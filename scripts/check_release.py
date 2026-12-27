"""Check local archives against their sources and required license files."""

import argparse
import base64
import io
import json
import re
import zipfile
from html.parser import HTMLParser
from pathlib import Path, PurePosixPath

from package import (
    CHECKSUMS,
    DIST,
    NAME,
    NOTICES,
    OFFLINE,
    ROOT,
    VERSION,
    WEB,
    core_texts,
    embedded_styles,
    release_checksums,
)


def require(condition, message):
    if not condition:
        raise ValueError(message)


class Page(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids = {}
        self.limits = {}
        self.icons = set()

    def handle_starttag(self, tag, attrs):
        item = dict(attrs)
        name = item.get("id")
        if name in {"edge", "edgeValue"}:
            self.limits[name] = item["max"]
        if name:
            require(name not in self.ids, f"Duplicate id on {tag} and {self.ids.get(name)}: {name}")
            self.ids[name] = tag
        if tag == "use":
            self.icons.add(item["href"].removeprefix("#"))


def check_controls(site):
    page = Page()
    page.feed(site["index.html"].decode("utf8"))
    require(
        page.ids.get("current") == "canvas" and page.ids.get("source") == "img",
        "Missing image comparison",
    )
    require(not {"pin", "reference", "prior"}.intersection(page.ids), "Stale extra reference view")
    require(page.limits == {"edge": "64", "edgeValue": "64"}, "Expected a 64-pixel upper limit")
    for name in page.icons:
        require(page.ids.get(name) == "symbol", f"Missing icon: {name}")
    for name in set(re.findall(r'\$\("([\w-]+)"\)', site["app.js"].decode("utf8"))):
        require(name in page.ids and page.ids[name] != "symbol", f"Missing control: {name}")
    for name in ("copy", "download", "crop", "choices", "pick", "applyCrop", "more", "less"):
        require(page.ids.get(name) == "button", f"Expected button: {name}")


def unpack(archive, prefix=""):
    result = {}
    with zipfile.ZipFile(archive) as z:
        for item in z.infolist():
            key = item.filename.removeprefix(prefix)
            path = PurePosixPath(key)
            require(
                item.filename.startswith(prefix)
                and path.as_posix() == key
                and not path.is_absolute()
                and "\\" not in key
                and ":" not in key
                and not set(path.parts) & {"..", ".git", ".gdignore", ".env", "dist", "__pycache__"}
                and key not in result,
                f"Unexpected path: {item.filename}",
            )
            result[key] = z.read(item)
    return result


def check_wheel(path):
    wheel = unpack(path)
    info = f"teeny_tiny_pixels-{VERSION}.dist-info/"
    for name in ("LICENSE", *NOTICES):
        require(
            wheel.get(info + "licenses/" + name) == (ROOT / name).read_bytes(),
            f"Wheel notice missing or stale: {name}",
        )
    metadata = wheel[info + "METADATA"].decode("utf8").replace("\r\n", "\n")
    headers, _, body = metadata.partition("\n\n")
    require("License-Expression: MIT" in headers.splitlines(), "Wrong wheel license")
    require(f"Version: {VERSION}" in headers.splitlines(), "Wrong wheel version")
    require(body.strip() == (ROOT / "README.md").read_text("utf8").strip(), "Stale wheel README")
    for src in (ROOT / "src" / "teeny_tiny_pixels").glob("*.py"):
        require(wheel.get("teeny_tiny_pixels/" + src.name) == src.read_bytes(), f"Stale {src.name}")
    require(any(n.endswith((".dll", ".so", ".dylib")) for n in wheel), "Missing native module")
    print(f"Verified {path.name} and its license files")


def check_offline(site):
    page = OFFLINE.read_bytes().decode("utf-8")
    require(embedded_styles() in page, "Stale embedded styles")
    match = re.search(r"<script>window\.ttpFiles=(.*?)</script>", page, re.DOTALL)
    require(match and "<script src=" not in page, "Missing embedded studio")
    data = json.loads(match[1])
    require(base64.b64decode(data["wasm"]) == site["pixels.wasm"], "Stale embedded WebAssembly")
    for name in ("gallery",):
        require(data[name] == json.loads(site[name + ".json"]), f"Stale {name}")
    for name, value in site.items():
        if name.endswith((".txt", ".png", ".zip")):
            url = data["assets"][name]
            require(base64.b64decode(url.split(",", 1)[1]) == value, f"Stale embedded {name}")
        elif name.endswith((".woff2", ".svg")):
            require(base64.b64encode(value).decode() in page, f"Missing embedded {name}")
        elif name.endswith(".js"):
            script = value.decode().replace("\r\n", "\n")
            source = data["worker"] if name == "worker.js" else page
            require(script.replace("</script>", "<\\/script>") in source, f"Stale script: {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wheel", type=Path)
    args = parser.parse_args()
    full = unpack(DIST / (NAME + "-source.zip"), "teeny-tiny-pixels/")
    site = unpack(DIST / (NAME + "-site.zip"))
    core = unpack(io.BytesIO(site["core.zip"]))
    for name, data in full.items():
        file = ROOT / name
        require(file.resolve().is_relative_to(ROOT) and file.read_bytes() == data, f"Stale {name}")
        if file.suffix not in {".png", ".woff2", ".wasm", ".zip"}:
            require(b"\r" not in data, f"Use LF line endings: {name}")
    require(site == {k[4:]: v for k, v in full.items() if k.startswith("web/")}, "Site differs")
    for name in ("LICENSE", *NOTICES, "web/THIRD_PARTY.txt", "web/pixels.wasm", "pyproject.toml"):
        require(name in full and core.get(name) == full[name], f"Core package missing {name}")
    for name in ("dm-sans", "pixelify-sans"):
        require(
            b"SIL OPEN FONT LICENSE" in site[f"fonts/{name}-LICENSE.txt"], f"Missing OFL: {name}"
        )
    require(site["LICENSE.txt"] == full["LICENSE"], "Site license differs")
    require(b"MIT License" in full["LICENSE"], "Missing MIT license")
    require(site["core.zip"] == (WEB / "core.zip").read_bytes(), "Wrong core download")
    require({"NOTICE.md", "CONTRIBUTING.md", "docs/ASSETS.md"} <= full.keys(), "Missing docs")
    expected = {name: content.encode("utf8") for name, content in core_texts().items()}
    require(expected.keys() <= core.keys(), "Missing core package documentation")
    for name, content in core.items():
        require(expected.get(name, full.get(name)) == content, f"Stale core file: {name}")
    check_controls(site)
    check_offline(site)
    require(
        CHECKSUMS.read_bytes() == release_checksums().encode("utf-8"),
        "Release files have changed. Rebuild with python scripts/package.py.",
    )
    print(f"Verified source ({len(full)}), site ({len(site)}), core ({len(core)}) and offline HTML")
    if args.wheel:
        check_wheel(args.wheel)


if __name__ == "__main__":
    main()
