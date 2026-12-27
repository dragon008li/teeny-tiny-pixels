import hashlib
import json
import unittest
from unittest.mock import patch

import numpy as np
from PIL import Image

from teeny_tiny_pixels import PixelGrid, pixelate
from teeny_tiny_pixels._native import convert


def gradient(width=191, height=113):
    y, x = np.mgrid[:height, :width]
    return np.stack([x * 255 // width, y * 255 // height, (x + 2 * y) % 256], axis=-1).astype(
        np.uint8
    )


class GridTests(unittest.TestCase):
    def test_thin_subject_uses_the_entire_long_axis(self):
        x = np.arange(361) % 24
        for thickness in (1, 4):
            stripe = np.full((thickness, 361, 3), [20, 30, 40], dtype=np.uint8)
            stripe[:, (x >= 3) & (x < 20)] = [224, 180, 109]
            for image in (stripe, stripe.transpose(1, 0, 2)):
                result = pixelate(image, size=15, remove_background=False)
                self.assertIn("#E0B46D", result.palette)
                self.assertNotIn("#141E28", result.palette)
                self.assertGreater(np.count_nonzero(result.indices >= 0), 8)

    def test_default_and_integer_sizes_are_square(self):
        source = gradient(120, 90)
        default = pixelate(source)
        self.assertEqual(default.indices.shape, (30, 30))
        self.assertEqual(default.to_dict(), pixelate(source, (30, 30), True).to_dict())
        portrait = source.transpose(1, 0, 2)
        self.assertEqual(pixelate(portrait, np.int64(16)).indices.shape, (16, 16))

    def test_explicit_size_and_extremes(self):
        for size in ((24, 32), (1, 15), (13, 1), (1, 1), (160, 1), (1, 160), (160, 160)):
            with self.subTest(size=size):
                grid = pixelate(gradient(), size)
                self.assertEqual(grid.to_image().size, size)
                self.assertEqual(grid.indices.shape, size[::-1])
                self.assertEqual(grid.indices.dtype, np.int32)
                self.assertTrue(grid.palette)
                self.assertTrue((grid.indices >= -1).all())
                self.assertTrue((grid.indices < len(grid.palette)).all())

    def test_noncontiguous_input_matches_pillow_and_is_not_modified(self):
        rgb = gradient(97, 46)
        rgba = np.asarray(Image.fromarray(rgb).convert("RGBA")).copy()
        for source in (rgb[:, ::-1], rgba[::-1, ::2], rgb[::-1, :, 0]):
            with self.subTest(shape=source.shape):
                before = source.copy()
                result = pixelate(source, (27, 14))
                expected = pixelate(Image.fromarray(before), (27, 14))
                self.assertEqual(result.to_dict(), expected.to_dict())
                np.testing.assert_array_equal(source, before)

    def test_grayscale(self):
        source = gradient()[..., 0]
        result = pixelate(source)
        self.assertEqual(result.to_dict(), pixelate(np.repeat(source[..., None], 3, 2)).to_dict())
        image = np.asarray(result.to_image())
        np.testing.assert_array_equal(image[..., 0], image[..., 1])
        np.testing.assert_array_equal(image[..., 1], image[..., 2])

    def test_exif_orientation_does_not_change_the_input(self):
        data = gradient(58, 39)
        source = Image.fromarray(data)
        source.getexif()[274] = 6
        result = pixelate(source, (31, 17))
        expected = pixelate(np.rot90(data, -1), (31, 17))
        self.assertEqual(result.to_dict(), expected.to_dict())
        self.assertNotEqual(result.to_dict(), pixelate(data, (31, 17)).to_dict())
        self.assertEqual(source.size, (58, 39))
        self.assertEqual(source.getexif()[274], 6)
        np.testing.assert_array_equal(source, data)

    def test_exact_visible_rgb_and_sorted_palette(self):
        red = (255, 15, 1, 255)
        blue = (0, 1, 254, 255)
        empty = (0, 0, 0, 0)
        black = (0, 0, 0, 255)
        rendered = np.array([[red, empty, blue], [black, blue, red]], np.uint8)
        with patch("teeny_tiny_pixels.convert", return_value=rendered):
            grid = pixelate(gradient(), (3, 2))
        self.assertEqual(grid.palette, ("#000000", "#0001FE", "#FF0F01"))
        np.testing.assert_array_equal(grid.indices, [[2, -1, 1], [0, 1, 2]])
        np.testing.assert_array_equal(grid.to_image(), rendered)

    def test_full_color_grid_matches_every_native_rgba_byte(self):
        source = np.asarray(Image.fromarray(gradient(209, 207)).convert("RGBA")).copy()
        source[:70, :90, 3] = 0
        grid = pixelate(source, (79, 75), remove_background=False)
        raw = convert(source, 79, 75, False)
        self.assertEqual(set(raw[..., 3].flat), {0, 255})
        colors = {"#" + rgb.tobytes().hex().upper() for rgb in raw[raw[..., 3] != 0, :3]}
        self.assertGreater(len(colors), 256)
        self.assertEqual(grid.palette, tuple(sorted(colors)))
        self.assertEqual(set(grid.indices.flat), set(range(-1, len(grid.palette))))
        np.testing.assert_array_equal(grid.to_image(), raw)

    def test_json_and_magnification(self):
        grid = pixelate(gradient(), (9, 7))
        doc = json.loads(json.dumps(grid.to_dict()))
        self.assertEqual((doc["width"], doc["height"]), (9, 7))
        self.assertEqual(doc["palette"], list(grid.palette))
        self.assertEqual(doc["indices"], grid.indices.tolist())
        full = np.asarray(grid.to_image()).repeat(5, axis=0).repeat(5, axis=1)
        np.testing.assert_array_equal(grid.to_image(scale=5), full)
        self.assertEqual(grid.to_dict(), doc)

    def test_fully_occupied_grid_renders_rgb(self):
        grid = PixelGrid(("#0000FF", "#FF0000"), np.array([[1, 0]], np.int32))
        self.assertEqual(grid.to_image().mode, "RGB")
        np.testing.assert_array_equal(grid.to_image(), [[[255, 0, 0], [0, 0, 255]]])


class InputTests(unittest.TestCase):
    def test_invalid_sizes(self):
        scalars = (False, 0, -1, 1.5, 161, 2**32 + 1, "30", None)
        pairs = ([], (), (1,), (1, 2, 3), (0, 1), (160, 161), (161, 1), (2, 1.0), (False, 4))
        for size in (*scalars, *pairs):
            with self.subTest(size=size), self.assertRaisesRegex(ValueError, "1..160"):
                pixelate(gradient(), size)

    def test_invalid_background_and_removed_options(self):
        for option in (1, 0, None, "false", 0.25):
            with (
                self.subTest(option=option),
                self.assertRaisesRegex(TypeError, "remove_background"),
            ):
                pixelate(gradient(), remove_background=option)
        for name, value in (("lines", False), ("detail", 1), ("colors", "auto"), ("palette", [])):
            with self.subTest(name=name), self.assertRaisesRegex(TypeError, name):
                pixelate(gradient(), **{name: value})

    def test_invalid_arrays_and_empty_images(self):
        for data in (
            np.zeros((1, 2)),
            np.zeros((0, 2), np.uint8),
            np.zeros((1, 0, 3), np.uint8),
            np.zeros((1, 1, 5), np.uint8),
            np.zeros((1, 1, 1), np.uint8),
            np.zeros((1, 1, 3, 1), np.uint8),
            np.zeros((3,), np.uint8),
            Image.new("RGBA", (0, 2)),
            None,
        ):
            with self.subTest(shape=getattr(data, "shape", None)), self.assertRaises(ValueError):
                pixelate(data)

    def test_input_limits_are_checked_before_decoding_or_copying(self):
        for shape in ((1, 16_385), (16_385, 1, 4), (4001, 8000, 3)):
            with self.subTest(shape=shape), self.assertRaisesRegex(ValueError, "32,000,000"):
                pixelate(np.broadcast_to(np.uint8(0), shape))
        oversized = Image.new("L", (16_385, 1))
        with (
            patch.object(oversized, "load", side_effect=AssertionError("unexpected decode")),
            self.assertRaisesRegex(ValueError, "16,384"),
        ):
            pixelate(oversized)

    def test_maximum_input_side_and_single_pixel_axes(self):
        for shape in ((1, 16_384), (16_384, 1), (1, 1)):
            with self.subTest(shape=shape):
                grid = pixelate(np.full(shape, 255, np.uint8), 15)
                self.assertEqual(grid.palette, ("#FFFFFF",))
                self.assertGreaterEqual(grid.indices[7, 7], 0)

    def test_invalid_preview_scales(self):
        grid = pixelate(gradient(), 5)
        for scale in (False, 0, 1.5, -1, 99999):
            with self.subTest(scale=scale), self.assertRaises(ValueError):
                grid.to_image(scale)

    def test_native_failure_is_not_an_empty_result(self):
        with (
            patch("teeny_tiny_pixels._native._core.ttp_pixelate_rgba", return_value=0),
            self.assertRaisesRegex(RuntimeError, "render"),
        ):
            pixelate(gradient())


class AlphaTests(unittest.TestCase):
    def test_transparent_padding_and_hidden_rgb_do_not_affect_the_subject(self):
        source = np.zeros((95, 147, 4), dtype=np.uint8)
        data = gradient(60, 49)
        source[10:59, 20:80, :3] = data
        source[10:59, 20:80, 3] = 255
        a = pixelate(source, (31, 27))
        source[source[..., 3] == 0, :3] = (240, 17, 96)
        b = pixelate(source, (31, 27))
        self.assertEqual(a.to_dict(), b.to_dict())
        self.assertEqual(a.to_dict(), pixelate(data, (31, 27), False).to_dict())
        self.assertEqual(a.indices[0, 0], -1)
        self.assertGreaterEqual(a.indices[13, 15], 0)
        self.assertEqual(a.to_image().getpixel((0, 0)), (0, 0, 0, 0))

    def test_fully_transparent_input(self):
        source = np.full((15, 25, 4), (120, 240, 37, 0), dtype=np.uint8)
        for remove_background in (True, False):
            grid = pixelate(source, (17, 10), remove_background)
            self.assertEqual(grid.palette, ())
            np.testing.assert_array_equal(grid.indices, np.full((10, 17), -1))
            self.assertEqual(grid.to_image(4).tobytes(), bytes(68 * 40 * 4))

    def test_semitransparent_inputs_produce_binary_alpha(self):
        source = np.zeros((80, 80, 4), np.uint8)
        source[10:70, 15:65] = (15, 75, 225, 210)
        grid = pixelate(source, 35)
        image = np.asarray(grid.to_image())
        self.assertEqual(set(image[..., 3].flat), {0, 255})
        self.assertEqual(image[17, 17, 3], 255)
        self.assertGreater(image[17, 17, 2], 200)
        self.assertTrue((image[grid.indices == -1] == 0).all())

    def test_paletted_transparency(self):
        source = Image.new("P", (29, 17), 0)
        source.putpalette([255, 0, 0, 0, 0, 255])
        source.info["transparency"] = 0
        source.paste(1, (6, 3, 23, 14))
        grid = pixelate(source)
        self.assertEqual(grid.to_dict(), pixelate(source.convert("RGBA")).to_dict())
        self.assertEqual(grid.to_image().getpixel((15, 15)), (0, 0, 255, 255))
        self.assertEqual(grid.to_image().getpixel((0, 0)), (0, 0, 0, 0))

    def test_only_edge_connected_plain_background_is_removed(self):
        source = np.full((90, 120, 3), 255, np.uint8)
        source[25:65, 20:100] = (218, 23, 47)
        source[35:55, 50:70] = 255
        masked = np.asarray(Image.fromarray(source).convert("RGBA")).copy()
        masked[..., 3] = 0
        masked[25:65, 20:100, 3] = 255
        auto = pixelate(source, 40)
        kept = pixelate(source, 40, remove_background=False)
        self.assertEqual(auto.to_dict(), pixelate(masked, 40).to_dict())
        self.assertEqual(auto.to_image().getpixel((20, 20)), (255, 255, 255, 255))
        self.assertEqual(auto.indices[8, 20], -1)
        self.assertGreaterEqual(kept.indices[8, 20], 0)

    def test_nonuniform_border_is_not_removed(self):
        data = gradient(123, 64)
        kept = pixelate(data, remove_background=False)
        self.assertEqual(pixelate(data).to_dict(), kept.to_dict())


class StructureTests(unittest.TestCase):
    def test_reference_rgba_for_a_30_by_30_grid(self):
        y, x = np.mgrid[:360, :360]
        source = np.stack((x * 2 // 3, y * 2 // 3, (x + y) // 3), axis=-1).astype(np.uint8)
        source[abs(2 * y - x - 87) < 5] = [19, 26, 41]
        source[(x - 150) ** 2 + (y - 190) ** 2 < 13**2] = [245, 244, 151]
        grid = pixelate(source)
        self.assertEqual(len(grid.palette), 784)
        self.assertEqual(
            hashlib.sha256(grid.to_image().tobytes()).hexdigest(),
            "8600c72c75e9fc9ed08d98d7f053e08c2114f3bac166ce0515ace0af6cb4dad6",
        )

    def test_uniform_color_is_preserved_in_the_centered_frame(self):
        for color in ((0, 0, 0), (255, 255, 255), (52, 77, 100), (90, 55, 21)):
            with self.subTest(color=color):
                source = np.full((40, 80, 3), color, dtype=np.uint8)
                grid = pixelate(source, 64)
                self.assertEqual(grid.palette, ("#" + bytes(color).hex().upper(),))
                self.assertEqual(grid.to_image().getbbox(), (2, 17, 62, 47))
                np.testing.assert_array_equal(grid.indices[17:47, 2:62], 0)

    def test_rectangular_size_stretches_the_prepared_square(self):
        data = np.full((80, 40, 3), (35, 78, 130), np.uint8)
        square = pixelate(data, 64).to_image()
        stretched = pixelate(data, (128, 64)).to_image()
        self.assertEqual(square.getbbox(), (17, 2, 47, 62))
        self.assertEqual(stretched.getbbox(), (34, 2, 94, 62))

    def test_thin_stroke_connects_shapes_without_filling_a_real_gap(self):
        data = np.zeros((160, 240, 4), np.uint8)
        ink = (11, 62, 102, 255)
        data[44:116, 8:68] = ink
        data[44:116, 172:232] = ink
        data[78:82, 68:172] = ink
        connected = pixelate(data, 30).indices >= 0
        self.assertTrue(connected[14:16, 2:28].any(0).all())
        self.assertFalse(connected[:13, 11:19].any())
        self.assertFalse(connected[17:, 11:19].any())
        data[:, 96:144] = 0
        separated = pixelate(data, 30).indices >= 0
        self.assertFalse(separated[:, 13:17].any())
        self.assertTrue(separated[15, 3] and separated[15, 26])

    def test_eye_highlight_inside_a_cell_and_across_four_cells(self):
        y, x = np.mgrid[:240, :240]
        for center in (105, 109):
            with self.subTest(center=center):
                image = np.full((240, 240, 3), 215, np.uint8)
                image[(x - 120) ** 2 + (y - 120) ** 2 < 50**2] = 21
                image[(x - center) ** 2 + (y - center) ** 2 < 5**2] = 255
                grid = pixelate(image, 24, remove_background=False)
                red = np.asarray(grid.to_image())[..., 0]
                spot = red[10:12, 10:12]
                if center == 105:
                    self.assertGreater(spot[0, 0], 140)
                else:
                    self.assertGreater(spot.min(), 40)
                self.assertGreater((spot.astype(int) - 21).sum(), 120)
                self.assertLess(red[12:14, 12:14].max(), 45)
                self.assertEqual(red[5, 5], 215)
