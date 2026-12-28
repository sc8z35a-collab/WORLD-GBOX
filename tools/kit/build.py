"""C++ の組み立て。種類ごとに別の置き場を使うので、行き来しても作り直しにならない。

  host   ふつうの版。検証用プログラムと絵のエンジン
  check  メモリの使いまちがいを見つける版 (ASan + UBSan)。5 倍ほど遅い
  tsan   流れどうしの取り合いを見つける版 (TSan)。10 倍ほど遅い
  arm64  スマホに入れる本物の .so (APK は `tools/gbox apk` が作る)
"""
from __future__ import annotations

import fcntl
from pathlib import Path

from . import core
from .core import CONF, DROID, ROOT, Fail, find, good, ndk_dir, run, step, work

SAN = "-fno-omit-frame-pointer"
KINDS = {
    "host": [],
    "check": ["-DCMAKE_BUILD_TYPE=RelWithDebInfo", f"-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined {SAN} -D_GLIBCXX_ASSERTIONS -D_GLIBCXX_SANITIZE_VECTOR=1"],
    "tsan": ["-DCMAKE_BUILD_TYPE=RelWithDebInfo", f"-DCMAKE_CXX_FLAGS=-fsanitize=thread {SAN}"],
}
PROGRAMS = CONF["build"]


def configure(kind: str) -> Path:
    b = work(f"cxx-{kind}", make=True)
    if (b / "build.ninja").exists():
        return b
    if kind in KINDS:
        args = ["-DCMAKE_C_COMPILER=" + find("clang"), "-DCMAKE_CXX_COMPILER=" + find("clang++"), *KINDS[kind]]
    else:
        ndk = ndk_dir()
        args = [f"-DCMAKE_TOOLCHAIN_FILE={ndk}/build/cmake/android.toolchain.cmake", f"-DANDROID_NDK={ndk}", f"-DANDROID_ABI={kind}", f"-DANDROID_PLATFORM=android-{DROID['api']}", "-DANDROID_STL=c++_static", "-DCMAKE_BUILD_TYPE=Release"]
    run([find("cmake"), "-S", ROOT, "-B", b, "-G", "Ninja", *args], log=f"cmake-{kind}")
    return b


def build(kind: str, *targets: str, show: bool = False) -> Path:
    """targets を最新にして、置き場を返す。何も変わっていなければ、すぐ終わる。

    同時に何本呼んでもよい (1 つが作っている間、ほかは待つ)。
    """
    lock = work("lock", make=True) / f"cxx-{kind}"
    with open(lock, "w") as f:
        fcntl.flock(f, fcntl.LOCK_EX)
        b = configure(kind)
        r = run([find("ninja"), "-C", b, *targets], log=f"ninja-{kind}", check=False)
        warn = [l for l in r.stdout.splitlines() if " warning: " in l]
        if r.returncode:
            err = [l for l in r.stdout.splitlines() if "error" in l or "undefined" in l or l.startswith("FAILED")]
            raise Fail("組み立てに失敗しました:\n" + "\n".join(err[:30] or r.stdout.splitlines()[-30:]), f"全部の記録: {work('log')}/ninja-{kind}.txt")
        if show or warn:
            for l in dict.fromkeys(warn):
                core.say(core.paint("注意", "33"), l)
    return b


def program(which: str, kind: str = "host") -> Path:
    """検証用プログラムを最新にして、その場所を返す"""
    name = PROGRAMS[which]
    return build(kind, name) / name


def cmd_build(args) -> int:
    for kind in args.kind or ["host"]:
        abi = {"arm64": "arm64-v8a"}.get(kind, kind)
        goals = args.target or ([PROGRAMS[k] for k in ("play", "shot", "sim", "sound", "unit", "font", "art")] if abi in KINDS else [core.APP["library"]])
        with step(f"{kind}: {' '.join(goals)}"):
            b = build(abi, *goals, show=True)
        good(f"{b}")
    return 0


def add(sub):
    p = sub.add_parser("build", help="C++ を組み立てる", description=__doc__, formatter_class=core.Doc)
    p.add_argument("kind", nargs="*", choices=[*KINDS, "arm64", "x86_64"], help="組み立てる種類 (既定は host)")
    p.add_argument("--target", action="append", metavar="名前", help="CMake の目標を選ぶ (何度でも)")
    p.set_defaults(run=cmd_build)
