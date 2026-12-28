"""絵を見くらべる道具。目で見て確かめるとき、何枚も開かずにすむ。"""
from __future__ import annotations

from pathlib import Path

from . import core
from .core import Fail, good, say


def tile(out: Path, cols: int, files: list[Path], names: bool = True) -> Path:
    """何枚もの絵を、1 枚に並べる。左上に、小さく名前を入れる"""
    core.rerun_with("PIL")
    from PIL import Image, ImageDraw
    ims = [Image.open(f).convert("RGB") for f in files]
    cols = max(1, min(cols, len(ims)))
    rows = [ims[i:i + cols] for i in range(0, len(ims), cols)]
    wide = [max(r[c].width for r in rows if c < len(r)) for c in range(cols)]
    high = [max(i.height for i in r) for r in rows]
    gap = 4
    sheet = Image.new("RGB", (sum(wide) + gap * (cols - 1), sum(high) + gap * (len(rows) - 1)), (255, 0, 255))
    d, y, k = ImageDraw.Draw(sheet), 0, 0
    for r, h in zip(rows, high):
        x = 0
        for i, w in zip(r, wide):
            sheet.paste(i, (x, y))
            if names:
                t = Path(files[k]).stem
                d.rectangle((x, y, x + 6 * len(t) + 5, y + 12), fill=(0, 0, 0))
                d.text((x + 3, y + 1), t.encode("ascii", "replace").decode(), fill=(255, 255, 255))
            x, k = x + w + gap, k + 1
        y += h + gap
    out.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out)
    return out


def compare(a: Path, b: Path, out: Path | None = None) -> tuple[float, int]:
    """2 枚のちがい。(ちがう画素の割合, 一番大きなちがい 0〜255)。out に、ちがう所を明るくした絵を書く"""
    core.rerun_with("PIL", "numpy")
    import numpy as np
    from PIL import Image
    x, y = (np.asarray(Image.open(f).convert("RGB"), np.int16) for f in (a, b))
    if x.shape != y.shape:
        raise Fail(f"大きさが違います: {x.shape[1]}x{x.shape[0]} と {y.shape[1]}x{y.shape[0]}")
    d = np.abs(x - y).max(2)
    if out:
        dim = (x.mean(2, keepdims=True) * .35).repeat(3, 2)
        hot = np.clip(d[..., None] / 64, 0, 1) * np.array([255, 80, 40])
        Image.fromarray(np.clip(dim * (d[..., None] < 3) + hot, 0, 255).astype(np.uint8)).save(out)
    return float((d > 2).mean()), int(d.max())


def cmd_tile(args) -> int:
    good(str(tile(args.out.resolve(), args.cols, args.images, not args.no_names)))
    return 0


def cmd_compare(args) -> int:
    share, top = compare(args.a, args.b, args.out)
    say(f"ちがう画素 {share:.3%}・一番大きなちがい {top}/255" + (f"・{args.out}" if args.out else ""))
    return 0 if share <= args.allow / 100 else 1


def add(sub):
    p = sub.add_parser("tile", help="何枚もの絵を 1 枚に並べる")
    p.add_argument("out", type=Path)
    p.add_argument("cols", type=int, help="横に何枚")
    p.add_argument("images", type=Path, nargs="+")
    p.add_argument("--no-names", action="store_true", help="名前を入れない")
    p.set_defaults(run=cmd_tile)
    p = sub.add_parser("compare", help="2 枚の絵のちがいを数える")
    p.add_argument("a", type=Path)
    p.add_argument("b", type=Path)
    p.add_argument("-o", "--out", type=Path, help="ちがう所を明るくした絵")
    p.add_argument("--allow", type=float, default=0, metavar="%", help="ここまでのちがいは、同じとみなす")
    p.set_defaults(run=cmd_compare)
