#include "game/render/ui_draw.h"

#include <numeric>

#include "engine/core/bytes.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#include "third_party/stb/stb_truetype.h"
#pragma clang diagnostic pop

namespace gb::render {

struct FontImpl {
    stbtt_fontinfo info;
    f32 scale;
};

namespace {
constexpr u32 BAKED = 0x46424247;  // "GBBF"
struct Baked {
    u32 cp;
    Font::Glyph g;
};
}  // namespace

// 作り置きの中身: 印、em、余白、幅、行数、字の数、字の表、画素 (圧縮)
bool Font::load(const u8* data, size_t n, std::span<const u8> baked) {
    data_.assign(data, data + n);
    f_ = {new FontImpl, [](FontImpl* p) { delete p; }};
    if (!stbtt_InitFont(&f_->info, data_.data(), stbtt_GetFontOffsetForIndex(data_.data(), 0))) return false;
    f_->scale = stbtt_ScaleForMappingEmToPixels(&f_->info, (f32)EM);
    int a, d, g;
    stbtt_GetFontVMetrics(&f_->info, &a, &d, &g);
    ascent = (f32)a * f_->scale / EM;
    descent = (f32)d * f_->scale / EM;
    f32 s = 1.f / (ascent - descent);
    ascent *= s;
    descent *= s;
    pix.assign((size_t)W * H, 0);
    map_.clear();
    x_ = y_ = fixed_ = 1;
    row_ = 0;
    made_.clear();
    dirty0 = 0;
    dirty1 = H;
    if (baked.empty()) return true;
    ByteReader r(baked.data(), baked.size());
    const u32 magic = r.pod<u32>(), em = r.pod<u32>(), pad = r.pod<u32>(), wide = r.pod<u32>(), rows = r.pod<u32>(), count = r.pod<u32>();
    std::vector<Baked> list(magic == BAKED && count < 20000 ? count : 0);
    std::vector<u8> px;
    if (magic != BAKED || em != (u32)EM || pad != (u32)PAD || wide != (u32)W || rows > (u32)H || !r.raw(list.data(), list.size() * sizeof(Baked))
        || !zunpack(r.p, r.left(), px) || px.size() != (size_t)rows * W) {
        logf("文字の作り置きが読めません。その場で作ります");
        return true;
    }
    std::memcpy(pix.data(), px.data(), px.size());
    for (const Baked& b : list) map_[b.cp] = b.g;
    y_ = fixed_ = (int)rows;
    return true;
}

Font::Shape Font::shape(u32 cp) const {
    Shape s;
    s.g.ok = true;
    const int gi = stbtt_FindGlyphIndex(&f_->info, (int)cp);
    int adv, lsb, xo = 0, yo = 0;
    stbtt_GetGlyphHMetrics(&f_->info, gi, &adv, &lsb);
    s.g.adv = (f32)adv * f_->scale / EM;
    u8* sdf = stbtt_GetGlyphSDF(&f_->info, f_->scale, gi, PAD, 128, 128.f / PAD, &s.w, &s.h, &xo, &yo);
    if (!sdf) return s;
    s.px.assign(sdf, sdf + (size_t)s.w * (size_t)s.h);
    stbtt_FreeSDF(sdf, nullptr);
    s.g.ox = (f32)xo / EM;
    s.g.oy = (f32)yo / EM;
    s.g.w = (f32)s.w / EM;
    s.g.h = (f32)s.h / EM;
    return s;
}
bool Font::put(Shape& s) {
    if (s.px.empty()) return true;
    if (x_ + s.w + 1 > W) {
        x_ = 1;
        y_ += row_ + 1;
        row_ = 0;
    }
    if (y_ + s.h + 1 > H) return false;
    for (int j = 0; j < s.h; j++) std::memcpy(&pix[(size_t)(y_ + j) * W + (size_t)x_], &s.px[(size_t)j * (size_t)s.w], (size_t)s.w);
    s.g.u0 = (f32)x_ / W;
    s.g.v0 = (f32)y_ / H;
    s.g.u1 = (f32)(x_ + s.w) / W;
    s.g.v1 = (f32)(y_ + s.h) / H;
    dirty0 = tmin(dirty0, y_);
    dirty1 = tmax(dirty1, y_ + s.h);
    x_ += s.w + 1;
    row_ = tmax(row_, s.h);
    return true;
}

void putCp(std::string& s, u32 v) {  // 番号を UTF-8 で足す
    if (v < 0x80) {
        s += (char)v;
        return;
    }
    const int n = v < 0x800 ? 1 : (v < 0x10000 ? 2 : 3);
    static constexpr u32 HEAD[4] = {0, 0xc0, 0xe0, 0xf0};
    s += (char)(HEAD[n] | v >> (6 * n));
    for (int i = n - 1; i >= 0; i--) s += (char)(0x80 | (v >> (6 * i) & 0x3f));
}

const Font::Glyph& Font::glyph(u32 cp) {
    auto it = map_.find(cp);
    if (it != map_.end()) return it->second;
    if (cp != '?' && cp != ' ' && !stbtt_FindGlyphIndex(&f_->info, (int)cp)) {
        const Glyph q = glyph('?');
        return map_[cp] = q;
    }
    if (made_.size() < 256) putCp(made_, cp);
    Shape s = shape(cp);
    if (!put(s)) {  // 満杯: 足した字だけを片づけて作り直す (使う字は次のフレームで戻る)
        const f32 v = (f32)fixed_ / H;
        std::erase_if(map_, [&](const auto& e) { return e.second.w > 0 && e.second.v0 >= v; });
        std::fill(pix.begin() + (long)fixed_ * W, pix.end(), (u8)0);
        x_ = 1;
        y_ = fixed_;
        row_ = 0;
        dirty0 = tmin(dirty0, fixed_);
        dirty1 = H;
        put(s);
    }
    return map_[cp] = s.g;
}

std::vector<u8> Font::bake(std::span<const u32> cps, JobSystem& js) {
    std::vector<Shape> all(cps.size());
    js.parallelFor((int)cps.size(), 8, [&](int b, int e, int) {
        for (int i = b; i < e; i++) all[(size_t)i] = shape(cps[(size_t)i]);
    });
    std::vector<int> order(cps.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return all[(size_t)a].h > all[(size_t)b].h; });  // 高さの近い字を同じ段に
    std::vector<Baked> list;
    for (const int i : order) {
        if (!put(all[(size_t)i])) return {};
        list.push_back({cps[(size_t)i], all[(size_t)i].g});
    }
    const u32 rows = (u32)(y_ + row_ + 1);
    ByteWriter w;
    for (const u32 v : {BAKED, (u32)EM, (u32)PAD, (u32)W, rows, (u32)list.size()}) w.pod(v);
    w.raw(list.data(), list.size() * sizeof(Baked));
    const std::vector<u8> z = zpack(pix.data(), (size_t)rows * W, 9);
    w.raw(z.data(), z.size());
    return std::move(w.buf);
}

