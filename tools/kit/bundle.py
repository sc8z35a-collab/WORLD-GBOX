"""道具箱を、1 つの zip にまとめる。別のパソコンや、別のゲームに持って行くときに使う。

入る物: 道具 (tools)・説明書 (docs/tools)・道具が使うエンジンの部分 (engine)・検証用プログラム・自動試験の手順・約束の文。
入らない物: Google の部品・仮想スマホの中身・署名の鍵・作った絵や世界・個人の情報。
"""
from __future__ import annotations

import subprocess
import time
import zipfile
from pathlib import Path

from . import VERSION, core
from .core import ROOT, Fail, find, good, human

TOOLBOX = ("tools/", "docs/tools/", "engine/", "platform/headless/", "third_party/", ".claude/skills/", ".github/workflows/", "CLAUDE.md", "CMakeLists.txt", ".clang-format", ".gitignore",
           "game/render/ui_draw.")                             # 文字の形を作る所。gbox font が使う
NEVER = (".jks", ".keystore", ".pass", ".apk", ".pyc", ".idsig")


def files(everything: bool) -> list[str]:
    """git が見ているファイルだけを入れる (作業場や鍵が、まちがって入らない)"""
    out = subprocess.run([find("git"), "-C", str(ROOT), "ls-files", "-z", "--cached", "--others", "--exclude-standard"], capture_output=True, check=True).stdout.decode().split("\0")
    out = [f for f in out if f and (ROOT / f).is_file() and (everything or f.startswith(TOOLBOX))]
    if bad := [f for f in out if f.endswith(NEVER)]:
        raise Fail("入れてはいけない物があります: " + ", ".join(bad))
    return sorted(out)


def cmd_bundle(args) -> int:
    names = files(args.all)
    top = f"GBOX-{'Source' if args.all else 'Toolbox'}-{VERSION}"
    out = (args.out or ROOT / "out" / f"{top}.zip").resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for n in names:
            f = ROOT / n
            i = zipfile.ZipInfo(f"{top}/{n}", time.gmtime(f.stat().st_mtime)[:6])
            i.compress_type = zipfile.ZIP_DEFLATED
            i.external_attr = (f.stat().st_mode & 0o777 | 0o100000) << 16       # 動かせる印も残す
            z.writestr(i, f.read_bytes())
    good(f"{out}  {human(out.stat().st_size)}  ({len(names)} 個)")
    return 0


def add(sub):
    p = sub.add_parser("bundle", help="道具箱を 1 つの zip にまとめる", description=__doc__, formatter_class=core.Doc)
    p.add_argument("--all", action="store_true", help="道具だけでなく、ゲームのソースも全部入れる")
    p.add_argument("--out", type=Path)
    p.set_defaults(run=cmd_bundle)
