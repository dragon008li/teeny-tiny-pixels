"""Build the small browser module using Zig's bundled WASI and C++ runtime."""

import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    target = ROOT / "web" / "pixels.wasm"
    target.parent.mkdir(exist_ok=True)
    sources = sorted((ROOT / "native").glob("*.cpp"))
    with tempfile.TemporaryDirectory(dir=target.parent) as scratch:
        staged = Path(scratch) / target.name
        subprocess.run(
            [
                os.getenv("TTP_ZIG", "zig"),
                "c++",
                "-target",
                "wasm32-wasi",
                "-std=c++17",
                "-O3",
                "-fno-exceptions",
                "-ffp-contract=off",
                "-mexec-model=reactor",
                "-Wl,--export=ttp_abi_version",
                "-Wl,--export=ttp_prepare_rgba",
                "-Wl,--export=ttp_prepare_frame",
                "-Wl,--export=ttp_source_rect",
                "-Wl,--export=ttp_render_rgba",
                "-Wl,--export=ttp_destroy",
                "-Wl,--export=ttp_pixelate_rgba",
                "-Wl,-z,stack-size=2097152",
                "-Wl,--export=malloc",
                "-Wl,--export=free",
                "-Wl,--strip-all",
                "-o",
                staged,
                *sources,
            ],
            cwd=ROOT,
            check=True,
        )
        if staged.read_bytes()[:4] != b"\0asm":
            raise RuntimeError("missing WebAssembly header")
        staged.replace(target)
    print(target, target.stat().st_size, "bytes")


if __name__ == "__main__":
    main()
