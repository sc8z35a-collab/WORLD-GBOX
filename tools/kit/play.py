"""このパソコンの中だけで、ゲームを動かして確かめる。画面もスマホも要らない。

  app    アプリ全体 (題名・世界作り・指・板・セーブ・音) を、台本の指の動きで動かして写す
  shot   世界を 1 枚だけ写す (場所・時刻・季節・神の力を選べる)
  sim    世界の計算だけを、何百年も早回しする
  worlds 試験に使う世界 (Lv1・Lv5・Lv9) を作る
"""
from __future__ import annotations

import os
import resource
import shutil
import signal
import subprocess
import time
from pathlib import Path

from . import art, build, core
from .core import CONF, ROOT, Fail, bad, good, note, run, say, step, work

NOISE = ("gpu", "load", "GPU:", "texture pack", "読みこみ: 1", "戻る: 1")
SAN_ENV = {"UBSAN_OPTIONS": "print_stacktrace=1", "ASAN_OPTIONS": "detect_leaks=0"}

APP_HELP = """アプリ全体を、画面なしで台本どおりに動かす。写真と記録は <作業場>/run/<名前>/ に入る。

  tools/gbox app demo "wait 1; load; wait 1; tap 433 65; wait 1; shot menu" --world lv5

台本の言葉 (; か行で区切る。# から後ろは説明。場所は dp。画面は 465x1008 dp が基準)
  wait 秒 | until | ready                 待つ / 世界ができて遊べるまで / 絵の読みこみが終わるまで
  tap x y | long x y | drag x y x y [秒] | pinch x y 幅 幅 | back
  load                                    --world の世界を開く
  page 種類 a b c タブ                    情報のページを直接開く (種類は game/ui/doc.h の PG_…)
  power 名前 | cam x y 倍率 | speed 0..5  力を選ぶ / 見る場所 / 速さ
  answer 文字                             文字の窓に答える
  pause | resume | close | open           画面を閉じる・戻る / 描画を片づける・作り直す
  gone | again | turn                     窓を取り上げる・返す・横にする (--window のとき)
  shot 名前 | stat                        写す / 数字を出す
"""


def surroundings(gpu: str = "lavapipe", kind: str = "host") -> dict[str, str]:
    """検証用プログラムに渡す環境変数。swiftshader のときは、スマホと同じ形の絵を使う"""
    env = {**core.vulkan(gpu), "GBOX_ASSETS": str(art.assets("phone" if gpu == "swiftshader" else "raw")), "GBOX_DATA": str(ROOT / CONF["assets"]["data"])}
    if kind == "check":
        env |= SAN_ENV
    if kind == "tsan":
        f = work("run", make=True) / "tsan.supp"
        f.write_text("race:libvulkan_lvp\nrace:libLLVM\ncalled_from_lib:libvulkan_lvp.so\n")      # 描画部品の中の話は数えない
        env["TSAN_OPTIONS"] = f"suppressions={f} halt_on_error=0 history_size=4"
    return env


def world(name: str) -> Path:
    """試験用の世界のファイル。名前なら、なければ作る"""
    if name not in CONF["worlds"]:
        p = Path(name).expanduser().resolve()
        if not p.exists():
            raise Fail(f"世界のファイルがありません: {name}", f"名前なら {'・'.join(CONF['worlds'])}、またはセーブ (.sav) の場所")
        return p
    f = work("worlds", make=True) / f"{name}.sav"
    if not f.exists():
        with step(f"試験用の世界を作る: {name}"):
            tmp = f.with_suffix(".new")
            run([build.program("sim"), "--threads", "1", *CONF["worlds"][name].split(), "--save", tmp], log=f"world-{name}", env={"GBOX_DATA": ROOT / CONF["assets"]["data"]})
            tmp.replace(f)
    return f


