// アトラスの書き出し。スプライト約 1.8 万枚を 2048 角のレイヤーへ詰め、ミップを作って 1 ファイルにまとめる。
// ここでは非圧縮 (RGBA8) で書き、端末用は tools/pack_astc.py が ASTC に変換する。
#include <chrono>
#include <numeric>

#include "engine/core/bytes.h"
#include "engine/core/jobs.h"
#include "tools/artgen/models.h"

namespace gb::vox {
using namespace art;

namespace {

struct Item {
    SpriteImg s;
    int dup = -1, layer = 0, x = 0, y = 0, hx = 0, hy = 0;
};

// スカイライン詰め
struct Skyline {
    struct Node {
        int x, y, w;
    };
    int W, H;
    std::vector<Node> n;
    i64 used = 0;
    Skyline(int w, int h) : W(w), H(h) { n.push_back({0, 0, w}); }
    bool fit(size_t i, int w, int h, int& y) const {
        if (n[i].x + w > W) return false;
        int left = w;
        y = n[i].y;
        for (size_t k = i; left > 0; k++) {
            if (k >= n.size()) return false;
            y = tmax(y, n[k].y);
            if (y + h > H) return false;
            left -= n[k].w;
        }
        return true;
    }
    bool add(int w, int h, int& ox, int& oy) {
        int best = 1 << 30, bi = -1, bw = 1 << 30, by = 0;
        for (size_t i = 0; i < n.size(); i++) {
            int y;
            if (fit(i, w, h, y) && (y + h < best || (y + h == best && n[i].w < bw))) {
                best = y + h;
                bi = (int)i;
                bw = n[i].w;
                by = y;
            }
        }
        if (bi < 0) return false;
        ox = n[(size_t)bi].x;
        oy = by;
        n.insert(n.begin() + bi, {ox, by + h, w});
        for (size_t i = (size_t)bi + 1; i < n.size();) {
            int over = n[i - 1].x + n[i - 1].w - n[i].x;
            if (over <= 0) break;
            if (over >= n[i].w)
                n.erase(n.begin() + (long)i);
            else {
                n[i].x += over;
                n[i].w -= over;
                break;
            }
        }
        for (size_t i = 0; i + 1 < n.size();)
            if (n[i].y == n[i + 1].y) {
                n[i].w += n[i + 1].w;
                n.erase(n.begin() + (long)i + 1);
            } else
                i++;
        used += (i64)w * h;
        return true;
    }
};

struct Blob {
    u32 kind, layer, mip, w, h, fmt;
    u64 raw;
    std::vector<u8> z;
};
enum Kind : u32 { KA, KB, KC, KH, KGA, KGN };
enum Fmt : u32 { RGBA8, R8 };

// 透明画素の色を周囲の不透明画素で埋める (拡大縮小での黒い縁を防ぐ)
void dilate(std::vector<u32>& a, std::vector<u32>* b, int w, int h, int it) {
    for (int k = 0; k < it; k++) {
        std::vector<u32> sa = a, sb;
        if (b) sb = *b;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                size_t i = (size_t)y * (size_t)w + (size_t)x;
                if ((sa[i] & 0xff000000u) || (sa[i] & 0xffffffu)) continue;
                u32 r = 0, g = 0, bl = 0, n = 0, pick = 0;
                for (int j = -1; j <= 1; j++)
                    for (int q = -1; q <= 1; q++) {
                        int X = x + q, Y = y + j;
                        if (X < 0 || Y < 0 || X >= w || Y >= h) continue;
                        u32 c = sa[(size_t)Y * (size_t)w + (size_t)X];
                        if (!c) continue;
                        r += c & 255;
                        g += (c >> 8) & 255;
                        bl += (c >> 16) & 255;
                        n++;
                        if (b) pick = sb[(size_t)Y * (size_t)w + (size_t)X];
                    }
                if (n) {
                    u32 c = (r / n) | ((g / n) << 8) | ((bl / n) << 16);
                    a[i] = c ? c : 1;
                    if (b) (*b)[i] = pick;
                }
            }
    }
}
std::vector<u32> mipColor(const std::vector<u32>& s, int w, int h) {
    std::vector<u32> d((size_t)(w / 2) * (size_t)(h / 2));
    static const auto lin = [] {
        std::array<f32, 256> t{};
        for (int i = 0; i < 256; i++) t[(size_t)i] = srgbToLin((f32)i / 255.f);
        return t;
    }();
    for (int y = 0; y < h / 2; y++)
        for (int x = 0; x < w / 2; x++) {
            f32 r = 0, g = 0, b = 0, a = 0, r0 = 0, g0 = 0, b0 = 0;
            for (int k = 0; k < 4; k++) {
                u32 c = s[(size_t)(y * 2 + (k >> 1)) * (size_t)w + (size_t)(x * 2 + (k & 1))];
                f32 al = (f32)(c >> 24);
                f32 cr = lin[c & 255], cg = lin[(c >> 8) & 255], cb = lin[(c >> 16) & 255];
                r += cr * al;
                g += cg * al;
                b += cb * al;
                a += al;
                r0 += cr;
                g0 += cg;
                b0 += cb;
            }
            if (a > 0) {
                r /= a;
                g /= a;
                b /= a;
            } else {
                r = r0 * .25f;
                g = g0 * .25f;
                b = b0 * .25f;
            }
            auto q = [](f32 v) { return (u32)clamp((int)(linToSrgb(v) * 255.f + .5f), 0, 255); };
            d[(size_t)y * (size_t)(w / 2) + (size_t)x] = q(r) | (q(g) << 8) | (q(b) << 16) | ((u32)(a * .25f + .5f) << 24);
        }
    return d;
}
// 法線・高さなど線形の値。wa があれば被覆で重み付けする
std::vector<u32> mipLinear(const std::vector<u32>& s, int w, int h, const std::vector<u32>* wa) {
    std::vector<u32> d((size_t)(w / 2) * (size_t)(h / 2));
    for (int y = 0; y < h / 2; y++)
        for (int x = 0; x < w / 2; x++) {
            u32 v[4] = {0, 0, 0, 0}, tw = 0;
            for (int k = 0; k < 4; k++) {
                size_t i = (size_t)(y * 2 + (k >> 1)) * (size_t)w + (size_t)(x * 2 + (k & 1));
                u32 c = s[i], m = wa ? ((*wa)[i] >> 24) + 1 : 1;
                for (int q = 0; q < 4; q++) v[q] += ((c >> (q * 8)) & 255) * m;
                tw += m;
            }
            d[(size_t)y * (size_t)(w / 2) + (size_t)x] =
                ((v[0] + tw / 2) / tw) | (((v[1] + tw / 2) / tw) << 8) | (((v[2] + tw / 2) / tw) << 16) | (((v[3] + tw / 2) / tw) << 24);
        }
    return d;
}
std::vector<u8> mipCode(const std::vector<u8>& s, int w, int h) {
    std::vector<u8> d((size_t)(w / 2) * (size_t)(h / 2));
    for (int y = 0; y < h / 2; y++)
        for (int x = 0; x < w / 2; x++) {
            u8 c[4];
            int bn = 0;
            u8 bc = 0;
            for (int k = 0; k < 4; k++) c[k] = s[(size_t)(y * 2 + (k >> 1)) * (size_t)w + (size_t)(x * 2 + (k & 1))];
            for (int k = 0; k < 4; k++) {
                int n = 0;
                for (int q = 0; q < 4; q++) n += c[q] == c[k];
                if (n > bn || (n == bn && c[k] > bc)) {
                    bn = n;
                    bc = c[k];
                }
            }
            d[(size_t)y * (size_t)(w / 2) + (size_t)x] = bc;
        }
    return d;
}
u64 hashImg(const SpriteImg& s) {
    u64 h = 1469598103934665603ULL;
    auto mix = [&](const void* p, size_t n) {
        const u8* q = (const u8*)p;
        for (size_t i = 0; i + 8 <= n; i += 8) {
            u64 v;
            std::memcpy(&v, q + i, 8);
            h = (h ^ v) * 0x9E3779B97F4A7C15ULL;
            h ^= h >> 29;
        }
    };
    mix(s.A.data(), s.A.size() * 4);
    mix(s.B.data(), s.B.size() * 4);
    mix(s.C.data(), s.C.size());
    return h ^ (u64)(u32)s.w << 40 ^ (u64)(u32)s.h << 20 ^ (u64)(u32)(s.ox * 131 + s.oy);
}

}  // namespace
}  // namespace gb::vox

