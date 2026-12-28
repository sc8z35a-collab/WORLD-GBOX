"""音を、耳を使わずに確かめる道具。音はすべて計算で作っているので、スピーカーのない機械でも、絵と数字で確かめられる。

  sound clips            効果音と環境音を全部、WAV に書き出す
  sound song 昼 …        曲を 1 つ書いて、WAV と音符の表 (CSV) にする
  sound check 300        曲を何百も書いて、にごる音・高すぎる音・長さを数える
  spec                   WAV の波形と、音の高さの絵 (スペクトログラム)
  roll                   音符の表を、楽譜のような絵 (ピアノロール) にする
"""
from __future__ import annotations

import csv
import subprocess
import wave
from pathlib import Path

from . import build, core
from .core import Fail, good, work

MOODS = ["題名", "昼", "夜", "雪", "いくさ", "災い", "大きな曲"]
TOOLS = "Harp Lute Koto Kalimba Musicbox Marimba Glass Temple Flute Ocarina Reed Strings Choir Horn Pad Bass Sub EPiano Piano Synth".split()    # engine/audio/mixer.h の Tool と同じ順
TINT = [(80, 120, 200), (150, 120, 70), (160, 90, 120), (110, 150, 90), (230, 150, 220), (140, 110, 60), (130, 220, 230), (220, 220, 120), (255, 230, 90), (255, 200, 60), (255, 150, 60), (210, 80, 80), (200, 130, 230), (240, 110, 40), (60, 70, 110), (70, 150, 110), (60, 120, 90), (90, 200, 170), (220, 220, 220), (120, 240, 120)]


def load(path: Path):
    import numpy as np
    with wave.open(str(path)) as w:
        if w.getsampwidth() != 2:
            raise Fail(f"16 ビットの WAV だけ読めます: {path}")
        a = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(np.float32) / 32768
        return a.reshape(-1, w.getnchannels()).mean(1), w.getframerate()


def level(a) -> tuple[float, float]:
    """平均の大きさ (dB) と、一番大きな所 (1 で割れる)"""
    import numpy as np
    return float(20 * np.log10(np.sqrt((a ** 2).mean()) + 1e-9)) if len(a) else -180.0, float(np.abs(a).max()) if len(a) else 0.0


