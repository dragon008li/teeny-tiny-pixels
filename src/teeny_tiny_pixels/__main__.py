import argparse
import json
from itertools import combinations
from pathlib import Path

from PIL import Image

from . import pixelate


def _size(text):
    parts = text.lower().split("x")
    if len(parts) not in (1, 2) or not all(part.isdecimal() for part in parts):
        raise argparse.ArgumentTypeError("size must look like 30 or 24x32")
    return int(parts[0]) if len(parts) == 1 else tuple(map(int, parts))


def main(argv=None):
    parser = argparse.ArgumentParser(
        prog="teeny-tiny-pixels",
        description="Turn an image into full-color pixel art and save it as PNG.",
        allow_abbrev=False,
    )
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path, help="output PNG file")
    parser.add_argument(
        "--size", type=_size, default=30, help="square side or WIDTHxHEIGHT (1..160, default 30)"
    )
    parser.add_argument(
        "--keep-background", action="store_true", help="keep solid edge-connected backgrounds"
    )
    parser.add_argument("--scale", type=int, default=1, help="integer PNG magnification")
    parser.add_argument("--json", type=Path, help="also save the palette and unscaled index grid")
    args = parser.parse_args(argv)
    if args.output.suffix.lower() != ".png":
        parser.error("output must have a .png extension")
    try:
        paths = [p.resolve() for p in (args.input, args.output, args.json) if p]
        for a, b in combinations(paths, 2):
            if a == b or (a.exists() and b.exists() and a.samefile(b)):
                parser.error("input and output paths must all be distinct")
        with Image.open(args.input) as image:
            result = pixelate(image, args.size, remove_background=not args.keep_background)
        result.to_image(args.scale).save(args.output, format="PNG")
        if args.json:
            args.json.write_text(json.dumps(result.to_dict()) + "\n", encoding="utf-8")
    except (TypeError, ValueError, OSError, RuntimeError, Image.DecompressionBombError) as problem:
        parser.error(str(problem))


if __name__ == "__main__":
    main()
