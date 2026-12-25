"""Reproduce the gallery, controlled comparisons and their verification manifest."""

import argparse
import hashlib
import io
import json
from pathlib import Path

from PIL import Image

from teeny_tiny_pixels import pixelate

ROOT = Path(__file__).resolve().parents[1]
GALLERY = ROOT / "web" / "gallery"
DOCS = ROOT / "docs"
SAMPLES = json.loads((ROOT / "web" / "gallery.json").read_text(encoding="utf-8"))
FIXED = json.loads((ROOT / "web" / "palettes.json").read_text(encoding="utf-8"))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def build(check):
    manifest = {"version": "0.3.0", "inputs": {}, "outputs": {}}

    def save(path, data):
        if check:
            if not path.exists() or path.read_bytes() != data:
                raise ValueError(f"Different artifact: {path.relative_to(ROOT)}")
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)

    def output(key, src, size, mode="pixelate", **options):
        with Image.open(GALLERY / f"{src}.png") as image:
            if mode == "nearest":
                w, h = image.size
                ow, oh = [max(1, (size * n + max(w, h) // 2) // max(w, h)) for n in (w, h)]
                x = [(i * 2 + 1) * w // (2 * ow) for i in range(ow)]
                y = [(i * 2 + 1) * h // (2 * oh) for i in range(oh)]
                rendered = Image.new("RGB", (ow, oh))
                rendered.putdata([image.getpixel((i, j)) for j in y for i in x])
                used = len(rendered.getcolors(65536))
            else:
                grid = pixelate(image, size, **options)
                rendered = grid.to_image()
                used = len(grid.palette)
        scale = max(1, 576 // max(rendered.size))
        preview = rendered.resize(tuple(n * scale for n in rendered.size), Image.Resampling.NEAREST)
        png = io.BytesIO()
        preview.save(png, format="PNG", optimize=True)
        path = DOCS / f"{key}.png"
        save(path, png.getvalue())
        manifest["outputs"][path.relative_to(ROOT).as_posix()] = {
            "input": src,
            "method": mode,
            "size": size,
            **options,
            "dimensions": rendered.size,
            "colors_used": used,
            "scale": scale,
            "rgba_sha256": digest(rendered.convert("RGBA").tobytes()),
        }

    def fixed(src, size, cap):
        with Image.open(GALLERY / f"{src}.png") as image:
            return pixelate(image, size, colors=cap).palette

    save(GALLERY / "cable.png", (ROOT / "examples" / "source.png").read_bytes())
    if FIXED["dusk"] != json.loads((ROOT / "examples" / "dusk.json").read_text(encoding="utf-8")):
        raise ValueError("The web and example Dusk palettes differ")
    for entry in SAMPLES:
        name = entry["id"]
        path = GALLERY / f"{name}.png"
        manifest["inputs"][name] = {
            "path": path.relative_to(ROOT).as_posix(),
            "origin": entry["credit"],
            "sha256": digest(path.read_bytes()),
        }
        output(f"gallery/{name}", name, entry["size"], colors=entry["colors"], lines=entry["lines"])

    output("compare/panda-auto", "panda", 64, colors="auto")
    palette = fixed("panda", 64, 24)
    for size in (24, 48, 96):
        output(f"compare/size-{size}", "panda", size, palette=palette)
    for count in (4, 8, 16, 32):
        output(f"compare/colors-{count}", "pilot", 48, colors=count)
    palette = fixed("chelsea", 48, 24)
    for detail in (0, 50, 100):
        output(f"compare/detail-{detail}", "chelsea", 48, palette=palette, detail=detail / 100)
    palette = fixed("cable", 48, 16)
    for lines in (False, True):
        output(
            "compare/lines-" + ("on" if lines else "off"), "cable", 48, palette=palette, lines=lines
        )
    for key, inks in FIXED.items():
        output(f"compare/{key}", "lake", 64, palette=inks)
    output("compare/nearest", "tram", 48, mode="nearest")
    output("compare/area", "tram", 48, detail=0)
    output("compare/structure", "tram", 48, detail=1)

    save(
        DOCS / "gallery.json", (json.dumps(manifest, ensure_ascii=False, indent=2) + "\n").encode()
    )
    print(
        "Verified" if check else "Generated",
        len(manifest["inputs"]),
        "sources and",
        len(manifest["outputs"]),
        "previews",
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true", help="check files without writing")
    build(parser.parse_args().check)
