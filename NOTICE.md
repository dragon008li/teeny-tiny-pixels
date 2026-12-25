# Licenses and sources · 许可与来源

The project's code, documentation, examples, interface icons and red panda logo are available under the [MIT license](LICENSE). You can use them commercially, modify them and include them in closed-source applications. Include the copyright and permission notice with copies or substantial portions. The following third-party components retain their own terms.

本项目的代码、文档、示例、界面图标和小熊猫标志采用 [MIT 许可](LICENSE)。允许商业使用、修改和集成到闭源应用。分发副本或实质性部分时请保留版权与许可声明。下列第三方内容各有对应条款。

## Software · 软件

| Component · 内容 | Source and distribution · 来源与分发 |
|---|---|
| Browser module · 浏览器模块 | The Zig 0.14.1 WASI build ships with [its runtime notices](web/THIRD_PARTY.txt). Keep them with `pixels.wasm`. |
| Windows x64 builds · Windows 构建 | The LLVM-MinGW build links runtime code statically. Keep the [MinGW-w64 runtime](licenses/MinGW-w64-runtime.txt), [winpthreads](licenses/winpthreads.txt) and [LLVM](licenses/LLVM.txt) notices with those binaries. They are included in the wheel's `.dist-info/licenses` directory. |
| Python package · Python 包 | [NumPy](https://numpy.org/doc/stable/license.html) and [Pillow](https://pillow.readthedocs.io/en/stable/about.html#license) are installed as dependencies. The project wheel does not bundle them. |
| Color conversion · 颜色转换 | [Björn Ottosson's OKLab article](https://bottosson.github.io/posts/oklab/) provides the conversion matrices and a public-domain reference implementation. |

If you change the compiler or redistribute other runtime components, check the terms of those components. The included Windows notices apply to the LLVM-MinGW build. 用其他工具链构建或自行打包依赖时，请按实际分发的组件核对许可。

## Images and fonts · 图像与字体

The [gallery credits](docs/ASSETS.md) identify two CC0 photos, five images generated with OpenAI Imagegen, and a programmatically drawn cable car. The project permits reuse of generated images under MIT to the extent of its rights. The two fonts use SIL OFL 1.1. See [DM Sans](web/fonts/dm-sans-LICENSE.txt) and [Pixelify Sans](web/fonts/pixelify-sans-LICENSE.txt).

[素材清单](docs/ASSETS.md)列明了两张 CC0 摄影、五张生成素材和一张程序绘图。项目在自身拥有权利的范围内按 MIT 许可开放生成素材。字体采用 SIL OFL 1.1，随网站分发时保留两份字体许可。
