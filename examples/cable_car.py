import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

from teeny_tiny_pixels import pixelate

HERE = Path(__file__).resolve().parent


def scene():
    sky = np.linspace([96, 139, 172], [255, 176, 128], 200)
    haze = np.linspace(sky[-1], [255, 232, 165], 280)
    colors = np.vstack([sky, haze]).astype(np.uint8)
    image = Image.fromarray(np.repeat(colors[:, None], 720, axis=1))
    draw = ImageDraw.Draw(image)
    draw.ellipse((91, 71, 251, 231), fill="#FFF2B3")
    draw.polygon([(0, 144), (99, 137), (175, 146), (0, 152)], fill="#FFE0A3")
    draw.polygon([(135, 180), (238, 166), (358, 173)], fill="#FFDC9E")

    def ridge(points, color):
        draw.polygon([*points, (720, 480), (0, 480)], fill=color)

    ridge(
        [
            (0, 183),
            (113, 227),
            (213, 191),
            (268, 209),
            (377, 148),
            (536, 226),
            (608, 183),
            (720, 207),
        ],
        "#BD8390",
    )
    ridge([(0, 245), (95, 217), (286, 299), (359, 273), (438, 287), (720, 157)], "#806784")
    ridge([(0, 188), (114, 267), (213, 296), (349, 372), (540, 304), (720, 215)], "#505677")
    ridge([(0, 383), (173, 410), (309, 394), (536, 330), (590, 350), (720, 271)], "#304665")
    ink = "#182B42"
    ridge([(0, 311), (166, 372), (307, 431), (530, 480), (720, 480)], ink)
    for x in range(0, 330, 13):
        floor = int(321 + x * 0.39)
        height = 25 + (37 * x) % 56
        draw.polygon([(x - 14, floor), (x, floor - height), (x + 14, floor)], fill=ink)

    draw.line((0, 147, 719, 2), fill=ink, width=5)
    draw.line((0, 164, 719, 19), fill=ink, width=3)
    draw.line([(459, 65), (434, 130), (434, 165)], fill=ink, width=15, joint="curve")
    draw.line((402, 76, 506, 55), fill=ink, width=14)
    for x in (413, 493):
        y = round(147 - x * 145 / 719)
        draw.ellipse((x - 10, y - 10, x + 10, y + 10), fill=ink)
    draw.rounded_rectangle((312, 155, 562, 333), radius=45, fill=ink)
    draw.rounded_rectangle((318, 155, 556, 320), radius=40, fill="#BF3044")
    draw.rounded_rectangle((318, 155, 503, 312), radius=34, fill="#FC5439")
    draw.rounded_rectangle((342, 146, 534, 164), radius=8, fill=ink)
    draw.rectangle((318, 254, 555, 268), fill="#FFE9AB")
    for x, w in ((330, 72), (412, 72), (494, 52)):
        draw.rounded_rectangle((x, 184, x + w, 248), radius=10, fill=ink)
        draw.rounded_rectangle((x + 6, 190, x + w - 6, 241), radius=5, fill="#88C5C7")
        draw.polygon([(x + 6, 209), (x + 24, 191), (x + 32, 191), (x + 6, 217)], fill="#FBF3C3")
        draw.rectangle((x + 6, 226, x + w - 6, 241), fill="#37627B")
    draw.ellipse((368, 278, 389, 299), fill="#FFF5B8")
    return image


def main():
    source = scene()
    dusk = json.loads((HERE / "dusk.json").read_text(encoding="utf-8"))
    source.save(HERE / "source.png")
    pixelate(source, 48, colors=16, lines=True).to_image(scale=12).save(HERE / "tiny.png")
    pixelate(source, 36, palette=dusk, lines=True).to_image(scale=16).save(HERE / "dusk.png")


if __name__ == "__main__":
    main()
