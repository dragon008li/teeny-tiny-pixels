"""Assemble the local one-file app and the static site. No network access."""

import base64
import hashlib
import json
import re
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
DIST = ROOT / "dist"
VERSION = re.search(r'^version = "([^"]+)"', (ROOT / "pyproject.toml").read_text(), re.MULTILINE)[1]
NAME = "teeny-tiny-pixels-" + VERSION
OFFLINE = DIST / "Teeny-Tiny-Pixels.html"
CHECKSUMS = DIST / f"SHA256SUMS-{VERSION}.txt"
NOTICES = {
    "licenses/MinGW-w64-runtime.txt": "1db8da07b436c68833c0673ffee3d9fcb2526047f3820b81661865dfedc79a1f",
    "licenses/winpthreads.txt": "63263614cdd29f2f93cba85e992f041b31f9fc7b4033692f31269489a8a1b177",
    "licenses/LLVM.txt": "8d85c1057d742e597985c7d4e6320b015a9139385cff4cbae06ffc0ebe89afee",
}


def text(path):
    return path.read_text(encoding="utf8")


def archive(path, contents):
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as output:
        for name, value in sorted(contents.items()):
            if isinstance(value, Path):
                if not value.resolve().is_relative_to(ROOT) or value.is_symlink():
                    raise ValueError(f"Outside project: {value}")
                value = value.read_bytes()
            entry = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
            output.writestr(entry, value, compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(path) as result:
        if result.testzip() is not None:
            raise ValueError("Invalid ZIP")
    print(path.name, len(contents), path.stat().st_size)


def files(patterns):
    return {
        item.relative_to(ROOT).as_posix(): item
        for pattern in patterns
        for item in ROOT.glob(pattern)
        if item.is_file()
    }


def data_url(path):
    mime = {
        ".svg": "image/svg+xml",
        ".png": "image/png",
        ".woff2": "font/woff2",
        ".txt": "text/plain;charset=utf-8",
        ".zip": "application/zip",
    }[path.suffix]
    return "data:" + mime + ";base64," + base64.b64encode(path.read_bytes()).decode("ascii")


def embedded_styles():
    css = text(WEB / "styles.css")
    for name in ("pixelify-sans", "dm-sans"):
        font = f"fonts/{name}.woff2"
        css = css.replace(font, data_url(WEB / font))
    return "<style>" + css + "</style>"


def offline(site):
    page = text(WEB / "index.html")
    page = page.replace('<link rel="stylesheet" href="styles.css">', embedded_styles())
    page = page.replace('"mark.svg"', '"' + data_url(WEB / "mark.svg") + '"')
    pack = {
        "gallery": json.loads(text(WEB / "gallery.json")),
        "assets": {
            name: data_url(path)
            for name, path in sorted(site.items())
            if path.suffix in {".txt", ".png", ".zip"}
        },
        "worker": text(WEB / "pixels.js") + "\n" + text(WEB / "worker.js"),
        "wasm": base64.b64encode((WEB / "pixels.wasm").read_bytes()).decode("ascii"),
    }
    data = json.dumps(pack, separators=(",", ":"), ensure_ascii=False).replace("<", "\\u003c")
    page = page.replace("</head>", "<script>window.ttpFiles=" + data + "</script>\n</head>")
    page = re.sub(
        r'<script src="([\w.-]+\.js)"></script>',
        lambda m: (
            "<script>\n" + text(WEB / m[1]).replace("</script>", "<\\/script>") + "\n</script>"
        ),
        page,
    )
    if "<script src=" in page or 'href="styles.css"' in page:
        raise RuntimeError("Unbundled dependency")
    OFFLINE.write_text(page, encoding="utf8", newline="\n")
    print(OFFLINE.name, OFFLINE.stat().st_size)


def release_checksums():
    outputs = [OFFLINE, DIST / (NAME + "-source.zip"), DIST / (NAME + "-site.zip")]
    originals = DIST / (NAME + "-gallery-originals.zip")
    if originals.is_file():
        outputs.append(originals)
    outputs.extend(sorted(DIST.glob(f"teeny_tiny_pixels-{VERSION}-*.whl")))
    return "".join(
        f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n" for path in outputs
    )


def core_texts():
    return {
        "README.md": text(ROOT / "docs/CORE.md")
        .replace("(usage", "(docs/usage")
        .replace("(../", "("),
        "docs/usage.zh-CN.md": text(ROOT / "docs/usage.zh-CN.md").replace(
            "../README.zh-CN.md", "../README.md"
        ),
        "NOTICE.md": text(ROOT / "NOTICE.md").split("## Images and fonts")[0].rstrip() + "\n",
    }


def main():
    DIST.mkdir(exist_ok=True)
    manifest = json.loads(text(ROOT / "docs" / "gallery.json"))
    if manifest["version"] != VERSION or "v" + VERSION not in text(WEB / "index.html"):
        raise ValueError("Update the visible website version")
    sources = {}
    for key, item in manifest["inputs"].items():
        if not re.fullmatch(r"[a-z0-9-]+", key) or item["path"] != f"web/gallery/{key}.png":
            raise ValueError(f"Invalid gallery path: {key}")
        path = ROOT / item["path"]
        if hashlib.sha256(path.read_bytes()).hexdigest() != item["sha256"]:
            raise ValueError(f"Gallery input changed: {key}")
        sources[f"gallery/{key}.png"] = path
    previews = {}
    for path in manifest["outputs"]:
        if not re.fullmatch(r"web/steps/[a-z0-9-]+\.png", path):
            raise ValueError(f"Invalid preview path: {path}")
        sources[path.removeprefix("web/")] = ROOT / path
    for key in manifest["inputs"]:
        name = f"docs/gallery/{key}.png"
        previews[name] = ROOT / name
    if (WEB / "LICENSE.txt").read_bytes() != (ROOT / "LICENSE").read_bytes():
        raise ValueError("Missing or stale license on site")
    for name, expected in NOTICES.items():
        if hashlib.sha256((ROOT / name).read_bytes()).hexdigest() != expected:
            raise ValueError(f"Check the runtime notice against the toolchain: {name}")
    for name in (
        "web/THIRD_PARTY.txt",
        "web/fonts/dm-sans-LICENSE.txt",
        "web/fonts/pixelify-sans-LICENSE.txt",
    ):
        if not text(ROOT / name).strip():
            raise ValueError(f"Empty notice: {name}")
    core = files(
        [
            "LICENSE",
            *NOTICES,
            "CMakeLists.txt",
            "pyproject.toml",
            "src/teeny_tiny_pixels/*.py",
            "native/*.cpp",
            "native/*.hpp",
            "native/*.h",
            "examples/browser.html",
            "examples/cable_car.py",
            "examples/indexed.py",
            "examples/native.cpp",
            "examples/source.png",
            "tests/*.py",
            "docs/usage*.md",
            "web/pixels.js",
            "web/pixels.wasm",
            "web/THIRD_PARTY.txt",
            "NOTICE.md",
        ]
    )
    core.update(core_texts())
    archive(WEB / "core.zip", core)
    site = {
        key.removeprefix("web/"): path
        for key, path in files(
            [
                "web/*.js",
                "web/*.css",
                "web/*.json",
                "web/*.html",
                "web/*.svg",
                "web/*.txt",
                "web/pixels.wasm",
                "web/core.zip",
                "web/fonts/*.woff2",
                "web/fonts/*.txt",
            ]
        ).items()
    }
    site.update(sources)
    archive(DIST / (NAME + "-site.zip"), site)
    offline(site)
    full = core | files(
        [
            ".gitignore",
            ".gitattributes",
            ".github/ISSUE_TEMPLATE/*.md",
            "CONTRIBUTING.md",
            "NOTICE.md",
            "README*.md",
            "scripts/*.py",
            "scripts/*.cjs",
            "docs/*.md",
            "docs/*.json",
        ]
    )
    full.update(previews)
    full.update({"web/" + k: v for k, v in site.items()})
    archive(DIST / (NAME + "-source.zip"), {"teeny-tiny-pixels/" + k: v for k, v in full.items()})
    CHECKSUMS.write_text(release_checksums(), encoding="utf8", newline="\n")
    print(CHECKSUMS.name)


if __name__ == "__main__":
    main()
