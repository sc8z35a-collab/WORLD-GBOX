#!/usr/bin/env python3
"""アトラス (.gbp, RGBA8) を端末用の ASTC パックへ変換する。

使い方 (ふつうは tools/gbox art が呼ぶ): astc.py 入力.gbp 出力.gbp [--a 6] [--b 5] [--ground 5] [--quality 60] [--jobs 4]
  --a / --b / --ground : ASTC ブロックの辺 (4, 5, 6, 8)
"""
import argparse
import struct
import sys
import time
import zlib
from concurrent.futures import ThreadPoolExecutor

import astc_encoder as astc

HDR = struct.Struct("<16I")
BLOB = struct.Struct("<6I3Q")
SPRITE_SIZE = 36
KA, KB, KC, KH, KGA, KGN = range(6)
FMT = {4: 2, 5: 3, 6: 4, 8: 5}  # 0 = RGBA8, 1 = R8


def encode(raw: bytes, w: int, h: int, block: int, srgb: bool, alpha: bool, quality: float) -> bytes:
    prof = astc.ASTCProfile.LDR_SRGB if srgb else astc.ASTCProfile.LDR
    flags = astc.ASTCConfigFlags.USE_APLHA_WEIGHT if alpha else astc.ASTCConfigFlags(0)
    cfg = astc.ASTCConfig(prof, block, block, 1, quality, flags)
    ctx = astc.ASTCContext(cfg)
    img = astc.ASTCImage(astc.ASTCType.U8, w, h, 1, raw)
    out = ctx.compress(img, astc.ASTCSwizzle.from_str("RGBA"))
    need = ((w + block - 1) // block) * ((h + block - 1) // block) * 16
    if len(out) != need:
        raise RuntimeError(f"ASTC size {len(out)} != {need}")
    return out


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("dst")
    ap.add_argument("--a", type=int, default=6)
    ap.add_argument("--b", type=int, default=5)
    ap.add_argument("--ground", type=int, default=5)
    ap.add_argument("--quality", type=float, default=60.0)
    ap.add_argument("--jobs", type=int, default=4)
    args = ap.parse_args()

    with open(args.src, "rb") as f:
        data = f.read()
    hdr = list(HDR.unpack_from(data, 0))
    if hdr[0] != 0x41584247:
        print("not a GBXA pack", file=sys.stderr)
        return 1
    sprites = hdr[6]
    off = HDR.size + sprites * SPRITE_SIZE
    defs = data[HDR.size:off]
    count, _ = struct.unpack_from("<2I", data, off)
    off += 8
    blobs = [BLOB.unpack_from(data, off + i * BLOB.size) for i in range(count)]

    block = {KA: args.a, KB: args.b, KGA: args.ground, KGN: args.ground}
    t0 = time.time()

    def job(b):
        kind, layer, mip, w, h, fmt, o, zn, raw_n = b
        # zpack は先頭 8 バイトに元サイズを置く
        raw = zlib.decompress(data[o + 8:o + zn])
        if kind in block and fmt == 0:
            srgb = kind in (KA, KGA)
            raw = encode(raw, w, h, block[kind], srgb, kind == KA, args.quality)
            fmt = FMT[block[kind]]
        z = struct.pack("<Q", len(raw)) + zlib.compress(raw, 9)
        return (kind, layer, mip, w, h, fmt, len(raw), z)

    # 大きい画像から順に渡して待ち時間を均す
    order = sorted(range(count), key=lambda i: -blobs[i][8])
    res = [None] * count
    with ThreadPoolExecutor(args.jobs) as ex:
        for i, r in zip(order, ex.map(lambda i: job(blobs[i]), order)):
            res[i] = r

    hdr[8] = 1
    hdr[9], hdr[10] = args.a, args.b
    base = HDR.size + len(defs) + 8 + count * BLOB.size
    table, pos, by_kind = [], base, {}
    for kind, layer, mip, w, h, fmt, raw_n, z in res:
        table.append(BLOB.pack(kind, layer, mip, w, h, fmt, pos, len(z), raw_n))
        pos += len(z)
        k = by_kind.setdefault(kind, [0, 0])
        k[0] += raw_n
        k[1] += len(z)
    with open(args.dst, "wb") as f:
        f.write(HDR.pack(*hdr))
        f.write(defs)
        f.write(struct.pack("<2I", count, 0))
        f.write(b"".join(table))
        for r in res:
            f.write(r[7])
    names = ["A", "B", "C", "H", "groundA", "groundN"]
    for k, (r, z) in sorted(by_kind.items()):
        print(f"  {names[k]:8s} GPU {r / 1e6:7.1f} MB  file {z / 1e6:7.1f} MB")
    print(f"{args.dst}: {pos / 1e6:.1f} MB, {time.time() - t0:.0f}s")
    return 0


if __name__ == "__main__":
    sys.exit(main())
