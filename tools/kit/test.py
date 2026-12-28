"""まとめて試す。1 つでもおかしければ、終わりの番号が 1 になる。

  tools/gbox test                 ふだんの試験 (数分)
  tools/gbox test full            全部 (長い計算・メモリの検査・流れの検査・APK まで。1 時間ほど)
  tools/gbox test --only app,same 選んで試す
  tools/gbox test --list          何を試すかの一覧

記録と写真は <作業場>/run/test/ に残る。プログラムを直したら、少なくとも「ふだんの試験」を通してから残すこと。
"""
from __future__ import annotations

import re
import struct
import subprocess
import sys
import threading
import time
import traceback
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
from pathlib import Path
from typing import Callable

from . import art, build, core, play
from .core import CONF, CORES, ROOT, TOOLS, Fail, paint, say, work

DATA = {"GBOX_DATA": str(ROOT / CONF["assets"]["data"])}


@dataclass
class Case:
    name: str
    text: str
    fn: Callable[["Case"], str]
    full: bool = False          # full のときだけ
    alone: bool = False         # ほかと同時に動かさない (時間を見る物・重い物)

    @property
    def log(self) -> Path:
        return work("run/test", make=True) / f"{self.name}.txt"


CASES: list[Case] = []


def case(name: str, text: str, full: bool = False, alone: bool = False):
    def wrap(fn):
        CASES.append(Case(name, text, fn, full, alone))
        return fn
    return wrap


def need(ok, what: str):
    if not ok:
        raise Fail(what)


def program(c: Case, which: str, *args, kind: str = "host", env: dict | None = None, timeout: float = 900, name: str = "") -> str:
    """検証用プログラムを 1 つ動かして、出た文を返す。落ちたり、番号が 0 でなければ失敗"""
    exe, log = build.program(which, kind), c.log.with_name(f"{c.name}{name}.txt")
    folder = work("run/test", c.name + name, make=True)
    code = play.launch([exe, *args], {**DATA, **play.surroundings(kind=kind), **(env or {})}, ROOT if which == "sim" else folder, log, timeout)
    text = log.read_text(encoding="utf-8", errors="replace")
    need(code == 0, f"終わりの番号 {code}\n" + play.tail(log, 12))
    trouble = [l for l in text.splitlines() if re.search(r"runtime error:|ERROR: (Address|Leak|Thread)Sanitizer|WARNING: ThreadSanitizer|VUID-", l)]
    need(not trouble, f"{len(trouble)} 件の知らせ\n" + "\n".join(t[:300] for t in trouble[:6]))
    return text


def many(jobs: list[Callable[[], str]]) -> list[str]:
    with ThreadPoolExecutor(max(1, CORES - 1)) as pool:
        return [f.result() for f in [pool.submit(j) for j in jobs]]


def lively(picture: Path, what: str):
    """真っ黒や 1 色の絵ではないか"""
    core.rerun_with("PIL", "numpy")
    import numpy as np
    from PIL import Image
    need(picture.exists(), f"{what}: 写真がありません")
    a = np.asarray(Image.open(picture).convert("RGB"), np.float32)
    need(a.std() > 12 and len(np.unique(a.reshape(-1, 3)[::37], axis=0)) > 300, f"{what}: ほとんど 1 色です ({picture})")


# ---------------------------------------------------------------- 道具と文書
@case("tools", "道具箱: 全部の道具の説明が出て、説明書に載っている。公開してはいけない物が入っていない")
def _(c):
    from . import bundle, cli
    _, helps = cli.parser()
    listed = [n for _, names in cli.GROUPS for n in names]
    need(sorted(listed) == sorted(helps), f"一覧と道具が合いません: {set(listed) ^ set(helps)}")
    for n in helps:
        r = subprocess.run([sys.executable, str(TOOLS / "gbox"), n, "--help"], capture_output=True, text=True)
        need(r.returncode == 0 and len(r.stdout) > 40, f"{n} --help が動きません: {r.stderr[-300:]}")
    docs = "\n".join(f.read_text(encoding="utf-8") for f in (ROOT / "docs/tools").glob("*.md"))
    need(docs, "docs/tools の説明書がありません")
    lost = [n for n in helps if f"gbox {n}" not in docs]
    need(not lost, f"説明書に載っていない道具: {'・'.join(lost)}")
    for f in (ROOT / "docs/tools").glob("*.md"):
        for link in re.findall(r"\]\(([^)#:]+)(?:#[^)]*)?\)", f.read_text(encoding="utf-8")):
            need((f.parent / link).exists(), f"{f.name} のつなぎ先がありません: {link}")
    names = bundle.files(True)
    secret = [n for n in names if re.search(r"\.(jks|keystore|pass|p12|pem|env)$|credentials", n)]
    need(not secret, f"公開してはいけない物: {secret}")
    return f"道具 {len(helps)}・説明書 {len(docs):,} 文字・ファイル {len(names)}"


