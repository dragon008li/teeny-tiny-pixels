# <img src="web/mark.svg" width="39" alt=""> Teeny Tiny Pixels · 像素小极了

**一只小熊猫，缩到几格还能认出来？**

把照片、插画或透明底角色转成全彩像素画。从 1 格到 64 格，拖动滑杆，看一张图缩小后，哪些线索还能让你一眼认出它。

**[在线体验](https://dragon008li.github.io/teeny-tiny-pixels/?lang=zh)** · [示例图库](docs/gallery.zh-CN.md) · [开发指南](docs/usage.zh-CN.md) · [下载](https://github.com/dragon008li/teeny-tiny-pixels/releases) · [English](README.md)

**原图 · 5 × 5 · 8 × 8 · 15 × 15 · 30 × 30**

![戴着蓝绿色围巾的小熊猫和四张不同尺寸的像素画](docs/gallery/scarf.png)

8 × 8 时，两只眼睛只占两个深色方块。到了 15 × 15，能看出围巾和弯向一边的尾巴。四种尺寸用的是同一套算法，每次都从原图计算。

## 拿自己的图片试试

打开[转换器](https://dragon008li.github.io/teeny-tiny-pixels/?lang=zh)，拖入文件、粘贴图片或选择示例。左边是原图，右边是随滑杆变化的像素画。不同尺寸在浏览器内一次准备好，图片始终留在你的设备上。

- **选取主体**。如果画面里的人物很小，可以先裁剪。街景里的一张脸，缩小后可能只剩两三格。
- **调整边长**。默认 30 × 30。点选 3、5、8、12、15、20、25、30、48、64 格，或拖到中间的任意整数。尺寸包含透明位置。输出使用全彩，无需选色板或指定色数。
- **保存结果**。下载原尺寸 PNG、整数倍放大图、原图与结果对照，或带有实际颜色和格子索引的 JSON。

在[版本下载页](https://github.com/dragon008li/teeny-tiny-pixels/releases)取得单文件 HTML 后，可直接离线打开。拿到完整源码后，也可以运行 `python scripts/preview.py`，在浏览器打开[本机网站](http://127.0.0.1:8080/?lang=zh)。

## 缩小时，哪些信息值得保留？

![星光药水原图与 5、8、15、30 格对照](docs/gallery/elixir.png)

瓶子里的星星在小画布上只是一块亮黄色。画布逐渐变大，星星的几个尖角才分开。算法会看每种颜色集中在哪里、轮廓是否相连、小色块周围有没有足够空间。位置紧张时，优先保留大形状和主色。

![虎斑猫 Chelsea 的原图与四档像素画](docs/gallery/chelsea.png)

照片更难。眼睛里有一点反光，周围也留得住深色时，那一点亮色才有机会保留下来。细线、微弱反光和远处的人脸仍可能消失。算法直接分析像素，不依赖训练模型或角色名称。

[九张原图与各档结果](docs/gallery.zh-CN.md) · [素材来源与许可](docs/ASSETS.md)

## 接入自己的项目

网页、Python、命令行和原生应用共用一份 C++17 核心。可以用结果制作小图标、游戏素材、低分辨率屏幕画面，也可以在自己的编辑器里把颜色映射到实际材料。

~~~sh
python -m pip install .
teeny-tiny-pixels examples/source.png car.png --size 30 --json grid.json
~~~

从源码安装需要 Python 3.10 以上版本和 C++17 编译器。对应平台的 wheel 安装包已包含编译好的核心。

~~~python
from PIL import Image
from teeny_tiny_pixels import pixelate

with Image.open("examples/source.png") as image:
    grid = pixelate(image, size=15)

grid.to_image(scale=24).save("preview.png")
~~~

上面的代码生成 15 × 15 的网格，并保存一张 360 × 360 的放大图。`grid.palette` 列出实际颜色，`grid.indices[y, x]` 表示该格对应的颜色编号，−1 代表透明。

| 使用方式 | 入口 |
| --- | --- |
| Python 和命令行 | [用法](docs/usage.zh-CN.md) · [保存网格与统计颜色](examples/indexed.py) |
| 浏览器 | [滑杆示例](examples/browser.html) · [JavaScript 接口](web/pixels.js) |
| C 或 C++ | [C 接口](native/teeny_tiny_pixels.h) · [一次读取，输出多种尺寸](examples/native.cpp) |
| 参与开发 | [构建与复核](docs/reproduce.md) · [贡献指南](CONTRIBUTING.md) |

## 许可

使用 [MIT 许可证](LICENSE)，允许修改和商业使用。再分发时请保留许可声明，并核对[第三方声明](NOTICE.md)和[图库素材条款](docs/ASSETS.md)。
