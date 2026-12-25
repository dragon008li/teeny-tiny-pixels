# Teeny Tiny Pixels

This ZIP contains the C++17 image engine, Python wrapper, CLI and minimal browser bindings. It also includes the synthetic cable car, the example palette and tests. See [English usage](usage.md) or [中文指南](usage.zh-CN.md).

```sh
python -m pip install .
teeny-tiny-pixels examples/source.png tiny.png --size 48 --colors 16 --lines --scale 12
python -m unittest discover -s tests -v
```

Use a C++17 compiler for a source build. For the browser example, run `python -m http.server 8080 --bind 127.0.0.1` here and open `http://127.0.0.1:8080/examples/browser.html`.

[MIT license](../LICENSE) · [WebAssembly runtime notices](../web/THIRD_PARTY.txt) · [LLVM-MinGW runtime notices for Windows builds](../licenses/)
