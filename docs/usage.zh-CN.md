# 如何使用像素网格

[项目首页](../README.zh-CN.md) · [English](usage.md)

## Python

准备 Python 3.10 以上版本及虚拟环境。在仓库或源码压缩包的根目录运行 `python -m pip install .`。从源码编译需要支持 C++17 的编译器。安装对应平台的 wheel 包时，原生库已包含在内。

~~~python
from PIL import Image
from teeny_tiny_pixels import pixelate

with Image.open("examples/source.png") as image:
    grid = pixelate(image, size=15)

grid.to_image().save("tiny.png")
grid.to_image(scale=24).save("preview.png")
print(grid.indices.shape, len(grid.palette))
~~~

输入可以是 Pillow 图片或无符号 8 位 NumPy 数组。支持单通道灰度、RGB、RGBA。图像按 sRGB 解释，透明度使用直通 Alpha，Pillow 输入会按 EXIF 方向转正。

`size=30` 生成 **30 × 30** 画布，尺寸包括透明位置。传入 `(宽, 高)` 会把预处理后的正方形分别拉伸到两个方向，主体比例可能改变。每边允许 1–160。`scale` 只影响保存时的整数放大倍数，Python 放大图最多 33,554,432 像素。

默认的 `remove_background=True` 会去除连到边缘的近似纯色背景。设为 `False` 保留原背景。两种设置都会裁掉透明边并居中。全透明输入会得到空颜色表，所有索引均为 −1。[示例代码](../examples/indexed.py)会保存两种尺寸的 PNG 和 JSON，并统计每种颜色的格数。

## 命令行

~~~sh
teeny-tiny-pixels examples/source.png tiny.png --size 30 --json grid.json
teeny-tiny-pixels examples/source.png preview.png --size 15 --scale 24 --keep-background
~~~

输出文件为 PNG。可用 `--size 24x32` 分别指定宽和高。导出 JSON 时，网格尺寸永远是放大前的尺寸。

## 浏览器与 Node

在你的脚本之前加载 [pixels.js](../web/pixels.js)，把 [pixels.wasm](../web/pixels.wasm) 放在同源静态网站，传入相对网页的地址。Node 也可以直接传 WASM 字节。打开[最小网页示例](../examples/browser.html)查看画布的完整准备过程。

~~~js
const engine = await TeenyTinyPixels.create("pixels.wasm");
const {data, width, height} = input.getImageData(0, 0, w, h);
const grid = engine.pixelate(data, width, height, {size: 30});
output.putImageData(new ImageData(grid.rgba, grid.width, grid.height), 0, 0);
~~~

`input` 和 `output` 是两个画布的 2D 上下文，`w` 和 `h` 是输入宽高，示例输出画布为 30 × 30。可设 `removeBackground: false` 保留纯色背景，也可以传入 `size: [宽, 高]`。同一张图要反复切换尺寸时，用 `engine.prepare(data, width, height)` 得到 drawing。调用 `drawing.render(15)` 得到完整网格，或 `drawing.raster(15)` 只取 RGBA 字节。最后用 `finally` 确保调用 `drawing.close()`。

## 格式和原生接口

Python 的 `grid.to_dict()` 与 JavaScript 的 `TeenyTinyPixels.indexed(grid.rgba, grid.width, grid.height)` 使用相同结构。颜色表记录结果实际用过的全部 RGB 颜色，按 RGB 数值升序排列。`indices[y][x]` 从左上角起算，编号从 0 开始，−1 代表透明。

~~~json
{"width":2,"height":2,"palette":["#226658","#FF763F"],"indices":[[1,-1],[0,1]]}
~~~

[C 接口](../native/teeny_tiny_pixels.h)使用 ABI 2。输入是逐行紧密排列的 RGBA8，需准备 `宽×高×4` 字节，最大边长 16,384，总像素不超过 3,200 万。输出分配 `列×行×4` 字节，`ttp_pixelate_rgba` 成功时返回 1。多次渲染可参考 [native.cpp](../examples/native.cpp)。需要手工指定取景时用 `ttp_prepare_frame` 跳过自动去底与留边，超出原图的位置透明。`ttp_source_rect` 返回取景矩形，`ttp_destroy` 释放资源。
