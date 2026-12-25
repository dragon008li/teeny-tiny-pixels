import hashlib
import json
import unittest

import numpy as np
from PIL import Image

from teeny_tiny_pixels import pixelate


def gradient(width=191, height=113):
    y, x = np.mgrid[:height, :width]
    return np.stack([x * 255 // width, y * 255 // height, (x + 2 * y) % 256], axis=-1).astype(
        np.uint8
    )


class GridTests(unittest.TestCase):
    def test_integer_size_preserves_aspect_ratio(self):
        source = gradient(120, 90)
        self.assertEqual(pixelate(source).indices.shape, (24, 32))
        self.assertEqual(pixelate(source.transpose(1, 0, 2), 16).indices.shape, (16, 12))

    def test_explicit_size_and_one_pixel_axes(self):
        for size in ((19, 13), (1, 15), (13, 1), (1, 1), (200, 4)):
            with self.subTest(size=size):
                result = pixelate(gradient(), size, colors=8)
                self.assertEqual(result.to_image().size, size)
                self.assertEqual(result.indices.shape, size[::-1])

    def test_free_rgb_round_trip(self):
        source = gradient(27, 14)[:, ::-1]
        before = source.copy()
        result = pixelate(source, (27, 14))
        np.testing.assert_array_equal(source, before)
        np.testing.assert_array_equal(result.to_image(), before)

    def test_grayscale(self):
        result = pixelate(gradient()[..., 0], 32, colors=6)
        image = np.asarray(result.to_image())
        np.testing.assert_array_equal(image[..., 0], image[..., 1])
        np.testing.assert_array_equal(image[..., 1], image[..., 2])

    def test_exif_orientation_and_rgb_order(self):
        source = Image.fromarray(gradient(12, 6))
        source.getexif()[274] = 6
        result = pixelate(source, 12)
        expected = np.rot90(np.asarray(source), -1)
        np.testing.assert_array_equal(result.to_image(), expected)
        self.assertEqual(source.size, (12, 6))

    def test_uniform_colors_survive_reduction(self):
        for color in ((0, 0, 0), (255, 255, 255), (52, 77, 100), (90, 55, 21)):
            source = np.full((79, 56, 3), color, dtype=np.uint8)
            reduced = pixelate(source, (13, 11), colors=4)
            self.assertEqual(len(reduced.palette), 1)
            np.testing.assert_array_equal(reduced.to_image(), np.full((11, 13, 3), color))

    def test_fixed_palette_is_compact_and_ordered(self):
        source = np.array([[[255, 0, 0], [0, 0, 255]]], np.uint8)
        palette = ["#0000ff", "#00ff00", (255, 0, 0), "#FF0000"]
        grid = pixelate(source, (2, 1), palette=palette)
        self.assertEqual(grid.palette, ("#0000FF", "#FF0000"))
        np.testing.assert_array_equal(grid.indices, [[1, 0]])
        np.testing.assert_array_equal(grid.to_image(), source)

    def test_fixed_budget_and_unused_colors(self):
        palette = np.arange(0, 256, 8, dtype=np.uint8)[:, None].repeat(3, axis=1)
        grid = pixelate(gradient(), 41, colors=4, palette=palette)
        available = {"#" + row.tobytes().hex().upper() for row in palette}
        self.assertLessEqual(len(grid.palette), 4)
        self.assertTrue(set(grid.palette) <= available)
        self.assertEqual(set(grid.indices.ravel()), set(range(len(grid.palette))))

    def test_automatic_palette_and_repeatability(self):
        source = gradient()
        for cap in (1, 2, 8, 24, 256):
            with self.subTest(cap=cap):
                a = pixelate(source, (32, 22), colors=cap)
                b = pixelate(Image.fromarray(source), (32, 22), colors=cap)
                self.assertEqual(a.to_dict(), b.to_dict())
                self.assertLessEqual(len(a.palette), cap)
                self.assertGreaterEqual(len(a.palette), 1)
                self.assertEqual(set(a.indices.ravel()), set(range(len(a.palette))))

    def test_json_and_magnification(self):
        grid = pixelate(gradient(), (9, 7), colors=5)
        doc = json.loads(json.dumps(grid.to_dict()))
        self.assertEqual((doc["width"], doc["height"]), (9, 7))
        self.assertEqual(doc["palette"], list(grid.palette))
        self.assertEqual(doc["indices"], grid.indices.tolist())
        full = np.asarray(grid.to_image()).repeat(5, axis=0).repeat(5, axis=1)
        np.testing.assert_array_equal(grid.to_image(5), full)

    def test_invalid_parameters(self):
        for size in (True, 0, -1, (5, 0), (1.2, 5), (1, 2, 3), (10000, 10000)):
            with self.subTest(size=size), self.assertRaises(ValueError):
                pixelate(gradient(), size)
        for colors in (True, -1, 0, 2.5, 257):
            with self.subTest(colors=colors), self.assertRaises(ValueError):
                pixelate(gradient(), colors=colors)
        for detail in (-0.01, 1.1, float("inf"), float("nan"), True, "one"):
            with self.subTest(detail=detail), self.assertRaises(ValueError):
                pixelate(gradient(), detail=detail)
        for palette in ([], ["red"], ["#FFF"], [[1, 2, 256]], [[0.5, 2, 3]], [[1, 2]]):
            with self.subTest(palette=palette), self.assertRaises(ValueError):
                pixelate(gradient(), palette=palette)
        for scale in (False, 0, 1.5, -1, 99999):
            with self.subTest(scale=scale), self.assertRaises(ValueError):
                pixelate(gradient(), 5).to_image(scale)

    def test_invalid_arrays(self):
        for data in (
            np.zeros((1, 2)),
            np.zeros((1, 0, 3), np.uint8),
            np.zeros((1, 1, 5), np.uint8),
        ):
            with self.assertRaises(ValueError):
                pixelate(data)


class AutoColorTests(unittest.TestCase):
    def test_solid_and_flat_images_keep_exact_colors(self):
        pixels = np.array(
            [[[254, 128, 38], [17, 43, 62], [255, 255, 255], [33, 201, 255]]], np.uint8
        )
        for length in range(1, 5):
            source = np.tile(pixels[:, :length], (4, 3, 1))
            grid = pixelate(source, source.shape[1::-1], colors="auto")
            self.assertEqual(len(grid.palette), length)
            np.testing.assert_array_equal(grid.to_image(), source)

    def test_resolution_and_color_diversity_change_the_budget(self):
        ramp = gradient(192, 192)
        fine = pixelate(ramp, 96, colors="auto")
        tiny = pixelate(ramp, 12, colors="auto")
        gray = pixelate(ramp[:, :, 0], 96, colors="auto")
        self.assertLess(len(tiny.palette), len(fine.palette))
        self.assertLess(len(gray.palette), len(fine.palette))
        self.assertLessEqual(len(fine.palette), 64)
        self.assertEqual(fine.to_dict(), pixelate(ramp, 96, colors="auto").to_dict())

    def test_rare_accents_remain_visible(self):
        image = np.empty((40, 80, 3), np.uint8)
        image[:] = np.linspace(36, 126, 80).astype(np.uint8)[None, :, None]
        image[3, 3] = [255, 0, 0]
        image[5, 53] = [0, 241, 255]
        auto = pixelate(image, (80, 40), colors="auto")
        self.assertLess(len(auto.palette), 32)
        self.assertEqual(auto.to_image().getpixel((3, 3)), (255, 0, 0))
        self.assertEqual(auto.to_image().getpixel((53, 5)), (0, 241, 255))

    def test_transparent_padding_does_not_inflate_the_budget(self):
        patch = gradient(23, 17)
        padded = np.zeros((38, 48, 4), np.uint8)
        padded[..., :3] = gradient(48, 38)
        empty = pixelate(padded, (48, 38), colors="auto")
        self.assertEqual(empty.palette, ())
        self.assertTrue((empty.indices == -1).all())
        padded[5:22, 7:30, :3] = patch
        padded[5:22, 7:30, 3] = 255
        small = pixelate(patch, (23, 17), colors="auto")
        large = pixelate(padded, (48, 38), colors="auto")
        self.assertEqual(large.palette, small.palette)
        np.testing.assert_array_equal(large.indices[5:22, 7:30], small.indices)
        self.assertTrue((large.indices[padded[..., 3] == 0] == -1).all())

    def test_auto_is_distinct_from_manual_and_free_rgb(self):
        data = gradient(90, 60)
        self.assertEqual(pixelate(data).to_dict(), pixelate(data, colors=None).to_dict())
        self.assertLessEqual(len(pixelate(data, colors=13).palette), 13)
        for value in ("", "AUTO", "32", "full", -1):
            with self.subTest(value=value), self.assertRaises(ValueError):
                pixelate(data, colors=value)
        with self.assertRaisesRegex(ValueError, "fixed palette"):
            pixelate(data, colors="auto", palette=["#000000"])


class AlphaTests(unittest.TestCase):
    def test_transparent_rgb_never_affects_output(self):
        source = np.zeros((95, 147, 4), dtype=np.uint8)
        source[10:59, 20:80, :3] = gradient(60, 49)
        source[10:59, 20:80, 3] = 255
        a = pixelate(source, (21, 15), colors=8)
        source[source[..., 3] == 0, :3] = (240, 17, 96)
        b = pixelate(source, (21, 15), colors=8)
        self.assertEqual(a.to_dict(), b.to_dict())
        self.assertEqual(a.indices[0, 0], -1)
        self.assertGreaterEqual(a.indices[4, 7], 0)
        self.assertEqual(a.to_image().getpixel((0, 0)), (0, 0, 0, 0))

    def test_half_coverage_uses_center(self):
        source = np.zeros((2, 4, 4), dtype=np.uint8)
        source[:, [0, 3]] = (255, 0, 0, 255)
        grid = pixelate(source, (2, 1), palette=["#FF0000", "#00FFFF"])
        np.testing.assert_array_equal(grid.indices, [[-1, 0]])
        self.assertEqual(grid.palette, ("#FF0000",))

    def test_empty_and_semitransparent(self):
        source = np.zeros((15, 25, 4), dtype=np.uint8)
        grid = pixelate(source, 10, colors=2)
        self.assertEqual(grid.palette, ())
        self.assertTrue((grid.indices == -1).all())
        self.assertIsNone(grid.to_image(4).getbbox())
        source[:, :10] = (5, 20, 200, 127)
        source[:, 10:] = (245, 200, 100, 128)
        grid = pixelate(source, (5, 3))
        self.assertTrue((grid.indices[:, :2] == -1).all())
        self.assertTrue((grid.indices[:, 2:] >= 0).all())

    def test_paletted_transparency(self):
        source = Image.new("P", (4, 2), 0)
        source.putpalette([255, 0, 0, 0, 0, 255])
        source.info["transparency"] = 0
        source.putpixel((2, 0), 1)
        grid = pixelate(source, 4)
        self.assertEqual(grid.palette, ("#0000FF",))
        self.assertEqual(grid.indices[0, 2], 0)
        self.assertEqual((grid.indices < 0).sum(), 7)


class StructureTests(unittest.TestCase):
    def test_reference_rgb_for_a_30_by_30_grid(self):
        y, x = np.mgrid[:360, :360]
        source = np.stack((x * 2 // 3, y * 2 // 3, (x + y) // 3), axis=-1).astype(np.uint8)
        source[abs(2 * y - x - 87) < 5] = [19, 26, 41]
        source[(x - 150) ** 2 + (y - 190) ** 2 < 13**2] = [245, 244, 151]
        palette = np.indices((4, 4, 4)).reshape(3, -1).T * 85
        grid = pixelate(source, (30, 30), palette=palette, colors=24)
        self.assertEqual(len(grid.palette), 24)
        self.assertEqual(
            hashlib.sha256(grid.to_image().tobytes()).hexdigest(),
            "f54f1847a0beff875f8837e82b57291452a34cae88f9de5a3c7090af6ce4c739",
        )

    def test_slanted_strokes_survive_two_color_mapping(self):
        y, x = np.mgrid[:288, :288]
        target = np.where(abs(y - 28 - 0.45 * x) < 2, 21, 231).astype(np.uint8)
        for axis in (0, 1):
            for dark in (True, False):
                source = target if dark else 255 - target
                result = pixelate(
                    source.swapaxes(0, axis), 24, lines=True, palette=["#111111", "#EEEEEE"]
                )
                stroke = result.indices.swapaxes(0, axis) == (0 if dark else 1)
                np.testing.assert_array_equal(stroke.sum(0), np.ones(24))
                self.assertTrue((abs(np.diff(stroke.argmax(0))) <= 1).all())

    def test_stroke_protection_leaves_a_real_gap(self):
        source = np.full((144, 288), 233, np.uint8)
        source[48:51, :] = 18
        source[48:51, 108:144] = 233
        grid = pixelate(source, 24, palette=["#111111", "#EEEEEE"], lines=True)
        expected = np.ones(24)
        expected[9:12] = 0
        np.testing.assert_array_equal((grid.indices == 0).sum(axis=0), expected)

    def test_zero_detail_skips_additional_strokes(self):
        source = gradient(160, 96)
        a = pixelate(source, 16, lines=True, detail=0)
        b = pixelate(source, 16, lines=False, detail=0)
        self.assertEqual(a.to_dict(), b.to_dict())

    def test_line_and_highlight_survive_area_reduction(self):
        for background, stroke, point in [(25, 214, 255), (219, 25, 0)]:
            source = np.full((192, 192, 3), background, np.uint8)
            source[:, 89:91] = stroke
            source[40:44, 40:44] = point
            area = np.asarray(pixelate(source, 16, detail=0).to_image()).astype(int)[..., 0]
            detail = np.asarray(pixelate(source, 16).to_image()).astype(int)[..., 0]
            for y, x in [(3, 3), (7, 7)]:
                self.assertGreater(
                    abs(detail[y, x] - background), abs(area[y, x] - background) + 15
                )
            self.assertLess(abs(detail[7, 6] - background), 8)
            self.assertLess(abs(detail[7, 8] - background), 8)
