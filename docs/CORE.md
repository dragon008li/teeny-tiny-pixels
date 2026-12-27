# Teeny Tiny Pixels 1.0

A full-color image-to-pixel-art engine for C++17, Python and browsers. All three interfaces call the same implementation. See [English usage](usage.md) or [中文指南](usage.zh-CN.md).

~~~sh
python -m pip install .
teeny-tiny-pixels examples/source.png tiny.png --size 30 --json grid.json
python -m unittest discover -s tests -v
~~~

Use Python 3.10+ with a C++17 compiler for the source build. To try the browser example, run `python -m http.server 8080 --bind 127.0.0.1` here and open [the example](http://127.0.0.1:8080/examples/browser.html).

[MIT](../LICENSE) · [WebAssembly runtime licenses](../web/THIRD_PARTY.txt) · [Windows runtime notices](../licenses/)
