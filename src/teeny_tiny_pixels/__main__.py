import argparse
import json
from pathlib import Path

from PIL import Image

from . import pixelate


def _size(text):
    parts = text.lower().split("x")
    if len(parts) not in (1, 2) or not all(part.isdecimal() for part in parts):
        raise argparse.ArgumentTypeError("size must look like 32 or 48x32")
    return int(parts[0]) if len(parts) == 1 else tuple(map(int, parts))


def _colors(value):
    if value == "auto":
        return value
    try:
        return int(value)
    except ValueError as exc:
        raise argparse.ArgumentTypeError("use auto or a positive integer") from exc


def _palette(path):
    raw = json.loads(path.read_text(encoding="utf-8-sig"))
    if isinstance(raw, dict):
        raw = raw.get("palette")
    if not isinstance(raw, list):
        raise TypeError("palette file must contain an array or an object with a palette array")
    return raw


def main(argv=None):
    parser = argparse.ArgumentParser(
        prog="teeny-tiny-pixels",
        description="Turn an image into a small pixel grid and save it as PNG.",
    )
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path, help="output PNG file")
    parser.add_argument(
        "--size", type=_size, default=32, help="longest side or WIDTHxHEIGHT (default 32)"
    )
    parser.add_argument("--colors", type=_colors, help="auto or a maximum number of visible colors")
    parser.add_argument("--palette", type=Path, help="JSON array of #RRGGBB strings or RGB triples")
    parser.add_argument("--detail", type=float, default=1.0, help="feature enhancement from 0 to 1")
    parser.add_argument("--lines", action="store_true", help="boost thin continuous strokes")
    parser.add_argument("--scale", type=int, default=1, help="integer PNG magnification")
    parser.add_argument("--json", type=Path, help="also save the palette and unscaled index grid")
    args = parser.parse_args(argv)
    paths = [p.resolve() for p in (args.input, args.palette, args.output, args.json) if p]
    if len(set(paths)) != len(paths):
        parser.error("input and output paths must all be distinct")
    if args.output.suffix.lower() != ".png":
        parser.error("output must have a .png extension")
    try:
        palette = _palette(args.palette) if args.palette else None
        with Image.open(args.input) as image:
            result = pixelate(
                image,
                args.size,
                colors=args.colors,
                palette=palette,
                detail=args.detail,
                lines=args.lines,
            )
        result.to_image(args.scale).save(args.output, format="PNG")
        if args.json:
            args.json.write_text(json.dumps(result.to_dict()) + "\n", encoding="utf-8")
    except (TypeError, ValueError, OSError, Image.DecompressionBombError) as problem:
        parser.error(str(problem))


if __name__ == "__main__":
    main()