using namespace gb;
using namespace gb::vox;

int packAtlas(const char* outPath, bool hd, JobSystem& js) {
    using namespace art;
    f64 t0 = nowSec();
    std::vector<Item> it((size_t)SPRITE_COUNT);
    std::atomic<int> done{0};
    js.parallelFor(SPRITE_COUNT, 16, [&](int b, int e, int) {
        thread_local Grid g;
        for (int i = b; i < e; i++) {
            buildSprite(g, i, spriteR(i, hd));
            render(g, spriteOpts(i, hd), it[(size_t)i].s);
        }
        int d = done.fetch_add(e - b) + e - b;
        if (d / 2000 != (d - (e - b)) / 2000) logf("  %d / %d  (%.0fs)", d, SPRITE_COUNT, nowSec() - t0);
    });
    // 同じ絵は 1 枚だけ持つ
    std::vector<std::pair<u64, int>> hs;
    hs.reserve(it.size());
    for (int i = 0; i < SPRITE_COUNT; i++) hs.push_back({hashImg(it[(size_t)i].s), i});
    std::sort(hs.begin(), hs.end());
    int dups = 0;
    i64 px = 0;
    for (size_t k = 1; k < hs.size(); k++)
        if (hs[k].first == hs[k - 1].first) {
            int a = it[(size_t)hs[k - 1].second].dup >= 0 ? it[(size_t)hs[k - 1].second].dup : hs[k - 1].second;
            it[(size_t)hs[k].second].dup = a;
            dups++;
        }
    const int S = 2048, gut = hd ? 4 : 2, al = hd ? 4 : 2, HS = 2048;
    std::vector<int> ord;
    for (int i = 0; i < SPRITE_COUNT; i++)
        if (it[(size_t)i].dup < 0) {
            ord.push_back(i);
            px += (i64)it[(size_t)i].s.w * it[(size_t)i].s.h;
        }
    std::sort(ord.begin(), ord.end(), [&](int a, int b) {
        auto& x = it[(size_t)a].s;
        auto& y = it[(size_t)b].s;
        return x.h != y.h ? x.h > y.h : x.w > y.w;
    });
    std::vector<Skyline> sk;
    size_t first = 0;
    for (int i : ord) {
        auto& s = it[(size_t)i];
        int w = (s.s.w + gut + al - 1) / al * al, h = (s.s.h + gut + al - 1) / al * al;
        bool ok = false;
        GB_CHECK(w <= S && h <= S, "sprite %d too large %dx%d", i, w, h);
        for (size_t l = first; l < sk.size() && !ok; l++)
            if (sk[l].add(w, h, s.x, s.y)) {
                s.layer = (int)l;
                ok = true;
            }
        if (!ok) {
            sk.emplace_back(S, S);
            s.layer = (int)sk.size() - 1;
            sk.back().add(w, h, s.x, s.y);
        }
        while (first < sk.size() && sk[first].used > (i64)S * S * 97 / 100) first++;
    }
    // 俯瞰高さ (髪や帽子など影を落とさない物は省く)
    Skyline hs2(HS, HS);
    std::vector<int> ho;
    for (int i : ord)
        if (decode(i).cat <= Cat::Body) ho.push_back(i);
    std::sort(ho.begin(), ho.end(), [&](int a, int b) { return it[(size_t)a].s.hh > it[(size_t)b].s.hh; });
    std::vector<u8> HM((size_t)HS * HS, 0);
    for (int i : ho) {
        auto& s = it[(size_t)i];
        if (!hs2.add(s.s.hw + 1, s.s.hh + 1, s.hx, s.hy)) fatal("height atlas full");
        for (int y = 0; y < s.s.hh; y++) std::memcpy(&HM[(size_t)(s.hy + y) * HS + (size_t)s.hx], &s.s.H[(size_t)y * (size_t)s.s.hw], (size_t)s.s.hw);
    }
    int layers = (int)sk.size(), mips = hd ? 5 : 4, sb = hd ? S / 2 : S;
    logf("%d sprites (%d duplicates), %.1f Mpx, %d layers, %.0fs", SPRITE_COUNT, dups, (f64)px / 1e6, layers, nowSec() - t0);

    AtlasHeader hdr;
    hdr.hd = hd;
    hdr.size = S;
    hdr.layers = (u32)layers;
    hdr.mips = (u32)mips;
    hdr.sprites = SPRITE_COUNT;
    hdr.heightSize = HS;
    hdr.sizeB = (u32)sb;
    hdr.groundSize = hd ? 512 : 256;
    hdr.groundTiles = hd ? 8 : 16;
    hdr.groundMips = hd ? 7 : 6;
    std::vector<SpriteDef> defs((size_t)SPRITE_COUNT);
    for (int i = 0; i < SPRITE_COUNT; i++) {
        const Item& me = it[(size_t)i];
        const Item& a = me.dup >= 0 ? it[(size_t)me.dup] : me;
        auto& d = defs[(size_t)i];
        d.layer = (u16)a.layer;
        d.x = (u16)a.x;
        d.y = (u16)a.y;
        d.w = (u16)a.s.w;
        d.h = (u16)a.s.h;
        d.ox = (i16)a.s.ox;
        d.oy = (i16)a.s.oy;
        d.hx = (u16)a.hx;
        d.hy = (u16)a.hy;
        d.hw = (u16)a.s.hw;
        d.hh = (u16)a.s.hh;
        d.hox = (i16)a.s.hox;
        d.hoy = (i16)a.s.hoy;
        d.ppt = (u16)spritePpt(i, hd);
        d.maxZ = a.s.maxZ;
        d.depthY = me.s.depthY;
    }
    std::vector<std::vector<int>> perLayer((size_t)layers);
    for (int i : ord) perLayer[(size_t)it[(size_t)i].layer].push_back(i);

    const int GN = GROUNDS, gs = (int)hdr.groundSize, gm = (int)hdr.groundMips;
    std::vector<Blob> blobs((size_t)(layers * mips * 3 + 1 + GN * gm * 2));
    auto put = [&](size_t k, u32 kind, int layer, int mip, int w, int h, Fmt f, const void* p, size_t n) {
        Blob& b = blobs[k];
        b = {kind, (u32)layer, (u32)mip, (u32)w, (u32)h, f, n, zpack(p, n, 1)};
    };
    js.parallelFor(layers + GN, 1, [&](int b0, int e0, int) {
        for (int L = b0; L < e0; L++) {
            if (L >= layers) {
                int gi = L - layers;
                std::vector<u32> A, B;
                groundTexture((Ground)gi, gs, (int)hdr.groundTiles, hd, A, B);
                int w = gs;
                size_t base = (size_t)(layers * mips * 3 + 1 + gi * gm * 2);
                for (int m = 0; m < gm; m++) {
                    put(base + (size_t)m * 2, KGA, gi, m, w, w, RGBA8, A.data(), A.size() * 4);
                    put(base + (size_t)m * 2 + 1, KGN, gi, m, w, w, RGBA8, B.data(), B.size() * 4);
                    if (m + 1 < gm) {
                        std::vector<u32> A2((size_t)(w / 2) * (size_t)(w / 2));
                        {
                            auto c = A;
                            for (auto& v : c) v |= 0xff000000u;
                            auto cm = mipColor(c, w, w), am = mipLinear(A, w, w, nullptr);
                            for (size_t i = 0; i < A2.size(); i++) A2[i] = (cm[i] & 0xffffffu) | (am[i] & 0xff000000u);
                        }
                        B = mipLinear(B, w, w, nullptr);
                        A.swap(A2);
                        w /= 2;
                    }
                }
                continue;
            }
            std::vector<u32> A((size_t)S * S, 0), B((size_t)S * S, 0x00008080u);
            std::vector<u8> C((size_t)S * S, 0);
            for (int i : perLayer[(size_t)L]) {
                Item& s = it[(size_t)i];
                int w = s.s.w + gut, h = s.s.h + gut, o = 0;
                std::vector<u32> a((size_t)w * (size_t)h, 0), bb((size_t)w * (size_t)h, 0x8080u);
                for (int y = 0; y < s.s.h; y++)
                    for (int x = 0; x < s.s.w; x++) {
                        size_t q = (size_t)(y + o) * (size_t)w + (size_t)(x + o), k = (size_t)y * (size_t)s.s.w + (size_t)x;
                        if (s.s.A[k] >> 24) {
                            a[q] = s.s.A[k];
                            bb[q] = s.s.B[k];
                        }
                        C[(size_t)(s.y + y) * S + (size_t)(s.x + x)] = s.s.C[k];
                    }
                dilate(a, &bb, w, h, gut);
                for (int y = 0; y < h && s.y + y < S; y++) {
                    int cw = tmin(w, S - s.x);
                    std::memcpy(&A[(size_t)(s.y + y) * S + (size_t)s.x], &a[(size_t)y * (size_t)w], (size_t)cw * 4);
                    std::memcpy(&B[(size_t)(s.y + y) * S + (size_t)s.x], &bb[(size_t)y * (size_t)w], (size_t)cw * 4);
                }
                s.s = SpriteImg{};
            }
            size_t base = (size_t)(L * mips * 3);
            if (hd) B = mipLinear(B, S, S, &A);
            std::vector<u32> wA = hd ? mipColor(A, S, S) : A;  // B の縮小に使う被覆
            int w = S, wb = sb;
            for (int m = 0; m < mips; m++) {
                put(base + (size_t)m * 3, KA, L, m, w, w, RGBA8, A.data(), A.size() * 4);
                put(base + (size_t)m * 3 + 1, KB, L, m, wb, wb, RGBA8, B.data(), B.size() * 4);
                put(base + (size_t)m * 3 + 2, KC, L, m, w, w, R8, C.data(), C.size());
                if (m + 1 < mips) {
                    B = mipLinear(B, wb, wb, &wA);
                    wA = mipColor(wA, wb, wb);
                    A = mipColor(A, w, w);
                    C = mipCode(C, w, w);
                    w /= 2;
                    wb /= 2;
                }
            }
        }
    });
    put((size_t)(layers * mips * 3), KH, 0, 0, HS, HS, R8, HM.data(), HM.size());

    FILE* f = fopen(outPath, "wb");
    if (!f) fatal("open %s", outPath);
    fwrite(&hdr, sizeof hdr, 1, f);
    fwrite(defs.data(), sizeof(SpriteDef), defs.size(), f);
    u32 nb = (u32)blobs.size(), pad = 0;
    fwrite(&nb, 4, 1, f);
    fwrite(&pad, 4, 1, f);
    u64 off = sizeof hdr + defs.size() * sizeof(SpriteDef) + 8 + blobs.size() * 48;
    for (auto& b : blobs) {
        u32 h[6] = {b.kind, b.layer, b.mip, b.w, b.h, b.fmt};
        u64 q[3] = {off, (u64)b.z.size(), b.raw};
        fwrite(h, 4, 6, f);
        fwrite(q, 8, 3, f);
        off += b.z.size();
    }
    for (auto& b : blobs) fwrite(b.z.data(), 1, b.z.size(), f);
    fclose(f);
    logf("%s: %.1f MB, %.0fs", outPath, (f64)off / 1e6, nowSec() - t0);
    return 0;
}

