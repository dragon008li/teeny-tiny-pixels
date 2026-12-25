# Teeny Tiny Pixels · 开发者指南

[English](usage.md) · [项目介绍](../README.zh-CN.md)

## 安装

使用 Python 3.10 或更新版本，建议创建独立环境。运行时依赖 NumPy 2+ 和 Pillow 10.4+。有对应平台的 wheel 时可以直接安装。源码安装需要支持 C++17 的编译器。Windows 可使用 Visual Studio 开发者终端，或者把 `CXX` 设为兼容的 Clang 编译器并使用 Ninja 作为 CMake 生成器。

```sh
python -m pip install .
python -m unittest discover -s tests -v
python examples/indexed.py
```

[索引网格示例](../examples/indexed.py)会在 `example-output/` 生成一张 36 × 24 的 PNG、一张放大 16 倍的预览图和一份 JSON，并在终端打印每种颜色使用的格数。换自己的图可以运行 `python examples/indexed.py my-image.png --out my-result`。

## Python 和命令行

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

如果找不到命令，可用 `python -m teeny_tiny_pixels`。输入图、色板和两个输出文件的路径需要不同，已有的输出文件可能被替换。

| Python | 命令行 | 含义 |
|---|---|---|
| `image` | 输入图片路径 | Pillow 图像或灰度、RGB、RGBA 顺序的 NumPy 字节数组。命令行使用 Pillow 解码并读取 EXIF 方向。颜色按 sRGB 解释。 |
| `size=32` | `--size 32` | 整数指定最长边并等比缩放。传 `(48, 32)` 或命令行 `48x32` 指定宽高，比例不同会拉伸。 |
| `colors="auto"` | `--colors auto` | 结合可见格数与颜色分布估算用色，最多 64 色。工坊默认使用该模式。不能与固定色板同时使用。 |
| `colors=16` | `--colors 16` | 手动指定可见颜色上限。没有固定色板时支持 1 到 256 色。传入色板时可继续限制使用的种数。 |
| `colors=None` | 省略 `--colors` | 保持库原有的默认行为，保留自由 RGB 或使用传入的完整色板。 |
| `palette=None` | `--palette path.json` | 最多 1,024 种不同颜色，支持十六进制字符串或 RGB 整数三元组。指定数量上限时只在给定色板里选色。命令行可以读取列表或已有网格 JSON。 |
| `detail=1.0` | `--detail 0.5` | 范围 0 到 1。0 表示配色前使用 OKLab 面积均值。数值增大时逐步增强局部反差、饱和度和小亮暗点。 |
| `lines=False` | `--lines` | 加强连续的高反差细线。细节为 0 时关闭此步骤。用于树叶和毛发时也可能带来碎色。 |
| `grid.to_image(scale=1)` | `--scale 8` | 按整数倍最近邻放大 PNG，网格及 JSON 始终保持原始分辨率。 |

### 读取网格

`grid.palette` 以 `#RRGGBB` 记录实际使用的不同颜色。固定色板会剔除重复及未使用的颜色，保留其余颜色的输入顺序。请按输出色板查色。`grid.indices` 是形状为 `(高度, 宽度)` 的 int32 数组。**查色前先判断 -1**，它表示透明空格，不能当作 Python 的倒数第一个元素。

```json
{"width":3,"height":2,"palette":["#182B42","#FFF2B3"],"indices":[[-1,0,0],[1,1,-1]]}
```

以上为格式示意。透明格不占用颜色。输出透明度为二值，覆盖率过半时可见，恰好一半时看格子中心。网格最多 65,536 格，放大后的 PNG 最多 33,554,432 个像素。适合静态图片，超大输入会先做预缩小。

## 浏览器

从项目根目录运行 `python -m http.server 8080 --bind 127.0.0.1`，浏览器打开 `http://127.0.0.1:8080/examples/browser.html`。[最小示例](../examples/browser.html)使用 [pixels.js](../web/pixels.js) 和 [pixels.wasm](../web/pixels.wasm)，不依赖前端框架。

```js
const engine = await TeenyTinyPixels.create("pixels.wasm");
const { data, width, height } = imageData;
const grid = engine.pixelate(data, width, height, {
  size: [48, 32], colors: "auto", lines: true, detail: 1
});
const picture = new ImageData(grid.rgba, grid.width, grid.height);
```

这里的 `imageData` 是 Canvas 的 ImageData，模块路径相对于页面。引擎只需初始化一次。转换函数同步接收 RGBA 字节，返回上述 JSON 字段和 `rgba`。交互应用可放入 Web Worker 运行。不同平台解码图片、读取 EXIF 和管理色彩的方式可能不同。跨端核对应使用完全相同的解码数据。

## C 和 C++

已有 RGBA 缓冲区时，用 [image.h](../native/image.h) 中的 `ttp_pixelate_rgba`。[原生示例](../examples/native.cpp)直接在内存里创建测试图并输出色号矩阵，无需 Python 或图片解码库。

```sh
c++ -std=c++17 -O2 -I native examples/native.cpp native/image.cpp native/sampling.cpp native/palette.cpp -o tiny-example
```

两个输出缓冲区分别至少容纳每格三个字节和一个 int32。函数返回实际色数，完全透明时返回 0，参数错误时返回 -1。颜色采用未预乘透明度的 sRGB。颜色上限为 0 且不传色板时，不做限色。启用自动估算时，上限传 `TTP_AUTO_COLORS`，色板指针传空，色板长度传 0。自动估算和固定色板不可同时使用。

已经缓存 OKLab 数据的应用可以直接使用 [teeny_tiny_pixels.h](../native/teeny_tiny_pixels.h)。取景、大小或遮罩变化时调用 `ttp_sample`，更换色板或禁用库存色时复用缓存，只调用 `ttp_map`。两个函数成功时返回 1，参数无效时返回 0。**只有底层配色接口保持输入色板的原始编号**，RGBA 接口会整理实际用色。

使用 `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` 和 `cmake --build build --config Release` 构建动态库。所有输入和输出缓冲区都由调用方管理。
