"""速さと、落ちた場所を調べる道具。

  prof   動いているプログラムを何十回も止めて、どの関数にいるかを数える。組み立て直しも、特別な権限も要らない
  where  スマホが残した「落ちた記録」の番地を、ソースのファイルと行に直す
"""
from __future__ import annotations

import os
import re
import subprocess
import sys
import time
from collections import Counter
from pathlib import Path

from . import core
from .core import APP, ROOT, Fail, find, good, ndk_tool, note, say


def sample(cmd: list[str], times: int, skip: float, env: dict | None = None, thread: str = "") -> tuple[Counter, Counter, int]:
    """(その関数の中にいた回数, その関数から呼んだ先まで含めた回数, 数えた流れの数)"""
    p = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env={**os.environ, **(env or {})})
    here, under, n = Counter(), Counter(), 0
    try:
        time.sleep(skip)
        for _ in range(times):
            if p.poll() is not None:
                break
            out = subprocess.run(["gdb", "-p", str(p.pid), "-batch", "-nx", "-ex", "thread apply all bt 40"], capture_output=True, text=True, timeout=120).stdout
            for block in re.split(r"\nThread \d+ ", out)[1:]:
                if thread and thread not in block.split("\n", 1)[0]:
                    continue
                names, first = [], ""
                for m in re.findall(r"^#\d+ +(?:0x[0-9a-f]+ in )?(.*)$", block, re.M):
                    fn = re.sub(r"^gb::", "", re.split(r" \(|<", m, maxsplit=1)[0]).strip()
                    at = re.search(r" at (?:\S*/)?([^/\s:]+):(\d+)$", m)
                    if fn.startswith("operator") and at:            # 名前のない関数 (ラムダ) は、書いてある場所で呼ぶ
                        fn = f"名なしの関数 {at[1]}:{at[2]}"
                    if fn:
                        first = first or (f"{fn}  ({at[1]}:{at[2]})" if at else fn)
                        names.append(fn)
                if not names or re.match(r"(__)?(futex|syscall|poll|epoll|clock_nanosleep|nanosleep|usleep|pthread_cond|ppoll|select|read|accept)", names[0]):
                    continue                                       # 待っているだけの流れは数えない
                n += 1
                here[first] += 1
                under.update(set(names))
    finally:
        p.kill()
        p.wait()
    return here, under, n


def locate(text: str, abi: str) -> str:
    """記録の中の「lib〜.so+番地」や「pc 番地 …/lib〜.so」の後ろに、関数の名前とソースの行を書き足す"""
    lib = f"lib{APP['library']}"
    sym = ROOT / "out/symbols" / f"{lib}-{abi}.so"
    if not sym.exists():
        raise Fail(f"記号つきの .so がありません: {sym}", f"落ちた版と同じ中身で、tools/gbox apk --abi {abi} をすると残ります")
    out, first = [], True
    for l in text.splitlines():
        out.append(l)
        m = re.search(rf"{lib}\.so\+([0-9a-f]+)", l) or re.search(rf"pc ([0-9a-f]+)\s+\S*(?:{lib}\.so|base\.apk)", l)
        if not m:
            continue
        at = int(m.group(1), 16) - (0 if first else 1)             # 2 つ目からは「戻る場所」なので、1 つ前の命令を見る
        first = False
        r = subprocess.run([str(ndk_tool("llvm-symbolizer")), f"--obj={sym}", "--demangle", "--inlines", "--basenames", hex(at)], capture_output=True, text=True).stdout.strip().splitlines()
        out += [f"      → {fn}  {where}" for fn, where in zip(r[::2], r[1::2])]
    return "\n".join(out)


def cmd_prof(args) -> int:
    find("gdb")
    here, under, n = sample(args.cmd, args.times, args.skip, thread=args.thread)
    if not n:
        raise Fail("動いている所を、1 度も見られませんでした", "--skip を短く、またはもっと長く動く命令で試してください")
    say(f"動いていた流れを {n} 回見ました\n\n  その中にいた割合")
    for f, k in here.most_common(args.top):
        say(f"  {k / n:6.1%}  {f[:110]}")
    say("\n  呼んだ先まで含めた割合")
    for f, k in under.most_common(args.top):
        say(f"  {k / n:6.1%}  {f[:110]}")
    return 0


def cmd_where(args) -> int:
    text = sys.stdin.read() if args.file == "-" else Path(args.file).read_text(encoding="utf-8", errors="replace")
    say(locate(text, args.abi))
    return 0


def add(sub):
    p = sub.add_parser("prof", help="どの関数で時間がかかっているかを数える", description="例: tools/gbox prof --skip 5 -- build/cxx-host/gbox_sim --size 384 --years 200")
    p.add_argument("cmd", nargs="+", help="調べる命令 (-- の後ろに書く)")
    p.add_argument("--times", type=int, default=40, help="止める回数 (既定 40)")
    p.add_argument("--skip", type=float, default=3, help="はじめの何秒を見ないか (既定 3)")
    p.add_argument("--thread", default="", help="この名前の流れだけを数える")
    p.add_argument("--top", type=int, default=20)
    p.set_defaults(run=cmd_prof)
    p = sub.add_parser("where", help="落ちた記録の番地を、ソースの行に直す", description="例: tools/gbox where crash.txt   /   tools/gbox phone log --crash | tools/gbox where - --abi x86_64")
    p.add_argument("file", help="記録のファイル (- なら標準入力)")
    p.add_argument("--abi", default="arm64-v8a", choices=["arm64-v8a", "x86_64"], help="落ちたスマホの種類 (既定は本物のスマホ)")
    p.set_defaults(run=cmd_where)