def launch(cmd: list, env: dict, cwd: Path, log: Path, timeout: float) -> int:
    """1 つ動かして、記録をファイルに残す。落ちたら、落ちた場所も書き足す。終わりの番号を返す"""
    for c in cwd.glob("core*"):
        c.unlink()

    def big_core():
        resource.setrlimit(resource.RLIMIT_CORE, (resource.getrlimit(resource.RLIMIT_CORE)[1],) * 2)

    with open(log, "wb") as f:
        p = subprocess.Popen([str(c) for c in cmd], stdout=f, stderr=subprocess.STDOUT, env={**os.environ, **env}, cwd=cwd, preexec_fn=big_core)
        try:
            code = p.wait(timeout)
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait()
            f.write(f"\n{timeout:.0f} 秒たっても終わらないので、止めました\n".encode())
            return 124
    if code < 0:
        dumped = next(iter(cwd.glob("core*")), None)
        with open(log, "a", encoding="utf-8") as f:
            f.write(f"\n落ちました: {signal.Signals(-code).name}\n")
            if dumped and shutil.which("gdb"):
                r = subprocess.run(["gdb", "-q", "-batch", "-ex", "bt 20", str(cmd[0]), str(dumped)], capture_output=True, text=True, timeout=300)
                f.write("\n".join(l[:240] for l in r.stdout.splitlines() if l.startswith("#")) + "\n")
                dumped.unlink()
    return code


def app(name: str, script: str, where: str | None = None, size: str = "698x1512", dp: float = 1.5, kind: str = "host", gpu: str = "lavapipe", window: bool = False, validate: bool = False, wav: bool = False, timeout: float = 580, extra: list[str] = (), keep: bool = False) -> tuple[int, Path]:
    """アプリを台本どおりに動かす。keep でなければ、前の回のセーブと設定を片づけて、はじめて開いたときと同じにする"""
    d = work("run", name, make=True)
    for pat in ("*.png", *(() if keep else ("config.txt", "session.bin", "ops.bin", "*.gbs"))):
        for f in d.glob(pat):
            f.unlink()
    cmd = [build.program("play", kind), "--app", f"--dir={d}", f"--out={d}", f"--do={script}", f"--size={size}", f"--dp={dp}"]
    if where:
        cmd.append(f"--import={world(where)}")
    cmd += [f for f, on in (("--window", window), ("--validate", validate), (f"--wav={d}/sound.wav", wav)) if on]
    return launch([*cmd, *extra], surroundings(gpu, kind), d, d / "log.txt", timeout), d


def tail(log: Path, n: int = 8) -> str:
    return "\n".join([l[:300] for l in log.read_text(errors="replace").splitlines() if l.strip() and not l.startswith(NOISE)][-n:])


# ---------------------------------------------------------------- 命令
def cmd_app(args) -> int:
    script = "; ".join(core.script(args.script))
    t = time.time()
    code, d = app(args.name, script, args.world, args.size, args.dp, args.kind, args.gpu, args.window, args.validate, args.wav, args.timeout, args.extra, args.keep)
    say(tail(d / "log.txt", 30 if code else 8))
    shots = sorted(d.glob("*.png"))
    if args.tile and shots:
        from . import look
        look.tile(d / "all.png", args.tile, shots)
        shots = [d / "all.png"]
    (good if code == 0 else bad)(f"{args.name}: 終わりの番号 {code}  ({time.time() - t:.0f} 秒)  {d}  写真 {len(shots)} 枚")
    return 0 if code == 0 else 1


def cmd_shot(args) -> int:
    d = work("run/shots", make=True)
    out = (args.out or d / f"{args.name}.png").resolve()
    cmd = [build.program("shot"), *([f"--load={world(args.world)}"] if args.world else []), *args.extra, f"--shot={out}"]
    code = launch(cmd, surroundings(args.gpu), d, d / f"{args.name}.txt", args.timeout)
    say(tail(d / f"{args.name}.txt", 30 if code else 2))
    (good if code == 0 else bad)(f"{out}")
    return 0 if code == 0 else 1


def cmd_sim(args) -> int:
    extra = list(args.extra)
    for k, v in enumerate(extra):                # --load lv5 のように、名前でも書ける
        if v == "--load" and k + 1 < len(extra):
            extra[k + 1] = str(world(extra[k + 1]))
    return subprocess.call([str(build.program("sim", args.kind)), *extra], env={**os.environ, **(SAN_ENV if args.kind == "check" else {}), "GBOX_DATA": str(ROOT / CONF["assets"]["data"])}, cwd=ROOT)


