<p align="center"><img src="web/mark.svg" width="78" alt="Pixel red panda"></p>

# Teeny Tiny Pixels

**Making every pixel count.** · [简体中文](README.zh-CN.md)

Shrink a photo, illustration or transparent icon to a few dozen pixels while keeping an eye glint or a wire in the sky. Pick a size and the browser studio estimates a palette for the image. Export a PNG or an indexed JSON grid. Python, the CLI and native applications can run the same C++ core offline.

**[Try it in your browser](https://dragon008li.github.io/teeny-tiny-pixels/?lang=en)** · [Gallery and comparisons](docs/gallery.md) · [API and examples](docs/usage.md) · [Downloads](https://github.com/dragon008li/teeny-tiny-pixels/releases) · [Image credits](docs/ASSETS.md)

| Original · red panda | 64 × 43 · 42 colors selected automatically |
|:--:|:--:|
| ![Red panda on a branch, generated source](web/gallery/panda.png) | ![The same red panda reduced to 64 by 43 pixels](docs/compare/panda-auto.png) |

At 48 pixels on the long side, the [coffee cup](web/gallery/coffee.png) uses 20 colors and the [tram](web/gallery/tram.png) uses 49. Auto estimates the count from the visible cells and their color distribution, up to 64 colors. It can merge subtle gradients. See [how Auto works](docs/auto-color.md).

## Can a cable survive a 48-pixel sky?

Follow the wire across the sun. Both outputs use the same [input](web/gallery/cable.png), the same 48 × 32 grid and the same 16-color palette. Only the extra line protection changes.

| Default | Thin lines enabled |
|:--:|:--:|
| ![Cable car with a partly lost wire](docs/compare/lines-off.png) | ![Cable car with a more continuous wire](docs/compare/lines-on.png) |

The extra pass can also emphasize stray texture on fur or foliage. Leave it off for a first pass on a photo. Try it on cables, rails or outlines. The [comparison gallery](docs/gallery.md) includes six controlled experiments and eight reproducible examples.

| Illustrated portrait · 16 colors | Transparent icon · 16 colors | Alpine dawn · 24 colors |
|:--:|:--:|:--:|
| ![Aviator in a red scarf](docs/gallery/pilot.png) | ![Bottle on a transparent background](docs/gallery/elixir.png) | ![Mountains and a lakeside cabin](docs/gallery/lake.png) |

## Browser studio

The [static site](web/) includes the WebAssembly binary, fonts and examples. Drop or paste a picture, adjust the resolution, drag the divider to inspect the details, then download a PNG or JSON. Expand **Color** to set or remove a limit or import your own palette. The image stays in the browser. The site has no backend or analytics.

Open the [live studio](https://dragon008li.github.io/teeny-tiny-pixels/?lang=en) to start immediately. To run it locally, run this command from the repository root and open [the local studio](http://127.0.0.1:8080/).

```sh
python -m http.server 8080 --bind 127.0.0.1 --directory web
```

For offline use, download **Teeny-Tiny-Pixels.html** from [Releases](https://github.com/dragon008li/teeny-tiny-pixels/releases) and open it in a modern browser. To rebuild it, run `python scripts/package.py`. For a static host, serve the contents of `web/` with `.wasm` mapped to `application/wasm`. All links and assets work from a subdirectory.

## Python and command line

Use Python 3.10+ with a C++17 compiler for a source install. A matching wheel skips compilation. Runtime dependencies are NumPy and Pillow.

```sh
python -m pip install .
teeny-tiny-pixels examples/source.png car.png --size 48 --colors auto --lines --scale 12 --json car.json
```

```python
from PIL import Image
from teeny_tiny_pixels import pixelate

with Image.open("examples/source.png") as source:
    grid = pixelate(source, size=48, colors="auto", lines=True)

grid.to_image(scale=12).save("preview.png")
print(grid.indices.shape, len(grid.palette))
```

This produces a 48 × 32 grid and a 576 × 384 preview. A single size preserves aspect ratio. A pair such as `(32, 32)` sets both dimensions. Empty pixels have index `-1`. The studio starts in Auto. The library and CLI use Auto when you request it explicitly and keep unrestricted RGB when you omit both color options. See the [developer guide](docs/usage.md).

## What can you build?

- Display a photo on a 32 × 32 LED matrix or map an illustration to four shades of gray.
- Prepare a small transparent item or character study for further pixel-art editing.
- Turn an image into a craft pattern with a real stock palette. An offline fuse-bead editor already uses the native sampler and reuses its output when the available colors change.

The engine targets still images. It does not infer objects, repair an existing pixel grid or promise that a face stays recognizable at any size.

## One engine, multiple entry points

The C++17 core estimates color and contrast in OKLab using 4 × 4 and 6 × 6 samples per cell. It protects small light and dark features, optionally checks stroke continuity, then favors coherent colors in smooth regions. Fixed-palette reduction removes the least costly color at each step. Adaptive selection uses separated color seeds and five refinement passes.

| Need | Start here |
|---|---|
| Read or save an indexed grid | [Python example](examples/indexed.py) |
| Integrate a browser canvas | [Minimal HTML example](examples/browser.html) · [JS wrapper](web/pixels.js) |
| Pass RGBA bytes directly | [C API](native/image.h) · [C++ example](examples/native.cpp) |
| Reuse an OKLab grid for multiple palettes | [Two-stage API](native/teeny_tiny_pixels.h) |
| Rebuild WebAssembly and verify results | [Reproduction guide](docs/reproduce.md) |

## Tests and reuse

```sh
python -m unittest discover -s tests -v
python scripts/check_wasm.py
```

The second check needs Node.js 18+ and the included WebAssembly module. [Image sources](docs/ASSETS.md) distinguish two CC0 photographs, five generated inputs and one programmatic drawing. Code and the red panda logo use [MIT](LICENSE), which permits commercial use. See [third-party notices](NOTICE.md) and [how to contribute](CONTRIBUTING.md).
