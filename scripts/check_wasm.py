"""Compare native Python and WebAssembly with identical decoded RGBA inputs."""

import base64
import json
import re
import subprocess
from pathlib import Path

from PIL import Image

from teeny_tiny_pixels import pixelate

ROOT = Path(__file__).resolve().parents[1]


def main():
    samples = json.loads((ROOT / "web" / "gallery.json").read_text(encoding="utf-8"))
    dusk = json.loads((ROOT / "examples" / "dusk.json").read_text(encoding="utf-8"))
    manifest = json.loads((ROOT / "docs" / "gallery.json").read_text(encoding="utf-8"))
    pending = manifest["outputs"].copy()
    table = (ROOT / "docs" / "auto-color.md").read_text(encoding="utf-8")
    counts = {
        name: [int(x) for x in values.split("|") if x.strip()]
        for name, values in re.findall(r"\.\./web/gallery/([\w-]+)\.png\)\s*\|([ 0-9|]+)", table)
    }
    tested = 0
    cells = 0
    for entry in samples:
        with Image.open(ROOT / "web" / "gallery" / (entry["id"] + ".png")) as original:
            image = original.convert("RGBA")
        settings = [
            {"size": entry["size"], "colors": entry["colors"], "lines": entry["lines"]},
            {"size": 24, "colors": 4},
            {"size": 36, "palette": dusk, "lines": True},
            {"size": (31, 27), "colors": 16, "detail": 0.25},
            {"size": 32},
            {"size": 48, "detail": 0},
            {"size": 24, "colors": "auto"},
            {"size": 48, "colors": "auto"},
            {"size": 64, "colors": "auto"},
            {"size": 96, "colors": "auto"},
            {"size": (41, 29), "colors": "auto", "detail": 0.5, "lines": True},
        ]
        payload = {
            "sample": entry["id"],
            "image": base64.b64encode(image.tobytes()).decode("ascii"),
            "dimensions": image.size,
            "cases": settings,
        }
        run = subprocess.run(
            ["node", "scripts/wasm_cases.cjs"],
            cwd=ROOT,
            input=json.dumps(payload),
            text=True,
            capture_output=True,
            timeout=90,
            check=False,
        )
        if run.returncode:
            raise RuntimeError(run.stderr)
        results = json.loads(run.stdout)
        for path, actual in results["previews"].items():
            expected = pending.pop(path, None)
            if not expected or any(expected.get(k) != v for k, v in actual.items()):
                raise RuntimeError(f"Website differs from the gallery manifest: {path}")
        observed = []
        for config, js in zip(settings, results["grids"], strict=True):
            native = pixelate(image, **config)
            pixels = base64.b64decode(js.pop("pixels"))
            if js != native.to_dict() or native.to_image().convert("RGBA").tobytes() != pixels:
                raise RuntimeError(f"Mismatch on {entry['id']} with {config}")
            if config.get("colors") == "auto" and isinstance(config["size"], int):
                observed.append(len(native.palette))
            tested += 1
            cells += native.indices.size
        if counts.get(entry["id"]) != observed:
            raise RuntimeError(f"Auto count table is stale for {entry['id']}: {observed}")
    if pending:
        raise RuntimeError(f"Missing website previews: {sorted(pending)}")
    print(f"Matched {tested} grids and {cells:,} cells, including colors, labels and alpha")
    print(f"Matched {len(manifest['outputs'])} website previews to the gallery manifest")


if __name__ == "__main__":
    main()
