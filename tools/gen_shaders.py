#!/usr/bin/env python3
"""shaders/*.vert, *.frag を SPIR-V にして C++ の配列へ埋め込む。

使い方: gen_shaders.py <glslc> <shaders ディレクトリ> <出力 .cpp>
"""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


def main() -> int:
    glslc, src, out = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
    files = sorted([*src.glob("*.vert"), *src.glob("*.frag")])
    with tempfile.TemporaryDirectory() as td:
        def build(f: Path):
            spv = Path(td) / (f.name + ".spv")
            r = subprocess.run([glslc, "-O", "--target-env=vulkan1.3", f"-I{src}", str(f), "-o", str(spv)], capture_output=True, text=True)
            return f.name, (spv.read_bytes() if r.returncode == 0 else b""), r.stderr

        with ThreadPoolExecutor(4) as ex:
            res = list(ex.map(build, files))
    bad = [r for r in res if not r[1]]
    for name, _, err in bad:
        print(f"{name}:\n{err}", file=sys.stderr)
    if bad:
        return 1
    s = ['#include "engine/gfx/vk.h"\n', "namespace gb::gfx {\n"]
    for i, (_, b, _) in enumerate(res):
        words = [int.from_bytes(b[k:k + 4], "little") for k in range(0, len(b), 4)]
        s.append(f"static const u32 S{i}[] = {{{','.join(hex(w) for w in words)}}};\n")
    s.append("const ShaderBlob SHADERS[] = {\n")
    for i, (n, _, _) in enumerate(res):
        s.append(f'    {{"{n}", S{i}, sizeof S{i}}},\n')
    s.append(f"}};\nconst int SHADER_COUNT = {len(res)};\n}}  // namespace gb::gfx\n")
    text = "".join(s)
    if not out.exists() or out.read_text() != text:
        out.write_text(text)
    print(f"{len(res)} shaders, {sum(len(r[1]) for r in res)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