u32 nextCp(const char*& p) {
    u8 c = (u8)*p++;
    if (c < 0x80) return c;
    int n = c >= 0xf0 ? 3 : (c >= 0xe0 ? 2 : 1);
    u32 v = c & (0x3fu >> n);
    while (n-- > 0 && ((u8)*p & 0xc0) == 0x80) v = v << 6 | ((u8)*p++ & 0x3fu);
    return v;
}

void Draw2D::pushClip(Rect r) {
    vec4 c = clips_.back();
    clips_.push_back({tmax(c.x, r.x), tmax(c.y, r.y), tmin(c.z, r.x + r.w), tmin(c.w, r.y + r.h)});
}

void Draw2D::box(Rect r, Color a, Color b, const Box& x) {
    if (r.w <= 0 || r.h <= 0) return;
    prims.push_back({{r.x, r.y, r.w, r.h}, {x.radius, x.border, x.shadow, x.glass}, a.packed(), b.packed(), x.bc.packed(), 1u | (x.gloss ? 256u : 0u),
        clips_.back()});
}
f32 Draw2D::width(std::string_view s, f32 px) {
    std::string t(s);
    const char* p = t.c_str();
    f32 w = 0;
    while (*p) w += font->glyph(nextCp(p)).adv;
    return w * px;
}
f32 Draw2D::text(vec2 p, std::string_view s, f32 px, Color c, Align a, f32 maxW, Color oc, f32 ow) {
    std::string t(s);
    f32 w = width(t, px), k = maxW > 0 && w > maxW ? maxW / w : 1.f;
    w *= k;
    f32 q = px * k;
    p.y += (px - q) * .5f;
    if (a == Align::Center)
        p.x -= w * .5f;
    else if (a == Align::Right)
        p.x -= w;
    const vec4 cl = clips_.back();
    f32 x = p.x, base = p.y + font->ascent * q;
    if (p.y > cl.w || p.y + px * 1.3f < cl.y) return w;
    const char* s0 = t.c_str();
    while (*s0) {
        const Font::Glyph& g = font->glyph(nextCp(s0));
        if (g.w > 0 && x < cl.z && x + q * 1.5f > cl.x)
            prims.push_back({{x + g.ox * q, base + g.oy * q, g.w * q, g.h * q}, {g.u0, g.v0, g.u1, g.v1}, c.packed(), oc.packed(), 0,
                2u | (u32)(sat(ow) * 255.f) << 8, cl});
        x += g.adv * q;
    }
    return w;
}
f32 Draw2D::textMid(Rect r, std::string_view s, f32 px, Color c, Align a, Color oc, f32 ow) {
    f32 x = a == Align::Left ? r.x : (a == Align::Center ? r.x + r.w * .5f : r.x + r.w);
    return text({x, r.y + (r.h - px) * .5f}, s, px, c, a, r.w, oc, ow);
}
int Draw2D::textWrap(vec2 p, std::string_view s, f32 px, f32 w, Color c, f32 lh, int maxLines, bool draw) {
    std::string t(s), line;
    const char* q = t.c_str();
    f32 cur = 0;
    int n = 0;
    auto flush = [&] {
        if (n < maxLines && draw) text({p.x, p.y + (f32)n * px * lh}, line, px, c);
        n++;
        line.clear();
        cur = 0;
    };
    while (*q) {
        const char* s0 = q;
        u32 cp = nextCp(q);
        if (cp == '\n') {
            flush();
            continue;
        }
        f32 a = font->glyph(cp).adv * px;
        bool noHead = cp == 0x3001 || cp == 0x3002 || cp == 0x300d || cp == 0xff09 || cp == ')' || cp == 0x30fc || cp == 0x3063 || cp == 0x30c3;
        if (cur + a > w && !line.empty() && !noHead) flush();
        line.append(s0, (size_t)(q - s0));
        cur += a;
    }
    if (!line.empty()) flush();
    return tmin(n, maxLines);
}
void Draw2D::icon(int id, Rect r, Color c, bool gray) {
    if (id < 0 || id >= (int)icons.size()) return;
    const IconInfo& i = icons[(size_t)id];
    prims.push_back({{r.x, r.y, r.w, r.h}, {i.u0, i.v0, i.u1, i.v1}, c.packed(), 0, 0, 3u | (gray ? 256u : 0u) | (u32)i.layer << 16, clips_.back()});
}
void Draw2D::line(vec2 a, vec2 b, f32 w, Color c) { prims.push_back({{a.x, a.y, b.x, b.y}, {w, 0, 0, 0}, c.packed(), 0, 0, 6, clips_.back()}); }
void Draw2D::circle(vec2 c, f32 r, Color col) { prims.push_back({{c.x - r, c.y - r, r * 2, r * 2}, {}, col.packed(), 0, 0, 5, clips_.back()}); }
void Draw2D::arc(vec2 c, f32 r, f32 th, f32 f, Color on, Color off) {
    prims.push_back({{c.x - r, c.y - r, r * 2, r * 2}, {0, sat(f), th, 0}, on.packed(), off.packed(), 0, 4, clips_.back()});
}
void Draw2D::sym(Sym s, Rect r, Color c) { prims.push_back({{r.x, r.y, r.w, r.h}, {(f32)(int)s, 0, 0, 0}, c.packed(), 0, 0, 7, clips_.back()}); }
void Draw2D::map(Rect r, vec4 uv, f32 rad) {
    prims.push_back({{r.x, r.y, r.w, r.h}, uv, 0xffffffffu, 0, 0, 8u | (u32)clamp((int)rad, 0, 255) << 8, clips_.back()});
}
void Draw2D::sprite(Rect r, int layer, vec4 px, u32 dye, u32 team, f32 al) {
    prims.push_back({{r.x, r.y, r.w, r.h}, px, dye, team, Color(255, 255, 255).alpha(al).packed(), 9u | (u32)layer << 16, clips_.back()});
}
void Draw2D::pic(Rect r, vec4 px, f32 rad, f32 al) {
    const f32 k = 1.f / (f32)PICS;
    prims.push_back({{r.x, r.y, r.w, r.h}, {px.x * k, px.y * k, px.z * k, px.w * k}, Color(255, 255, 255).alpha(al).packed(), 0, 0,
        10u | (u32)clamp((int)rad, 0, 255) << 8, clips_.back()});
}

}  // namespace gb::render
