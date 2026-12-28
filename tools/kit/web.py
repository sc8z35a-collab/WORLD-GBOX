"""公式の説明のページを、文字だけにして読む。

  tools/gbox read https://developer.android.com/about/versions/17/behavior-changes-17
  tools/gbox read page.html

決まりごと (Android の動きの変わり目など) は、おぼえではなく、その時の公式のページで確かめるため。
"""
from __future__ import annotations

import html
import re
import urllib.request
from pathlib import Path

from . import core
from .core import Fail, say


def text(page: str) -> str:
    """HTML から本文だけを取り出す"""
    a = page.find("<article")
    b = page.find("</article>", a)
    s = page[a:b] if a >= 0 and b > a else page
    s = s[max(0, s.find("<h1")):]                               # 題名より前の案内は読まない
    s = re.sub(r"<(script|style|noscript|devsite-toc|devsite-feedback)\b[^>]*>.*?</\1>", "", s, flags=re.S)
    s = re.sub(r"<h([1-6])[^>]*>", lambda m: "\n\n" + "#" * int(m[1]) + " ", s)
    s = re.sub(r"<li[^>]*>", "\n- ", s)
    s = re.sub(r"</?(p|div|tr|pre|table|section|h[1-6]|br)[^>]*>", "\n", s)
    s = re.sub(r"</t[dh]>", " | ", s)
    s = html.unescape(re.sub(r"<[^>]+>", "", s))
    s = re.sub(r"[ \t]+", " ", s)
    s = re.sub(r"\n- *(?=\n)", "", s)
    return re.sub(r"\n\s*\n+", "\n\n", s).strip()


def cmd_read(args) -> int:
    if re.match(r"https?://", args.page):
        try:
            with urllib.request.urlopen(urllib.request.Request(args.page, headers={"User-Agent": "Mozilla/5.0 (compatible; gbox-toolbox)"}), timeout=60) as r:
                page = r.read().decode(r.headers.get_content_charset() or "utf-8", "replace")
        except OSError as x:
            raise Fail(f"読めません: {args.page}\n{x}") from None
    else:
        page = Path(args.page).read_text(encoding="utf-8", errors="replace")
    say(text(page))
    return 0


def add(sub):
    p = sub.add_parser("read", help="Web の説明のページを、文字だけにして読む", description=__doc__, formatter_class=core.Doc)
    p.add_argument("page", help="ページの場所 (https://…) か、保存した HTML")
    p.set_defaults(run=cmd_read)
