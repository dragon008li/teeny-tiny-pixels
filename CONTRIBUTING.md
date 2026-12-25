# Contributing · 参与项目

Good reports show what changed at a specific grid size. A single missing glint, a broken wire or a lost transparent gap makes a useful example.

一个具体例子就能帮上忙。请说明网格尺寸，以及哪一处高光、细线或透明空隙发生了变化。

## Share a result · 反馈效果

Use the **Image quality** issue template for a visual comparison or **Bug report** for an error. Include the version, the input dimensions, and the settings. A bundled sample ID, a small synthetic image or a reproducible drawing is ideal. Share only material you have permission to publish. Remove personal data, location metadata and private paths. GitHub issues may be public.

画质问题可用 **Image quality** 模板，运行错误可用 **Bug report** 模板。请附上版本、原图宽高和转换参数。优先使用内置样图、合成数据或能复现的绘图代码。请只上传有权公开的素材，移除个人信息、定位元数据和私人路径。

## Develop locally · 本地开发

Use Python 3.10 or later, a C++17 compiler and Node.js 18 or later. Start in a virtual environment at the repository root. Reinstall after changing the native code.

在仓库根目录的独立 Python 环境中运行。需要 Python 3.10 及以上、C++17 编译器和 Node.js 18 及以上。原生代码改动后重新安装。

```sh
python -m pip install .
python -m unittest discover -s tests -v
python scripts/check_wasm.py
python scripts/make_gallery.py --check
```

- Keep the conversion logic in [native/](native/). Python and JavaScript pass inputs to that core. Rebuild the browser module with Zig 0.14.1 after a native change. See [reproduction instructions](docs/reproduce.md).
- Test a change with the smallest input that demonstrates it. If an expected image changes, show the previous and new results with the same crop and settings. Explain one trade-off and check another subject.
- For the studio, check keyboard input, narrow screens, both languages and PNG / JSON export. For a new asset, document the source and redistribution rights in [the credits](docs/ASSETS.md).
- Submit a focused change with the motivation, verification steps and any platform you could not test. Contributions are distributed under the [project license](LICENSE), subject to the [third-party notices](NOTICE.md).

转换逻辑集中在 [native/](native/) 中。修改核心后，按[复现说明](docs/reproduce.md)重建网页模块。请随改动提供一个能复现问题的小测试。若输出发生变化，附上同一取景与设置下的新旧效果，说明取舍，并换一个场景复核。改网页时检查键盘、窄屏、中英文及导出功能。新增素材需记录来源和许可。提交时说明动机、验证步骤和未测平台，项目贡献遵循 [MIT 许可](LICENSE)及[第三方说明](NOTICE.md)。
