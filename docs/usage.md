# Working with tiny grids

[Overview](../README.md) · [简体中文](usage.zh-CN.md)

## Python

Use Python 3.10+ in a virtual environment. Run `python -m pip install .` at the root of the extracted source archive or checkout. A source build needs a C++17 compiler. A matching wheel includes the native library.

~~~python
from PIL import Image
from teeny_tiny_pixels import pixelate

with Image.open("examples/source.png") as image:
    grid = pixelate(image, size=15)

grid.to_image().save("tiny.png")
grid.to_image(scale=24).save("preview.png")
print(grid.indices.shape, len(grid.palette))
~~~

Pass a Pillow image or an unsigned 8-bit NumPy array of shape `(h,w)`, `(h,w,3)` or `(h,w,4)`. Use sRGB and straight alpha. Pillow inputs honor EXIF orientation. `size=30` makes a **30 × 30** canvas, including transparent space. A tuple `(width, height)` projects the prepared square onto a rectangle and can distort the subject. Each edge accepts 1–160. Integer enlargement only changes the saved preview. The Python preview limit is 33,554,432 pixels.

The default `remove_background=True` trims a near-uniform background connected to the border. Pass `False` to keep it. Both paths trim transparent margins and center the subject. Fully transparent images return an empty palette and only −1 indices. See [indexed.py](../examples/indexed.py) for PNGs, JSON and a count for each color.

## CLI

~~~sh
teeny-tiny-pixels examples/source.png tiny.png --size 30 --json grid.json
teeny-tiny-pixels examples/source.png preview.png --size 15 --scale 24 --keep-background
~~~

The output is PNG. Use `--size 24x32` for explicit width and height. An optional JSON file always describes the unscaled grid.

## Browser and Node

Load [pixels.js](../web/pixels.js) before your script, and serve [pixels.wasm](../web/pixels.wasm) from the same origin. Use a relative path from the page. Node can pass the WASM bytes directly. The [standalone example](../examples/browser.html) shows the full canvas setup.

~~~js
const engine = await TeenyTinyPixels.create("pixels.wasm");
const {data, width, height} = input.getImageData(0, 0, w, h);
const grid = engine.pixelate(data, width, height, {size: 30});
output.putImageData(new ImageData(grid.rgba, grid.width, grid.height), 0, 0);
~~~

Here `input` and `output` are 2D canvas contexts, `w` and `h` are the input dimensions, and the output canvas is 30 × 30. Set `removeBackground: false` to keep a solid background. An explicit pair uses `size: [width, height]`. To reuse the analysis for multiple sizes, call `engine.prepare(data, width, height)`, then `drawing.render(15)` for a grid or `drawing.raster(15)` for RGBA bytes. Call `drawing.close()` in a `finally` block.

## Data and native integration

`grid.to_dict()` in Python and `TeenyTinyPixels.indexed(grid.rgba, grid.width, grid.height)` in JavaScript produce the same schema. The palette stores each actual color once, sorted by RGB value. The first row is the top row. Empty cells use −1.

~~~json
{"width":2,"height":2,"palette":["#226658","#FF763F"],"indices":[[1,-1],[0,1]]}
~~~

[The C interface](../native/teeny_tiny_pixels.h) uses ABI 2. Allocate `width*height*4` bytes of tightly packed RGBA8 for input and `columns*rows*4` for output. Input is limited to 16,384 pixels per side and 32,000,000 pixels in total. A single call to `ttp_pixelate_rgba` returns 1 on success. For repeated renders, follow [native.cpp](../examples/native.cpp). `ttp_prepare_frame` selects an explicit source rectangle, bypassing automatic cropping and the usual margin. Rectangles may extend outside the image. Query the actual rectangle with `ttp_source_rect` and release the drawing with `ttp_destroy`.