def spectrogram(out: Path, cols: int, files: list[Path], width: int = 300, height: int = 150):
    core.rerun_with("numpy", "PIL")
    import numpy as np
    from PIL import Image, ImageDraw
    wave_h, top = 34, 14
    rows = (len(files) + cols - 1) // cols
    im = Image.new("RGB", (cols * width, rows * (height + wave_h + top)), (12, 14, 20))
    d, freq, inner = ImageDraw.Draw(im), np.geomspace(40, 16000, height), width - 6
    for k, p in enumerate(files):
        a, rate = load(p)
        x0, y0 = (k % cols) * width, (k // cols) * (height + wave_h + top)
        n = 2048 if len(a) > 12000 else 1024
        hop = max(1, len(a) // inner)
        pad, win = np.concatenate([np.zeros(n // 2, np.float32), a, np.zeros(n + hop, np.float32)]), np.hanning(n)
        mag = np.stack([np.abs(np.fft.rfft(pad[i * hop:i * hop + n] * win)) for i in range(inner)], 1) / n * 4
        at = np.clip(freq * n / rate, 1, n // 2 - 2)
        lo = at.astype(int)
        f = (at - lo)[:, None]
        v = np.clip((20 * np.log10(mag[lo] * (1 - f) + mag[lo + 1] * f + 1e-6) + 78) / 66, 0, 1)
        rgb = np.stack([np.clip(v * 2.2 - .5, 0, 1), np.clip(v * 1.8 - .7, 0, 1) + .25 * np.clip(v * 2, 0, 1) * (v < .5), np.clip(np.sin(v * 3) * .8 + v * .35, 0, 1)], 2)[::-1]
        im.paste(Image.fromarray((np.clip(rgb, 0, 1) * 255).astype(np.uint8)), (x0 + 2, y0 + top))
        mid = y0 + top + height + wave_h // 2
        for i in range(inner):
            s = a[i * hop:(i + 1) * hop]
            if len(s):
                d.line([(x0 + 2 + i, mid - s.max() * wave_h / 2), (x0 + 2 + i, mid - s.min() * wave_h / 2)], fill=(120, 200, 240))
        db, peak = level(a)
        d.text((x0 + 4, y0 + 1), f"{p.stem[:24]} {len(a) / rate:.2f}s {db:.0f}dB max{peak:.2f}", fill=(255, 90, 90) if peak > .99 else (255, 255, 255))
        for q in (100, 1000, 10000):
            y = y0 + top + height - 1 - int(np.searchsorted(freq, q))
            d.line([(x0 + 2, y), (x0 + 6, y)], fill=(255, 255, 255))
    out.parent.mkdir(parents=True, exist_ok=True)
    im.save(out)


def pianoroll(out: Path, seconds: float, files: list[Path]):
    core.rerun_with("PIL")
    from PIL import Image, ImageDraw
    w, h = 1700, 300
    im = Image.new("RGB", (w, h * len(files)), (14, 16, 22))
    d = ImageDraw.Draw(im)
    for k, f in enumerate(files):
        y0, seen = k * h, set()
        with open(f, encoding="utf-8") as c:
            rows = list(csv.DictReader(c))
        t1 = seconds or max((float(r["t"]) + float(r["len"]) for r in rows), default=1)
        height = lambda p: y0 + h - 8 - (p - 28) * h / 80                     # noqa: E731
        for m in range(36, 104, 12):
            d.line([(0, height(m)), (w, height(m))], fill=(36, 40, 52))
        for r in rows:
            t, n, tool, v = float(r["t"]), float(r["len"]), int(r["what"]), float(r["vel"])
            if t > t1:
                continue
            x0, x1 = t / t1 * w, min(w, (t + n) / t1 * w)
            if r["clip"] == "1":                                              # 打楽器などの録り音は、下の縦線
                d.line([(x0, y0 + h - 6), (x0, y0 + h - 6 - 18 * v)], fill=(230, 230, 230))
                continue
            seen.add(tool)
            y, q = height(float(r["pitch"])), .45 + .55 * min(1, v * 2)
            d.rectangle([x0, y - 1.6, max(x0 + 2, x1 - 1), y + 1.6], fill=tuple(int(c * q) for c in TINT[tool % len(TINT)]))
        d.text((6, y0 + 4), f"{f.stem}  {t1:.0f}s", fill=(255, 255, 255))
        for i, tool in enumerate(sorted(seen)):
            d.text((220 + 70 * i, y0 + 4), TOOLS[tool] if tool < len(TOOLS) else str(tool), fill=TINT[tool % len(TINT)])
    out.parent.mkdir(parents=True, exist_ok=True)
    im.save(out)


# ---------------------------------------------------------------- 命令
def cmd_sound(args) -> int:
    exe = str(build.program("sound"))
    if args.what == "clips":
        d = (args.out or work("run/clips")).resolve()
        d.mkdir(parents=True, exist_ok=True)
        code = subprocess.call([exe, "--clips", str(d)])
        good(f"{d}  絵にするには:  tools/gbox spec clips.png 8 {d}/*.wav")
        return code
    if args.what == "check":
        return subprocess.call([exe, "--check", str(int(args.args[0]) if args.args else 200)])
    try:
        mood = MOODS.index(args.args[0]) if args.args[0] in MOODS else int(args.args[0])
        era, race, season, seed = ([*args.args[1:], *("5", "0", "0.3", "7")[len(args.args) - 1:]])[:4]
    except (IndexError, ValueError):
        raise Fail("曲の種類を書いてください: " + "・".join(MOODS), "例: tools/gbox sound song 昼 5 0 0.3 7   (時代 1〜12・種族 0〜7・季節 0〜1・種)") from None
    d = (args.out or work("run/songs")).resolve()
    d.mkdir(parents=True, exist_ok=True)
    f = d / f"song-{mood}-{era}-{race}-{season}-{seed}"
    code = subprocess.call([exe, "--song", str(mood), era, race, season, seed, f"{f}.wav", "--notes", f"{f}.csv"])
    good(f"{f}.wav と .csv")
    return code


def cmd_spec(args) -> int:
    spectrogram(args.out.resolve(), args.cols, args.files, args.width, args.height)
    good(str(args.out.resolve()))
    return 0


def cmd_roll(args) -> int:
    pianoroll(args.out.resolve(), args.seconds, args.files)
    good(str(args.out.resolve()))
    return 0


def add(sub):
    p = sub.add_parser("sound", help="効果音や曲を、ファイルに書き出す・検査する", description=__doc__, formatter_class=core.Doc)
    p.add_argument("what", choices=["clips", "song", "check"])
    p.add_argument("args", nargs="*", help="song: 種類 [時代 種族 季節 種] / check: 曲の数")
    p.add_argument("--out", type=Path, help="置き場")
    p.set_defaults(run=cmd_sound)
    p = sub.add_parser("spec", help="WAV を、音の高さの絵にする", description="上が高い音、明るいほど大きい音。下の青い線は波形。名前が赤いときは、音が割れている。")
    p.add_argument("out", type=Path)
    p.add_argument("cols", type=int, help="横に何個")
    p.add_argument("files", type=Path, nargs="+")
    p.add_argument("--width", type=int, default=300, help="1 個の幅 (長い音は 1600 くらい)")
    p.add_argument("--height", type=int, default=150)
    p.set_defaults(run=cmd_spec)
    p = sub.add_parser("roll", help="音符の表 (CSV) を、楽譜のような絵にする")
    p.add_argument("out", type=Path)
    p.add_argument("files", type=Path, nargs="+")
    p.add_argument("--seconds", type=float, default=0, help="はじめの何秒か (既定は全部)")
    p.set_defaults(run=cmd_roll)
