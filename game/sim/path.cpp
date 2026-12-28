#include "game/sim/path.h"

namespace gb::sim {

void Paths::rebuild() {
    World& w = s_.w;
    const int cw = w.w / CL, ch = w.h / CL;
    size_t n = (size_t)w.w * (size_t)w.h;
    reg_.assign(n, 0);
    std::vector<std::vector<std::pair<u8, ivec2>>> loc((size_t)(cw * ch));
    auto type = [&](int i) -> u8 { return w.land(i) ? 1 : (w.water(i) ? 2 : 0); };  // 0 = 通れない (山・溶岩)
    s_.js->parallelFor(ch, 2, [&](int a, int b, int) {
        i32 st[CL * CL];
        for (int cy = a; cy < b; cy++)
            for (int cx = 0; cx < cw; cx++) {
                auto& L = loc[(size_t)(cy * cw + cx)];
                int x0 = cx * CL, y0 = cy * CL;
                for (int y = y0; y < y0 + CL; y++)
                    for (int x = x0; x < x0 + CL; x++) {
                        int i = w.at(x, y);
                        if (reg_[(size_t)i]) continue;
                        u8 t = type(i);
                        L.push_back({t, {}});
                        u32 id = (u32)L.size();
                        int sp = 0, cnt = 0;
                        i64 sx = 0, sy = 0;
                        st[sp++] = i;
                        reg_[(size_t)i] = id;
                        while (sp) {
                            int k = st[--sp], X = k % w.w, Y = k / w.w;
                            cnt++;
                            sx += X;
                            sy += Y;
                            auto put = [&](int X2, int Y2) {
                                if (X2 < x0 || Y2 < y0 || X2 >= x0 + CL || Y2 >= y0 + CL) return;
                                int q = w.at(X2, Y2);
                                if (!reg_[(size_t)q] && type(q) == t) {
                                    reg_[(size_t)q] = id;
                                    st[sp++] = q;
                                }
                            };
                            put(X + 1, Y);
                            put(X - 1, Y);
                            put(X, Y + 1);
                            put(X, Y - 1);
                        }
                        // 重心に近い、その区域の中のタイル
                        ivec2 m{(int)(sx / cnt), (int)(sy / cnt)}, best{x, y};
                        int bd = 1 << 30;
                        for (int Y = y0; Y < y0 + CL; Y++)
                            for (int X = x0; X < x0 + CL; X++)
                                if (reg_[(size_t)w.at(X, Y)] == id) {
                                    int d = sq(X - m.x) + sq(Y - m.y);
                                    if (d < bd) {
                                        bd = d;
                                        best = {X, Y};
                                    }
                                }
                        L.back().second = best;
                    }
            }
    });
    std::vector<u32> base((size_t)(cw * ch));
    u32 tot = 0;
    kind_.clear();
    cen_.clear();
    for (size_t c = 0; c < loc.size(); c++) {
        base[c] = tot;
        tot += (u32)loc[c].size();
        for (auto& e : loc[c]) {
            kind_.push_back(e.first);
            cen_.push_back(e.second);
        }
    }
    s_.js->parallelFor(w.h, 32, [&](int a, int b, int) {
        for (int y = a; y < b; y++)
            for (int x = 0; x < w.w; x++) {
                u32& r = reg_[(size_t)w.at(x, y)];
                r = r - 1 + base[(size_t)((y / CL) * cw + x / CL)];
            }
    });
    adj_.assign(tot, {});
    comp_.resize(tot);
    for (u32 i = 0; i < tot; i++) comp_[i] = (i32)i;
    auto find = [&](i32 a) {
        while (comp_[(size_t)a] != a) {
            comp_[(size_t)a] = comp_[(size_t)comp_[(size_t)a]];
            a = comp_[(size_t)a];
        }
        return a;
    };
    auto link = [&](u32 a, u32 b) {
        if (kind_[a] != kind_[b] || !kind_[a]) return;
        auto& v = adj_[a];
        for (u32 q : v)
            if (q == b) return;
        v.push_back(b);
        adj_[b].push_back(a);
        i32 p = find((i32)a), q = find((i32)b);
        if (p != q) comp_[(size_t)tmax(p, q)] = tmin(p, q);
    };
    for (int y = 0; y < w.h; y++)
        for (int x = CL; x < w.w; x += CL) link(reg_[(size_t)w.at(x - 1, y)], reg_[(size_t)w.at(x, y)]);
    for (int y = CL; y < w.h; y += CL)
        for (int x = 0; x < w.w; x++) link(reg_[(size_t)w.at(x, y - 1)], reg_[(size_t)w.at(x, y)]);
    for (u32 i = 0; i < tot; i++) comp_[i] = find((i32)i);
    s_.regDirty = false;
}

bool Paths::clear(vec2 a, vec2 b) const {
    const World& w = s_.w;
    vec2 d = b - a;
    f32 l = length(d);
    if (l < .01f) return true;
    int n = (int)(l * 1.6f) + 1;
    d = d / (f32)n;
    int last = -1;
    const int goal = w.clampAt((int)b.x, (int)b.y), start = w.clampAt((int)a.x, (int)a.y);
    for (int k = 0; k <= n; k++) {
        int x = (int)(a.x + d.x * (f32)k), y = (int)(a.y + d.y * (f32)k);
        if (!w.in(x, y)) return false;
        int i = w.at(x, y);
        if (i == last) continue;
        last = i;
        if (i == goal || i == start) continue;
        if (!w.land(i) || w.occ[(size_t)i]) return false;
    }
    return true;
}

int Paths::local(vec2 a, vec2 b, bool water, u16* px, u16* py, int cap, int lane) {
    const World& w = s_.w;
    int ax = (int)a.x, ay = (int)a.y, bx = (int)b.x, by = (int)b.y;
    if (!w.in(ax, ay) || !w.in(bx, by)) return 0;
    Lane& L = lane_[(size_t)lane];
    auto& stamp_ = L.stamp;
    auto& g_ = L.g;
    auto& from_ = L.from;
    auto& gen_ = L.gen;
    auto& heap_ = L.heap;
    int x0 = clamp((ax + bx) / 2 - WIN / 2, 0, tmax(0, w.w - WIN)), y0 = clamp((ay + by) / 2 - WIN / 2, 0, tmax(0, w.h - WIN));
    if (std::abs(ax - bx) > WIN - 8 || std::abs(ay - by) > WIN - 8) return 0;
    if (stamp_.empty()) {
        stamp_.assign(WIN * WIN, 0);
        g_.resize(WIN * WIN);
        from_.resize(WIN * WIN);
    }
    gen_++;
    heap_.clear();
    auto id = [&](int x, int y) { return (y - y0) * WIN + (x - x0); };
    auto h = [&](int x, int y) {
        f32 dx = (f32)std::abs(x - bx), dy = (f32)std::abs(y - by);
        return (tmax(dx, dy) + .414f * tmin(dx, dy)) * .62f;
    };
    auto push = [&](f32 f, i32 i) {
        heap_.push_back({-f, i});
        std::push_heap(heap_.begin(), heap_.end());
    };
    constexpr int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DY[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    int s = id(ax, ay), t = id(bx, by);
    stamp_[(size_t)s] = gen_;
    g_[(size_t)s] = 0;
    from_[(size_t)s] = 255;
    push(h(ax, ay), s);
    int exp = 0, best = s;
    f32 bh = h(ax, ay);
    bool found = false;
    while (!heap_.empty() && exp < 7000) {
        std::pop_heap(heap_.begin(), heap_.end());
        auto [nf, k] = heap_.back();
        heap_.pop_back();
        int x = k % WIN + x0, y = k / WIN + y0;
        f32 g = g_[(size_t)k];
        if (-nf > g + h(x, y) + .01f) continue;
        if (k == t) {
            found = true;
            break;
        }
        exp++;
        f32 hh = h(x, y);
        if (hh < bh) {
            bh = hh;
            best = k;
        }
        bool open[4];
        for (int d = 0; d < 8; d++) {
            int X = x + DX[d], Y = y + DY[d];
            if (d < 4) open[d] = false;
            if (X < x0 || Y < y0 || X >= x0 + WIN || Y >= y0 + WIN || X >= w.w || Y >= w.h) continue;
            if (d >= 4 && !(open[DX[d] > 0 ? 0 : 1] && open[DY[d] > 0 ? 2 : 3])) continue;
            int i = w.at(X, Y);
            size_t z = (size_t)i;
            bool isT = X == bx && Y == by;
            f32 c;
            if (water) {
                if (!isT && !w.water(i)) continue;
                c = 1.f;
            } else {
                if (!isT && (!w.land(i) || w.occ[z])) continue;
                c = w.flags[z] & TF_ROAD ? .62f : (w.water(i) ? 2.6f : (w.height[z] >= H_HILL ? 1.7f : (w.obj[z] ? 1.25f : 1.f)));
                if (w.fire[z]) c += 8;
            }
            if (d < 4) open[d] = true;
            f32 ng = g + c * (d < 4 ? 1.f : 1.414f);
            int q = id(X, Y);
            if (stamp_[(size_t)q] == gen_ && g_[(size_t)q] <= ng) continue;
            stamp_[(size_t)q] = gen_;
            g_[(size_t)q] = ng;
            from_[(size_t)q] = (u8)d;
            push(ng + h(X, Y), q);
        }
    }
    if (!found) {
        if (best == s || bh > .5f * h(ax, ay)) return 0;
        t = best;
    }
    // 折れ曲がる点だけを残す
    static thread_local std::vector<i32> rev;
    rev.clear();
    int k = t, lastD = -1;
    while (k != s) {
        int d = from_[(size_t)k];
        if (d != lastD) {
            rev.push_back(k);
            lastD = d;
        }
        k -= DY[d] * WIN + DX[d];
    }
    int n = 0;
    for (int i = (int)rev.size() - 1; i >= 0 && n < cap; i--) {
        px[n] = (u16)(rev[(size_t)i] % WIN + x0);
        py[n] = (u16)(rev[(size_t)i] / WIN + y0);
        n++;
    }
    return n;
}

bool Paths::regions(vec2 a, vec2 b, bool water, std::vector<ivec2>& out, int lane) {
    const World& w = s_.w;
    out.clear();
    if (reg_.empty()) return false;
    Lane& L = lane_[(size_t)lane];
    auto& rs_ = L.rs;
    auto& rg_ = L.rg;
    auto& rf_ = L.rf;
    auto& rgen_ = L.rgen;
    auto& heap_ = L.heap;
    if (!w.in((int)a.x, (int)a.y) || !w.in((int)b.x, (int)b.y)) return false;
    u32 s = reg_[(size_t)w.at((int)a.x, (int)a.y)], t = reg_[(size_t)w.at((int)b.x, (int)b.y)];
    u8 want = water ? 2 : 1;
    if (kind_[s] != want || kind_[t] != want || comp_[s] != comp_[t]) return false;
    if (rs_.size() != kind_.size()) {
        rs_.assign(kind_.size(), 0);
        rg_.resize(kind_.size());
        rf_.resize(kind_.size());
        rgen_ = 0;
    }
    rgen_++;
    heap_.clear();
    auto h = [&](u32 r) { return std::hypot((f32)cen_[r].x - b.x, (f32)cen_[r].y - b.y); };
    rs_[s] = rgen_;
    rg_[s] = 0;
    rf_[s] = -1;
    heap_.push_back({-h(s), (i32)s});
    bool ok = false;
    while (!heap_.empty()) {
        std::pop_heap(heap_.begin(), heap_.end());
        auto [nf, k] = heap_.back();
        heap_.pop_back();
        u32 u = (u32)k;
        if (u == t) {
            ok = true;
            break;
        }
        if (-nf > rg_[u] + h(u) + .01f) continue;
        for (u32 v : adj_[u]) {
            f32 g = rg_[u] + std::hypot((f32)(cen_[u].x - cen_[v].x), (f32)(cen_[u].y - cen_[v].y));
            if (rs_[v] == rgen_ && rg_[v] <= g) continue;
            rs_[v] = rgen_;
            rg_[v] = g;
            rf_[v] = k;
            heap_.push_back({-(g + h(v)), (i32)v});
            std::push_heap(heap_.begin(), heap_.end());
        }
    }
    if (!ok) return false;
    for (i32 k = (i32)t; k >= 0 && k != (i32)s; k = rf_[(size_t)k]) out.push_back(cen_[(size_t)k]);
    std::reverse(out.begin(), out.end());
    if (!out.empty())
        out.back() = {(int)b.x, (int)b.y};
    else
        out.push_back({(int)b.x, (int)b.y});
    return true;
}

}  // namespace gb::sim