def cmd_worlds(args) -> int:
    if args.force:
        for f in work("worlds", make=True).glob("*.sav"):
            f.unlink()
    for n in CONF["worlds"]:
        good(f"{n}: {world(n)}")
    return 0


def add(sub):
    p = sub.add_parser("app", help="アプリ全体を、画面なしで台本どおりに動かして写す", description=APP_HELP, formatter_class=core.Doc)
    p.add_argument("name", help="置き場の名前")
    p.add_argument("script", help="台本、または台本を書いたファイル")
    p.add_argument("--world", help=f"load で開く世界: {'・'.join(CONF['worlds'])}、または .sav の場所")
    p.add_argument("--size", default="698x1512", help="画面の画素 (既定 698x1512)")
    p.add_argument("--dp", type=float, default=1.5, help="1 dp の画素 (既定 1.5)")
    p.add_argument("--kind", default="host", choices=list(build.KINDS), help="host ふつう / check メモリの検査 / tsan 流れの検査")
    p.add_argument("--gpu", default="lavapipe", choices=["lavapipe", "swiftshader", "host"], help="描画の部品。swiftshader はスマホと同じ圧縮の絵を使う")
    p.add_argument("--window", action="store_true", help="窓に出す道 (スワップチェーン) も通す")
    p.add_argument("--validate", action="store_true", help="Vulkan の使い方を検査する")
    p.add_argument("--wav", action="store_true", help="鳴った音も sound.wav に書き出す")
    p.add_argument("--keep", action="store_true", help="前の回のセーブと設定を残して、その続きから始める")
    p.add_argument("--tile", type=int, metavar="列", help="写真を 1 枚 (all.png) に並べる")
    p.add_argument("--timeout", type=float, default=580)
    p.add_argument("extra", nargs="*", help="プログラムにそのまま渡す引数 (-- の後ろに書く)")
    p.set_defaults(run=cmd_app)

    p = sub.add_parser("shot", help="世界を 1 枚写す", formatter_class=core.Doc, description="""世界を 1 枚写す。-- の後ろの引数は gbox_headless にそのまま渡る。

  tools/gbox shot near --world lv5 -- --city=0 --day=.45 --ppt=40 --size=900x900
  tools/gbox shot boom --world lv9 -- --city=1 --power=噴火 --ticks=60 --ppt=26

  --city=番号 (0 が一番大きい街) --crowd (人が一番多い所) --x= --y= --dx= --dy=   場所
  --ppt=1 マスの画素  --size=幅x高さ  --quality=0..2  --scale=
  --day=0..1 (0 真夜中・.5 正午)  --season=0..4  --ticks=何回進めてから  --frames=
  --power=力の名前 (--px= --py= --r=)  --list 力の名前の一覧  --validate Vulkan の検査
  --map=大きさ --tmpl=地形の型 --seed=   保存した世界の代わりに、新しい土地を作る""")
    p.add_argument("name")
    p.add_argument("--world", help="保存した世界")
    p.add_argument("--gpu", default="lavapipe", choices=["lavapipe", "swiftshader", "host"])
    p.add_argument("--out", type=Path)
    p.add_argument("--timeout", type=float, default=300)
    p.add_argument("extra", nargs="*")
    p.set_defaults(run=cmd_shot)

    p = sub.add_parser("sim", help="世界の計算だけを早回しする", formatter_class=core.Doc, description="""世界の計算だけを早回しして、数字を見る。-- の後ろの引数は gbox_sim にそのまま渡る。

  tools/gbox sim -- --size 384 --seed 21 --years 300 --every 20 --log 2 --save x.sav
  tools/gbox sim -- --load lv5 --years 50 --why 1          (亡くなった理由と、出来事の数)
  tools/gbox sim -- --size 256 --check 20000               (同じ種なら同じ世界になるか)
  tools/gbox sim -- --powers 1 --part 0                    (神の力を全部使ってみる。part は 0〜5)""")
    p.add_argument("--kind", default="host", choices=list(build.KINDS))
    p.add_argument("extra", nargs="*")
    p.set_defaults(run=cmd_sim)

    p = sub.add_parser("worlds", help="試験に使う世界を作る")
    p.add_argument("--force", action="store_true", help="計算の決まりを変えた後に、作り直す")
    p.set_defaults(run=cmd_worlds)
