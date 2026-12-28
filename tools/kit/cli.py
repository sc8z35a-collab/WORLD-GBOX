"""命令の一覧と、入口"""
from __future__ import annotations

import argparse
import subprocess
import sys

from . import VERSION, apk, art, build, bundle, core, debug, font, form, look, phone, play, setup, sound, test, web
from .core import Fail, paint, say

GROUPS = [
    ("はじめに", ["doctor", "setup"]),
    ("作る", ["build", "format", "font", "art", "sheet", "colors", "appicon", "apk", "key"]),
    ("このパソコンで動かす", ["app", "shot", "sim", "worlds", "test"]),
    ("スマホで動かす", ["phone"]),
    ("目と数字で確かめる", ["tile", "compare", "sound", "spec", "roll", "prof", "where", "read"]),
    ("残す", ["bundle"]),
]


def parser() -> tuple[argparse.ArgumentParser, dict[str, str]]:
    p = argparse.ArgumentParser(prog="tools/gbox", add_help=False)
    p.add_argument("-h", "--help", action="store_true")
    p.add_argument("--version", action="version", version=f"GBOX の道具箱 {VERSION}")
    sub = p.add_subparsers(dest="command", metavar="道具")
    for m in (setup, build, form, font, art, apk, play, test, phone, look, sound, debug, web, bundle):
        m.add(sub)
    return p, {a.dest: a.help or "" for a in sub._choices_actions}


def overview(helps: dict[str, str]):
    say(f"{paint(f'GBOX の道具箱 {VERSION}', '1')}  ({core.APP['name']})\n")
    for title, names in GROUPS:
        say(paint(title, "36"))
        for n in names:
            say(f"  {n:9} {helps[n]}")
        say()
    say("使い方   tools/gbox <道具> --help\n説明書   docs/tools/README.md\nはじめて tools/gbox doctor")


def main(argv: list[str] | None = None) -> int:
    p, helps = parser()
    args = p.parse_args(argv)
    if args.help or not args.command:
        overview(helps)
        return 0
    try:
        return args.run(args) or 0
    except Fail as x:
        say(paint("× ", "31") + str(x))
        if x.hint:
            say(paint("→ ", "33") + x.hint)
        return 1
    except core.Skip as x:
        say(paint("△ ", "33") + str(x))
        return 1
    except subprocess.CalledProcessError as x:
        say(paint("× ", "31") + str(x))
        return 1
    except KeyboardInterrupt:
        say("\nやめました")
        return 130
    except BrokenPipeError:                      # 「| head」などで、先に読むのをやめられた
        sys.stderr.close()
        return 0
