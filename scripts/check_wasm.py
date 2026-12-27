"""Exercise the browser module in Node and compare decoded inputs with the native package."""

import base64
import hashlib
import json
import subprocess
from pathlib import Path

from PIL import Image

from teeny_tiny_pixels import pixelate

ROOT = Path(__file__).resolve().parents[1]


def verify():
    manifest = json.loads((ROOT / "docs/gallery.json").read_text(encoding="utf8"))
    sizes = (
        1,
        3,
        5,
        8,
        12,
        15,
        20,
        25,
        27,
        28,
        29,
        30,
        31,
        32,
        33,
        48,
        64,
        128,
        160,
        (1, 5),
        (15, 30),
        (127, 104),
        (160, 2),
    )
    count = cells = previews = 0
    for name, info in manifest["inputs"].items():
        with Image.open(ROOT / info["path"]) as src:
            image = src.convert("RGBA")
        request = {
            "image": base64.b64encode(image.tobytes()).decode("ascii"),
            "dimensions": image.size,
            "sizes": sizes,
        }
        reply = subprocess.run(
            ["node", "scripts/wasm_cases.cjs"],
            input=json.dumps(request),
            cwd=ROOT,
            text=True,
            stdout=subprocess.PIPE,
            check=True,
        )
        result = json.loads(reply.stdout)
        for i, (edge, entry) in enumerate(zip((*sizes, 30), result["out"], strict=True)):
            grid = pixelate(image, size=edge, remove_background=i < len(sizes))
            data = grid.to_image().convert("RGBA").tobytes()
            pixels = base64.b64decode(entry.pop("pixels"))
            if data != pixels or grid.to_dict() != entry:
                differences = sum(a != b for a, b in zip(data, pixels, strict=True))
                raise ValueError(
                    f"Native and WASM differ for {name} at {edge}, {differences} channels"
                )
            count += 1
            cells += grid.indices.size
        for path, record in manifest["outputs"].items():
            if record["input"] != name:
                continue
            n = record["size"]
            with Image.open(ROOT / path) as preview:
                raw = preview.convert("RGBA").resize((n, n), Image.Resampling.NEAREST)
            expected = hashlib.sha256(raw.tobytes()).hexdigest()
            if expected != record["rgba"] or result["hashes"][n - 1] != expected:
                raise ValueError(f"Preview differs for {path}")
            previews += 1
        print(name, "ok", flush=True)
    if previews != len(manifest["outputs"]):
        raise ValueError("Missing gallery previews")
    print(f"Verified {count} native/WASM pairs, {cells} cells and {previews} gallery grids.")


if __name__ == "__main__":
    verify()
