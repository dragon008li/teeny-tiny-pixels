# Reproduce the demo · 复现实验

[English overview](../README.md) · [中文首页](../README.zh-CN.md) · [Gallery settings](gallery.json) · [Asset credits](ASSETS.md)

## Build and verify · 构建与检查

Use a checkout of the complete repository. The native wheel by itself does not contain the test sources or website. Python 3.10+, a C++17 compiler and Node.js 18+ cover the tests below. WebAssembly rebuilds use Zig 0.14.1. Set `TTP_ZIG` to the executable path when it is outside PATH.

以下命令在完整仓库根目录运行。单独的 Python 安装包不包含网站或测试素材。需要 Python 3.10 以上版本、C++17 编译器和 Node.js 18 以上版本。若要重新编译 WebAssembly，请使用 Zig 0.14.1，可用环境变量 `TTP_ZIG` 指定可执行文件。

```sh
python -m pip install .
python -m unittest discover -s tests -v
python scripts/check_wasm.py
python scripts/make_gallery.py --check
```

The gallery check regenerates 28 previews in memory. It compares PNG files and the parameter manifest with the checked-in versions. The reference used Python 3.14, Pillow 13.0.0 and NumPy 2.5.5. PNG encoding can vary by platform. The manifest also lists SHA-256 digests of the unscaled RGBA bytes, separately from the PNG files.

图库检查在内存中重新生成 28 张预览，核对 PNG 和参数清单。制作素材时使用 Python 3.14、Pillow 13.0.0、NumPy 2.5.5。不同平台的 PNG 编码可能有差异，参数清单还记录了放大前 RGBA 字节的 SHA-256，可独立核对像素。

`check_wasm.py` passes identical decoded bytes into the installed Python binding and the actual browser module using Node. It checks dimensions, palette order, indices, RGB and alpha for eleven cases on each of eight inputs. It checks [the Auto counts](auto-color.md) and all 28 results in the [gallery manifest](gallery.json), including the separate nearest-neighbor baseline.

`check_wasm.py` 将同一份解码数据分别交给 Python 包和 Node 加载的网站模块。8 张图各检查 11 种配置，逐项比较尺寸、色板顺序、索引、RGB 和透明度。还会检查[自动色数表](auto-color.md)和[图库清单](gallery.json)中的 28 张结果，包括独立计算的最近邻对照。

## Regenerate after a change · 修改后重新生成

```sh
python -m pip install .
python scripts/build_wasm.py
python examples/cable_car.py
python scripts/make_gallery.py
python scripts/check_wasm.py
python scripts/package.py
python scripts/check_release.py
```

The scripts update generated artifacts. Inspect visual changes before replacing a reference. The gallery script copies the cable-car drawing from `examples/source.png` and verifies that the Dusk palette matches the example. The site uses [gallery presets](../web/gallery.json) and [fixed palettes](../web/palettes.json).

上面这组命令会更新生成文件。替换参考结果前请先检查实际画面。图库脚本会从 `examples/source.png` 同步缆车绘图，并检查落日六色与示例色板是否一致。网站使用[图库预设](../web/gallery.json)和[固定色板](../web/palettes.json)。

## Local preview and distribution · 本机预览与分发

```sh
python -m http.server 8080 --bind 127.0.0.1 --directory web
```

Open `http://127.0.0.1:8080/?lang=en` or `http://127.0.0.1:8080/?lang=zh`. The same static files work in a subdirectory. The worker creates no remote requests. Source files, the runtime, fonts and samples must be served together. For a restrictive Content Security Policy allow same-origin workers and WebAssembly compilation. The single-file edition also needs inline scripts and styles, data images and fonts, and a blob worker.

在浏览器打开上述地址，可用 `?lang=zh` 或 `?lang=en` 切换语言。静态站可放在子目录中，运行文件、字体和样图需一同提供。严格的内容安全策略需要允许同源 Worker 和 WebAssembly 编译。单文件版还使用内联脚本及样式、数据图片与字体和 Blob Worker。

| Output | Purpose · 用途 |
|---|---|
| `web/core.zip` | Developer download with the native core, Python package and small examples · 网站提供的核心源码包 |
| `dist/Teeny Tiny Pixels.html` | Self-contained, includes the core source ZIP · 内嵌核心源码下载包的单文件离线版 |
| `dist/*-site.zip` | Static host root · 静态网站文件 |
| `dist/*-source.zip` | Full checkout without private data, Git history or build caches · 完整源码与文档 |
| `dist/SHA256SUMS-<version>.txt` | SHA-256 digests of the current release files · 当前版本的文件校验值 |

Keep source text in LF format so a Git checkout preserves the bytes in the archives. When updating the Windows toolchain notices, verify each original and update its SHA-256 in `scripts/package.py`. Run the packager after adding or replacing any optional wheels or original gallery ZIP in `dist/`. The checksum list covers the offline HTML, source ZIP, site ZIP and those optional files for the current version. The checker verifies the list and the embedded stylesheet.

源码文本统一使用 LF 换行，确保 Git 检出后打包的内容一致。更换 Windows 运行库声明时，先核对上游原件，再更新 `scripts/package.py` 中相应的 SHA-256。如需附带 wheel 或原始图库 ZIP，在 `dist/` 放好文件后运行打包脚本。脚本会为当前版本的离线 HTML、源码包、网站包及这些可选文件生成校验清单。验包时会检查清单和离线版内嵌样式。

To check a wheel, use `python scripts/check_release.py --wheel path/to/package.whl`. See [runtime licenses](../NOTICE.md). The packaging checks run locally and do not publish anything.

可用 `python scripts/check_release.py --wheel 安装包路径.whl` 同时检查 wheel。参见[运行库许可说明](../NOTICE.md)。所有操作均在本机执行，不会发布网站或创建远程仓库。