def cmap(font: Path) -> set[int]:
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


@case("form", "C++ の並べ方が、決まり (.clang-format) どおり")
def _(c):
    from . import form
    odd = form.crooked(form.files())
    need(not odd, "そろっていません: " + "・".join(str(f.relative_to(ROOT)) for f, _ in odd[:8]) + "  → tools/gbox format")
    return "そろっている"


@case("font", "文字: 画面に出る文字が、全部フォントに入っている (なければ ? になる)")
def _(c):
    have, used = cmap(ROOT / CONF["assets"]["font"]), {}
    for f in sorted([*(ROOT / CONF["assets"]["data"]).glob("*.txt"), *(ROOT / "game").rglob("*.cpp"), *(ROOT / "game").rglob("*.h")]):
        t = f.read_text(encoding="utf-8")
        if f.suffix != ".txt":                                                        # ソースは、"…" の中だけ
            t = "".join(re.findall(r'"((?:[^"\\\n]|\\.)*)"', re.sub(r"//[^\n]*", "", t)))
        for ch in t:
            if ord(ch) > 0x7E:
                used.setdefault(ch, f.relative_to(ROOT))
    lost = {ch: f for ch, f in used.items() if ord(ch) not in have}
    need(not lost, "フォントにない文字: " + "・".join(f"{ch}(U+{ord(ch):04X} {f})" for ch, f in list(lost.items())[:20]))
    return f"使っている文字 {len(used):,} 種・フォントの文字 {len(have):,} 種"


@case("unit", "小さな部品: データの表・アイコン・圧縮・乱数・仕事の分け方・セーブの壊れ・設定・音")
def _(c):
    t = program(c, "unit", timeout=300)
    return f"{sum(int(n) for n in re.findall(r'(\d+) か所', t)):,} か所"


# ---------------------------------------------------------------- 世界の計算
@case("same", "同じ種なら、同じ世界: 担当 1 つと 3 つで、途中で保存しても、同じ指紋になる")
def _(c):
    ran = many([lambda n=n: program(c, "sim", "--threads", n, "--size", 256, "--seed", 7, "--check", 20000, name=f"-{n}") for n in (1, 3)])
    prints = [re.findall(r"continue\s+hash ([0-9a-f]{16})", t) for t in ran]
    need(all(prints) and prints[0] == prints[1] and all("DIFFERENT" not in t for t in ran), f"指紋が違います: {prints}")
    return f"20,000 回・指紋 {prints[0][0]}"


@case("powers", "神の力 298 種を全部、街と野原と海へ何度も使う。人数や持ち物の数が合い続ける")
def _(c):
    ran = many([lambda k=k: program(c, "sim", "--powers", 1, "--part", k, "--rseed", 7 + k, "--mix", 150, "--reload", int(k == 0), name=f"-{k}") for k in range(6)])
    last = [re.search(r"命令(\d+).*おかしな所 (\d+)", t) for t in ran]
    need(all(last) and all(m.group(2) == "0" for m in last), "数が合いません")
    return f"命令 {sum(int(m.group(1)) for m in last):,} 回"


@case("host", "計算の流れ: 倍速・保存・取り消し・急な終わりからのやり直しが、同じ世界に戻る", alone=True)
def _(c):
    t = program(c, "play", "--host", f"--dir={work('run/test/host', make=True)}", timeout=400)
    need("NG" not in t, play.tail(c.log, 12))
    return f"{len(re.findall(r'\bok\b', t))} 項目"


@case("growth", "文明の育ち: Lv1 から 110 年、Lv9 から 60 年。人が絶えず、文明が進む", full=True)
def _(c):
    a, b = many([lambda: program(c, "sim", "--threads", 1, "--size", 256, "--seed", 7, "--years", 110, "--every", 110, name="-lv1", timeout=3000),
                 lambda: program(c, "sim", "--threads", 1, "--size", 256, "--seed", 9, "--level", 9, "--people", 3000, "--years", 60, "--every", 60, name="-lv9", timeout=3000)])
    folk = [int(re.findall(r"(?:人口|pop|人)\s*[:=]?\s*([\d,]+)", t)[-1].replace(",", "")) for t in (a, b)]
    need(folk[0] > 600 and folk[1] > 3000, f"人が減りすぎています: {folk}")
    return f"人口 {folk[0]:,} / {folk[1]:,}"


