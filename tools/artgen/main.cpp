// artgen: ボクセルアート生成ツール
//   artgen sheet <out.png> <種類> [通常=0/超高画質=1] [絞り込み...]   確認用の一覧
//   artgen pack  <出力先> <0|1>                                      アトラスの書き出し
#include <chrono>
#include <map>

#include "engine/core/bytes.h"
#include "engine/core/jobs.h"
#include "tools/artgen/models.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#include "third_party/stb/stb_image_write.h"
#pragma clang diagnostic pop

using namespace gb;
using namespace gb::vox;

int packAtlas(const char* outDir, bool hd, JobSystem& js);
int packIcons(const char* outDir, JobSystem& js);

namespace {

struct Img {
    int w = 0, h = 0;
    std::vector<u32> p;
    void init(int W, int H, u32 c) {
        w = W;
        h = H;
        p.assign((size_t)W * (size_t)H, c);
    }
    void put(int x, int y, u32 c) {
        if (x >= 0 && y >= 0 && x < w && y < h) p[(size_t)y * (size_t)w + (size_t)x] = c;
    }
    bool save(const char* f) const { return stbi_write_png(f, w, h, 4, p.data(), w * 4) != 0; }
};

constexpr auto lit = litPixel;

int sheet(int argc, char** argv, JobSystem& js) {
    const char* out = argv[2];
    std::string kind = argc > 3 ? argv[3] : "house";
    bool hd = argc > 4 && atoi(argv[4]);
    int a = argc > 5 ? atoi(argv[5]) : -1, b = argc > 6 ? atoi(argv[6]) : -1;
    f32 Rmul = argc > 7 ? (f32)atof(argv[7]) : 0;
    std::vector<int> ids;
    int cols = 12;
    using namespace art;
    if (kind == "house") {
        for (int r = 0; r < RACES; r++)
            if (a < 0 || r == a)
                for (int v = 0; v < HOUSE_VARIANTS; v++)
                    if (b < 0 || v == b)
                        for (int l = 1; l <= HOUSE_LEVELS; l++) ids.push_back(sprHouse(r, l, v));
        cols = 12;
    } else if (kind == "level") {
        for (int r = 0; r < RACES; r++)
            for (int v = 0; v < HOUSE_VARIANTS; v++) ids.push_back(sprHouse(r, a, v));
        cols = 12;
    } else if (kind == "civic") {
        for (int r = 0; r < RACES; r++)
            if (a < 0 || r == a)
                for (int t = 0; t < CIVIC_TIERS; t++)
                    if (b < 0 || t == b)
                        for (int c = 1; c < CIVICS; c++) ids.push_back(sprCivic(r, (Civic)c, t));
        cols = 16;
    } else if (kind == "hall") {
        for (int r = 0; r < RACES; r++)
            for (int t = 0; t < CIVIC_TIERS; t++)
                if ((a < 0 || r == a) && (b < 0 || t == b)) ids.push_back(sprCivic(r, Civic::Hall, t));
        cols = 8;
    } else if (kind == "wonder") {
        for (int w = 0; w < WONDERS; w++)
            if (a < 0 || w == a) ids.push_back(sprWonder((Wonder)w));
        cols = 4;
    } else if (kind == "tree") {
        for (int t = 0; t < TREES; t++)
            for (int v = 0; v < TREE_VARIANTS; v++)
                if ((a < 0 || t == a) && (b < 0 || v == b)) ids.push_back(sprTree(t, v));
        cols = 14;
    } else if (kind == "prop") {
        for (int p = 0; p < PROPS; p++)
            if (a < 0 || p == a) ids.push_back(sprProp((Prop)p));
        cols = 16;
    } else if (kind == "crop") {
        for (int i = 0; i < CROP_COUNT; i++) ids.push_back(CROP_BASE + i);
        cols = 8;
    } else if (kind == "vehicle") {
        for (int i = 0; i < VEHICLES; i++)
            for (int d = 0; d < VEHICLE_DIRS; d++)
                if ((a < 0 || i == a) && (b < 0 || d == b)) ids.push_back(sprVehicle(i, d));
        cols = 10;
    } else if (kind == "beast") {
        for (int i = 0; i < BEASTS; i++)
            if (a < 0 || i == a)
                for (int d = 0; d < DIRS; d++)
                    for (int f = 0; f < BEAST_FRAMES; f++)
                        if (b < 0 || f == b) ids.push_back(sprBeast(i, d, f));
        cols = b < 0 ? 18 : 15;
    } else if (kind == "body") {
        for (int r = 0; r < RACES; r++)
            if (a < 0 || r == a)
                for (int s = 0; s < SEXES; s++)
                    for (int o = 0; o < OUTFITS; o++)
                        for (int d = 0; d < DIRS; d++)
                            if (b < 0 || d == b) ids.push_back(sprBody(r, s, o, d, 0));
        cols = 33;
    } else if (kind == "anim") {
        for (int d = 0; d < DIRS; d++)
            for (int f = 0; f < UNIT_FRAMES; f++) ids.push_back(sprBody(a < 0 ? 0 : a, 0, b < 0 ? 4 : b, d, f));
        cols = 8;
    } else if (kind == "hair") {
        for (int r = 0; r < RACES; r++)
            if (a < 0 || r == a)
                for (int h = 0; h < HAIRS; h++)
                    for (int d = 0; d < DIRS; d++)
                        if (b < 0 || d == b) ids.push_back(sprHair(r, h, d));
        cols = 24;
    } else if (kind == "hat") {
        for (int h = 0; h < HATS; h++)
            for (int d = 0; d < DIRS; d++)
                if (b < 0 || d == b) ids.push_back(sprHat(a < 0 ? 0 : a, h, d));
        cols = 18;
    } else if (kind == "held") {
        for (int h = 0; h < HELDS; h++)
            for (int d = 0; d < DIRS; d++)
                for (int p = 0; p < HELD_POSES; p++)
                    if (b < 0 || d == b) ids.push_back(sprHeld(h, d, p));
        cols = 18;
    } else if (kind == "back") {
        for (int h = 0; h < BACKS; h++)
            for (int d = 0; d < DIRS; d++) ids.push_back(sprBack(h, d));
        cols = 12;
    }
    std::vector<SpriteImg> im(ids.size());
    auto t0 = nowSec();
    js.parallelFor((int)ids.size(), 1, [&](int s, int e, int) {
        thread_local Grid g;
        for (int i = s; i < e; i++) {
            RenderOpts o = spriteOpts(ids[(size_t)i], hd);
            f32 R = spriteR(ids[(size_t)i], hd);
            if (Rmul > 0) {
                R = (f32)o.ppt * Rmul;
                o.bevel = Rmul < .8f;
            }
            buildSprite(g, ids[(size_t)i], R);
            render(g, o, im[(size_t)i]);
        }
    });
    size_t px = 0;
    for (auto& s : im) px += (size_t)s.w * (size_t)s.h;
    logf("%zu sprites, %.2f Mpx, %.2fs", ids.size(), (double)px / 1e6, nowSec() - t0);
    int rows = ((int)ids.size() + cols - 1) / cols;
    std::vector<int> cw((size_t)cols, 0), rh((size_t)rows, 0);
    for (size_t i = 0; i < im.size(); i++) {
        cw[i % (size_t)cols] = tmax(cw[i % (size_t)cols], im[i].w + 6);
        rh[i / (size_t)cols] = tmax(rh[i / (size_t)cols], im[i].h + 6);
    }
    int W = 0, H = 0;
    for (int w : cw) W += w;
    for (int h : rh) H += h;
    Img o;
    u32 bg = kind == "hair" || kind == "hat" || kind == "held" || kind == "back" ? 0xff9a8f86u : 0xff5a9a72u;
    o.init(W, H, bg);
    vec3 teams[8] = {{.05f, .16f, .55f}, {.05f, .35f, .10f}, {.55f, .22f, .03f}, {.50f, .03f, .03f}, {.02f, .40f, .36f}, {.50f, .08f, .30f},
        {.05f, .30f, .60f}, {.30f, .10f, .55f}};
    int yy = 0;
    for (int r = 0; r < rows; r++) {
        int xx = 0;
        for (int c = 0; c < cols; c++) {
            size_t i = (size_t)(r * cols + c);
            if (i >= im.size()) break;
            auto& s = im[i];
            Key k = decode(ids[i]);
            vec3 tm = teams[(size_t)(k.cat <= Cat::Civic || k.cat == Cat::Body ? k.a : (int)(i % 8))];
            u32 hs = hash32((u32)i * 7u + 3u);
            vec3 d1 = toLin(hsv(h01(hs), .45f, .75f)), d2 = toLin(hsv(h01(hash32(hs)), .5f, .8f));
            vec3 hc = toLin(hsv(.02f + h01(hash32(hs + 1)) * .10f, .6f, .2f + .6f * h01(hash32(hs + 2)))),
                 sk = lerp(vec3{.86f, .58f, .42f}, vec3{.30f, .15f, .09f}, h01(hash32(hs + 3)));
            for (int y = 0; y < s.h; y++)
                for (int x = 0; x < s.w; x++)
                    o.put(xx + 3 + x + (cw[(size_t)c] - 6 - s.w) / 2, yy + rh[(size_t)r] - 3 - s.h + y, lit(s, x, y, bg, tm, d1, d2, hc, sk));
            xx += cw[(size_t)c];
        }
        yy += rh[(size_t)r];
    }
    if (!o.save(out)) fatal("write %s", out);
    logf("%s %dx%d", out, W, H);
    return 0;
}

int groundSheet(int argc, char** argv, JobSystem& js) {
    using namespace art;
    bool hd = argc > 4 && atoi(argv[4]);
    int only = argc > 5 ? atoi(argv[5]) : -1;
    int size = hd ? 512 : 256, tiles = hd ? 8 : 16, cols = 8, show = hd ? 256 : 128;
    if (only >= 0) {
        cols = 1;
        show = size;
    }
    int n = only >= 0 ? 1 : GROUNDS, rows = (n + cols - 1) / cols;
    Img o;
    o.init(cols * (show + 4), rows * (show + 4), 0xff202020u);
    js.parallelFor(n, 1, [&](int s, int e, int) {
        std::vector<u32> A, B;
        for (int i = s; i < e; i++) {
            groundTexture((Ground)(only >= 0 ? only : i), size, tiles, hd, A, B);
            for (int y = 0; y < show; y++)
                for (int x = 0; x < show; x++) {
                    u32 a = A[(size_t)y * (size_t)size + (size_t)x], b = B[(size_t)y * (size_t)size + (size_t)x];
                    vec3 c{srgbToLin((f32)(a & 255) / 255.f), srgbToLin((f32)((a >> 8) & 255) / 255.f), srgbToLin((f32)((a >> 16) & 255) / 255.f)};
                    vec3 nn;
                    nn.x = (f32)(b & 255) / 127.5f - 1;
                    nn.y = (f32)((b >> 8) & 255) / 127.5f - 1;
                    nn.z = std::sqrt(tmax(0.f, 1 - nn.x * nn.x - nn.y * nn.y));
                    vec3 L = normalize(vec3{-.55f, -.55f, .85f});
                    f32 nl = tmax(0.f, dot(nn, L));
                    f32 em = (f32)(b >> 24) / 255.f, ru = (f32)((b >> 16) & 255) / 255.f;
                    vec3 hv = normalize(normalize(vec3{0, -1, 1}) + L);
                    f32 sp = std::pow(tmax(0.f, dot(nn, hv)), 30.f) * (1 - ru) * .8f;
                    c = c * (vec3{1.62f, 1.52f, 1.34f} * nl + vec3{.38f, .46f, .60f} * (.55f + .45f * nn.z)) + vec3(sp) + c * (em * 1.6f);
                    auto q = [](f32 v) {
                        v = v / (1 + v * .22f) * 1.1f;
                        return (u32)clamp((int)(linToSrgb(sat(v)) * 255.f + .5f), 0, 255);
                    };
                    o.put(i % cols * (show + 4) + 2 + x, i / cols * (show + 4) + 2 + y, q(c.x) | (q(c.y) << 8) | (q(c.z) << 16) | 0xff000000u);
                }
        }
    });
    if (!o.save(argv[2])) fatal("write %s", argv[2]);
    return 0;
}

// 遠景 (1 タイル = 1 画素以下) で使う平均色を C++ の表として書き出す
int avgTable(const char* out, JobSystem& js) {
    using namespace art;
    auto avgSprite = [](int id) {
        Grid g;
        buildSprite(g, id, 12);
        SpriteImg s;
        RenderOpts o = spriteOpts(id, false);
        o.ppt = 12;
        render(g, o, s);
        f32 r = 0, gg = 0, b = 0, n = 0;
        for (size_t i = 0; i < s.A.size(); i++)
            if ((s.A[i] >> 24) > 100) {
                f32 nx = (f32)(s.B[i] & 255) / 127.5f - 1, ny = (f32)((s.B[i] >> 8) & 255) / 127.5f - 1,
                    nz = std::sqrt(tmax(0.f, 1 - nx * nx - ny * ny)), w = .15f + nz;
                r += srgbToLin((f32)(s.A[i] & 255) / 255.f) * w;
                gg += srgbToLin((f32)((s.A[i] >> 8) & 255) / 255.f) * w;
                b += srgbToLin((f32)((s.A[i] >> 16) & 255) / 255.f) * w;
                n += w;
            }
        if (n <= 0) return 0u;
        auto q = [&](f32 v) { return (u32)clamp((int)(linToSrgb(v / n) * 255.f + .5f), 0, 255); };
        return q(r) << 16 | q(gg) << 8 | q(b);
    };
    std::vector<u32> gr(GROUNDS), tr(TREES), pr(PROPS), ho(RACES * HOUSE_LEVELS), ci(RACES * CIVICS * CIVIC_TIERS), wo(WONDERS);
    js.parallelFor(GROUNDS, 1, [&](int a, int e, int) {
        for (int i = a; i < e; i++) {
            std::vector<u32> A, B;
            groundTexture((Ground)i, 256, 16, false, A, B);
            f32 r = 0, g = 0, b = 0;
            for (u32 c : A) {
                r += srgbToLin((f32)(c & 255) / 255.f);
                g += srgbToLin((f32)((c >> 8) & 255) / 255.f);
                b += srgbToLin((f32)((c >> 16) & 255) / 255.f);
            }
            f32 n = (f32)A.size();
            auto q = [&](f32 v) { return (u32)clamp((int)(linToSrgb(v / n) * 255.f + .5f), 0, 255); };
            gr[(size_t)i] = q(r) << 16 | q(g) << 8 | q(b);
        }
    });
    js.parallelFor(TREES, 1, [&](int a, int e, int) {
        for (int i = a; i < e; i++) tr[(size_t)i] = avgSprite(sprTree(i, 0));
    });
    js.parallelFor(PROPS, 1, [&](int a, int e, int) {
        for (int i = a; i < e; i++) pr[(size_t)i] = avgSprite(sprProp((Prop)i));
    });
    js.parallelFor((int)ho.size(), 1, [&](int a, int e, int) {
        for (int i = a; i < e; i++) ho[(size_t)i] = avgSprite(sprHouse(i / HOUSE_LEVELS, i % HOUSE_LEVELS + 1, 0));
    });
    js.parallelFor((int)ci.size(), 1, [&](int a, int e, int) {
        for (int i = a; i < e; i++) ci[(size_t)i] = avgSprite(CIVIC_BASE + i);
    });
    js.parallelFor(WONDERS, 1, [&](int a, int e, int) {
        for (int i = a; i < e; i++) wo[(size_t)i] = avgSprite(sprWonder((Wonder)i));
    });
    FILE* f = fopen(out, "wb");
    if (!f) fatal("open %s", out);
    fprintf(f, "// 自動生成: artgen avg。素材の平均色 (0xRRGGBB)\n#pragma once\n#include \"engine/core/base.h\"\n\nnamespace gb::art {\n");
    auto dump = [&](const char* n, const std::vector<u32>& v) {
        fprintf(f, "constexpr u32 %s[%zu] = {", n, v.size());
        for (size_t i = 0; i < v.size(); i++) fprintf(f, "%s0x%06x,", i % 16 ? " " : "\n    ", v[i]);
        fprintf(f, "\n};\n");
    };
    dump("AVG_GROUND", gr);
    dump("AVG_TREE", tr);
    dump("AVG_PROP", pr);
    dump("AVG_HOUSE", ho);
    dump("AVG_CIVIC", ci);
    dump("AVG_WONDER", wo);
    fprintf(f, "}  // namespace gb::art\n");
    fclose(f);
    return 0;
}

int iconSheet(const char* out, int size, const char* names, JobSystem& js) {  // names: 名前の一部を , で区切った物。空なら全部
    std::vector<int> pick;
    for (int i = 0; i < iconCount(); i++) {
        bool hit = !*names;
        for (const char* p = names; *p && !hit;) {
            const char* q = p;
            while (*q && *q != ',') q++;
            hit = q > p && std::string_view(iconName(i)).contains(std::string_view(p, (size_t)(q - p)));
            p = *q ? q + 1 : q;
        }
        if (hit) pick.push_back(i);
    }
    if (pick.empty()) fatal("その名前の絵はありません: %s", names);
    const int n = (int)pick.size(), cols = tmin(n, *names ? 12 : 24), rows = (n + cols - 1) / cols;
    Img o;
    o.init(cols * (size + 4), rows * (size + 4), 0xff4a3c34u);
    js.parallelFor(n, 1, [&](int s, int e, int) {
        std::vector<u32> im;
        for (int i = s; i < e; i++) {
            renderIconById(pick[(size_t)i], size, im);
            for (int y = 0; y < size; y++)
                for (int x = 0; x < size; x++) {
                    u32 c = im[(size_t)(y * size + x)];
                    f32 a = (f32)(c >> 24) / 255.f;
                    auto ch = [&](int sh, u32 b) { return (u32)((f32)((c >> sh) & 255) * a + (f32)b * (1 - a)); };
                    o.put(i % cols * (size + 4) + 2 + x, i / cols * (size + 4) + 2 + y,
                        ch(0, 0x34) | (ch(8, 0x3c) << 8) | (ch(16, 0x4a) << 16) | 0xff000000u);
                }
        }
    });
    if (!o.save(out)) fatal("write %s", out);
    logf("%d icons, %dx%d", n, o.w, o.h);
    return 0;
}

// 体・髪・帽子・持ち物・背負い物を重ねた「完成した人」の一覧 (本体と同じ重ね順)
int unitSheet(int argc, char** argv, JobSystem& js) {
    using namespace art;
    bool hd = argc > 4 && atoi(argv[4]);
    int only = argc > 5 ? atoi(argv[5]) : -1, cols = argc > 6 ? atoi(argv[6]) : 24;
    f32 Rmul = argc > 7 ? (f32)atof(argv[7]) : 0;
    int ppt = hd ? 56 : 24, cw = ppt * 7 / 4, ch = ppt * 21 / 10, rowsN = (only >= 0 ? 1 : RACES) * 3;
    Img o;
    o.init(cols * cw, rowsN * ch, 0xff5a9a72u);
    auto R1 = [&](int id, SpriteImg& s) {
        thread_local Grid g;
        RenderOpts op = spriteOpts(id, hd);
        f32 R = spriteR(id, hd);
        if (Rmul > 0) {
            R = (f32)op.ppt * Rmul;
            op.bevel = Rmul < .8f;
        }
        buildSprite(g, id, R);
        render(g, op, s);
    };
    js.parallelFor(cols * rowsN, 1, [&](int st, int e, int) {
        for (int i = st; i < e; i++) {
            int row = i / cols, col = i % cols, race = only >= 0 ? only : row / 3;
            Dir d = (Dir)(row % 3);
            u32 h = hash32((u32)(col * 131 + race * 7177));
            auto rnd = [&](int n) {
                h = hash32(h + 0x9e37u);
                return (int)(h % (u32)n);
            };
            int sex = col & 1, of = 4 + (col * 5 + race * 3) % (OUTFITS - 4);
            if (col < 2) of = col;
            if (col == 2 || col == 3) of = col;
            bool child = of < 2;
            int hs = rnd(HAIR_BEARD), hatId = rnd(3) == 0 ? rnd(HATS) : -1, heldId = rnd(2) ? rnd(HELDS) : -1, backId = rnd(5) == 0 ? rnd(6) : -1;
            Outfit oo = (Outfit)of;
            if (oo == Outfit::King) hatId = sex ? (int)Hat::Tiara : (int)Hat::Crown;
            if (oo == Outfit::Knight) {
                hatId = (int)Hat::PlumeHelm;
                heldId = (int)Held::Sword;
                backId = 0;
            }
            if (oo == Outfit::Soldier) {
                hatId = (int)Hat::ArmyHelm;
                heldId = (int)Held::Rifle;
            }
            if (oo == Outfit::Mage) {
                hatId = (int)Hat::WizardHat;
                heldId = (int)Held::Staff;
            }
            if (oo == Outfit::Farmer) {
                hatId = (int)Hat::Straw;
                heldId = (int)Held::Hoe;
            }
            int fr = col < cols / 2 ? 0 : 1 + rnd(4), pose = 0;
            if (rnd(6) == 0) {
                fr = 5 + rnd(2);
                pose = fr - 4;
            }
            Pose p = poseOf(race, sex, child, (int)d, fr);
            vec3 tm[8] = {{.05f, .16f, .55f}, {.05f, .35f, .10f}, {.55f, .22f, .03f}, {.50f, .03f, .03f}, {.02f, .40f, .36f}, {.50f, .08f, .30f},
                {.05f, .30f, .60f}, {.30f, .10f, .55f}};
            vec3 d1 = toLin(hsv(h01(hash32(h + 1)), .45f, .75f)), d2 = toLin(hsv(h01(hash32(h + 2)), .5f, .8f)),
                 hc = toLin(hsv(.02f + h01(hash32(h + 3)) * .10f, .6f, .15f + .7f * h01(hash32(h + 4)))),
                 sk = lerp(vec3{.86f, .58f, .42f}, vec3{.30f, .15f, .09f}, sq(h01(hash32(h + 5))));
            if (race == 3) sk = lerp(vec3{.24f, .36f, .10f}, vec3{.40f, .30f, .12f}, h01(hash32(h + 6)));
            if (race == 4) sk = lerp(vec3{.12f, .38f, .16f}, vec3{.42f, .34f, .08f}, h01(hash32(h + 6)));
            if (race == 6) sk = lerp(vec3{.18f, .46f, .60f}, vec3{.36f, .56f, .62f}, h01(hash32(h + 6)));
            if (race == 7) sk = lerp(vec3{.62f, .66f, .70f}, vec3{.60f, .42f, .22f}, h01(hash32(h + 6)));
            auto blit = [&](int id, vec3 at) {
                SpriteImg s;
                R1(id, s);
                int X = col * cw + cw / 2 + (int)std::lround(at.x * (f32)ppt) + s.ox,
                    Y = (row + 1) * ch - ppt / 5 - (int)std::lround((at.y + at.z) * (f32)ppt) - s.oy - s.h;
                for (int y = 0; y < s.h; y++)
                    for (int x = 0; x < s.w; x++) {
                        int px = X + x, py = Y + y;
                        if (px < 0 || py < 0 || px >= o.w || py >= o.h) continue;
                        o.put(px, py, lit(s, x, y, o.p[(size_t)py * (size_t)o.w + (size_t)px], tm[race], d1, d2, hc, sk));
                    }
            };
            bool N = d == Dir::N;
            if (N && heldId >= 0) blit(sprHeld(heldId, (int)d, pose), p.handR);
            if (!N && backId >= 0) blit(sprBack(backId, (int)d), p.chest);
            blit(sprBody(race, sex, of, (int)d, fr), {});
            blit(sprHair(race, hs, (int)d), p.head);
            if (!sex && !child && rnd(3) == 0) blit(sprHair(race, HAIR_BEARD + rnd(4), (int)d), p.head);
            if (hatId >= 0) blit(sprHat(race, hatId, (int)d), p.head);
            if (N && backId >= 0) blit(sprBack(backId, (int)d), p.chest);
            if (!N && heldId >= 0) blit(sprHeld(heldId, (int)d, pose), p.handR);
        }
    });
    if (!o.save(argv[2])) fatal("write %s", argv[2]);
    logf("%s %dx%d", argv[2], o.w, o.h);
    return 0;
}

// アプリのアイコン: 「箱の中の世界」。草の生えた 1 つの大きな箱の上に、木と家と塔が立つ
//   artgen appicon <出力先> : ic_front.png (432, 起動の絵と前の層) と ic_back.png (432, 後ろの空) と ic_store.png (1024, 角丸なしの 1 枚絵)
int appIcon(const std::string& dir, JobSystem& js) {
    using namespace art;
    auto lin = [](u32 c) {
        const vec3 v = rgb(c);
        return vec3{srgbToLin(v.x), srgbToLin(v.y), srgbToLin(v.z)};
    };
    const int N = 1728;
    const f32 ppt = 118;  // 4 倍で描いて縮める
    struct Piece {
        int spr;
        f32 x, y, k;
    };  // k = 模型の大きさ
    std::vector<vec4> px((size_t)(N * N), vec4{0, 0, 0, 0});
    const f32 top = 2.25f, W = 4.15f, D0 = -2.0f, D1 = 2.0f;
    const f32 ox = (f32)N * .5f, oy = (f32)N * .5f - ppt * 2.95f;  // oy: 箱の下のはし
    auto over = [&](const SpriteImg& s, f32 wx, f32 wy, vec3 team) {
        const int X = (int)std::lround(ox + wx * ppt) + s.ox, Y = N - (int)std::lround(oy + wy * ppt) - s.oy - s.h;
        vec3 d1 = lin(0xe8b060), d2 = lin(0xc85a44);
        for (int y = 0; y < s.h; y++)
            for (int x = 0; x < s.w; x++) {
                const int qx = X + x, qy = Y + y;
                if (qx < 0 || qy < 0 || qx >= N || qy >= N) continue;
                const f32 al = (f32)(s.A[(size_t)(y * s.w + x)] >> 24) / 255.f;
                if (al <= 0) continue;
                const u32 c = lit(s, x, y, 0xff000000u, team, d1, d2, lin(0x6a4428), lin(0xf0c098));
                vec4& o = px[(size_t)(qy * N + qx)];
                const vec3 l{srgbToLin((f32)(c & 255) / 255.f), srgbToLin((f32)(c >> 8 & 255) / 255.f), srgbToLin((f32)(c >> 16 & 255) / 255.f)};
                o = vec4{lerp(vec3{o.x, o.y, o.z}, l, al), tmax(o.w, al + o.w * (1 - al))};
            }
    };
    {  // 箱
        Grid g;
        g.reset(40, {-W - .5f, D0 - .6f, 0}, {W + .5f, D1 + .3f, top + .5f}, 7);
        auto mk = [&](u32 c, Pat p, u32 c2, f32 sc, f32 gl = 0) {
            Mat m;
            m.col = rgb(c);
            m.col2 = rgb(c2 ? c2 : c);
            m.pat = p;
            m.scale = sc;
            m.gloss = gl;
            m.grime = .15f;
            return g.mat(m);
        };
        const M grass = mk(0x6cbf4c, Pat::Moss, 0x8ad25c, .8f), soil = mk(0x8f5f3b, Pat::Noise, 0, 1),
                deep = mk(0x6d4630, Pat::Cobble, 0x4c3022, .8f), rock = mk(0x6f7a90, Pat::Cobble, 0x505a70, .8f),
                water = mk(0x3fb2e0, Pat::Plain, 0, 1, .9f), sand = mk(0xf0dc9c, Pat::Sand, 0, 1), gold = mk(0xffcb45, Pat::Metal, 0xe59a20, 1, .8f),
                path = mk(0xd8c39a, Pat::Cobble, 0xa8936c, .7f), gem = mk(0x7de8ff, Pat::Crystal, 0x3aa0e8, 1, .9f);
        const f32 r = .42f;
        auto in = [&](vec3 q, f32 e) {
            const f32 dx = std::fabs(q.x) - (W - e - r), dy = std::fabs(q.y - (D0 + D1) * .5f) - ((D1 - D0) * .5f - e - r),
                      dz = q.z < r ? r - q.z : 0;
            const f32 a = tmax(dx, 0.f), b = tmax(dy, 0.f);
            return std::sqrt(a * a + b * b + dz * dz) < r;
        };
        g.fill(g.lo, g.hi, [&](vec3 q) {
            const f32 n = vnoise(q.x * 2.2f + 9, q.y * 2.2f + 5, 3),
                      drip = top - .34f - .42f * std::fabs(std::sin(q.x * 2.3f + .6f)) * (.5f + .7f * vnoise(q.x * 3.1f, q.y * 2, 8));
            if (q.z > top || !in(q, q.z > drip ? -.10f : 0.f)) return -1;
            const f32 pond = std::hypot((q.x - 1.70f) / 1.35f, (q.y + 1.05f) / .60f) + (n - .5f) * .3f;
            if (q.z > top - .30f && pond < 1) return q.z > top - .13f ? -1 : (int)water;
            if (q.z > top - .35f && pond < 1.24f) return (int)sand;
            if (q.z > top - .2f && std::fabs(q.x + .75f + std::sin(q.y * 1.3f) * .35f) < .36f && q.y < .3f) return (int)path;
            if (q.z > drip) return (int)grass;
            const f32 l = q.z + (n - .5f) * .5f;
            if (l < .72f) {
                return std::fabs(q.x) < W - .5f && vnoise(q.x * 4, q.z * 4 + q.y * 3, 21) > .80f ? (int)gem : (int)rock;
            }
            return l < 1.25f ? (int)deep : (int)soil;
        });
        g.fill({-1.4f, D0 - .46f, .0f}, {1.4f, D0 + .2f, 2.6f}, [&](vec3 q) {  // 前の面の「G」
            const f32 x = q.x, z = q.z - 1.06f, d = std::hypot(x, z), a = std::atan2(z, x);
            const bool ring = d > .56f && d < 1.00f && !(a > -.12f && a < .74f), bar = z < .06f && z > -.34f && x > .10f && x < .98f,
                       leg = x > .56f && x < .98f && z < .06f && z > -.55f && d < 1.06f;
            return ring || bar || leg ? (int)gold : -1;
        });
        RenderOpts o;
        o.ppt = (int)ppt;
        o.ss = 1;
        o.hd = true;
        o.aoRays = 40;
        o.ground = false;
        SpriteImg s;
        render(g, o, s);
        over(s, 0, 0, lin(0x3a7ae0));
    }
    std::vector<Piece> v = {{sprHouse(0, 11, 0), .62f, 1.25f, .32f}, {sprHouse(0, 8, 0), 2.60f, 1.00f, .42f}, {sprHouse(0, 5, 1), -1.10f, .95f, .50f},
        {sprHouse(1, 3, 0), -2.95f, .55f, .50f}, {sprTree((int)Tree::Oak, 0), -3.15f, -1.25f, .95f},
        {sprTree((int)Tree::Cherry, 1), 3.45f, -.75f, .95f}, {sprTree((int)Tree::Pine, 0), -3.70f, 1.35f, .9f},
        {sprTree((int)Tree::Birch, 1), .15f, -.35f, .62f}, {sprProp(Prop::Tulip), -1.95f, -1.55f, 1}};
    std::stable_sort(v.begin(), v.end(), [](const Piece& a, const Piece& b) { return a.y > b.y; });
    std::vector<SpriteImg> im(v.size());
    js.parallelFor((int)v.size(), 1, [&](int a, int e, int) {
        for (int i = a; i < e; i++) {
            Grid g;
            RenderOpts o = spriteOpts(v[(size_t)i].spr, true);
            o.ppt = (int)(ppt * v[(size_t)i].k);
            o.hd = true;
            buildSprite(g, v[(size_t)i].spr, 40);
            render(g, o, im[(size_t)i]);
        }
    });
    for (size_t i = 0; i < v.size(); i++) {  // 足元の影を置いてから、物を重ねる
        const f32 rx = tmin(1.3f, (f32)im[i].w / ppt * .50f), cx = ox + (v[i].x + .18f) * ppt, cy = (f32)N - (oy + (v[i].y + top + .06f) * ppt);
        for (int y = 0; y < N; y++)
            for (int x = 0; x < N; x++) {
                const f32 d = std::hypot(((f32)x - cx) / (rx * ppt), ((f32)y - cy) / (rx * .62f * ppt));
                if (d < 1) {
                    vec4& p = px[(size_t)(y * N + x)];
                    if (p.w > .5f && (f32)y > (f32)N - (oy + (top + D1) * ppt)) {
                        const f32 k = 1 - .42f * smoothstep(1.f, .45f, d);
                        p.x *= k;
                        p.y *= k;
                        p.z *= k;
                    }
                }
            }
        over(im[i], v[i].x, v[i].y + top, lin(0x3a7ae0));
    }
    auto out = [&](const std::string& f, int n, f32 zoom, bool sky, bool art) {
        Img o;
        o.init(n, n, 0);
        const f32 k = (f32)N / (f32)n / zoom;
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                vec4 a{0, 0, 0, 0};
                const int S = 5;
                if (art)
                    for (int j = 0; j < S; j++)
                        for (int i = 0; i < S; i++) {
                            const int X = (int)((f32)N * .5f + ((f32)x + ((f32)i + .5f) / S - (f32)n * .5f) * k),
                                      Y = (int)((f32)N * .5f + ((f32)y + ((f32)j + .5f) / S - (f32)n * .5f) * k);
                            if (X >= 0 && Y >= 0 && X < N && Y < N) {
                                const vec4& q = px[(size_t)(Y * N + X)];
                                a.x += q.x * q.w;
                                a.y += q.y * q.w;
                                a.z += q.z * q.w;
                                a.w += q.w;
                            }
                        }
                a = a * (1.f / 25.f);
                vec3 c = a.w > 0 ? vec3{a.x, a.y, a.z} * (1 / a.w) : vec3{0, 0, 0};
                f32 al = a.w;
                if (sky) {
                    const f32 v0 = (f32)y / (f32)n, u0 = (f32)x / (f32)n - .5f, d = std::hypot(u0, v0 - .52f);
                    vec3 b = lerp(lin(0x2b6fd6), lin(0x9fdcff), smoothstep(0.f, .95f, v0));
                    b = lerp(b, lin(0xfff0c4), .75f * smoothstep(.46f, .02f, d));
                    const f32 cl = smoothstep(.55f, .8f, fbm(u0 * 5 + 3, v0 * 9, 5, 4));
                    b = lerp(b, vec3{1, 1, 1}, cl * .5f);
                    c = lerp(b, c, al);
                    al = 1;
                }
                auto q = [](f32 t) { return (u32)clamp((int)(linToSrgb(sat(t)) * 255.f + .5f), 0, 255); };
                o.p[(size_t)(y * n + x)] = q(c.x) | q(c.y) << 8 | q(c.z) << 16 | (u32)(al * 255.f + .5f) << 24;
            }
        if (!o.save((dir + "/" + f).c_str())) fatal("write %s", f.c_str());
    };
    out("ic_front.png", 432, .84f, false, true);
    out("ic_back.png", 432, 1, true, false);
    out("ic_splash.png", 864, .84f, false, true);
    out("ic_store.png", 1024, 1.16f, true, true);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        logf("usage: artgen sheet|ground|pack|icons ...");
        return 1;
    }
    JobSystem js((int)std::thread::hardware_concurrency() - 1, "artgen");
    std::string cmd = argv[1];
    if (cmd == "sheet") return sheet(argc, argv, js);
    if (cmd == "ground") return groundSheet(argc, argv, js);
    if (cmd == "unit") return unitSheet(argc, argv, js);
    if (cmd == "avg") return avgTable(argv[2], js);
    if (cmd == "appicon") return appIcon(argv[2], js);
    if (cmd == "iconsheet") return iconSheet(argv[2], argc > 3 ? atoi(argv[3]) : 72, argc > 4 ? argv[4] : "", js);
#ifndef ARTGEN_STUB
    if (cmd == "pack") return packAtlas(argv[2], argc > 3 && atoi(argv[3]), js);
    if (cmd == "icons") return packIcons(argv[2], js);
#endif
    logf("unknown command %s", argv[1]);
    return 1;
}
