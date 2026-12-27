# <img src="web/mark.svg" width="39" alt=""> Teeny Tiny Pixels

**How few pixels does it take to recognize a red panda?**

Turn a photo, drawing or transparent character into tiny, full-color pixel art. Slide from 1 to 64 pixels per side and see which parts of the picture carry its identity.

**[Open the studio](https://dragon008li.github.io/teeny-tiny-pixels/?lang=en)** · [Gallery](docs/gallery.md) · [Developer guide](docs/usage.md) · [Downloads](https://github.com/dragon008li/teeny-tiny-pixels/releases) · [简体中文](README.zh-CN.md)

**Original · 5 × 5 · 8 × 8 · 15 × 15 · 30 × 30**

![A red panda in a teal scarf, followed by four increasingly detailed pixel grids](docs/gallery/scarf.png)

At 8 × 8 the eyes are two dark squares. By 15 × 15 the scarf and the curve of the tail start to separate. All four images use the same algorithm. Every result is rendered from the original.

## Try a picture

Drop a file, paste an image or select an example in the [browser studio](https://dragon008li.github.io/teeny-tiny-pixels/?lang=en). Compare the original with one adjustable grid. The studio prepares the sizes in your browser and keeps your picture on your device.

- **Crop first** if the subject is small. A face in a busy street can shrink to just a few cells.
- **Choose a size.** Start at 30 × 30. Jump to 3, 5, 8, 12, 15, 20, 25, 30, 48 or 64, or slide to any size in between. Transparent cells count toward the dimensions.
- **Save the exact pixels**, an enlarged PNG, a side-by-side comparison or an indexed JSON grid. Colors are taken from the result without a preset palette or color cap.

To work offline, open the single-file HTML from [Releases](https://github.com/dragon008li/teeny-tiny-pixels/releases). To preview a checkout, run `python scripts/preview.py` and visit [localhost](http://127.0.0.1:8080/?lang=en).

## What survives at small sizes?

![A corked bottle with a red ribbon and a star, from the original down to five pixels across and back to thirty](docs/gallery/elixir.png)

The yellow star becomes a patch of light before it looks like a star again. The engine measures where each color appears, how the silhouette connects and whether a small accent has enough room around it. It favors larger shapes when space is scarce.

![Chelsea the cat at the same four grid sizes](docs/gallery/chelsea.png)

Real photos are harder. A small reflection can survive inside a dark eye if the surrounding dark tone still fits. Fine wires, faint highlights and distant faces can disappear. The engine has no object labels or learned model.

[See all nine originals and their grids](docs/gallery.md) · [Image credits](docs/ASSETS.md)

## Build with it

One C++17 core powers the browser, Python, CLI and native integrations. Use the RGBA output for icons, game art or small displays. An editor can map the resulting grid to its own physical materials.

~~~sh
python -m pip install .
teeny-tiny-pixels examples/source.png car.png --size 30 --json grid.json
~~~

A source install needs a C++17 compiler and Python 3.10+. A compatible wheel includes the compiled core.

~~~python
from PIL import Image
from teeny_tiny_pixels import pixelate

with Image.open("examples/source.png") as image:
    grid = pixelate(image, size=15)

grid.to_image(scale=24).save("preview.png")
~~~

This makes a 15 × 15 grid and a 360 × 360 preview. `grid.palette` lists the colors in use. `grid.indices[y, x]` is the color index at a cell, with −1 for transparency.

| Integration | Start here |
| --- | --- |
| Python or CLI | [Usage](docs/usage.md) · [Save grids and count colors](examples/indexed.py) |
| WebAssembly | [Minimal slider](examples/browser.html) · [JavaScript API](web/pixels.js) |
| C or C++ | [C header](native/teeny_tiny_pixels.h) · [Render several sizes](examples/native.cpp) |
| Development | [Build and verify](docs/reproduce.md) · [Contributing](CONTRIBUTING.md) |

## License

[MIT](LICENSE). Commercial use and modification are welcome. Keep the license notice and review [third-party notices](NOTICE.md) and [sample image terms](docs/ASSETS.md) when redistributing.
