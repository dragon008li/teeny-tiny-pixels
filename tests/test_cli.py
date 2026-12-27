import json
import subprocess
import sys
import unittest
from contextlib import redirect_stderr
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

import numpy as np
from PIL import Image

from teeny_tiny_pixels import pixelate
from teeny_tiny_pixels.__main__ import main


class CommandTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.source = self.folder / "样本 image.png"
        self.png = self.folder / "tiny.png"
        self.grid = self.folder / "tiny.json"
        image = Image.new("RGB", (100, 60), "#FFFFFF")
        image.paste("#2244AA", (23, 16, 77, 44))
        image.paste("#EF3152", (23, 16, 38, 44))
        image.save(self.source)

    def convert(self, *options):
        main([str(p) for p in (self.source, self.png, *options)])

    def assert_cli_error(self, *args):
        stream = StringIO()
        with redirect_stderr(stream), self.assertRaises(SystemExit) as error:
            main([str(p) for p in args])
        self.assertEqual(error.exception.code, 2)
        self.assertIn("error:", stream.getvalue())
        self.assertNotIn("Traceback", stream.getvalue())
        return stream.getvalue()

    def test_default_module_command_matches_python(self):
        subprocess.run(
            [sys.executable, "-m", "teeny_tiny_pixels", self.source, self.png, "--json", self.grid],
            check=True,
        )
        with Image.open(self.source) as source:
            expected = pixelate(source)
        self.assertEqual(json.loads(self.grid.read_text("utf-8")), expected.to_dict())
        with Image.open(self.png) as result:
            self.assertEqual(result.size, (30, 30))
            self.assertEqual(result.format, "PNG")
            self.assertEqual(result.mode, "RGBA")
            self.assertEqual(result.tobytes(), expected.to_image().tobytes())

    def test_json_cells_reproduce_every_scaled_png_pixel(self):
        self.convert("--size", "24x32", "--json", self.grid, "--scale", 3)
        doc = json.loads(self.grid.read_text("utf-8"))
        self.assertEqual(set(doc), {"width", "height", "palette", "indices"})
        self.assertEqual((doc["width"], doc["height"]), (24, 32))
        self.assertEqual(doc["palette"], sorted(set(doc["palette"])))
        indices = np.array(doc["indices"])
        self.assertEqual(indices.shape, (32, 24))
        self.assertEqual(set(indices.flat), set(range(-1, len(doc["palette"]))))
        colors = [(*bytes.fromhex(entry[1:]), 255) for entry in doc["palette"]]
        pixels = np.array([*colors, (0, 0, 0, 0)], dtype=np.uint8)[indices]
        with Image.open(self.png) as image:
            self.assertEqual(image.size, (72, 96))
            np.testing.assert_array_equal(image, pixels.repeat(3, axis=0).repeat(3, axis=1))

    def test_square_size_and_keep_background(self):
        self.convert("--size", 19, "--keep-background", "--json", self.grid)
        with Image.open(self.source) as source:
            expected = pixelate(source, 19, remove_background=False)
            self.assertNotEqual(expected.to_dict(), pixelate(source, 19).to_dict())
        self.assertEqual(json.loads(self.grid.read_text("utf-8")), expected.to_dict())
        with Image.open(self.png) as image:
            self.assertEqual(image.size, (19, 19))
            self.assertEqual(image.tobytes(), expected.to_image().tobytes())

    def test_exif_orientation(self):
        with Image.open(self.source) as source:
            data = np.asarray(source)
        tagged = Image.fromarray(data)
        tagged.getexif()[274] = 6
        tagged.save(self.source, exif=tagged.getexif())
        self.convert("--size", "18X13")
        expected = pixelate(np.rot90(data, -1), (18, 13))
        with Image.open(self.png) as result:
            np.testing.assert_array_equal(result, expected.to_image())

    def test_transparent_png_and_empty_palette(self):
        Image.new("RGBA", (24, 43), (255, 0, 0, 0)).save(self.source)
        self.convert("--size", "1x4", "--json", self.grid, "--scale", 2)
        self.assertEqual(
            json.loads(self.grid.read_text("utf-8")),
            {"width": 1, "height": 4, "palette": [], "indices": [[-1]] * 4},
        )
        with Image.open(self.png) as image:
            self.assertEqual(image.size, (2, 8))
            self.assertEqual(image.mode, "RGBA")
            self.assertEqual(image.tobytes(), bytes(2 * 8 * 4))

    def test_invalid_settings_and_removed_options(self):
        original = self.source.read_bytes()
        for options in (
            ("--size", "8x"),
            ("--size", "1x2x3"),
            ("--size", "0"),
            ("--size", "161"),
            ("--size", "160x161"),
            ("--scale", "0"),
            ("--scale", "2.5"),
            ("--scale", "9999999"),
            ("--colors", "auto"),
            ("--palette", self.grid),
            ("--detail", "1"),
            ("--lines",),
        ):
            with self.subTest(options=options):
                self.assert_cli_error(self.source, self.png, *options)
                self.assertFalse(self.png.exists())
                self.assertFalse(self.grid.exists())
        self.assertEqual(self.source.read_bytes(), original)

    def test_path_collisions_and_wrong_extension_preserve_input(self):
        original = self.source.read_bytes()
        for paths in (
            (self.source, self.source),
            (self.source, self.png, "--json", self.source),
            (self.source, self.png, "--json", self.png),
            (self.source, self.folder / "out.jpg"),
        ):
            with self.subTest(paths=paths):
                self.assert_cli_error(*paths)
                self.assertFalse(self.png.exists())
        self.assertEqual(self.source.read_bytes(), original)

    def test_distinct_names_for_the_same_file_are_rejected(self):
        original = self.source.read_bytes()
        self.png.write_bytes(original)
        with patch.object(Path, "samefile", return_value=True):
            self.assertIn("distinct", self.assert_cli_error(self.source, self.png))
        self.assertEqual(self.png.read_bytes(), original)
        self.assertEqual(self.source.read_bytes(), original)

    def test_unreadable_and_oversized_input(self):
        self.source.write_bytes(b"not a picture")
        self.assert_cli_error(self.source, self.png)
        Image.new("L", (16_385, 1)).save(self.source)
        self.assertIn("16,384", self.assert_cli_error(self.source, self.png))
        self.assertFalse(self.png.exists())
