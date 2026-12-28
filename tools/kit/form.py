"""C++ の並べ方を、.clang-format の決まりにそろえる。

  tools/gbox format                 全部のファイル
  tools/gbox format --check         そろっているかを調べるだけ (gbox test でも調べる)

変えるのは改行と空白だけ。並べる前と後で、空白とコメントを取りのぞいた中身が 1 文字でもちがえば、書きこまずに止まる。
"""
from __future__ import annotations

import re
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from . import core
from .core import CORES, ROOT, Fail, find, good, say

KINDS = ("*.cpp", "*.h")
WORDS = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])\'|//[^\n]*|/\*.*?\*/|\\\n|\s+', re.S)


def essence(text: str) -> str:
    """空白とコメントを取りのぞいた中身。並べ方を変えても同じになる"""
    return WORDS.sub(lambda m: m[0] if m[0][0] in "\"'" else "", text)


def files() -> list[Path]:
    r = subprocess.run([find("git"), "-C", str(ROOT), "ls-files", "-z", "--cached", "--others", "--exclude-standard", *KINDS], capture_output=True, text=True, check=True)
    return [ROOT / f for f in r.stdout.split("\0") if f and not f.startswith("third_party/") and (ROOT / f).exists()]


def tidy(f: Path) -> tuple[Path, str, str]:
    old = f.read_text(encoding="utf-8")
    new, before = old, None
    for _ in range(4):                          # 1 回では落ち着かないファイルが、まれにある
        if new == before:
            break
        before = new
        new = subprocess.run([find("clang-format"), "--style=file", f"--assume-filename={f}"], input=new, capture_output=True, text=True, check=True, cwd=ROOT).stdout
    if essence(old) != essence(new):
        raise Fail(f"並べると中身が変わってしまいます: {f.relative_to(ROOT)}", "そのファイルの、変わった書き方の所を直してください")
    return f, old, new


def crooked(which: list[Path]) -> list[tuple[Path, str]]:
    """決まりどおりに並んでいないファイルと、並べた後の中身"""
    major = re.search(r"version (\d+)", subprocess.run([find("clang-format"), "--version"], capture_output=True, text=True).stdout)
    if not major or major[1] != "18":
        raise core.Skip(f"clang-format 18 が要ります (今は {major[1] if major else '?'}。版がちがうと並べ方も少しちがう)")
    with ThreadPoolExecutor(CORES) as pool:
        return [(f, new) for f, old, new in pool.map(tidy, which) if old != new]


def cmd_format(args) -> int:
    which = [f.resolve() for f in args.files] or files()
    todo = crooked(which)
    if args.check:
        for f, _ in todo:
            say(f"  {f.relative_to(ROOT)}")
        (good if not todo else say)(f"{len(which)} 個のうち、そろっていない物: {len(todo)}")
        return 1 if todo else 0
    for f, new in todo:
        f.write_text(new, encoding="utf-8")
    good(f"{len(which)} 個のうち {len(todo)} 個を並べ直しました (中身は同じ)")
    return 0


def add(sub):
    p = sub.add_parser("format", help="C++ の並べ方をそろえる (改行と空白だけ)", description=__doc__, formatter_class=core.Doc)
    p.add_argument("files", nargs="*", type=Path, help="なければ全部")
    p.add_argument("--check", action="store_true", help="調べるだけ")
    p.set_defaults(run=cmd_format)
