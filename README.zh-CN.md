<p align="center"><img src="web/mark.svg" width="78" alt="像素小熊猫"></p>

# Teeny Tiny Pixels · 像素小极了

**一张图缩到几十格，还能认出多少细节？** · [English](README.md)

Teeny Tiny Pixels 把照片、插画和透明图标缩成小尺寸像素画，尽量留住眼神光、轮廓和细线。给出目标尺寸，就能在浏览器中自动选色，导出 PNG 或带颜色编号的 JSON 网格。Python、命令行和原生应用也能离线使用同一套 C++ 核心。

**[在线体验](https://dragon008li.github.io/teeny-tiny-pixels/?lang=zh)** · [图库与效果对照](docs/gallery.zh-CN.md) · [使用指南与代码示例](docs/usage.zh-CN.md) · [版本下载](https://github.com/dragon008li/teeny-tiny-pixels/releases) · [素材来源](docs/ASSETS.md)

| 小熊猫原图 | 64 × 43 格 · 自动选出 42 色 |
|:--:|:--:|
| ![树枝上的小熊猫，AI 生成原图](web/gallery/panda.png) | ![缩成 64 × 43 格的小熊猫](docs/compare/panda-auto.png) |

同样把长边设为 48 格，[咖啡](web/gallery/coffee.png)用了 20 色，[电车](web/gallery/tram.png)用了 49 色。自动模式根据可见格数和色彩分布估算数量，最多使用 64 色。它有时会合并柔和的渐变。[原理和适用范围](docs/auto-color.md)

## 天空只剩 48 格宽，缆线还连着吗？

沿着太阳上方的缆线看。左右两张图使用[同一张原图](web/gallery/cable.png)、相同的 48 × 32 网格和同一份 16 色色板，只切换细线保护。

| 默认效果 | 开启细线保护 |
|:--:|:--:|
| ![缆线有部分缺失](docs/compare/lines-off.png) | ![缆线更连贯](docs/compare/lines-on.png) |

细线保护也可能放大毛发和树叶里的杂色。处理照片时可以先试默认效果，遇到电线、栏杆和轮廓线再打开。[效果对照](docs/gallery.zh-CN.md)里有六组实验和八张可复现的示例。

| 人物插画 · 16 色 | 透明图标 · 16 色 | 雪山晨光 · 24 色 |
|:--:|:--:|:--:|
| ![戴飞行镜的飞行员](docs/gallery/pilot.png) | ![透明背景的星光药水](docs/gallery/elixir.png) | ![雪山与湖边木屋](docs/gallery/lake.png) |

## 浏览器体验站

[静态站](web/)已包含 WebAssembly 模块、字体和示例。拖入或粘贴一张图片，调整分辨率，拉动分隔线查看轮廓和细节，再下载 PNG 或 JSON。需要限制色数、取消限色或导入自己的色板时，再展开「颜色」。转换在浏览器内完成，图片不上传，没有后端和访问统计。

直接打开[中文像素工坊](https://dragon008li.github.io/teeny-tiny-pixels/?lang=zh)即可使用。想在本机运行时，在仓库根目录执行下面的命令，再打开[本机体验站](http://127.0.0.1:8080/?lang=zh)。

```sh
python -m http.server 8080 --bind 127.0.0.1 --directory web
```

离线使用时，从[版本下载页](https://github.com/dragon008li/teeny-tiny-pixels/releases)下载 **Teeny-Tiny-Pixels.html**，用现代浏览器打开即可。运行 `python scripts/package.py` 可重新打包。部署静态站时，把 `web/` 内的文件放到网站目录，服务器将 `.wasm` 作为 `application/wasm` 提供。放在子路径下也能使用。

## Python 与命令行

源码安装需要 Python 3.10 以上版本和支持 C++17 的编译器。有对应平台的 wheel 时可以直接安装。运行依赖为 NumPy 和 Pillow。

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

上例得到 48 × 32 格的结果，预览图为 576 × 384。传一个整数会保持长宽比，传 `(32, 32)` 则指定精确宽高。透明格使用编号 `-1`。工坊默认使用自动模式，库和命令行显式传入 `auto` 启用。省略颜色数量与色板会保留自由 RGB。详见[开发者指南](docs/usage.zh-CN.md)。

## 可以用来做什么？

- 把照片显示在 32 × 32 的 LED 点阵屏上，或者把插画转换成四级灰度。
- 给像素画编辑器准备小尺寸图标、道具和人物草稿，保留透明背景。
- 用实际库存色板生成手工图案。一个离线拼豆工作台已经接入原生采样接口，更换可用颜色时可以复用采样结果。

算法主要处理静态图片。它不做物体识别或现有像素网格修复。分辨率很低时，人脸、表情和细小间隙仍可能丢失。

## 同一套核心，多种接入方式

C++17 核心在 OKLab 空间中，用每格 4 × 4 和 6 × 6 两种采样密度估计颜色与反差。它会照顾小面积亮暗点，按需加强连续线条，再在平缓区域减少碎色。固定色板会逐次移除对整体影响最小的颜色。自动选色从分散的代表色开始，再做五轮调整。

| 需求 | 入口 |
|---|---|
| 读取和保存索引网格 | [Python 示例](examples/indexed.py) |
| 网页 Canvas 接入 | [最小网页示例](examples/browser.html) · [JS 接口](web/pixels.js) |
| 直接传 RGBA 数据 | [C 接口](native/image.h) · [C++ 示例](examples/native.cpp) |
| 一次采样，多次换色板 | [两阶段接口](native/teeny_tiny_pixels.h) |
| 编译 WebAssembly 和复现实验 | [复现说明](docs/reproduce.md) |

## 测试与使用许可

```sh
python -m unittest discover -s tests -v
python scripts/check_wasm.py
```

第二项检查使用 Node.js 18 以上版本和仓库自带的 WebAssembly 模块。[素材清单](docs/ASSETS.md)列出了两张 CC0 实拍照片、五张生成素材和一张程序绘图。代码和小熊猫标志采用 [MIT 许可证](LICENSE)，允许商用。另见[第三方声明](NOTICE.md)和[贡献指南](CONTRIBUTING.md)。
