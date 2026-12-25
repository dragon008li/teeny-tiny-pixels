# Teeny Tiny Pixels · Developer guide

[中文](usage.zh-CN.md) · [Project overview](../README.md)

## Install from a checkout

Use Python 3.10 or newer and a fresh virtual environment. The Python runtime needs NumPy 2+ and Pillow 10.4+. Installing a compatible wheel skips compilation. To install from source, have a C++17 compiler available. On Windows use a Visual Studio developer shell, or set `CXX` to a compatible Clang executable and use the Ninja CMake generator.

```sh
python -m pip install .
python -m unittest discover -s tests -v
python examples/indexed.py
```

The [indexed example](../examples/indexed.py) writes a 36 × 24 PNG, a 16× preview and a JSON grid to `example-output/`. It also prints how many cells use each color. Specify a different source and output directory with `python examples/indexed.py my-image.png --out my-result`.

## Python and CLI

```python
from PIL import Image
from teeny_tiny_pixels import pixelate

with Image.open("examples/source.png") as image:
    grid = pixelate(image, size=48, colors="auto", detail=1.0, lines=True)
grid.to_image().save("native.png")
grid.to_image(scale=12).save("preview.png")
data = grid.to_dict()
```

```sh
teeny-tiny-pixels examples/source.png preview.png --size 48 --colors auto --detail 1 --lines --scale 12 --json grid.json
teeny-tiny-pixels examples/source.png dusk.png --size 36x24 --palette examples/dusk.json --lines
```

Use `python -m teeny_tiny_pixels` if your environment does not put the executable on PATH. Use distinct input, palette, PNG and JSON paths. An existing output at the specified path may be replaced.

| Python | CLI | Meaning |
|---|---|---|
| `image` | input path | Pillow image or a grayscale, RGB or RGBA NumPy byte array. The CLI uses Pillow and honors EXIF orientation. Values are interpreted as sRGB. |
| `size=32` | `--size 32` | Integer sets the longest side. A pair such as `(48, 32)` or CLI `48x32` forces exact dimensions. Mismatched aspect ratios stretch. |
| `colors="auto"` | `--colors auto` | Estimate a palette from the visible cells and their colors, up to 64. The studio uses this mode by default. Use it without a fixed palette. |
| `colors=16` | `--colors 16` | Maximum visible colors. Use 1–256 without a fixed palette. Use a lower limit to restrict a supplied palette. |
| `colors=None` | omit `--colors` | The library default. Keep unrestricted RGB, or use the full supplied palette. |
| `palette=None` | `--palette path.json` | Supply up to 1,024 distinct hex strings or integer RGB triples. With a limit, choose a subset. The CLI accepts a JSON list or an earlier grid JSON. |
| `detail=1.0` | `--detail 0.5` | 0–1. Zero uses OKLab area means before palette mapping. Saturation, local contrast and peak protection increase with the setting. |
| `lines=False` | `--lines` | Guard continuous high-contrast strokes. A detail of 0 bypasses the extra pass. It can also amplify branches or noisy textures. |
| `grid.to_image(scale=1)` | `--scale 8` | Integer magnification, using nearest neighbor for the PNG. The JSON and underlying indices stay at native resolution. |

### Using the grid

`grid.palette` contains the distinct colors actually used, as `#RRGGBB`. Supplied palettes keep their order after duplicates and unused colors are removed. Use the returned palette when reading indices. `grid.indices` is an int32 array of shape `(height, width)`. **Check for -1 first**. It means empty and must never be used as a Python negative index.

```json
{"width":3,"height":2,"palette":["#182B42","#FFF2B3"],"indices":[[-1,0,0],[1,1,-1]]}
```

The example above illustrates the schema. Transparent cells do not consume a color. The output is binary-alpha. Coverage above one half is visible. At an exact tie the source sample at the cell center decides. The grid is limited to 65,536 pixels and the enlarged PNG to 33,554,432. Use still images. Very large inputs are box-filtered first.

## Browser

From the project root, run `python -m http.server 8080 --bind 127.0.0.1` and open `http://127.0.0.1:8080/examples/browser.html`. The [minimal example](../examples/browser.html) shows how to load [pixels.js](../web/pixels.js) and [pixels.wasm](../web/pixels.wasm). No bundler is required.

```js
const engine = await TeenyTinyPixels.create("pixels.wasm");
const { data, width, height } = imageData;
const grid = engine.pixelate(data, width, height, {
  size: [48, 32], colors: "auto", lines: true, detail: 1
});
const picture = new ImageData(grid.rgba, grid.width, grid.height);
```

Here `imageData` is a Canvas ImageData and the module path is relative to the page. Create the engine once. The call accepts RGBA bytes, returns the JSON fields above plus `rgba`, and runs synchronously. For interactive applications use a Web Worker. Image decoding, EXIF and color management can differ between platforms. Compare identical decoded bytes for parity tests.

## C and C++

For an RGBA buffer, [image.h](../native/image.h) exposes `ttp_pixelate_rgba`. The [standalone example](../examples/native.cpp) builds an image in memory and converts it to indexed colors, without Python or an image codec.

```sh
c++ -std=c++17 -O2 -I native examples/native.cpp native/image.cpp native/sampling.cpp native/palette.cpp -o tiny-example
```

The output buffers must hold three bytes and one int32 value per cell, respectively. The function returns the used palette size, zero for an empty result, or -1 for invalid parameters. Colors are straight-alpha sRGB. A limit of zero disables color reduction unless a palette is supplied. Pass `TTP_AUTO_COLORS` as the limit with a null palette and zero palette size to estimate the count. A fixed palette and Auto cannot be combined.

When your renderer already stores OKLab samples, use [teeny_tiny_pixels.h](../native/teeny_tiny_pixels.h). Call `ttp_sample` when the crop, size or mask changes. Call `ttp_map` on the cached targets to try different stock restrictions or palettes. Both functions return 1 on success and 0 on invalid arguments. **Only the low-level mapping API returns indices into the original palette.** The RGBA entry point packs used colors.

Build a shared library with `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` and `cmake --build build --config Release`. The caller owns all input and output buffers.
