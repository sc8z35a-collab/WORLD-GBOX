"""文字: 画面で使う字の形を、前もって全部作っておく。

くっきりした字の形 (縁までの距離の絵) を作るには、1 字に数ミリ秒かかる。遊んでいる最中に作ると、
初めての画面を開くたびに引っかかるので、使う字を全部集めて、組み立てのときに作ってアプリに入れる。

使う字は、ソースの "…" の中と、データの一覧 (assets/data) から自動で集めるので、書き足す物はない。
人が打った名前などの、作り置きにない字だけは、アプリがその場で作る。

  tools/gbox font            作り直す (何も変わっていなければ、すぐ終わる。app・test・apk も自分で呼ぶ)
"""
from __future__ import annotations

import fcntl
import hashlib
import re
import struct
from pathlib import Path

from . import build, core
from .core import CONF, ROOT, Fail, good, human, note, run, work
from .form import essence

TTF = ROOT / CONF["assets"]["font"]
SOURCES = ("game/render/ui_draw.h", "game/render/ui_draw.cpp", "platform/headless/font.cpp", "third_party/stb/stb_truetype.h")
ALWAYS = "".join(map(chr, [*range(0x20, 0x7F), *range(0x3041, 0x3097), *range(0x30A1, 0x30FD)]))   # 英数字と、ひらがな・カタカナの全部


def used() -> dict[str, Path]:
    """画面に出るかもしれない字と、その字が最初に出てくるファイル"""
    out: dict[str, Path] = {}
    for f in sorted([*(ROOT / CONF["assets"]["data"]).glob("*.txt"), *(ROOT / "game").rglob("*.cpp"), *(ROOT / "game").rglob("*.h")]):
        t = f.read_text(encoding="utf-8")
        if f.suffix != ".txt":                                                        # ソースは、"…" の中だけ
            t = "".join(re.findall(r'"((?:[^"\\\n]|\\.)*)"', re.sub(r"//[^\n]*", "", t)))
        for ch in t:
            if ord(ch) > 0x7E:
                out.setdefault(ch, f.relative_to(ROOT))
    return out


def cmap(font: Path = TTF) -> set[int]:
    """文字の形のファイル (TrueType) が持っている、文字の番号の集まり"""
    d = font.read_bytes()
    tables = {d[12 + 16 * i:16 + 16 * i]: struct.unpack(">II", d[20 + 16 * i:28 + 16 * i]) for i in range(struct.unpack(">H", d[4:6])[0])}
    base, have = tables[b"cmap"][0], set()
    for i in range(struct.unpack(">H", d[base + 2:base + 4])[0]):
        o = base + struct.unpack(">I", d[base + 8 + 8 * i:base + 12 + 8 * i])[0]
        kind = struct.unpack(">H", d[o:o + 2])[0]
        if kind == 12:
            for k in range(struct.unpack(">I", d[o + 12:o + 16])[0]):
                a, b, g = struct.unpack(">III", d[o + 16 + 12 * k:o + 28 + 12 * k])
                have.update(v for v in range(a, b + 1) if g + v - a)
        elif kind == 4:
            n = struct.unpack(">H", d[o + 6:o + 8])[0] // 2
            col = lambda at: struct.unpack(f">{n}H", d[o + at:o + at + 2 * n])                       # noqa: E731
            end, start, delta, ro = col(14), col(16 + 2 * n), col(16 + 4 * n), 16 + 6 * n
            off = col(ro)
            for k in range(n):
                for v in range(start[k], end[k] + 1):
                    g = v + delta[k] & 0xFFFF if not off[k] else struct.unpack(">H", d[(p := o + ro + 2 * k + off[k] + 2 * (v - start[k])):p + 2])[0]
                    if g and v != 0xFFFF:
                        have.add(v)
    return have


def make() -> Path:
    """作り置きを最新にして、その場所を返す"""
    out, have = work("art", make=True) / "font.gbf", cmap()
    text = "".join(sorted(ch for ch in {*used(), *ALWAYS} if ord(ch) in have))
    h = hashlib.sha256(text.encode() + TTF.read_bytes())
    for f in SOURCES:
        h.update(essence((ROOT / f).read_text(encoding="utf-8")).encode())
    want, mark = h.hexdigest()[:20], out.with_name("font.gbf.stamp")
    fresh = lambda: out.exists() and mark.exists() and mark.read_text().strip() == want              # noqa: E731
    if fresh():
        return out
    with open(work("lock", make=True) / "font", "w") as lock:                                        # 同時に呼ばれても、作るのは 1 つだけ
        fcntl.flock(lock, fcntl.LOCK_EX)
        if not fresh():
            exe = build.program("font")
            chars, tmp = out.with_name("font.chars.txt"), out.with_name("font.gbf.new")
            chars.write_text(text, encoding="utf-8")
            r = run([exe, TTF, chars, tmp], check=False)
            if r.returncode:
                raise Fail("文字の作り置きを作れません:\n" + r.stdout)
            tmp.replace(out)
            mark.write_text(want + "\n")
            note(f"文字の形を作りました: {r.stdout.strip()}・{human(out.stat().st_size)}")
    return out


def cmd_font(args) -> int:
    f = make()
    good(f"{f}  {human(f.stat().st_size)}")
    return 0


def add(sub):
    p = sub.add_parser("font", help="画面で使う字の形を、前もって作る", description=__doc__, formatter_class=core.Doc)
    p.set_defaults(run=cmd_font)
