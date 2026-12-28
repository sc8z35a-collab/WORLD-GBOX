"""絵: 自作のボクセル絵のエンジン (tools/artgen) で、ゲームの絵を全部描く。

作る物 (置き場は <作業場>/art)
  raw/atlas.gbp      通常・高画質の絵。圧縮なし (このパソコンで試すとき用)
  raw/atlas_hd.gbp   超高画質の絵。圧縮なし
  phone/…            同じ絵を、スマホの GPU がそのまま読める形 (ASTC) にした物。APK に入れる
  icons.gbi          画面の部品の絵

絵の元 (下の SOURCES) が変わったときだけ描き直す。4 コアで、全部描くと 20 分ほど。
束の形 (tools/artgen/pack.cpp が使う engine/core/bytes) だけを変えたときは、見ても分からないので --force を付けること。
"""
from __future__ import annotations

import hashlib
import json
import os
import shutil
import time
from pathlib import Path

from . import build, core, font
from .core import CONF, ROOT, Fail, good, note, run, say, step, work
from .form import essence

SOURCES = ("tools/artgen/*", "game/art/art_ids.h", "engine/core/base.h")
TOOL_ONLY = ("main.cpp",)                        # 命令の受付と見本の並べ方。描いた絵は変わらない
ICON_ONLY = ("icons.cpp",)                       # 画面の部品の絵だけに使う物。ここを直しても、ゲームの絵 (20 分) は描き直さない
PACKS = {"atlas.gbp": "0", "atlas_hd.gbp": "1"}
ASTC = {"a": 6, "b": 5, "ground": 5, "quality": 60}
SHEETS = {
    "house": "家 [種族 0-7] [変種 0-2]", "level": "家を段階で [Lv 1-12]", "civic": "公共施設 [種族] [段階 0-3]", "hall": "政庁 [種族] [段階]", "wonder": "世界遺産 [番号]",
    "tree": "木 [種類] [変種]", "prop": "自然物と小物 [番号]", "crop": "作物", "vehicle": "乗り物 [番号] [向き 0-4]", "beast": "生き物 [番号] [コマ 0-5]",
    "body": "人の体と服 [種族] [向き 0-2]", "anim": "人の動き [種族] [服]", "hair": "髪 [種族] [向き]", "hat": "帽子 [種族] [向き]", "held": "持ち物 [-1] [向き]", "back": "背負い物",
    "ground": "地面 [番号]", "unit": "組み立てた人 [種族] [横の数]", "icons": "画面の部品の絵 [大きさ] [名前の一部,…]",
}


def stamp(*extra, icons: bool = False) -> str:
    """絵の元になるファイル全部の指紋。改行・空白・コメントだけを変えても、変わらない"""
    h = hashlib.sha256(json.dumps(extra, sort_keys=True).encode())
    for pat in SOURCES:
        for f in sorted(ROOT.glob(pat)):
            if f.is_file() and f.name not in TOOL_ONLY and (icons or f.name not in ICON_ONLY):
                h.update(f.name.encode())
                h.update(essence(f.read_text(encoding="utf-8")).encode())
    return h.hexdigest()[:20]


def fresh(f: Path, want: str) -> bool:
    s = f.with_name(f.name + ".stamp")
    return f.exists() and s.exists() and s.read_text().strip() == want


def mark(tmp: Path, f: Path, want: str):
    tmp.replace(f)
    f.with_name(f.name + ".stamp").write_text(want + "\n")


def engine() -> Path:
    return build.program("art")


def make(only: set[str] | None = None, force: bool = False) -> list[str]:
    """古くなった絵だけを描き直す。描いた物の名前を返す"""
    done, exe = [], None
    raw, phone = work("art/raw", make=True), work("art/phone", make=True)
    jobs = [("icons.gbi", work("art") / "icons.gbi", ["icons"], [])] + [(n, raw / n, ["pack"], [k]) for n, k in PACKS.items()]
    for name, f, head, tail in jobs:
        want = stamp(icons=name == "icons.gbi")
        if (only and name not in only) or (fresh(f, want) and not force):
            continue
        exe = exe or engine()
        tmp = f.with_name(f.name + ".new")
        with step(f"描く: {name}"):
            r = run([exe, *head, tmp, *tail], log=f"art-{name}")
            last = [l for l in r.stdout.splitlines() if l.strip()]
            if last:
                note(last[-1][:160])
        mark(tmp, f, want)
        done.append(name)
    for name in PACKS:
        if only and name not in only:
            continue
        f, w = phone / name, stamp(ASTC)
        if fresh(f, w) and not force and name not in done:
            continue
        tmp = f.with_name(f.name + ".new")
        with step(f"スマホ用に圧縮する: {name}"):
            r = run([core.py_with("astc_encoder", "archspec"), Path(__file__).with_name("astc.py"), raw / name, tmp, "--jobs", core.CORES, *[x for k, v in ASTC.items() for x in (f"--{k}", v)]], log=f"astc-{name}")
            for l in r.stdout.strip().splitlines():
                note(l)
        mark(tmp, f, w)
        done.append("phone/" + name)
    return done