int packIcons(const char* outPath, JobSystem& js) {
    const int sz = 128, cols = 16, n = iconCount(), layers = (n + 255) / 256, S = sz * cols;
    std::vector<std::vector<u32>> L((size_t)layers, std::vector<u32>((size_t)S * (size_t)S, 0));
    js.parallelFor(n, 1, [&](int b, int e, int) {
        std::vector<u32> im;
        for (int i = b; i < e; i++) {
            renderIconById(i, sz, im);
            dilate(im, nullptr, sz, sz, 2);
            auto& t = L[(size_t)(i / 256)];
            int cx = i % 256 % cols * sz, cy = i % 256 / cols * sz;
            for (int y = 0; y < sz; y++) std::memcpy(&t[(size_t)(cy + y) * (size_t)S + (size_t)cx], &im[(size_t)y * sz], sz * 4);
        }
    });
    // "GBXI", 枚数, レイヤー数, 辺, 名前表, 画像 (ミップ 4 段)
    ByteWriter w;
    w.pod((u32)0x49584247u);
    w.pod((u32)n);
    w.pod((u32)layers);
    w.pod((u32)S);
    w.pod((u32)sz);
    w.pod((u32)4);
    w.pod((u32)0);
    w.pod((u32)0);
    for (int i = 0; i < n; i++) w.str(iconName(i));
    for (int l = 0; l < layers; l++) {
        std::vector<u32> a = L[(size_t)l];
        int s = S;
        for (int m = 0; m < 4; m++) {
            auto z = zpack(a.data(), a.size() * 4, 6);
            w.pod((u32)s);
            w.pod((u32)z.size());
            w.raw(z.data(), z.size());
            if (m < 3) {
                a = mipColor(a, s, s);
                s /= 2;
            }
        }
    }
    FILE* f = fopen(outPath, "wb");
    if (!f) fatal("open %s", outPath);
    fwrite(w.buf.data(), 1, w.buf.size(), f);
    fclose(f);
    logf("%s: %d icons, %.1f MB", outPath, n, (f64)w.buf.size() / 1e6);
    return 0;
}