# ---------------------------------------------------------------- アプリ
TOUR = "ready; wait .6; shot 1title; tap 232 628; wait .6; shot 2new; tap 232 951; until; wait 1; shot 3play; tap 433 65; wait .6; shot 4menu; back; wait .3; power 恵みの雨; tap 232 500; wait .8; shot 5power; back; page 8; wait .5; shot 6world; back; speed 5; wait 1; pause; sleep .3; resume; wait .4; turn; wait .8; shot 7side; turn; wait .5; gone; wait .3; again; wait .5; shot 8again"
PAGES = "wait .4; load; wait .6; " + "; ".join(f"page {k} -1; wait .22" for k in range(1, 31)) + "; shot page"


@case("app", "アプリ: 題名 → 世界作り → 遊ぶ → 力 → 板 → 閉じて戻る → 横向き → 窓の出し入れ。Vulkan の使い方の間違い 0 件")
def _(c):
    code, d = play.app("test/app", TOUR, window=True, validate=True, size="350x756", dp=.75, timeout=500)
    need(code == 0, f"終わりの番号 {code}\n" + play.tail(d / "log.txt", 14))
    wrong = [l for l in (d / "log.txt").read_text(errors="replace").splitlines() if "VUID" in l]
    need(not wrong, "\n".join(w[:300] for w in wrong[:5]))
    shots = sorted(d.glob("*.png"))
    need(len(shots) == 8, f"写真が {len(shots)} 枚しかありません")
    for s in shots:
        lively(s, s.stem)
    from . import look
    look.tile(d / "all.png", 4, shots)
    return f"写真 {len(shots)} 枚: {d / 'all.png'}"


@case("pages", "情報のページ 30 種を、Lv1・Lv5・Lv9 の世界で全部開く")
def _(c):
    def one(w):
        code, d = play.app(f"test/pages-{w}", PAGES, where=w, size="240x520", dp=.52, timeout=500)
        need(code == 0, f"{w}: 終わりの番号 {code}\n" + play.tail(d / "log.txt", 14))
        lively(d / "page.png", w)
        return w
    for w in CONF["worlds"]:
        play.world(w)                                                   # 先に作っておく
    return "・".join(many([lambda w=w: one(w) for w in CONF["worlds"]]))


@case("phone-gpu", "スマホと同じ圧縮の絵と、もう 1 つの描画部品 (SwiftShader) でも、同じように描ける", alone=True)
def _(c):
    try:
        core.vulkan("swiftshader")
    except Fail:
        raise core.Skip("SwiftShader がありません (tools/gbox setup phone で入る)") from None
    code, d = play.app("test/phone-gpu", "ready; wait 6; shot title", gpu="swiftshader", size="350x756", dp=.75, timeout=500)
    need(code == 0, f"終わりの番号 {code}\n" + play.tail(d / "log.txt", 14))
    lively(d / "title.png", "題名")
    return "題名の画面"


@case("sound", "曲 60 種を書いて、にごりと高さを数える。遊びながら出る音が、割れない")
def _(c):
    t = program(c, "sound", "--check", 60)
    need("おかしな音符はない" in t, play.tail(c.log, 12))
    code, d = play.app("test/sound", "wait .5; load; wait 6; power 雷; tap 232 500; wait 4", where="lv5", size="240x520", dp=.52, wav=True, timeout=400)
    need(code == 0, f"終わりの番号 {code}\n" + play.tail(d / "log.txt", 14))
    core.rerun_with("numpy")
    from . import sound
    db, peak = sound.level(sound.load(d / "sound.wav")[0])
    need(-60 < db < -6 and peak < 1, f"音の大きさ {db:.1f} dB・最大 {peak:.2f}")
    return f"平均 {db:.0f} dB・最大 {peak:.2f}"


