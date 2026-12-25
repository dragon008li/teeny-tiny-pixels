import json
import unittest
from contextlib import redirect_stderr
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory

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
        self.palette = self.folder / "palette.json"
        Image.linear_gradient("L").resize((80, 40)).save(self.source)
        self.palette.write_text('["#000000", "#999999", "#FFFFFF"]', encoding="utf-8")

    def convert(self, *options):
        main([str(p) for p in (self.source, self.png, *options)])

    def test_cli_palette_and_grid_reuse(self):
        self.convert(
            "--size", "18x12", "--palette", self.palette, "--json", self.grid, "--scale", 3
        )
        doc = json.loads(self.grid.read_text("utf-8"))
        self.assertEqual(doc["palette"], ["#000000", "#999999", "#FFFFFF"])
        self.assertEqual((doc["width"], doc["height"]), (18, 12))
        with Image.open(self.png) as image:
            self.assertEqual(image.size, (54, 36))
            for y, row in enumerate(doc["indices"]):
                for x, index in enumerate(row):
                    expected = bytes.fromhex(doc["palette"][index][1:])
                    self.assertEqual(image.getpixel((x * 3, y * 3)), tuple(expected))
        self.convert("--size", "16", "--palette", self.grid, "--colors", "2", "--detail", "0")
        with Image.open(self.png) as image:
            self.assertEqual(image.size, (16, 8))
            self.assertEqual(len(image.getcolors()), 2)

    def test_auto_color_cli_matches_python(self):
        self.convert("--size", "30", "--colors", "auto", "--json", self.grid)
        with Image.open(self.source) as source:
            expected = pixelate(source, 30, colors="auto")
        self.assertEqual(json.loads(self.grid.read_text("utf-8")), expected.to_dict())
        with Image.open(self.png) as result:
            self.assertEqual(result.tobytes(), expected.to_image().tobytes())

    def test_errors_report_cause_without_overwriting_input(self):
        self.palette.write_text('{"invalid": true}', encoding="utf-8")
        original = self.source.read_bytes()
        for options in (
            ("--size", "8x"),
            ("--size", "0"),
            ("--palette", self.palette),
            ("--json", self.source),
            ("--json", self.png),
            ("--scale", "0"),
            ("--colors", "-1"),
            ("--colors", "other"),
        ):
            with self.subTest(options=options):
                stream = StringIO()
                with redirect_stderr(stream), self.assertRaises(SystemExit) as error:
                    self.convert(*options)
                self.assertEqual(error.exception.code, 2)
                self.assertIn("error:", stream.getvalue())
                self.assertFalse(self.png.exists())
        self.assertEqual(self.source.read_bytes(), original)
