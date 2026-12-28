#include "game/ui/kit.h"

namespace gb::ui {
using namespace th;

namespace {
constexpr f32 SLOP = 9;  // これより動いたら、押すのではなくなぞっている (dp)
Rect meet(Rect a, Rect b) {
    const f32 x0 = tmax(a.x, b.x), y0 = tmax(a.y, b.y), x1 = tmin(a.x + a.w, b.x + b.w), y1 = tmin(a.y + a.h, b.y + b.h);
    return {x0, y0, tmax(0.f, x1 - x0), tmax(0.f, y1 - y0)};
}
Rect grow(Rect r, f32 k) { return {r.x - k, r.y - k, r.w + k * 2, r.h + k * 2}; }
f32 ease(f32 dt, f32 speed) { return 1.f - std::exp(-dt * speed); }
}  // namespace

// ------------------------------------------------------------ 1 フレーム
void Kit::begin(vec2 s, Rect sf, f32 k, f64 t, f32 step) {
    scr = s;
    safe = sf;
    dp = k;
    now = t;
    dt = tmin(step, .1f);
    d.begin(s.x, s.y);
    hits_.clear();
    open_.clear();
    taps = 0;
    for (auto& e : scrolls_) e.second.held = false;
    for (auto& q : drags_) q.on = q.on && q.id;
    std::vector<DragV> once;
    for (auto& q : drags_)
        if (q.on && q.first) once.push_back(q);
    drags_.clear();
    for (Finger& f : fingers_) {
        const vec2 m = f.p - f.q;
        f.q = f.p;
        if (dt > 0) f.v = lerp(f.v, m / dt, .45f);
        if (f.mode == 1 || f.mode == 2) {
            Scroll& c = scrolls_[f.mode == 1 ? f.sy : f.sx];
            const f32 mv = f.mode == 1 ? m.y : m.x, mx = tmax(0.f, c.size - c.view);
            const bool out = c.at < 0 || c.at > mx;
            c.at -= mv * (out ? .4f : 1.f);
            c.v = 0;
            c.goal = -1;
            c.held = true;
            c.moved = now;
        }
        if (f.mode == 3) {
            drags_.push_back({f.drag, f.p, m, true, f.pan});
            f.pan = false;
        }
        if (!f.gone && f.press && f.mode == 0 && now - f.t0 > .42)
            for (const u32 l : longs_)
                if (l == f.press) {
                    long_ = l;
                    f.gone = true;
                }
    }
    for (auto& q : once) {
        q.first = false;
        drags_.push_back(q);
    }
    longs_.clear();
    taps = (int)clicks_.size();
}
void Kit::end() {
    last_.swap(hits_);
    clicks_.clear();
    long_ = 0;
    if ((int)std::fmod(now * 3, 60.0) == 7) {
        std::erase_if(scrolls_, [&](auto& e) { return now - e.second.seen > 30; });
        std::erase_if(anims_, [&](auto& e) { return now - e.second.seen > 5; });
    }
}

// ------------------------------------------------------------ 指
bool Kit::down(int id, vec2 p) {
    std::erase_if(fingers_, [&](const Finger& f) { return f.id == id; });
    Finger f;
    f.id = id;
    f.p0 = f.p = f.q = p;
    f.t0 = now;
    bool on = false;
    for (size_t i = last_.size(); i-- > 0;) {
        const Hit& h = last_[i];
        if (!h.r.has(p)) continue;
        on = true;
        if (h.k == Wall) break;
        if (h.k == Tap && !f.press && !f.sy && !f.sx)
            f.press = h.id;
        else if ((h.k == Slide || h.k == Pan) && !f.drag) {
            f.drag = h.id;
            f.wide = h.k == Pan;
        } else if (h.k == ScrollY && !f.sy)
            f.sy = h.id;
        else if (h.k == ScrollX && !f.sx)
            f.sx = h.id;
    }
    if (!on) return false;
    for (const u32 s : {f.sy, f.sx})
        if (s) {
            Scroll& c = scrolls_[s];
            if (std::fabs(c.v) > u(90)) f.gone = true;
            c.v = 0;
            c.goal = -1;
        }  // すべっている物を止めるために触れた
    fingers_.push_back(f);
    return true;
}
bool Kit::move(int id, vec2 p) {
    for (Finger& f : fingers_)
        if (f.id == id) {
            f.p = p;
            const vec2 m = p - f.p0;
            if (f.mode || dot(m, m) < u(SLOP) * u(SLOP)) return true;
            const bool wide = std::fabs(m.x) > std::fabs(m.y);
            if (f.drag && (f.wide || wide || (!f.sy && !f.sx))) {
                f.mode = 3;
                f.pan = true;
            } else if (wide && f.sx)
                f.mode = 2;
            else if (!wide && f.sy)
                f.mode = 1;
            else if (f.sx && !f.sy)
                f.mode = 2;
            else
                f.mode = 4;
            f.gone = true;
            if (f.mode != 3) f.q = p;
            return true;
        }
    return false;
}
bool Kit::up(int id, vec2 p) {
    for (size_t i = 0; i < fingers_.size(); i++)
        if (fingers_[i].id == id) {
            Finger f = fingers_[i];
            f.p = p;
            if (!f.gone && f.press)
                clicks_.push_back(f.press);
            else if (!f.gone && f.drag && f.mode == 0 && !f.wide)
                drags_.push_back({f.drag, p, {}, true, true});
            if (f.mode == 1 || f.mode == 2) {
                Scroll& c = scrolls_[f.mode == 1 ? f.sy : f.sx];
                const f32 v = f.mode == 1 ? f.v.y : f.v.x;
                c.v = std::fabs(v) > u(40) ? -clamp(v, -u(5200), u(5200)) : 0;
            }
            fingers_.erase(fingers_.begin() + (long)i);
            return true;
        }
    return false;
}
void Kit::cancel() {
    fingers_.clear();
    clicks_.clear();
    drags_.clear();
}

Rect Kit::cut(Rect r) const { return meet(r, d.clip()); }
bool Kit::tap(u32 id, Rect r) {
    const Rect c = cut(r);
    if (c.w > 0 && c.h > 0) hits_.push_back({c, id, Tap});
    return std::find(clicks_.begin(), clicks_.end(), id) != clicks_.end();
}
bool Kit::held(u32 id) const {
    for (const Finger& f : fingers_)
        if (f.press == id && !f.gone) return true;
    return false;
}
bool Kit::longTap(u32 id) {
    longs_.push_back(id);
    return long_ == id;
}
Kit::Drag Kit::drag(u32 id, Rect r, bool any) {
    const Rect c = cut(r);
    if (c.w > 0 && c.h > 0) hits_.push_back({c, id, any ? Pan : Slide});
    Drag o;
    for (const DragV& q : drags_)
        if (q.id == id) {
            o.on = true;
            o.first |= q.first;
            o.p = q.p;
            o.d += q.d;
        }
    return o;
}

vec2 Kit::open(u32 id, Rect r, bool side) {
    Scroll& s = scrolls_[id];
    s.seen = now;
    s.view = side ? r.w : r.h;
    const f32 mx = tmax(0.f, s.size - s.view);
    if (!s.held) {
        if (s.goal >= 0) {
            const f32 to = clamp(s.goal, 0.f, mx);
            s.at += (to - s.at) * ease(dt, 13);
            s.v = 0;
            if (std::fabs(to - s.at) < .6f) {
                s.at = to;
                s.goal = -1;
            }
        } else {
            s.at += s.v * dt;
            s.v *= std::exp(-dt * 2.6f);
            if (std::fabs(s.v) < u(6))
                s.v = 0;
            else
                s.moved = now;
            if (s.at < 0 || s.at > mx) {
                const f32 to = clamp(s.at, 0.f, mx);
                s.at += (to - s.at) * ease(dt, 16);
                s.v *= std::exp(-dt * 18);
                if (std::fabs(s.at - to) < .5f) s.at = to;
            }
        }
    }
    const Rect c = cut(r);
    if (c.w > 0 && c.h > 0) hits_.push_back({c, id, side ? ScrollX : ScrollY});
    d.pushClip(r);
    open_.push_back({id, r, side});
    return side ? vec2{r.x - std::round(s.at), r.y} : vec2{r.x, r.y - std::round(s.at)};
}
void Kit::close(f32 content) {
    if (open_.empty()) return;
    const Open o = open_.back();
    open_.pop_back();
    Scroll& s = scrolls_[o.id];
    s.size = content;
    d.popClip();
    if (content <= s.view + 2) return;
    const f32 a = anim(o.id ^ 0x5c4011u, now - s.moved < .5 ? 1.f : 0.f, 8);
    if (a < .02f) return;
    const f32 k = s.view / content, at = clamp(s.at / content, 0.f, 1.f - k);
    const Color c = Color(255, 255, 255, 110).alpha(a);  // すべらせている間だけ出る印
    if (o.side)
        d.rect({o.r.x + at * o.r.w, o.r.y + o.r.h - u(3), k * o.r.w, u(2.5f)}, c, u(1.3f));
    else
        d.rect({o.r.x + o.r.w - u(4), o.r.y + at * o.r.h, u(2.5f), k * o.r.h}, c, u(1.3f));
}

f32 Kit::anim(u32 id, f32 to, f32 speed, f32 from) {
    auto it = anims_.find(id);
    if (it == anims_.end()) {
        anims_[id] = {from > -1e8f ? from : to, now};
        return from > -1e8f ? from : to;
    }
    Anim& a = it->second;
    if (now - a.seen > .5 && from > -1e8f) a.v = from;
    a.seen = now;
    a.v += (to - a.v) * ease(dt, calm ? 40 : speed);
    if (std::fabs(to - a.v) < .0015f * tmax(1.f, std::fabs(to))) a.v = to;
    return a.v;
}

// ------------------------------------------------------------ 描く
void Kit::glass(Rect r, f32 rad, Color c, f32 shadow) {
    Draw2D::Box b;
    b.radius = u(rad);
    b.border = tmax(1.f, u(.6f));
    b.bc = EDGE;
    b.shadow = u(shadow);
    b.glass = 1;
    b.gloss = true;
    d.box(r, c, mix(c, Color(4, 6, 16, c.a), .35f), b);
}
void Kit::card(Rect r, f32 rad, Color c, Color edge) {
    Draw2D::Box b;
    b.radius = u(rad);
    if (edge.a) {
        b.border = tmax(1.f, u(1));
        b.bc = edge;
    }
    d.box(r, c, c, b);
}
void Kit::art(int id, Rect r, u32 dye, int team, f32 a, bool flip) {
    const art::SpriteDef* s = sprite && id >= 0 ? sprite(id) : nullptr;
    if (!s || !s->w || !s->h) return;
    const f32 k = tmin(r.w / (f32)s->w, r.h / (f32)s->h);
    const Rect o{r.x + (r.w - (f32)s->w * k) * .5f, r.y + (r.h - (f32)s->h * k) * .5f, (f32)s->w * k, (f32)s->h * k};
    vec4 px{(f32)s->x, (f32)s->y, (f32)(s->x + s->w), (f32)(s->y + s->h)};
    if (flip) std::swap(px.x, px.z);
    d.sprite(o, s->layer, px, dye, (u32)team, a);
}
void Kit::icon(std::string_view n, Rect r, Color c, bool gray) {
    if (n.rfind("s:", 0) == 0)
        art(std::atoi(std::string(n.substr(2)).c_str()), r, 0x22222222u, 0, (f32)c.a / 255.f);
    else if (n.rfind("f:", 0) == 0) {
        u32 a = 0, b = 0;
        int k = 0;
        if (std::sscanf(std::string(n).c_str(), "f:%x:%x:%d", &a, &b, &k) == 3) flag(r, a, b, k, (f32)c.a / 255.f);
    } else
        d.icon(n, r, c, gray);
}
void Kit::flag(Rect q, u32 a0, u32 a1, int design, f32 al) {  // 旗ざおと布。柄は 12 種
    const f32 k = tmin(q.w, q.h) / 24.f;
    q = {q.x + (q.w - 24 * k) * .5f, q.y + (q.h - 24 * k) * .5f, 24 * k, 24 * k};
    const Color c0 = Color(a0).alpha(al), c1 = Color(a1).alpha(al), W = Color(255, 255, 255).alpha(al);
    const Rect f{q.x + 4 * k, q.y + 3 * k, 18.6f * k, 13.2f * k};
    d.rect({q.x + 2 * k, q.y + 2 * k, 2 * k, 21 * k}, Color(214, 178, 104).alpha(al), k);
    d.circle({q.x + 3 * k, q.y + 2 * k}, 1.9f * k, Color(255, 232, 158).alpha(al));
    Draw2D::Box b;
    b.radius = 1.3f * k;
    b.shadow = 1.5f * k;
    d.box(f, mix(c0, W, .14f), c0, b);
    auto R = [&](f32 x, f32 y, f32 w, f32 h, Color c) { d.rect({f.x + x * f.w, f.y + y * f.h, w * f.w, h * f.h}, c, tmin(w * f.w, h * f.h) * .08f); };
    auto star = [&](f32 x, f32 y, f32 s, Color c) {
        d.sym(Sym::Star, {f.x + x * f.w - s * f.h * .5f, f.y + y * f.h - s * f.h * .5f, s * f.h, s * f.h}, c);
    };
    auto dot = [&](f32 x, f32 y, f32 s, Color c) { d.circle({f.x + x * f.w, f.y + y * f.h}, s * f.h, c); };
    switch (((design % 12) + 12) % 12) {
        case 0: R(0, .5f, 1, .5f, c1); break;    // 上下
        case 1: R(.34f, 0, .32f, 1, c1); break;  // たて三つ
        case 2:
            R(0, .33f, 1, .34f, c1);
            star(.5f, .5f, .34f, c0);
            break;  // 横の帯と星
        case 3:
            R(.26f, 0, .15f, 1, c1);
            R(0, .4f, 1, .2f, c1);
            break;                                // 十字
        case 4: dot(.5f, .5f, .30f, c1); break;   // 日の丸
        case 5: star(.5f, .5f, .74f, c1); break;  // 星
        case 6:
            R(0, 0, .34f, 1, c1);
            star(.67f, .5f, .5f, c1);
            break;                                                                                                        // さお側の帯と星
        case 7: d.line({f.x + f.w * .1f, f.y + f.h * .86f}, {f.x + f.w * .9f, f.y + f.h * .14f}, f.h * .24f, c1); break;  // ななめ
        case 8:
            for (int i = 0; i < 3; i++) R(0, .12f + .3f * (f32)i, 1, .14f, c1);
            break;  // しま
        case 9:
            d.arc({f.x + f.w * .5f, f.y + f.h * .5f}, f.h * .34f, f.h * .12f, 1, c1, c1);
            dot(.5f, .5f, .12f, c1);
            break;  // 輪
        case 10:
            R(0, 0, 1, .2f, c1);
            R(0, .8f, 1, .2f, c1);
            dot(.5f, .5f, .17f, c1);
            break;  // 上下のふち
        default:
            R(0, 0, .44f, .54f, c1);
            star(.22f, .27f, .36f, c0);
            break;  // 左上の四角
    }
    R(.26f, 0, .16f, 1, Color(255, 255, 255, 34).alpha(al * .13f));
    R(.6f, 0, .18f, 1, Color(0, 0, 0).alpha(al * .13f));  // 布のゆれ
}
void Kit::look(Rect r, const Look& l, f32 a) {
    if (l.kind == Look::None) return;
    if (l.gray) a *= .42f;
    if (l.kind == Look::Spr) {
        art(l.spr, r, l.dye, l.team, a);
        return;
    }
    if (!sprite) return;
    const int race = tmin<int>(l.race, art::RACES - 1), sex = l.sex & 1;
    const art::Pose p = art::poseOf(race, sex, l.child, 0, 0);
    const f32 tall = art::bodyShape(race, sex, false).h, s = r.h / (tmin(tall, 1.12f) * (l.child ? 1.12f : 1.34f)), cx = r.x + r.w * .5f,
              by = r.y + r.h * .97f;
    auto put = [&](int id, vec3 at, f32 k = 1) {
        const art::SpriteDef* q = sprite(id);
        if (!q || !q->w) return;
        const f32 g = s / (f32)q->ppt * k;
        d.sprite({cx + at.x * s + (f32)q->ox * g, by - (at.y + at.z) * s - (f32)(q->oy + q->h) * g, (f32)q->w * g, (f32)q->h * g}, q->layer,
            {(f32)q->x, (f32)q->y, (f32)(q->x + q->w), (f32)(q->y + q->h)}, l.dye, l.team, a);
    };
    int hair = l.hair;
    if (l.hat != 255 && (hair == 3 || hair == 13 || hair == 14 || hair == 16)) hair = 1;
    const f32 hk = l.child ? .9f : 1.f;
    if (l.back != 255) put(art::sprBack(l.back, 0), p.chest);
    put(art::sprBody(race, sex, tmin<int>(l.outfit, art::OUTFITS - 1), 0, 0), {});
    put(art::sprHair(race, hair, 0), p.head, hk);
    if (l.beard != 255) put(art::sprHair(race, l.beard, 0), p.head, hk);
    if (l.hat != 255) put(art::sprHat(race, l.hat, 0), p.head, hk);
    if (l.held != 255) put(art::sprHeld(l.held, 0, 0), p.handR);
}
void Kit::bar(Rect r, f32 v, Color c, Color back) {
    const f32 rad = r.h * .5f;
    d.rect(r, back, rad);
    const f32 w = tmax(0.f, sat(v)) * r.w;
    if (w > .5f) {
        Draw2D::Box b;
        b.radius = rad;
        d.box({r.x, r.y, tmax(w, tmin(r.h, r.w * .02f + r.h)), r.h}, mix(c, Color(255, 255, 255, c.a), .22f), c, b);
    }
}

// ------------------------------------------------------------ 組み立てた部品
bool Kit::button(u32 id, Rect r, std::string_view s, std::string_view ic, Btn kind, bool on, bool can, f32 sp) {
    const bool hit = tap(id, r) && can;
    const f32 pr = anim(id ^ 0x71u, held(id) && can ? 1.f : 0.f, 26);
    r = r.inset(u(1.6f) * pr);
    Color a = CARD2, b = CARD, t = INK, e = EDGE;
    if (kind == Btn::Gold) {
        a = Color(0xffdf8e);
        b = Color(0xf0ae44);
        t = DARK;
        e = Color(255, 246, 214, 160);
    } else if (kind == Btn::Cyan) {
        a = Color(0x7fdcfa);
        b = Color(0x3a9fd8);
        t = DARK;
        e = Color(224, 248, 255, 150);
    } else if (kind == Btn::Red) {
        a = Color(0xf0766e);
        b = Color(0xb8403e);
        e = Color(255, 220, 216, 120);
    } else if (kind == Btn::Ghost) {
        a = b = Color(255, 255, 255, 0);
        e = Color(255, 255, 255, 0);
    }
    if (on) {
        a = GOLD.alpha(.34f);
        b = GOLD.alpha(.18f);
        e = GOLD.alpha(.85f);
    }
    a = mix(a, Color(255, 255, 255, tmin(255, a.a + 40)), pr * .3f);
    const f32 al = can ? 1.f : .4f;
    Draw2D::Box q;
    q.radius = tmin(r.h * .5f, u(13));
    q.border = e.a ? tmax(1.f, u(.8f)) : 0;
    q.bc = e.alpha(al);
    d.box(r, a.alpha(al), b.alpha(al), q);
    const bool has = !ic.empty() && hasIcon(ic);
    const f32 is = tmin(r.h - u(8), u(22)), tw = s.empty() ? 0 : tmin(d.width(s, u(sp)), r.w - u(12) - (has ? is + u(5) : 0)),
              w = tw + (has ? is + (s.empty() ? 0 : u(5)) : 0);
    f32 x = r.x + (r.w - w) * .5f;
    if (has) {
        icon(ic, {x, r.y + (r.h - is) * .5f, is, is}, Color(255, 255, 255).alpha(al));
        x += is + u(5);
    }
    if (!s.empty()) d.text({x, r.y + (r.h - u(sp) * 1.0f) * .5f - u(.5f)}, s, u(sp), t.alpha(al), Align::Left, tw + 1);
    return hit;
}
bool Kit::round(u32 id, Rect r, Sym s, Color c, bool back) {
    const bool hit = tap(id, grow(r, u(4)));
    const f32 pr = anim(id ^ 0x72u, held(id) ? 1.f : 0.f, 26);
    if (back || pr > .01f) d.rect(r, Color(255, 255, 255, (int)((back ? 24.f : 0.f) + 40.f * pr)), r.h * .5f);
    const f32 k = r.h * .30f;
    d.sym(s, r.inset(k), c);
    return hit;
}
bool Kit::roundIcon(u32 id, Rect r, std::string_view ic, bool on) {
    const bool hit = tap(id, grow(r, u(3)));
    const f32 pr = anim(id ^ 0x73u, held(id) ? 1.f : 0.f, 26);
    glass(r, r.h * .5f / dp, on ? Color(92, 74, 30, 205) : GLASS, 8);
    icon(ic, r.inset(r.h * (.17f + .03f * pr)));
    return hit;
}
bool Kit::toggle(u32 id, Rect r, bool v) {
    const bool hit = tap(id, grow(r, u(8)));
    const f32 t = anim(id ^ 0x74u, v ? 1.f : 0.f, 18), rad = r.h * .5f;
    Draw2D::Box b;
    b.radius = rad;
    b.border = tmax(1.f, u(.8f));
    b.bc = mix(EDGE, CYAN, t);
    d.box(r, mix(Color(255, 255, 255, 22), Color(70, 170, 214, 255), t), mix(Color(255, 255, 255, 16), Color(48, 132, 184, 255), t), b);
    d.circle({r.x + rad + (r.w - r.h) * t, r.y + rad}, rad - u(3), mix(Color(196, 206, 228), Color(255, 255, 255), t));
    return hit;
}
bool Kit::slider(u32 id, Rect r, f32& v, f32 lo, f32 hi, Color c, f32 step) {
    const Drag g = drag(id, r);
    const f32 pad = u(11);
    const Rect t{r.x + pad, r.y + r.h * .5f - u(3), r.w - 2 * pad, u(6)};
    bool ch = false;
    if (g.on) {
        f32 q = lo + (hi - lo) * sat((g.p.x - t.x) / tmax(1.f, t.w));
        if (step > 0) q = lo + std::round((q - lo) / step) * step;
        q = clamp(q, lo, hi);
        if (q != v) {
            v = q;
            ch = true;
        }
    }
    const f32 k = hi > lo ? sat((v - lo) / (hi - lo)) : 0, on = anim(id ^ 0x75u, g.on ? 1.f : 0.f, 20);
    bar(t, k, c);
    const vec2 at{t.x + t.w * k, t.y + t.h * .5f};
    if (on > .01f) d.circle(at, u(10 + 6 * on), c.alpha(.25f * on));
    d.circle(at, u(9), Color(255, 255, 255));
    d.circle(at, u(5), c);
    return ch;
}
int Kit::segment(u32 id, Rect r, const std::vector<std::string>& n, int sel, f32 sp) {
    if (n.empty()) return -1;
    Draw2D::Box b;
    b.radius = u(11);
    b.border = tmax(1.f, u(.6f));
    b.bc = EDGE;
    d.box(r, Color(0, 0, 0, 60), Color(0, 0, 0, 40), b);
    const f32 w = r.w / (f32)n.size();
    int out = -1;
    if (sel >= 0) {
        const f32 x = anim(id ^ 0x76u, (f32)sel, 18);
        Draw2D::Box q;
        q.radius = u(9);
        q.border = tmax(1.f, u(.8f));
        q.bc = GOLD.alpha(.8f);
        d.box(Rect{r.x + x * w, r.y, w, r.h}.inset(u(2.5f)), GOLD.alpha(.34f), GOLD.alpha(.18f), q);
    }
    for (size_t i = 0; i < n.size(); i++) {
        const Rect c{r.x + w * (f32)i, r.y, w, r.h};
        if (tap(id + (u32)i * 131u + 1u, c)) out = (int)i;
        mid(c.inset(u(4), 0), n[i], sp, (int)i == sel ? INK : SUB);
    }
    return out;
}
bool Kit::chip(u32 id, Rect r, std::string_view s, std::string_view ic, u32 col, bool on, f32 sp, bool can) {
    const bool hit = id && tap(id, r) && can;
    const f32 pr = id ? anim(id ^ 0x77u, held(id) ? 1.f : 0.f, 26) : 0;
    const Color base = col ? Color(col) : Color(255, 255, 255);
    Draw2D::Box b;
    b.radius = r.h * .5f;
    b.border = tmax(1.f, u(on ? 1.2f : .8f));
    b.bc = on ? GOLD : (col ? base.alpha(.55f) : EDGE);
    const Color f = on ? GOLD.alpha(.30f) : base.alpha(col ? .17f : .07f);
    d.box(r, mix(f, Color(255, 255, 255, 90), pr * .5f), f, b);
    f32 x = r.x + u(10);
    const f32 al = can ? 1.f : .45f;
    if (!ic.empty() && hasIcon(ic)) {
        const f32 is = r.h - u(8);
        icon(ic, {x - u(3), r.y + u(4), is, is}, Color(255, 255, 255).alpha(al));
        x += is + u(1);
    }
    d.text({x, r.y + (r.h - u(sp)) * .5f - u(.5f)}, s, u(sp),
        (on ? Color(255, 236, 190) : (col ? mix(base, Color(255, 255, 255), .45f) : INK)).alpha(al), Align::Left, r.x + r.w - x - u(6));
    return hit;
}

}  // namespace gb::ui
