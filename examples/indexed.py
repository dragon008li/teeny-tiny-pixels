"""Export an indexed grid and a scaled preview using a fixed six-color palette."""

import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image

from teeny_tiny_pixels import pixelate


def main():
    here = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser()
    parser.add_argument("image", type=Path, nargs="?", default=here / "source.png")
    parser.add_argument("--out", type=Path, default=Path("example-output"))
    args = parser.parse_args()
    palette = json.loads((here / "dusk.json").read_text(encoding="utf8"))
    with Image.open(args.image) as source:
        grid = pixelate(source, size=36, palette=palette, lines=True)
    args.out.mkdir(parents=True, exist_ok=True)
    grid.to_image().save(args.out / "native.png")
    grid.to_image(scale=16).save(args.out / "preview.png")
    (args.out / "grid.json").write_text(json.dumps(grid.to_dict()) + "\n", encoding="utf8")
    visible = grid.indices[grid.indices >= 0]
    for color, count in zip(grid.palette, np.bincount(visible), strict=True):
        print(color, int(count))


if __name__ == "__main__":
    main()
