"""道具箱の土台: 置き場・設定・命令の実行・表示。標準ライブラリだけで動く。

置き場の決まり
  作業場  環境変数 GBOX_WORK、なければ <リポジトリ>/build (git には入らない)
  SDK     ANDROID_HOME → ANDROID_SDK_ROOT → /opt/android-sdk → ~/Android/Sdk → <作業場>/sdk の順に、最初に見つかった所
"""
from __future__ import annotations

import argparse
import os
import re
import shlex
import shutil
import subprocess
import sys
import time
import tomllib
from contextlib import contextmanager
from pathlib import Path

TOOLS = Path(__file__).resolve().parent.parent
ROOT = TOOLS.parent
WORK = Path(os.environ.get("GBOX_WORK") or ROOT / "build").expanduser().resolve()
CONF = tomllib.loads((TOOLS / "project.toml").read_text(encoding="utf-8"))
APP, DROID = CONF["app"], CONF["android"]
CORES = len(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else os.cpu_count() or 4


class Doc(argparse.RawDescriptionHelpFormatter):
    """--help で、説明の改行をそのまま出す"""


class Skip(Exception):
    """この機械では試せない (壊れているのではない)"""


class Fail(Exception):
    """続けられないとき。message は何が起きたか、hint は次にどうすればよいか"""

    def __init__(self, message: str, hint: str = ""):
        super().__init__(message)
        self.hint = hint


# ---------------------------------------------------------------- 表示
_COLOR = sys.stdout.isatty() and not os.environ.get("NO_COLOR")


def paint(text: str, code: str) -> str:
    return f"\033[{code}m{text}\033[0m" if _COLOR else text


def say(*text):
    print(*text, flush=True)


def good(text: str):
    say(paint("○", "32"), text)


def bad(text: str):
    say(paint("×", "31"), text)


def note(text: str):
    say(paint("  " + text, "2"))


def human(n: float) -> str:
    """バイト数を読みやすく"""
    for unit in ("B", "KB", "MB"):
        if n < 1000:
            return f"{n:.0f} {unit}" if unit == "B" else f"{n:.1f} {unit}"
        n /= 1000
    return f"{n:.2f} GB"


@contextmanager
def step(title: str):
    """何をしているかを出し、終わったらかかった秒を出す"""
    say(paint("▶", "36"), title)
    t = time.time()
    yield
    note(f"{title}: {time.time() - t:.1f} 秒")


# ---------------------------------------------------------------- 置き場
def work(*parts: str, make: bool = False) -> Path:
    """作業場の中の場所。make=True なら、フォルダーを作っておく"""
    p = WORK.joinpath(*parts)
    if make:
        p.mkdir(parents=True, exist_ok=True)
    return p


def sdk(must: bool = True) -> Path:
    """Android SDK の場所"""
    for c in (os.environ.get("ANDROID_HOME"), os.environ.get("ANDROID_SDK_ROOT"), "/opt/android-sdk", "~/Android/Sdk", WORK / "sdk"):
        if c and (p := Path(c).expanduser()).joinpath("platform-tools").is_dir():
            return p
    if must:
        raise Fail("Android SDK が見つかりません", "tools/gbox setup android で用意できます")
    return WORK / "sdk"


def sdk_part(*parts: str, setup: str = "android") -> Path:
    """SDK の中の物。なければ、用意のしかたを添えて止まる"""
    p = sdk().joinpath(*parts)
    if not p.exists():
        raise Fail(f"SDK に {'/'.join(parts)} がありません", f"tools/gbox setup {setup} で用意できます")
    return p


def build_tool(name: str) -> Path:
    return sdk_part("build-tools", DROID["build_tools"], name)


def ndk_dir() -> Path:
    return sdk_part("ndk", DROID["ndk"])


def ndk_tool(name: str) -> Path:
    host = {"linux": "linux-x86_64", "darwin": "darwin-x86_64"}.get(sys.platform, "linux-x86_64")
    return ndk_dir() / "toolchains/llvm/prebuilt" / host / "bin" / name


def vulkan(which: str = "lavapipe") -> dict[str, str]:
    """画面なしで描くための、ソフトウェアの描画部品を選ぶ環境変数。

    lavapipe    Mesa の部品。速くて、検査にも向く。ASTC (端末用の圧縮) は読めない
    swiftshader 仮想スマホの中と同じ部品。ASTC も MSAA も使えるので、端末と同じ絵のファイルを試せる
    host        何も変えない (本物の GPU があるパソコン)
    """
    if which == "host":
        return {}
    places = {
        "lavapipe": ["/opt/lavapipe/lvp_icd.json", *sorted(map(str, Path("/usr/share/vulkan/icd.d").glob("lvp_icd*.json")))],
        "swiftshader": [str(sdk(must=False) / "emulator/lib64/vulkan/vk_swiftshader_icd.json")],
    }[which]
    for p in places:
        if Path(p).is_file():
            return {"VK_DRIVER_FILES": p}
    raise Fail(f"描画部品 {which} が見つかりません", "tools/gbox setup host (lavapipe) か setup phone (swiftshader)")


# ---------------------------------------------------------------- 命令の実行
def find(name: str, setup: str = "host") -> str:
    p = shutil.which(name)
    if not p:
        raise Fail(f"{name} が見つかりません", f"tools/gbox setup {setup} で用意できます")
    return p


def shown(cmd) -> str:
    s = shlex.join(str(c) for c in cmd)
    return s if len(s) < 400 else s[:400] + " …"


def run(cmd, log: str | Path | None = None, env: dict | None = None, cwd: Path | None = None, timeout: float | None = None, check: bool = True, quiet: bool = True, echo=None) -> subprocess.CompletedProcess:
    """命令を 1 つ動かし、出てきた文字を返す。

    log    書き残す名前 (<作業場>/log/<名前>.txt) か場所
    env    足す環境変数
    check  終わりの番号が 0 でないとき、最後の 40 行を見せて止まる
    quiet  False なら、動いている間の文字もそのまま出す
    echo   1 行ごとに呼ぶ関数 (進み具合を出すときに使う)
    """
    cmd = [str(c) for c in cmd]
    e = {**os.environ, **{k: str(v) for k, v in (env or {}).items()}}
    p = None
    if log:
        p = Path(log) if isinstance(log, Path) else work("log", make=True) / f"{log}.txt"
        p.parent.mkdir(parents=True, exist_ok=True)
    try:
        if quiet and not echo:
            r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=e, cwd=cwd, timeout=timeout)
            out, code = r.stdout.decode("utf-8", "replace"), r.returncode
        else:
            q = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=e, cwd=cwd)
            lines, end = [], time.time() + timeout if timeout else None
            for raw in q.stdout:
                lines.append(raw.decode("utf-8", "replace"))
                echo(lines[-1].rstrip()) if echo else sys.stdout.write(lines[-1])
                if end and time.time() > end:
                    q.kill()
                    raise subprocess.TimeoutExpired(cmd, timeout)
            out, code = "".join(lines), q.wait()
    except subprocess.TimeoutExpired as x:
        raise Fail(f"{timeout:.0f} 秒たっても終わりません: {shown(cmd)}") from x
    except FileNotFoundError as x:
        raise Fail(f"動かせません: {cmd[0]}", "tools/gbox doctor で足りない物を調べられます") from x
    if p:
        p.write_text(f"$ {shown(cmd)}\n{out}\n[終わりの番号 {code}]\n", encoding="utf-8")
    if check and code:
        tail = "\n".join(out.rstrip().splitlines()[-40:])
        raise Fail(f"失敗しました (番号 {code}): {shown(cmd)}\n{tail}", f"全部の記録: {p}" if p else "")
    return subprocess.CompletedProcess(cmd, code, out, "")


