#include "game/ui/docview.h"

namespace gb::ui {
using namespace th;

std::string shortNum(f64 v) {
    if (std::fabs(v) >= 1e8) return fmt("%.1f億", v / 1e8);
    if (std::fabs(v) >= 1e5) return fmt("%.0f万", v / 1e4);
    if (std::fabs(v) >= 1e4) return fmt("%.1f万", v / 1e4);
    if (std::fabs(v) < 10 && std::fabs(v - std::round(v)) > .01) return fmt("%.1f", v);
    std::string s = fmt("%.0f", v);
    for (int i = (int)s.size() - 3; i > (s[0] == '-' ? 1 : 0); i -= 3) s.insert((size_t)i, ",");
    return s;
}

void DocView::draw(Kit& k, const std::shared_ptr<const Doc>& d, Rect body, Hit& out, u32 slot) {
    if (!d) return;
    const PageReq& q = d->req;
    const u32 id = key("doc", (i64)q.kind << 40 ^ (i64)q.a << 20 ^ (i64)q.b, (i64)q.tab << 8 ^ slot ^ ((i64)q.c << 20));
    const f32 pad = k.u(14), w = body.w - pad * 2;
    bodyH_ = body.h;
    if (d != last_ || w != lastW_) {
        last_ = d;
        lastW_ = w;
        h_.assign(d->blocks.size(), -1.f);
    }
    const vec2 at = k.open(id, body);
    f32 y = at.y + k.u(6);
    const f32 y0 = y;
    for (size_t i = 0; i < d->blocks.size(); i++) {
        const Block& b = d->blocks[i];
        const u32 bid = key("b", id, (i64)i);
        if (h_[i] < 0) {
            Hit none;
            h_[i] = block(k, b, bid, {body.x + pad, y}, w, false, none);
        }
        if (k.shown(y - k.u(20), y + h_[i] + k.u(20))) block(k, b, bid, {body.x + pad, y}, w, true, out);
        y += h_[i];
    }
    k.close(y - y0 + k.u(26));
}

f32 DocView::chips(Kit& k, const std::vector<Chip>& v, u32 id, vec2 p, f32 w, bool draw, Hit& out, bool tight) {
    const f32 h = k.u(tight ? 26.f : 32.f), gap = k.u(6), sp = tight ? 11.f : 12.5f;
    f32 x = 0, y = 0;
    for (size_t i = 0; i < v.size(); i++) {
        const Chip& c = v[i];
        const f32 cw = tmin(w, k.chipW(c.text, !c.icon.empty() && k.hasIcon(c.icon), sp));
        if (x > 0 && x + cw > w) {
            x = 0;
            y += h + gap;
        }
        if (draw) {
            const u32 cid = key("chip", id, (i64)i);
            const Rect r{p.x + x, p.y + y, cw, h};
            const bool act = c.act.go != Go::None;
            if (k.chip(act || !c.sub.empty() ? cid : 0, r, c.text, c.icon, c.col, c.on, sp) && act) press(out, c.act);
            if (!c.sub.empty() && k.longTap(cid)) {
                out.kind = Hit::Tip;
                out.tip = c.text + "\n" + c.sub;
                out.at = r.center();
            }
        }
        x += cw + gap;
    }
    return v.empty() ? 0 : y + h;
}

f32 DocView::block(Kit& k, const Block& b, u32 id, vec2 p, f32 w, bool draw, Hit& out) {
    auto u = [&](f32 v) { return k.u(v); };
    const bool act = b.act.go != Go::None;
    Draw2D& d = k.d;
    const Color ink = b.col ? mix(Color(b.col), INK, .25f) : INK;
    auto picture = [&](Rect r) {
        if (b.look.kind != Look::None)
            k.look(r, b.look);
        else if (!b.icon.empty())
            k.icon(b.icon, r);
    };
    auto tapped = [&](Rect r, f32 rad) {
        if (!act) return;
        if (k.tap(id, r)) press(out, b.act);
        const f32 pr = k.anim(id ^ 0x9e1u, k.held(id) ? 1.f : 0.f, 26);
        if (pr > .01f) d.rect(r, Color(255, 255, 255, (int)(26 * pr)), u(rad));
    };
    switch (b.k) {
        case Bk::Head: {
            const f32 fr = u(78), tx = p.x + fr + u(12), tw = w - fr - u(12);
            const f32 ch = b.chips.empty() ? 0 : chips(k, b.chips, id, {tx, p.y + u(52)}, tw, false, out, true);
            const f32 h = tmax(fr, u(52) + ch);
            if (draw) {
                const Rect r{p.x, p.y, fr, fr};
                const Color base = b.col ? Color(b.col) : Color(86, 112, 168);
                Draw2D::Box q;
                q.radius = u(16);
                q.border = u(1.2f);
                q.bc = mix(base, Color(255, 255, 255), .35f).alpha(.8f);
                d.box(r, mix(base, Color(255, 255, 255), .16f).alpha(.85f), mix(base, Color(8, 12, 26), .55f).alpha(.9f), q);
                picture(r.inset(b.look.kind == Look::Man ? u(4) : u(11)));
                k.text({tx, p.y + u(2)}, b.text, 20, INK, Align::Left, tw);
                k.text({tx, p.y + u(29)}, b.sub, 12, SUB, Align::Left, tw);
                chips(k, b.chips, id, {tx, p.y + u(52)}, tw, true, out, true);
            }
            return h + u(12);
        }
        case Bk::Title: {
            if (draw) {
                const f32 y = p.y + u(12);
                f32 x = p.x;
                if (k.hasIcon(b.icon)) {
                    k.icon(b.icon, {x, y, u(20), u(20)});
                    x += u(26);
                }
                const f32 tw = k.text({x, y + u(3)}, b.text, 14, Color(255, 228, 164), Align::Left, w * .7f);
                f32 x1 = p.x + w;
                if (act) {
                    d.sym(Sym::Right, {x1 - u(14), y + u(3), u(14), u(14)}, SUB);
                    x1 -= u(18);
                }
                if (!b.val.empty()) x1 -= k.text({x1, y + u(4)}, b.val, 12, SUB, Align::Right) + u(8);
                x += tw + u(10);
                if (x1 > x) d.rect({x, y + u(10), x1 - x, tmax(1.f, u(.7f))}, Color(255, 228, 164, 56));
                tapped({p.x, p.y + u(6), w, u(32)}, 8);
            }
            return u(40);
        }
        case Bk::Text: {
            const bool box = !b.icon.empty();
            const f32 tw = box ? w - u(48) : w, h = k.wrap({}, b.text, b.v == 1 ? 12 : 13, tw, INK, 99, false);
            if (draw) {
                if (box) {
                    const Color c = b.col ? Color(b.col) : CYAN;
                    k.card({p.x, p.y, w, h + u(16)}, 11, c.alpha(.13f), c.alpha(.4f));
                    k.icon(b.icon, {p.x + u(9), p.y + (h + u(16) - u(24)) * .5f, u(24), u(24)});
                    k.wrap({p.x + u(40), p.y + u(9)}, b.text, 13, tw, INK);
                } else
                    k.wrap({p.x, p.y + u(2)}, b.text, b.v == 1 ? 12 : 13, tw, b.v == 1 ? FAINT : (b.col ? ink : INK));
            }
            return h + (box ? u(24) : u(10));
        }
        case Bk::Row: {
            const f32 h = u(36);
            if (draw) {
                f32 x = p.x;
                const f32 cy = p.y + h * .5f;
                if (k.hasIcon(b.icon)) {
                    k.icon(b.icon, {x + u(1), cy - u(11), u(22), u(22)});
                    x += u(31);
                }
                f32 x1 = p.x + w - u(2);
                if (act) {
                    d.sym(Sym::Right, {x1 - u(13), cy - u(6.5f), u(13), u(13)}, FAINT);
                    x1 -= u(18);
                }
                const f32 nw = tmin(k.fit(b.text, 13), (x1 - x) * .62f);
                k.mid({x, p.y, nw + 1, h}, b.text, 13, SUB, Align::Left);
                k.mid({x + nw + u(10), p.y, x1 - x - nw - u(10), h}, b.val, 14, b.col ? ink : INK, Align::Right);
                d.rect({p.x, p.y + h - 1, w, 1}, Color(255, 255, 255, 14));
                tapped({p.x - u(4), p.y, w + u(8), h}, 9);
            }
            return h;
        }
        case Bk::Bar: {
            const bool ic = k.hasIcon(b.icon);
            const f32 h = u(34), x = p.x + (ic ? u(31) : 0), bw = p.x + w - x;
            if (draw) {
                if (ic) k.icon(b.icon, {p.x + u(1), p.y + u(5), u(22), u(22)});
                const f32 vw = b.val.empty() ? 0 : k.text({p.x + w, p.y + u(5)}, b.val, 12, INK, Align::Right, bw * .6f);
                k.text({x, p.y + u(5)}, b.text, 12.5f, SUB, Align::Left, bw - vw - u(8));
                k.bar({x, p.y + u(22), bw, u(6)}, b.v, b.col ? Color(b.col) : CYAN);
                tapped({p.x - u(4), p.y, w + u(8), h}, 9);
            }
            return h + u(3);
        }
        case Bk::Chips: return chips(k, b.chips, id, p, w, draw, out) + u(10);
        case Bk::Item: {
            const bool pic = b.look.kind != Look::None || k.hasIcon(b.icon);
            const f32 is = u(42), tx = p.x + u(8) + (pic ? is + u(10) : u(4)), vw = b.val.empty() ? 0 : tmin(k.fit(b.val, 13), w * .34f),
                      tw = p.x + w - u(10) - tx - vw - (vw > 0 ? u(8) : 0) - (act ? u(16) : 0),
                      sh = b.sub.empty() ? 0 : k.wrap({}, b.sub, 11.5f, tw, SUB, 3, false),
                      th = k.fit(b.text, 14) > tw * 1.08f ? k.wrap({}, b.text, 13.5f, tw, INK, 3, false) : u(18),
                      h = tmax(u(pic ? 54.f : 38.f), u(9) + th + sh + u(9)) + (b.v >= 0 ? u(8) : 0);  // 長い題は、縮めずに折り返す
            if (draw) {
                const Rect r{p.x, p.y, w, h};
                const Color c = b.col ? Color(b.col) : Color(255, 255, 255);
                k.card(r, 12, b.col ? c.alpha(.10f) : CARD, b.col ? c.alpha(.30f) : Color(0, 0, 0, 0));
                tapped(r, 12);
                if (pic) {
                    const Rect f{p.x + u(8), p.y + (h - (b.v >= 0 ? u(6) : 0) - is) * .5f, is, is};
                    if (b.look.kind != Look::None) {
                        k.card(f, 10, Color(0, 0, 0, 64));
                        k.look(f.inset(u(2)), b.look);
                    } else if (b.icon.rfind("beast_", 0) == 0) {
                        k.card(f, 10, Color(0, 0, 0, 64));
                        k.d.icon(b.icon, f.inset(u(1)), Color(255, 255, 255, b.look.gray ? 150 : 255), b.look.gray);
                    } else
                        k.icon(b.icon, f.inset(u(5)));
                }
                const bool two = th > u(18.5f);
                const f32 ty = b.sub.empty() ? p.y + (h - (b.v >= 0 ? u(8) : 0) - (two ? th : u(14))) * .5f : p.y + u(9);
                if (two)
                    k.wrap({tx, ty}, b.text, 13.5f, tw, INK, 3);
                else
                    k.text({tx, ty}, b.text, 14, INK, Align::Left, tw);
                if (!b.sub.empty()) k.wrap({tx, p.y + u(10) + th}, b.sub, 11.5f, tw, SUB, 3);
                f32 x1 = p.x + w - u(10);
                if (act) {
                    d.sym(Sym::Right, {x1 - u(12), p.y + (h - u(12)) * .5f, u(12), u(12)}, FAINT);
                    x1 -= u(17);
                }
                if (vw > 0) k.mid({x1 - vw, p.y, vw, h - (b.v >= 0 ? u(6) : 0)}, b.val, 13, b.col ? ink : INK, Align::Right);
                if (b.v >= 0) {
                    const Color bc = b.w == 1 ? GREEN : (b.w == 2 ? GOLD : (b.w == 3 ? RED : (b.w == 9 ? VIO : (b.col ? Color(b.col) : CYAN))));
                    k.bar({tx, p.y + h - u(11), p.x + w - u(10) - tx, u(4)}, b.v, bc);
                }
            }
            return h + u(6);
        }
        case Bk::Buttons: {
            const int n = (int)b.chips.size();
            if (!n) return 0;
            const bool tile = n > 3;
            const int per = tile ? (w > u(520) ? tmin(n, 8) : 4) : n;
            const f32 g = u(7), bw = (w - g * (f32)(per - 1)) / (f32)per, bh = tile ? u(58) : u(42);
            const int rows = (n + per - 1) / per;
            if (draw)
                for (int i = 0; i < n; i++) {
                    const Chip& c = b.chips[(size_t)i];
                    const Rect r{p.x + (f32)(i % per) * (bw + g), p.y + (f32)(i / per) * (bh + g), bw, bh};
                    const u32 cid = key("btn", id, i);
                    const bool can = c.act.go != Go::None;
                    if (!tile) {
                        if (k.button(cid, r, c.text, c.icon, c.col ? Btn::Gold : Btn::Plain, c.on, can)) press(out, c.act);
                        continue;
                    }
                    if (k.tap(cid, r) && can) press(out, c.act);
                    const f32 pr = k.anim(cid ^ 0x31u, k.held(cid) ? 1.f : 0.f, 26);
                    const Rect q = r.inset(u(1.5f) * pr);
                    k.card(q, 13, c.on ? GOLD.alpha(.26f) : mix(CARD2, Color(255, 255, 255, 70), pr * .6f), c.on ? GOLD.alpha(.8f) : EDGE);
                    k.icon(c.icon, {q.x + (q.w - u(26)) * .5f, q.y + u(7), u(26), u(26)}, Color(255, 255, 255).alpha(can ? 1.f : .4f));
                    k.mid({q.x + u(3), q.y + u(35), q.w - u(6), u(16)}, c.text, 11, c.on ? Color(255, 236, 190) : INK);
                }
            return (f32)rows * (bh + g) + u(5);
        }
        case Bk::Tabs: {
            f32 sum = 0;
            for (const Chip& c : b.chips) sum += tmax(u(54), k.fit(c.text, 13) + u(22));
            const f32 h = u(38);
            if (draw) {
                const Rect r{p.x, p.y, w, h - u(2)};
                Draw2D::Box q;
                q.radius = u(11);
                q.border = tmax(1.f, u(.6f));
                q.bc = EDGE;
                d.box(r, Color(0, 0, 0, 62), Color(0, 0, 0, 42), q);
                const bool side = sum > w;
                vec2 at{r.x, r.y};
                if (side) at = k.open(id, r, true);
                f32 x = at.x;
                const f32 grow = side ? 0 : (w - sum) / (f32)tmax<size_t>(1, b.chips.size());
                for (size_t i = 0; i < b.chips.size(); i++) {
                    const Chip& c = b.chips[i];
                    const f32 cw = tmax(u(54), k.fit(c.text, 13) + u(22)) + grow;
                    const Rect t{x, r.y, cw, r.h};
                    if (c.on) {
                        Draw2D::Box s;
                        s.radius = u(9);
                        s.border = tmax(1.f, u(.8f));
                        s.bc = GOLD.alpha(.8f);
                        d.box(t.inset(u(2.5f)), GOLD.alpha(.34f), GOLD.alpha(.18f), s);
                    }
                    if (k.tap(key("tab", id, (i64)i), t)) press(out, c.act);
                    k.mid(t, c.text, 13, c.on ? INK : SUB);
                    x += cw;
                }
                if (side) k.close(sum);
            }
            return h + u(8);
        }
        case Bk::Choice: {
            const f32 th1 = k.wrap({}, b.text, 14, w - u(24), INK, 2, false),
                      sh = b.sub.empty() ? 0 : k.wrap({}, b.sub, 11.5f, w - u(24), SUB, 4, false),
                      ch = chips(k, b.chips, id, {}, w - u(24), false, out), h = u(10) + th1 + sh + u(4) + ch + u(10);
            if (draw) {
                k.card({p.x, p.y, w, h}, 13);
                k.wrap({p.x + u(12), p.y + u(10)}, b.text, 14, w - u(24), INK, 2);
                if (sh > 0) k.wrap({p.x + u(12), p.y + u(10) + th1}, b.sub, 11.5f, w - u(24), SUB, 4);
                chips(k, b.chips, id, {p.x + u(12), p.y + u(10) + th1 + sh + u(4)}, w - u(24), true, out);
            }
            return h + u(8);
        }
        case Bk::Grid: {
            const bool big = b.w == 1;
            const int per = tmax(big ? 2 : 4, (int)(w / u(big ? 176.f : 76.f))), n = (int)b.chips.size();
            const f32 g = u(7), cw = (w - g * (f32)(per - 1)) / (f32)per, ch = big ? u(76) : u(78);
            const int rows = (n + per - 1) / per;
            if (draw)
                for (int i = 0; i < n; i++) {
                    const Chip& c = b.chips[(size_t)i];
                    const Rect r{p.x + (f32)(i % per) * (cw + g), p.y + (f32)(i / per) * (ch + g), cw, ch};
                    if (!k.shown(r.y, r.y + r.h)) continue;
                    const u32 cid = key("cell", id, i);
                    if (k.tap(cid, r)) press(out, c.act);
                    if (!c.sub.empty() && k.longTap(cid)) {
                        out.kind = Hit::Tip;
                        out.tip = c.text + "\n" + c.sub;
                        out.at = r.center();
                    }
                    const f32 pr = k.anim(cid ^ 0x32u, k.held(cid) ? 1.f : 0.f, 26);
                    const Rect q = r.inset(u(1.5f) * pr);
                    const Color cc = c.col ? Color(c.col) : Color(255, 255, 255);
                    k.card(q, 13, c.on ? GOLD.alpha(.24f) : (c.col ? cc.alpha(.13f) : CARD),
                        c.on ? GOLD.alpha(.9f) : (c.col ? cc.alpha(.4f) : EDGE.alpha(.7f)));
                    if (big) {
                        k.icon(c.icon, {q.x + u(9), q.y + u(9), u(30), u(30)});
                        k.mid({q.x + u(45), q.y + u(9), q.w - u(52), u(30)}, c.text, 13, INK, Align::Left);
                        k.wrap({q.x + u(10), q.y + u(43)}, c.sub, 10.5f, q.w - u(18), SUB, 2);
                    } else {
                        k.icon(c.icon, {q.x + (q.w - u(40)) * .5f, q.y + u(8), u(40), u(40)});
                        k.mid({q.x + u(4), q.y + u(53), q.w - u(8), u(18)}, c.text, 10.5f, c.on ? Color(255, 236, 190) : INK);
                    }
                    if (c.on) {
                        d.circle({q.x + q.w - u(12), q.y + u(12)}, u(8), GOLD);
                        d.sym(Sym::Check, {q.x + q.w - u(17), q.y + u(7), u(10), u(10)}, DARK);
                    }
                }
            return (f32)rows * (ch + g) + u(6);
        }
        case Bk::Graph: return b.sub == "pyramid" ? pyramid(k, b, p, w, draw) : graph(k, b, id, p, w, draw);
        case Bk::Tree: return tree(k, b, id, p, w, draw, out);
        case Bk::Quote: {
            const bool ic = k.hasIcon(b.icon);
            const f32 x = ic ? u(46) : u(14), th1 = k.wrap({}, b.text, 14, w - x - u(12), INK, 8, false), h = th1 + (b.sub.empty() ? u(20) : u(37));
            if (draw) {
                const Rect r{p.x, p.y, w, h};
                Draw2D::Box q;
                q.radius = u(14);
                q.border = tmax(1.f, u(.8f));
                q.bc = CYAN.alpha(.40f);
                d.box(r, CYAN.alpha(.17f), CYAN.alpha(.07f), q);
                tapped(r, 14);
                if (ic) k.icon(b.icon, {p.x + u(9), p.y + (h - u(30)) * .5f, u(30), u(30)});
                f32 y = p.y + u(9);
                if (!b.sub.empty()) {
                    k.text({p.x + x, y}, b.sub, 11, CYAN);
                    y += u(17);
                }
                k.wrap({p.x + x, y}, b.text, 14, w - x - u(12), INK, 8);
            }
            return h + u(10);
        }
        case Bk::Search: {
            const f32 h = u(40);
            if (draw) {
                const Rect r{p.x, p.y, w, h};
                Draw2D::Box q;
                q.radius = h * .5f;
                q.border = tmax(1.f, u(.8f));
                q.bc = EDGE;
                d.box(r, Color(0, 0, 0, 80), Color(0, 0, 0, 60), q);
                k.icon("search", {p.x + u(10), p.y + u(10), u(20), u(20)});
                k.mid({p.x + u(38), p.y, w - u(56), h}, b.text.empty() ? "名前でさがす" : b.text, 13.5f, b.text.empty() ? FAINT : INK, Align::Left);
                if (k.tap(id, r)) out.kind = Hit::Find;
            }
            return h + u(10);
        }
        case Bk::Space: return u(12);
    }
    return 0;
}

// ------------------------------------------------------------ 折れ線。指でなぞると、その年の数が出る
f32 DocView::graph(Kit& k, const Block& b, u32 id, vec2 p, f32 w, bool draw) {
    auto u = [&](f32 v) { return k.u(v); };
    Draw2D& d = k.d;
    const bool many = b.lines.size() > 1;
    const int per = 3, rows = many ? ((int)b.lines.size() + per - 1) / per : 0;
    const f32 top = u(30), gh = u(150), leg = many ? u(6) + (f32)rows * u(20) : 0, h = top + gh + u(22) + leg + u(10);
    if (!draw) return h + u(10);
    k.card({p.x, p.y, w, h}, 14);
    if (k.hasIcon(b.icon)) k.icon(b.icon, {p.x + u(10), p.y + u(7), u(18), u(18)});
    k.text({p.x + u(34), p.y + u(9)}, b.text, 13, INK);
    f32 hi = 0;
    size_t n = 0;
    for (const Line& l : b.lines) {
        n = tmax(n, l.v.size());
        for (f32 v : l.v) hi = tmax(hi, v);
    }
    if (hi <= 0) hi = 1;
    {
        const f32 e = std::pow(10.f, std::floor(std::log10(hi)));
        const f32 m = hi / e;
        hi = e * (m <= 1 ? 1.f : (m <= 2 ? 2.f : (m <= 2.5f ? 2.5f : (m <= 5 ? 5.f : 10.f))));
        if (hi < 4) hi = 4;
    }
    const f32 lw = tmax(k.fit(shortNum(hi), 10), k.fit(shortNum(hi * .5f), 10));
    const Rect g{p.x + u(12) + lw + u(6), p.y + top + u(6), w - lw - u(34), gh - u(6)};
    for (int i = 0; i <= 4; i++) {
        const f32 y = g.y + g.h * (1 - (f32)i / 4);
        d.rect({g.x, y, g.w, tmax(1.f, u(.4f))}, Color(255, 255, 255, i ? 22 : 60));
        if (i % 2 == 0) k.text({g.x - u(6), y - u(6)}, shortNum(hi * (f32)i / 4), 10, FAINT, Align::Right);
    }
    const f32 y0 = b.v, y1 = tmax(b.v + 1, b.w);
    for (int i = 0; i <= 2; i++)
        k.text({g.x + g.w * (f32)i / 2, g.y + g.h + u(6)}, fmt("%.0f年", y0 + (y1 - y0) * (f32)i / 2), 10, FAINT,
            i == 0 ? Align::Left : (i == 1 ? Align::Center : Align::Right));
    if (n < 1) return h + u(10);
    const Kit::Drag dr = k.drag(id, {g.x - u(8), g.y, g.w + u(16), g.h});
    f32& pr = probe_.try_emplace(id, -1.f).first->second;
    if (dr.on) pr = sat((dr.p.x - g.x) / g.w);
    const int px = tmin<int>((int)n, tmax(2, (int)(g.w / u(2.4f))));
    auto val = [&](const Line& l, f32 t) {
        if (l.v.empty()) return 0.f;
        const f32 f = t * (f32)(l.v.size() - 1);
        const size_t i = (size_t)f;
        return lerp(l.v[i], l.v[tmin(i + 1, l.v.size() - 1)], f - (f32)i);
    };
    for (const Line& l : b.lines) {
        const Color c(l.col);
        vec2 q;
        if (!many)
            for (int i = 0; i + 1 < px; i++) {
                const f32 t = (f32)i / (f32)(px - 1), v = val(l, t) / hi;
                const f32 x = g.x + t * g.w, wd = g.w / (f32)(px - 1);
                d.rect({x, g.y + g.h * (1 - v), wd + .6f, g.h * v}, c.alpha(.10f));
            }  // 1 本だけのときは、下をうすくぬる
        for (int i = 0; i < px; i++) {
            const f32 t = (f32)i / (f32)(px - 1);
            const vec2 a{g.x + t * g.w, g.y + g.h * (1 - val(l, t) / hi)};
            if (i) d.line(q, a, u(2), c);
            q = a;
        }
        d.circle(q, u(5), SHEET.alpha(1));
        d.circle(q, u(3.6f), c);
    }
    if (!many && !b.lines.empty() && !b.lines[0].v.empty() && pr < 0) {
        const f32 v = b.lines[0].v.back();
        k.text({p.x + w - u(12), p.y + u(9)}, shortNum(v), 13, INK, Align::Right);
    }
    if (pr >= 0) {  // 指で止めた年
        const f32 x = g.x + pr * g.w;
        d.rect({x - u(.5f), g.y, u(1), g.h}, Color(255, 255, 255, 120));
        k.text({p.x + w - u(12), p.y + u(9)}, fmt("%.0f年%s", y0 + (y1 - y0) * pr, many ? "" : (" ・ " + shortNum(val(b.lines[0], pr))).c_str()), 13,
            INK, Align::Right);
        for (const Line& l : b.lines) {
            const vec2 a{x, g.y + g.h * (1 - val(l, pr) / hi)};
            d.circle(a, u(5), SHEET.alpha(1));
            d.circle(a, u(3.6f), Color(l.col));
        }
    }
    if (many)
        for (size_t i = 0; i < b.lines.size(); i++) {
            const Line& l = b.lines[i];
            const f32 cw = (w - u(20)) / (f32)per;
            const vec2 a{p.x + u(12) + (f32)(i % (size_t)per) * cw, p.y + top + gh + u(28) + (f32)(i / (size_t)per) * u(20)};
            d.rect({a.x, a.y + u(3), u(9), u(9)}, Color(l.col), u(3));
            const f32 v = pr >= 0 ? val(l, pr) : (l.v.empty() ? 0 : l.v.back());
            const f32 vw = k.fit(shortNum(v), 11);
            k.text({a.x + u(13), a.y + u(1)}, l.name, 11, SUB, Align::Left, cw - vw - u(26));
            k.text({a.x + cw - u(10), a.y + u(1)}, shortNum(v), 11, INK, Align::Right);
        }
    return h + u(10);
}
f32 DocView::pyramid(Kit& k, const Block& b, vec2 p, f32 w, bool draw) {
    auto u = [&](f32 v) { return k.u(v); };
    const f32 rh = u(17), h = u(34) + rh * 12 + u(10);
    if (!draw) return h + u(10);
    Draw2D& d = k.d;
    k.card({p.x, p.y, w, h}, 14);
    if (b.lines.size() < 2) return h + u(10);
    const f32 cx = p.x + w * .5f, gap = u(28), half = w * .5f - gap - u(44), top = tmax(1.f, b.w);
    k.text({cx - gap, p.y + u(9)}, b.lines[0].name, 12, SUB, Align::Right);
    k.text({cx + gap, p.y + u(9)}, b.lines[1].name, 12, SUB);
    d.rect({cx - gap - k.fit(b.lines[0].name, 12) - u(15), p.y + u(11), u(9), u(9)}, Color(b.lines[0].col), u(3));
    d.rect({cx + gap + k.fit(b.lines[1].name, 12) + u(6), p.y + u(11), u(9), u(9)}, Color(b.lines[1].col), u(3));
    for (int i = 0; i < 12; i++) {
        const f32 y = p.y + u(32) + rh * (f32)(11 - i);
        k.mid({cx - gap, y, gap * 2, rh}, i == 11 ? "110〜" : fmt("%d代", i * 10), 10, FAINT);
        for (int s = 0; s < 2; s++) {
            const f32 v = b.lines[(size_t)s].v[(size_t)i], bw = half * v / top;
            if (v > 0) {
                d.rect({s ? cx + gap : cx - gap - bw, y + u(2), tmax(bw, u(2)), rh - u(4)}, Color(b.lines[(size_t)s].col), u(3));
                k.mid({s ? cx + gap + bw + u(4) : cx - gap - bw - u(44), y, u(40), rh}, shortNum(v), 10, SUB, s ? Align::Left : Align::Right);
            }
        }
    }
    return h + u(10);
}

// ------------------------------------------------------------ 家系図。指で上下左右へ動かす。親は上、子は下、結婚した人は横
// 家系図。低い画面では、全体を縮める
f32 DocView::tree(Kit& k, const Block& b, u32 id, vec2 p, f32 w, bool draw, Hit& out) {
    const f32 h = clamp(bodyH_ - k.u(36), k.u(220), k.u(560));
    if (!draw) return h + k.u(8);
    const f32 sm = clamp(h / k.u(384), .62f, 1.f);
    auto u = [&](f32 v) { return k.u(v) * sm; };
    Draw2D& d = k.d;
    const Rect r{p.x, p.y, w, h};
    k.card(r, 16, Color(0, 0, 0, 70), EDGE);
    d.pushClip(r.inset(1));
    const Kit::Drag g = k.drag(id, r, true);
    if (g.on) panAt_ += g.d;
    const f32 nw = u(80), gx = u(88), gy = u(128), fh = u(66), nh = u(108);
    f32 lox = 0, hix = 0;
    for (const Node& n : b.nodes) {
        lox = tmin(lox, n.x);
        hix = tmax(hix, n.x);
    }
    const f32 mx = tmax(0.f, tmax(hix, -lox) * gx - w * .5f + nw), my = tmax(0.f, 2 * gy + nh * .5f - h * .5f);
    panAt_.x = clamp(panAt_.x, -mx, mx);
    panAt_.y = clamp(panAt_.y, -my, my);
    const vec2 c = r.center() + panAt_;
    auto at = [&](const Node& n) { return vec2{c.x + n.x * gx, c.y + n.y * gy - u(8)}; };
    const Color link(150, 176, 226, 150);
    const f32 lw = u(1.6f);
    auto elbow = [&](vec2 a, vec2 z, Color q) {
        const f32 ym = (a.y + z.y) * .5f;
        d.line(a, {a.x, ym}, lw, q);
        d.line({a.x, ym}, {z.x, ym}, lw, q);
        d.line({z.x, ym}, z, lw, q);
    };
    for (const Node& n : b.nodes) {
        const vec2 a = at(n);
        if (n.mate >= 0) {
            const vec2 m = at(b.nodes[(size_t)n.mate]);
            d.line({a.x, a.y - u(12)}, {m.x, m.y - u(12)}, lw, PINK.alpha(.75f));
        }
        if (n.up >= 0 || n.up2 >= 0) {
            const vec2 q0 = n.up >= 0 ? at(b.nodes[(size_t)n.up]) : at(b.nodes[(size_t)n.up2]), q1 = n.up2 >= 0 ? at(b.nodes[(size_t)n.up2]) : q0;
            const bool pair = n.up >= 0 && n.up2 >= 0 && b.nodes[(size_t)n.up].mate == n.up2;
            const vec2 from = pair ? vec2{(q0.x + q1.x) * .5f, q0.y - u(12)} : vec2{q0.x, q0.y + nh * .5f};
            elbow(from, {a.x, a.y - nh * .5f}, link);
        }
    }
    for (size_t i = 0; i < b.nodes.size(); i++) {
        const Node& n = b.nodes[i];
        const vec2 a = at(n);
        const Rect f{a.x - fh * .5f, a.y - nh * .5f, fh, fh};
        if (f.x > r.x + r.w || f.x + fh < r.x) continue;
        const u32 nid = key("node", id, (i64)i);
        const Rect cell{a.x - nw * .5f, a.y - nh * .5f, nw, nh};
        if (k.tap(nid, cell)) {
            press(out, n.act);
            panAt_ = {};
        }
        const f32 pr = k.anim(nid, k.held(nid) ? 1.f : 0.f, 26);
        if (n.me) d.rect(f.inset(-u(4)), GOLD.alpha(.30f), u(19));
        Draw2D::Box q;
        q.radius = u(15);
        q.border = u(n.me ? 2.f : 1.f);
        q.bc = n.me ? GOLD : Color(255, 255, 255, n.look.gray ? 36 : 90);
        d.box(f, n.look.gray ? Color(36, 42, 60) : Color(66, 88, 138), n.look.gray ? Color(22, 27, 42) : Color(28, 38, 68), q);
        if (pr > .01f) d.rect(f, Color(255, 255, 255, (int)(50 * pr)), u(15));
        k.look(f.inset(u(3)), n.look);
        k.mid({cell.x, f.y + fh + u(4), nw, u(16)}, n.name, 11.5f * sm, n.look.gray ? FAINT : INK);
        k.mid({cell.x - u(3), f.y + fh + u(20), nw + u(6), u(14)}, n.sub, tmax(8.f, 9.5f * sm), n.look.gray ? FAINT : SUB);
    }
    d.popClip();
    return h + k.u(8);
}

}  // namespace gb::ui