def stale() -> list[str]:
    out = [n for n, f in (("icons.gbi", work("art/icons.gbi")), *((n, work("art/raw") / n) for n in PACKS)) if not fresh(f, stamp(icons=n == "icons.gbi"))]
    return out + ["phone/" + n for n in PACKS if not fresh(work("art/phone") / n, stamp(ASTC))]


def assets(kind: str = "raw") -> Path:
    """検証用プログラムに見せる素材の置き場 (絵へのつなぎと、文字の形)。kind: raw 圧縮なし / phone スマホと同じ形"""
    d = work("assets", kind, make=True)
    links = {n: work("art", kind) / n for n in PACKS} | {"icons.gbi": work("art/icons.gbi"), "font.ttf": font.TTF, "font.gbf": font.make()}
    lack = [n for n, t in links.items() if not t.exists()]
    if lack:
        raise Fail(f"絵がまだありません: {', '.join(lack)}", "tools/gbox art で描けます (はじめの 1 回は 20 分ほど)")
    for n, t in links.items():
        p = d / n
        if not (p.is_symlink() and Path(os.readlink(p)) == t):
            p.unlink(missing_ok=True)
            p.symlink_to(t)
    return d


# ---------------------------------------------------------------- 命令
def cmd_art(args) -> int:
    t = time.time()
    if args.key:
        say(stamp(ASTC, icons=True))
        return 0
    if args.check:
        old = stale()
        if old:
            say("古い、またはまだない絵: " + "・".join(old))
            return 1
        good("絵は、全部いまの元から描いた物です")
        return 0
    done = make(set(args.only) if args.only else None, args.force)
    if done:
        good(f"{len(done)} 個を作りました ({time.time() - t:.0f} 秒): {work('art')}")
    else:
        good(f"描き直す物はありません: {work('art')}")
    return 0


def cmd_sheet(args) -> int:
    out = Path(args.out or work("run", make=True) / f"sheet-{args.kind}.png").resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    pick = [str(x) for x in args.pick]
    if args.kind == "icons":
        cmd = ["iconsheet", out, *(pick or ["96"])]
    elif args.kind in ("ground", "unit"):
        cmd = [args.kind, out, args.kind, "1" if args.hd else "0", *pick]
    else:
        cmd = ["sheet", out, args.kind, "1" if args.hd else "0", *pick]
    with step(f"見本を描く: {SHEETS[args.kind]}"):
        run([engine(), *cmd], log="art-sheet")
    good(str(out))
    return 0


def cmd_table(args) -> int:
    f = ROOT / "game/art/avg_colors.h"
    tmp = work("run", make=True) / "avg_colors.h"
    with step("素材の平均の色を数える"):
        run([engine(), "avg", tmp], log="art-avg")
    if f.read_bytes() == tmp.read_bytes():
        good("変わりはありません")
    else:
        shutil.copyfile(tmp, f)
        good(f"書きかえました: {f}")
    return 0


def cmd_appicon(args) -> int:
    d = work("run/appicon", make=True)
    with step("アプリのアイコンと起動の絵を描く"):
        run([engine(), "appicon", d], log="art-appicon")
    if args.apply:
        for n in ("ic_front.png", "ic_back.png", "ic_splash.png"):
            shutil.copyfile(d / n, ROOT / CONF["android"]["dir"] / "res/drawable-nodpi" / n)
        good("アプリに入れました")
    good(f"{d} (お店用の大きい絵は ic_store.png)")
    return 0


def add(sub):
    p = sub.add_parser("art", help="ゲームの絵を全部描く (変わった分だけ)", description=__doc__, formatter_class=core.Doc)
    p.add_argument("--only", action="append", choices=["icons.gbi", *PACKS], help="これだけを描く (何度でも)")
    p.add_argument("--force", action="store_true", help="変わっていなくても描き直す")
    p.add_argument("--check", action="store_true", help="古い絵がないかだけを調べる")
    p.add_argument("--key", action="store_true", help="絵の元の指紋だけを出す (同じなら、描いた絵を使い回せる)")
    p.set_defaults(run=cmd_art)
    p = sub.add_parser("sheet", help="絵の見本を 1 枚に並べる", description="絵のエンジンから直接描いて、一覧にします。\n\n" + "\n".join(f"  {k:8} {v}" for k, v in SHEETS.items()), formatter_class=core.Doc)
    p.add_argument("kind", choices=list(SHEETS), metavar="種類")
    p.add_argument("pick", nargs="*", help="しぼりこむ番号 (-1 は全部)。icons は 大きさ と 名前の一部")
    p.add_argument("--hd", action="store_true", help="超高画質の絵")
    p.add_argument("-o", "--out", help="書き出す場所")
    p.set_defaults(run=cmd_sheet)
    p = sub.add_parser("colors", help="遠くから見た色の表 (game/art/avg_colors.h) を作り直す")
    p.set_defaults(run=cmd_table)
    p = sub.add_parser("appicon", help="アプリのアイコンと起動の絵を描く")
    p.add_argument("--apply", action="store_true", help="できた絵を、アプリの res に入れる")
    p.set_defaults(run=cmd_appicon)
