# Build and verify · 构建与验收

[English](../README.md) · [简体中文](../README.zh-CN.md) · [Images](ASSETS.md)

## Verify a checkout · 复核当前源码

Use a virtual environment with Python 3.10+, a C++17 compiler and Node.js 18+. Run from the repository root. Reinstall the library whenever the native implementation changes.

使用 Python 3.10 以上的虚拟环境、支持 C++17 的编译器和 Node.js 18 以上版本。从仓库根目录执行。修改原生代码后应重新安装。

~~~sh
python -m pip install .
python -m unittest discover -s tests -v
python scripts/make_gallery.py --check
python scripts/check_wasm.py
python scripts/preview.py
~~~

- `make_gallery.py --check` compares all nine inputs, 36 rendered grids, nine side-by-side images and [their manifest](gallery.json). PNG bytes depend on the encoder. The reference uses Pillow 13.0.0 and NumPy 2.5.5. Each grid also has a SHA-256 digest of its native-size RGBA bytes.
- `check_wasm.py` decodes each sample once, passes identical RGBA bytes to Python and the browser WASM module under Node, then compares colors, indices, pixels and dimensions. There are 24 configurations per subject including the keep-background path, rectangles and sizes near 30. The studio worker is checked against all 64 sizes available on the slider. The script exercises the underlying library at every square edge from 1–160 and checks the four gallery results. Image decoders and display color profiles can affect comparisons of screenshots.
- `preview.py` serves only the static website on loopback. Open [English](http://127.0.0.1:8080/?lang=en) or [中文](http://127.0.0.1:8080/?lang=zh). Ctrl+C stops the server. It also stops after 12 idle hours. Use `--port 8081` to select a different port.

图库验证核对九张输入、36 张网格及九张对照图。PNG 编码器可能影响文件字节，因此另存了未放大网格的 RGBA 校验值。跨平台复核把同一份解码数据交给 Python 和网站实际加载的 WASM。每张图对照 24 项设置，检查尺寸、颜色、索引和透明度。网站后台只预备滑杆对应的 1–64 格，逐档核对未遗漏任何尺寸。底层库另测试 1–160 每个方形边长。网页只在本机提供预览，按 Ctrl+C 停止，空闲 12 小时也会关闭。

## Rebuild · 重新生成

Use Zig 0.14.1 to build the browser core. Set `TTP_ZIG` to the Zig executable if it is not on PATH. Use the same toolchain when checking the bundled runtime notices. The Python build uses CMake through scikit-build-core. Windows release binaries use LLVM-MinGW x64 with static runtimes.

网页核心使用 Zig 0.14.1 编译，在 PATH 外可用 `TTP_ZIG` 指向可执行文件。Python 包通过 scikit-build-core 调用 CMake 构建。Windows 发布包使用 LLVM-MinGW x64 静态运行库。

~~~sh
python -m pip install .
python scripts/build_wasm.py
python scripts/make_gallery.py
python scripts/check_wasm.py
python -m pip wheel . --no-deps --wheel-dir dist
python scripts/package.py
python scripts/check_release.py
~~~

Rebuild `examples/source.png` with `python examples/cable_car.py` if the drawing changes. Keep `web/gallery/cable.png` identical. Keep the release number in `pyproject.toml` and the studio footer in sync. Check the pictures and the [asset terms](ASSETS.md) before including any new input.

若修改了缆车绘图脚本，请运行 `python examples/cable_car.py`，同步示例和网站图库中对应的原图。版本号由 `pyproject.toml` 和网站页脚共同标明。更换输入素材后核对图像、来源和再分发条款。

For native integration, CMake installs the header, shared library and the Windows import library. Set your C++17 compiler through the usual CMake toolchain settings.

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --install build --config Release --prefix build/install
~~~

独立使用时，CMake 会安装头文件、动态库，以及 Windows 编译链接需要的导入库。

## Local output · 本机构建产物

| File | Contents · 内容 |
| --- | --- |
| `web/core.zip` | Native library, bindings, tests and small examples · 核心源码、绑定和测试 |
| `dist/Teeny-Tiny-Pixels.html` | Portable studio with embedded examples and WASM · 可双击打开的单文件网站 |
| `dist/*-site.zip` | Static site root · 静态网站部署包 |
| `dist/*-source.zip` | Source, docs, tests and gallery · 完整项目源码和图库 |
| `dist/*.whl` | Python wheel for the build platform · 对应平台的 Python 包 |
| `dist/SHA256SUMS-*.txt` | Release checksums · 发布文件校验值 |

To check a wheel too, append `--wheel path/to/file.whl` to the release check. Keep [runtime notices](../NOTICE.md) with the corresponding files. The packager never publishes the project.

The static site works from a subdirectory. Serve `.wasm` as `application/wasm`. A restrictive Content Security Policy needs to allow same-origin workers and WebAssembly compilation. The offline edition also uses inline scripts, styles, data URLs and a blob worker.

验收发布包时，可额外传入 `--wheel 安装包路径` 核对 wheel。打包不会上传项目。部署时可使用子目录，WASM 文件需按 `application/wasm` 提供。若启用内容安全策略，请允许同源 Worker 和 WebAssembly 编译。单文件离线版还使用内联脚本、样式、数据网址和 Blob Worker。