# ---------------------------------------------------------------- 念入りな検査
@case("memory", "メモリの検査 (ASan・UBSan): 部品・世界・力・アプリ", full=True, alone=True)
def _(c):
    program(c, "unit", kind="check", name="-unit", timeout=900)
    many([lambda: program(c, "sim", "--threads", 1, "--size", 192, "--seed", 5, "--check", 2500, kind="check", name="-sim", timeout=3000)]
         + [lambda k=k: program(c, "sim", "--powers", 1, "--part", k, "--mix", 60, "--warm", 1500, "--after", 1500, kind="check", name=f"-power{k}", timeout=3000) for k in range(1, 6)])
    code, d = play.app("test/memory-app", PAGES, where="lv5", kind="check", size="240x520", dp=.52, timeout=1500)
    text = (d / "log.txt").read_text(errors="replace")
    need(code == 0 and "runtime error" not in text and "AddressSanitizer" not in text, play.tail(d / "log.txt", 20))
    return "知らせ 0 件"


@case("threads", "流れの検査 (TSan): 計算の流れとアプリ", full=True, alone=True)
def _(c):
    program(c, "play", "--host", f"--dir={work('run/test/threads-host', make=True)}", kind="tsan", name="-host", timeout=3000)
    code, d = play.app("test/threads-app", "wait 1; load; wait 3; page 8; wait 1; back; speed 5; wait 4", where="lv5", kind="tsan", size="240x520", dp=.52, timeout=1500)
    text = (d / "log.txt").read_text(errors="replace")
    need(code == 0 and "WARNING: ThreadSanitizer" not in text, play.tail(d / "log.txt", 30))
    return "取り合い 0 件"


@case("art", "絵の束が、絵のプログラムより古くない", full=True)
def _(c):
    old = art.stale()
    need(not old, f"古い絵: {'・'.join(old)}  → tools/gbox art")
    return "最新"


@case("apk", "APK: 本物のスマホ用と仮想スマホ用の両方を組み立て、中身を検査する", full=True, alone=True)
def _(c):
    from . import apk
    made = [apk.make(abi) for abi in ("arm64-v8a", "x86_64")]
    return "・".join(f"{f.name} {core.human(f.stat().st_size)}" for f in made)


# ---------------------------------------------------------------- まとめ
def cmd_test(args) -> int:
    if args.list:
        for c in CASES:
            say(f"  {c.name:10} {'(full) ' if c.full else ''}{c.text}")
        return 0
    want = [n for n in (args.only or "").split(",") if n]
    if lost := [n for n in want if n not in {c.name for c in CASES}]:
        raise Fail(f"知らない試験です: {'・'.join(lost)}", "tools/gbox test --list")
    todo = [c for c in CASES if (c.name in want if want else args.what == "full" or not c.full)]
    for which in ("unit", "sim", "play", "sound"):                      # 先に組み立てておく (試験の時間に混ぜない)
        build.program(which)
    core.rerun_with("PIL", "numpy")
    t0, bad, skipped, lock = time.time(), [], [], threading.Lock()

    def one(c: Case):
        t = time.time()
        try:
            told, ok = c.fn(c), True
        except core.Skip as x:
            with lock:
                skipped.append(c.name)
                say(f"{paint('△', '33')} {c.name:10} とばしました: {x}")
            return
        except Fail as x:
            told, ok = str(x), False
        except Exception:
            told, ok = traceback.format_exc()[-1500:], False
        with lock:
            if not ok:
                bad.append(c.name)
            say(f"{paint('○', '32') if ok else paint('×', '31')} {c.name:10} {time.time() - t:6.1f} 秒  {told if ok else paint(told, '31')}")

    together, alone = [c for c in todo if not c.alone], [c for c in todo if c.alone]
    with ThreadPoolExecutor(max(1, CORES // 2)) as pool:
        for f in as_completed([pool.submit(one, c) for c in together]):
            f.result()
    for c in alone:
        one(c)
    say(f"\n{paint('全部よし', '32') if not bad else paint('おかしな所: ' + '・'.join(bad), '31')}{' (とばした物: ' + '・'.join(skipped) + ')' if skipped else ''}  ({len(todo)} 種・{time.time() - t0:.0f} 秒・記録 {work('run/test')})")
    return 1 if bad else 0


def add(sub):
    p = sub.add_parser("test", help="まとめて試す (直したら、残す前に必ず)", description=__doc__, formatter_class=core.Doc)
    p.add_argument("what", nargs="?", default="quick", choices=["quick", "full"])
    p.add_argument("--only", metavar="名前,名前", help="選んで試す")
    p.add_argument("--list", action="store_true", help="一覧だけ")
    p.set_defaults(run=cmd_test)
