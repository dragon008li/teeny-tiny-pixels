"""Render the public sample set with the installed engine and verify exact RGBA results."""

import argparse
import hashlib
import io
import json
from importlib.metadata import version
from pathlib import Path

from PIL import Image

from teeny_tiny_pixels import pixelate

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
SAMPLES = json.loads((WEB / "gallery.json").read_text(encoding="utf-8"))
EDGES = (5, 8, 15, 30)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def build(check):
    manifest = {"version": version("teeny-tiny-pixels"), "inputs": {}, "outputs": {}}

    def save(path, data):
        if check:
            if not path.is_file() or path.read_bytes() != data:
                raise ValueError(f"Different artifact: {path.relative_to(ROOT)}")
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)

    def image_file(path, picture):
        buf = io.BytesIO()
        picture.save(buf, format="PNG", optimize=True)
        save(path, buf.getvalue())

    for record in SAMPLES:
        key = record["id"]
        src = WEB / "gallery" / f"{key}.png"
        with Image.open(src) as source:
            image = source.convert("RGBA")
        manifest["inputs"][key] = {
            "path": src.relative_to(ROOT).as_posix(),
            "origin": record["credit"],
            "sha256": digest(src.read_bytes()),
        }
        preview = Image.new("RGBA", (1200, 240), "#f5f4ee")
        thumb = image.copy()
        thumb.thumbnail((224, 224), Image.Resampling.LANCZOS)
        preview.alpha_composite(thumb, ((240 - thumb.width) // 2, (240 - thumb.height) // 2))
        for i, n in enumerate(EDGES, start=1):
            grid = pixelate(image, n)
            rgba = grid.to_image().convert("RGBA")
            enlarged = grid.to_image(240 // n).convert("RGBA")
            preview.alpha_composite(enlarged, (i * 240, 0))
            step = WEB / "steps" / f"{key}-{n}.png"
            image_file(step, enlarged)
            manifest["outputs"][step.relative_to(ROOT).as_posix()] = {
                "input": key,
                "size": n,
                "scale": 240 // n,
                "colors": len(grid.palette),
                "filled": int((grid.indices >= 0).sum()),
                "rgba": digest(rgba.tobytes()),
            }
        for i in range(1, 5):
            preview.paste("#ffffff", (240 * i - 1, 0, 240 * i + 1, 240))
        image_file(ROOT / "docs" / "gallery" / f"{key}.png", preview.convert("RGB"))
    save(ROOT / "docs" / "gallery.json", (json.dumps(manifest, indent=2) + "\n").encode())
    print(f"{len(SAMPLES)} images, {len(manifest['outputs'])} grids, version {manifest['version']}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    build(parser.parse_args().check)