def script(text: str) -> list[str]:
    """台本 (文字、または台本を書いたファイルの場所) を、1 つずつの命令に分ける。 # から後ろは説明"""
    if len(text) < 200 and "\n" not in text and Path(text).is_file():
        text = Path(text).read_text(encoding="utf-8")
    text = re.sub(r"(^|\s)#.*$", "", text, flags=re.M)
    return [s.strip() for s in re.split(r"[;\n]", text) if s.strip()]


def in_repo(p: Path) -> bool:
    return p.resolve().is_relative_to(ROOT)


def py_with(*modules: str) -> str:
    """modules を使える Python。今の Python になければ、道具箱の専用の置き場 (<作業場>/venv) を使う"""
    test = "import " + ", ".join(modules)
    for exe in (sys.executable, str(work("venv/bin/python"))):
        if Path(exe).exists() and subprocess.run([exe, "-c", test], capture_output=True).returncode == 0:
            return exe
    raise Fail(f"Python の部品がありません: {', '.join(modules)}", "tools/gbox setup art で用意できます")


def rerun_with(*modules: str):
    """今の Python に modules がなければ、使える Python で、この道具をはじめからやり直す"""
    exe = py_with(*modules)
    if exe != sys.executable:
        os.execv(exe, [exe, *sys.argv])
