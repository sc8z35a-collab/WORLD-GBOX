// 軍と開拓団: 集まる・歩く・船で渡る・攻める・守る・帰る
#include "game/sim/path.h"
#include "game/sim/sim.h"

namespace gb::sim {

constexpr int SEAT = 8;  // 船とトラックは 8 人で 1 台
static vec2 gate(const City& c) { return {(f32)c.cx + .5f, (f32)c.oy - .5f}; }
static vec2 mid(ivec2 q) { return {(f32)q.x + .5f, (f32)q.y + .5f}; }
static Vehicle shipOf(int lv, bool settle) {
    if (lv <= 2) return Vehicle::Raft;
    if (settle) return lv <= 5 ? Vehicle::TradeShip : (lv <= 8 ? Vehicle::SteamShip : Vehicle::HoverShip);
    return lv <= 5 ? Vehicle::WarGalley : (lv == 6 ? Vehicle::SteamShip : (lv <= 8 ? Vehicle::Battleship : Vehicle::HoverShip));
}
static Vehicle heavyOf(int lv, int k) {  // 大きな武器: 投石機 → 大砲 → 戦車 → 浮かぶ戦車
    if (lv <= 4) return Vehicle::Catapult;
    if (lv <= 6) return Vehicle::Artillery;
    static const Vehicle L7[4] = {Vehicle::Tank, Vehicle::Artillery, Vehicle::Tank, Vehicle::Artillery},
                         L8[6] = {Vehicle::Tank, Vehicle::Tank, Vehicle::Helicopter, Vehicle::Artillery, Vehicle::Fighter, Vehicle::Tank},
                         L9[6] = {Vehicle::HoverTank, Vehicle::Drone, Vehicle::HoverTank, Vehicle::Fighter, Vehicle::HoverTank, Vehicle::Drone},
                         LX[6] = {Vehicle::Mech, Vehicle::HoverTank, Vehicle::Drone, Vehicle::HoverTank, Vehicle::Airship, Vehicle::HoverTank};
    return lv == 7 ? L7[k % 4] : (lv == 8 ? L8[k % 6] : (lv == 9 ? L9[k % 6] : LX[k % 6]));
}

// ------------------------------------------------------------ 道: 陸続きなら歩き、海をはさむなら岸から船に乗る
ivec2 Sim::shoreNear(vec2 a, int r, bool landSide, int comp) {  // 近くの岸。landSide: 陸側のタイル、そうでなければ水側
    const int ax = (int)a.x, ay = (int)a.y;
    ivec2 best{-1, -1};
    int bd = 1 << 30;
    for (int k = 0; k <= r; k++) {
        if (best.x >= 0 && k * k > bd) break;
        auto look = [&](int x, int y) {
            if (!w.in(x, y)) return;
            const int i = w.at(x, y);
            const bool wet = w.water(i);
            if (wet == landSide || (!wet && !w.land(i))) return;
            const int d = sq(x - ax) + sq(y - ay);
            if (d >= bd) return;
            static constexpr int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
            for (int e = 0; e < 4; e++) {
                const int X = x + DX[e], Y = y + DY[e];
                if (!w.in(X, Y)) continue;
                const int j = w.at(X, Y);
                const bool ok = landSide ? w.water(j) : (!w.water(j) && w.land(j));
                if (!ok) continue;
                if (comp >= 0 && paths->island(landSide ? X : x, landSide ? Y : y) != comp) continue;
                bd = d;
                best = {x, y};
                return;
            }
        };
        if (!k) {
            look(ax, ay);
            continue;
        }
        for (int q = -k; q <= k; q++) {
            look(ax + q, ay - k);
            look(ax + q, ay + k);
            if (q > -k && q < k) {
                look(ax - k, ay + q);
                look(ax + k, ay + q);
            }
        }
    }
    return best;
}
bool Sim::sameLand(vec2 a, vec2 b) {
    if (regDirty) paths->rebuild();
    const int p = paths->island((int)a.x, (int)a.y);
    return p >= 0 && p == paths->island((int)b.x, (int)b.y);
}
bool Sim::reach(vec2 a, vec2 b, bool ships, ivec2* port) {  // port[0..3]: 出る岸 (陸, 水), 着く岸 (水, 陸)
    if (sameLand(a, b)) {
        if (port) port[0] = {-1, -1};
        return true;
    }
    if (!ships) return false;
    struct Sp {
        int comp;
        ivec2 land, wet;
        f32 d;
    };
    std::vector<Sp> s[2];
    for (int g = 0; g < 2; g++) {  // それぞれの近くの岸を、つながった水域ごとに 1 つずつ探す
        const vec2 c = g ? b : a;
        const int home = paths->island((int)c.x, (int)c.y);
        if (home < 0) return false;
        // 街を中心に、四角い輪を広げながら、この島の岸を順に見る。水域ごとに、一番近い岸を 1 つだけ覚える
        static constexpr int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
        int far = 110;
        for (int k = 1; k <= far && s[g].size() < 4; k += k < 40 ? 1 : 2)
            for (int q = -k; q < k; q += k < 40 ? 1 : 2)
                for (int e = 0; e < 4; e++) {
                    const int x = (int)c.x + (e == 0 ? q : (e == 1 ? k : (e == 2 ? -q : -k))),
                              y = (int)c.y + (e == 0 ? -k : (e == 1 ? q : (e == 2 ? k : -q)));
                    if (!w.in(x, y) || paths->island(x, y) != home) continue;
                    for (int t = 0; t < 4; t++) {
                        const int X = x + DX[t], Y = y + DY[t];
                        if (!w.in(X, Y) || !w.water(w.at(X, Y))) continue;
                        const int cp = paths->island(X, Y);
                        bool have = false, deep = false;
                        for (auto& z : s[g]) have |= z.comp == cp;
                        for (int u = 0; u < 8 && !have && !deep; u++) {  // 船の浮かぶ深さが、すぐ先にあるか
                            const int U = X + DX[t] * u, V = Y + DY[t] * u;
                            if (!w.in(U, V) || paths->island(U, V) != cp) break;
                            deep = w.height[(size_t)w.at(U, V)] <= w.sea - 3;
                        }
                        if (have || !deep) continue;
                        s[g].push_back({cp, {x, y}, {X, Y}, (f32)k});
                        far = tmin(far, k + 40);
                        break;
                    }
                }
    }
    f32 bd = 1e9f;
    for (auto& p : s[0])
        for (auto& q : s[1])
            if (p.comp == q.comp && p.d + q.d < bd) {
                bd = p.d + q.d;
                if (port) {
                    port[0] = p.land;
                    port[1] = p.wet;
                    port[2] = q.wet;
                    port[3] = q.land;
                }
            }
    return bd < 1e8f;
}
bool Sim::findRoute(vec2 a, vec2 b, bool water, std::vector<ivec2>& out) {
    if (regDirty) paths->rebuild();
    return paths->regions(a, b, water, out);
}
bool Sim::planMarch(Army& a, vec2 dest) {
    a.route.clear();
    a.at = 0;
    a.pn = a.pi = a.tries = 0;
    a.sea0 = a.sea1 = 0;
    a.wait = a.hold = 0;
    if (!w.in((int)a.pos.x, (int)a.pos.y)) return false;
    ivec2 port[4];
    const int lv = a.nation >= 0 ? N[(size_t)a.nation].level : 1;
    std::vector<ivec2> leg;
    if (a.mode == 2) {  // 海の上から: まず近くの岸へ
        const ivec2 s = shoreNear(a.pos, 60, true), q = s.x < 0 ? s : shoreNear(mid(s), 2, false);
        if (q.x < 0) return false;
        if (!findRoute(a.pos, mid(q), true, leg)) leg = {q};
        a.route = leg;
        a.sea1 = (i32)a.route.size();
        a.route.push_back(s);
        if (sameLand(mid(s), dest) && findRoute(mid(s), dest, false, leg)) a.route.insert(a.route.end(), leg.begin(), leg.end());
        return true;
    }
    if (!reach(a.pos, dest, lv >= 2, port)) return false;
    if (port[0].x < 0) return findRoute(a.pos, dest, false, a.route);
    if (!findRoute(a.pos, mid(port[0]), false, a.route)) return false;
    a.sea0 = (i32)a.route.size();
    a.route.push_back(port[1]);
    if (!findRoute(mid(port[1]), mid(port[2]), true, leg)) {
        a.route.clear();
        return false;
    }
    a.route.insert(a.route.end(), leg.begin(), leg.end());
    a.sea1 = (i32)a.route.size();
    a.route.push_back(port[3]);
    if (!findRoute(mid(port[3]), dest, false, leg)) {
        a.route.clear();
        return false;
    }
    a.route.insert(a.route.end(), leg.begin(), leg.end());
    return true;
}

// ------------------------------------------------------------ 乗り物と隊列
void Sim::ride(Army& a, int mode) {
    if (a.mode == mode) return;
    if (!a.mode) {
        int h = 0;
        for (int i : a.men) h += P[(size_t)i].veh > 0;
        a.heavy = (u8)tmin(255, h);
    }
    a.mode = (u8)mode;
    a.trail.clear();
    const int lv = N[(size_t)a.nation].level, n = (int)a.men.size(), h0 = lv <= 6 ? n - a.heavy : 0;  // 投石機と大砲は列の後ろ、戦車は前
    for (int k = 0; k < n; k++) {
        const int i = a.men[(size_t)k];
        Person& p = P[(size_t)i];
        stop(p);
        p.flags &= (u16)~PF_ABOARD;
        p.veh = 0;
        if (p.at >= 0) goOut(i, a.pos);
        p.act = (u8)Act::March;
        if (!mode) {
            if (k >= h0 && k < h0 + a.heavy) p.veh = (u8)(1 + (int)heavyOf(lv, k - h0));
            const vec2 q = a.pos + vec2{(f32)(k % 7 - 3) * .7f, -(f32)(k / 7) * .7f};
            p.pos = passable(i, (int)q.x, (int)q.y) ? q : a.pos;
        } else {
            p.pos = a.pos;
            if (k % SEAT == 0)
                p.veh = (u8)(1 + (int)(mode == 2 ? shipOf(lv, a.state == AR_SETTLE) : (lv >= 9 ? Vehicle::HoverCar : Vehicle::Truck)));
            else
                p.flags |= PF_ABOARD;
        }
        p.prev = p.pos;
    }
    if (n)
        a.pace = mode ? .19f * vehDef(mode == 2 ? (int)shipOf(lv, a.state == AR_SETTLE) : (int)Vehicle::Truck).speed * .85f
                      : .165f * raceDef(P[(size_t)a.men[0]].race).speed * (1.f + N[(size_t)a.nation].fx[FX_SPEED] * .12f);
}
int Sim::moveArmy(Army& a) {  // 0 進んでいる 1 着いた -1 道がない
    if (a.at >= (i32)a.route.size()) return 1;
    if (a.rest) {
        a.rest--;
        return 0;
    }
    const bool sea = a.at >= a.sea0 && a.at < a.sea1;
    if (sea != (a.mode == 2)) {  // 岸で乗り換える。船に乗る前は、みんながそろうのを少し待つ
        if (sea) {
            if (++a.hold < 160) {
                int far = 0;
                for (int i : a.men) far += dist2(P[(size_t)i].pos, a.pos) > 64;
                if (far * 5 > (int)a.men.size()) return 0;
            }
        }
        a.hold = 0;
        a.pos = mid(a.route[(size_t)a.at]);
        a.at++;
        a.pn = a.pi = 0;
        ride(a, sea ? 2 : 0);
        emit(Ev::Splash, a.pos, 0, 1.5f);
        return 0;
    }
    if (a.pi >= a.pn) {
        const vec2 to = mid(a.route[(size_t)a.at]);
        if (dist2(a.pos, to) < 2.f) {
            a.at++;
            a.tries = 0;
            if (a.jam) a.jam--;
            return 0;
        }
        if (++a.tries > 12) return -1;
        if (a.tries > 6 && a.at + 1 < (i32)a.route.size() && a.at + 1 != a.sea0 && a.at + 1 != a.sea1) {
            a.at++;
            return 0;
        }
        if (a.mode != 2 && paths->clear(a.pos, to)) {
            a.px[0] = (u16)to.x;
            a.py[0] = (u16)to.y;
            a.pn = 1;
        } else
            a.pn = (u8)paths->local(a.pos, to, a.mode == 2, a.px, a.py, 24);
        a.pi = 0;
        if (!a.pn) {
            a.rest = 6;
            if (a.jam < 250) a.jam++;
            return 0;
        }
    }
    f32 s = a.pace;
    if (a.mode != 2) {
        const int t = w.clampAt((int)a.pos.x, (int)a.pos.y);
        if (w.flags[(size_t)t] & TF_ROAD)
            s *= 1.35f;
        else if (w.water(t))
            s *= .55f;
        else if (w.hill(t))
            s *= .72f;
    }
    for (int g = 0; g < 4 && a.pi < a.pn; g++) {
        const vec2 d = mid({a.px[a.pi], a.py[a.pi]}) - a.pos;
        const f32 l = length(d);
        if (l > .01f) a.step = d / l;
        if (l <= s) {
            a.pos += d;
            s -= l;
            a.pi++;
            continue;
        }
        a.pos += a.step * s;
        break;
    }
    if (a.trail.empty() || dist2(a.trail.back(), a.pos) >= .25f) {
        a.trail.push_back(a.pos);
        const size_t keep = 16 + a.men.size() * (a.mode ? 1 : 2);
        if (a.trail.size() > keep * 2) a.trail.erase(a.trail.begin(), a.trail.end() - (i64)keep);
    }
    return 0;
}
void Sim::marchMen(Army& a) {  // 兵は、先頭の足あとの少し後ろを列になって進む
    const int n = (int)a.men.size(), wid = a.mode ? 2 : clamp((int)std::sqrt((f32)n * .5f), 2, 7);
    const f32 gy = a.mode == 2 ? 3.2f : (a.mode ? 2.4f : .85f), gx = a.mode ? 2.4f : .8f;
    int slot = 0;
    const bool ship = a.mode == 2;
    auto free = [&](vec2 q) {
        if (!w.in((int)q.x, (int)q.y)) return false;
        const int t = w.at((int)q.x, (int)q.y);
        return ship ? w.water(t) : w.land(t);
    };
    for (int i : a.men) {
        Person& p = P[(size_t)i];
        if (p.flags & PF_ABOARD) {
            p.pos = p.prev = a.pos;
            continue;
        }
        if (p.at >= 0 || p.act != (u8)Act::March || p.stun) {
            if (p.at < 0) slot++;
            if (p.stun) p.prev = p.pos;
            continue;
        }
        const int s = slot++;
        if (p.pathI < p.pathN) {
            if (dist2(p.pos, a.pos) < 30)
                stop(p);
            else
                continue;
        }
        const f32 back = ((f32)(s / wid) + .6f) * gy;
        const int tn = (int)a.trail.size(), k = tn - 1 - (int)(back * 2.f);
        vec2 c, d;
        if (tn < 3) {
            d = a.step;
            c = a.pos - d * back;
        } else if (k < 1) {
            d = normalize(a.trail[1] - a.trail[0] + vec2{1e-4f, 0});
            c = a.trail[0] + d * ((f32)k * .5f);
        } else {
            d = normalize(a.trail[(size_t)tmin(tn - 1, k + 1)] - a.trail[(size_t)(k - 1)] + vec2{1e-4f, 0});
            c = a.trail[(size_t)k];
        }
        const vec2 side = c + vec2{-d.y, d.x} * (((f32)(s % wid) - (f32)(wid - 1) * .5f) * gx);
        vec2 t = free(side) ? side : (free(c) ? c : a.pos);
        vec2 v = t - p.pos;
        f32 l = length(v);
        if (l > 14 && !a.mode) {
            if (((i + (int)tick) & 31) == 0) {
                p.tries = 0;
                if (!go(i, a.pos) || p.tries >= 200) p.pos = p.prev = a.pos;
            }
            continue;
        }
        if (l < .15f) continue;
        const f32 sp = tmin(l, a.pace * 1.6f + (l > 4 ? .08f : 0.f));
        v = v / l;
        vec2 q = p.pos + v * sp;
        if (!free(q)) {
            q = p.pos + normalize(a.pos - p.pos + vec2{1e-4f, 0}) * sp;
            if (!free(q)) {
                if (((i + (int)tick) & 63) == 0) p.pos = p.prev = a.pos;
                continue;
            }
        }
        p.pos = q;
        p.anim++;
        p.dir = std::fabs(v.x) > std::fabs(v.y) * .8f ? (v.x > 0 ? 2 : 3) : (v.y > 0 ? 1 : 0);
    }
}

// ------------------------------------------------------------ 集める・帰す・守りにつく
void Sim::raiseArmy(int ni, int wi, int defend) {
    Nation& n = N[(size_t)ni];
    const War& v = wars[(size_t)wi];
    const int fr = rule(RU_FIGHTER, ni, n.race), ar = rule(RU_ARMY, ni, n.race);
    if ((ar != 0 && fr != 2 && defend < 0) || (ar == 2 && fr == 0)) return;
    const bool sideA = std::find(v.a.begin(), v.a.end(), ni) != v.a.end();
    const auto& foe = sideA ? v.b : v.a;
    auto idle = [&](int i) {
        const Person& p = P[(size_t)i];
        return p.alive() && p.adult() && p.army < 0 && p.at != -2 && p.act != (u8)Act::Fight && !(p.flags & (PF_SICK | PF_TRAVEL))
            && p.hp * 2 > p.hpMax;
    };
    int from = -1, bs = 5;
    for (int c : n.cities) {
        const City& k = C[(size_t)c];
        if (k.siegeBy >= 0 && c != defend) continue;
        int s = 0;
        for (int i : k.folk) s += P[(size_t)i].job == (u8)Job::Soldier && idle(i);
        if (fr == 2) s += k.adults / 8;
        if (s > bs) {
            bs = s;
            from = c;
        }
    }
    if (from < 0) return;
    int to = defend;
    if (to < 0) {  // 目的の街。取っていなければそれを、だめなら行ける所で一番近い街を
        const vec2 at = gate(C[(size_t)from]);
        std::vector<std::pair<f32, int>> cand;
        for (int f : foe)
            for (int c : N[(size_t)f].cities) {
                const City& q = C[(size_t)c];
                if (q.siegeBy >= 0 && q.siegeBy != ni && !ally(q.siegeBy, ni)) continue;
                f32 d = std::sqrt(dist2(at, gate(q))) + (f32)q.soldiers * .6f - (f32)tmin(q.pop, 1500) * .02f;
                if (c == v.goal) d -= 160;
                if (q.founder == ni) d -= 60;
                cand.push_back({d, c});
            }
        std::sort(cand.begin(), cand.end());
        for (size_t k = 0; k < cand.size() && k < 5; k++)
            if (reach(at, gate(C[(size_t)cand[k].second]), n.level >= 2, nullptr)) {
                to = cand[k].second;
                break;
            }
        if (to < 0) {  // 行ける所がない。道や船ができるまで、しばらく待つ
            n.lastArmy = month() - 3;
            return;
        }
    }
    City& c = C[(size_t)from];
    std::vector<i32> men;
    for (int i : c.folk)
        if (P[(size_t)i].job == (u8)Job::Soldier && idle(i)) men.push_back(i);
    std::sort(men.begin(), men.end(), [&](int l, int r) {
        const f32 a = attackOf(l), b = attackOf(r);
        return a != b ? a > b : l < r;
    });
    const bool wide = STRAT_DEF[(int)n.strat].army > 1.05f || v.goal == to;
    size_t want = (size_t)clamp((int)((f32)men.size() * (defend >= 0 ? .9f : (wide ? .62f : .5f))), 6, 420);
    if (men.size() > want) men.resize(want);
    if (fr == 2) {
        const int more = clamp((int)((f32)c.adults * n.draft), 0, 120);
        for (int g = 0; g < more * 3 && (int)men.size() < (int)want + more; g++) {
            const int i = c.folk[rng.below((u32)c.folk.size())];
            if (!idle(i) || P[(size_t)i].job == (u8)Job::Soldier || X[(size_t)i].title || (P[(size_t)i].flags & PF_OLD)
                || std::find(men.begin(), men.end(), i) != men.end())
                continue;
            P[(size_t)i].flags |= PF_MILITIA;
            men.push_back(i);
        }
    }
    if (men.size() < 5) return;
    size_t ai = 0;
    while (ai < armies.size() && armies[ai].alive) ai++;
    if (ai == armies.size()) {
        if (ai >= 400) return;
        armies.emplace_back();
    }
    // 率いる人: 元首が出るか、一番の将を選ぶ
    int lead = -1;
    if (valid(n.ruler) && P[(size_t)n.ruler.i].city == from && idle(n.ruler.i)) {
        const int i = n.ruler.i, kg = rule(RU_KINGGO, ni, n.race);
        if (kg == 1 || (kg == 0 && axisOf(i, X_AGGR) > 24 && !(P[(size_t)i].flags & PF_OLD) && defend < 0 && rng.chance(.5f))) {
            lead = i;
            men.insert(men.begin(), i);
        }
    }
    if (lead < 0) {
        f32 b = -1;
        for (int i : men) {
            const PersonX& x = X[(size_t)i];
            const f32 s = (f32)x.skill[K_LEAD] + (f32)x.stat[S_CHA] * 2 + (f32)x.skill[K_FIGHT] * .5f + (x.title == (u8)Title::General ? 60.f : 0.f);
            if (s > b) {
                b = s;
                lead = i;
            }
        }
        if (!X[(size_t)lead].title) X[(size_t)lead].title = (u8)Title::General;
        std::erase(men, lead);
        men.insert(men.begin(), lead);
    }
    Army a;
    a.alive = true;
    a.uid = uidNext++;
    a.nation = ni;
    a.city = from;
    a.target = to;
    a.war = wi;
    a.state = AR_GATHER;
    a.born = month();
    a.pos = gate(c) + vec2{0, -1.2f};
    if (!passable(0, (int)a.pos.x, (int)a.pos.y)) a.pos = gate(c);
    a.step = {0, -1};
    a.general = ref(lead);
    a.mode = 1;
    // 大きな武器を、倉庫にある材料の分だけ持っていく
    const int lv = c.level;
    int hv = lv < 3 ? 0 : (int)men.size() / (lv <= 5 ? 20 : (lv <= 7 ? 14 : (lv == 8 ? 9 : 6)));
    const Res m = lv >= 9 ? R_PARTS : (lv >= 5 ? R_IRON : R_WOOD);
    const f32 need = lv >= 9 ? 3.f : (lv >= 7 ? 5.f : 3.f);
    hv = tmin(hv, (int)(c.res[m] * .5f / need));
    hv = clamp(hv, 0, 60);
    c.res[m] -= (f32)hv * need;
    a.heavy = (u8)hv;
    const f32 food = tmin(c.food() * .1f, (f32)men.size() * 3.f), fk = c.food() > 1 ? food / c.food() : 0.f;
    for (int r = 0; r < FOODS; r++) c.res[r] *= 1.f - fk;
    const u32 en = C[(size_t)to].nation >= 0
        ? (u32)nameN(defend >= 0 && c.siegeBy >= 0 ? c.siegeBy : (C[(size_t)to].nation != ni ? C[(size_t)to].nation : foe[0]))
        : 0;
    for (int i : men) {
        Person& p = P[(size_t)i];
        if (p.at >= 0) goOut(i, B[(size_t)p.at].door());
        p.army = (i32)ai;
        p.target = -1;
        p.goal = -1;
        p.carry = 0;
        stop(p);
        p.act = (u8)Act::March;
        remember(i, Mem::Battle, -4, en);
        refreshLook(i);
        a.men.push_back(i);
    }
    a.size0 = (i32)a.men.size();
    n.lastArmy = month();
    armies[ai] = std::move(a);
    Army& z = armies[ai];
    std::vector<vec2> keep;
    for (int i : z.men) keep.push_back(P[(size_t)i].pos);
    ride(z, 0);
    for (size_t k = 0; k < z.men.size(); k++) P[(size_t)z.men[k]].pos = P[(size_t)z.men[k]].prev = keep[k];  // それぞれの家から歩いて集まる
}
void Sim::disband(int ai) {
    Army& a = armies[(size_t)ai];
    if (!a.alive) return;
    a.alive = false;
    std::vector<i32> men;
    men.swap(a.men);
    vec2 shore = a.pos;
    if (a.mode == 2) {
        const ivec2 s = shoreNear(a.pos, 90, true);
        if (s.x >= 0) shore = mid(s);
    }
    for (int i : men) {
        Person& p = P[(size_t)i];
        p.army = -1;
        p.veh = 0;
        p.flags &= (u16) ~(PF_ABOARD | PF_MILITIA);
        if (a.mode == 2) p.pos = p.prev = shore;
        if (X[(size_t)i].title == (u8)Title::General && !rng.chance(.5f)) X[(size_t)i].title = 0;
        if (p.at >= 0) continue;
        p.last = 0;
        refreshLook(i);
        p.target = -1;
        goHome(i);
    }
}
void Sim::alarm(int ci, int foe) {  // 敵が近い: 兵と見張りが門へ出る。ルールによっては平民も守る
    City& c = C[(size_t)ci];
    const bool civ = rule(RU_FIGHTER, c.nation, c.race) >= 1;
    int mil = 0;
    const int cap = tmax(0, c.adults / 6 - (int)c.called);
    const vec2 g = gate(c);  // 1 回の包囲で平民が出るのは、大人の 6 人に 1 人まで
    for (size_t k = 0; k < c.folk.size(); k++) {
        const int i = c.folk[k];
        Person& p = P[(size_t)i];
        if (p.at < 0 || p.army >= 0 || !p.adult() || p.hp * 3 < p.hpMax) continue;
        const bool arm = p.job == (u8)Job::Soldier || p.job == (u8)Job::Guard;
        if (!arm) {
            if (!civ || mil >= cap || (p.flags & (PF_OLD | PF_SICK)) || X[(size_t)i].title
                || axisOf(i, X_AGGR) + axisOf(i, X_LOYA) + (int)(hash32(p.uid) % 80) < 60)
                continue;
            mil++;
            c.called++;
            p.flags |= PF_MILITIA;
        }
        const vec2 from = B[(size_t)p.at].door();
        const bool near = dist2(from, g) < 30 * 30;
        goOut(i, near ? from : g + vec2{rng.range(-5, 5), rng.range(-3, 0)});
        if (!passable(i, (int)p.pos.x, (int)p.pos.y)) p.pos = p.prev = g;
        p.act = (u8)Act::Fight;
        p.target = foe;
        p.tk = 0;
        p.timer = foe >= 0 ? 160 : 2;
        p.phase = 1;
        X[(size_t)i].why = W_BRAVE;
        refreshLook(i);
    }
}

// ------------------------------------------------------------ 攻める
bool Sim::nextTarget(int ai) {
    Army& a = armies[(size_t)ai];
    if (a.war < 0 || !wars[(size_t)a.war].alive || (i32)a.men.size() * 10 < a.size0 * 7 || N[(size_t)a.nation].tired > 55) return false;
    const War& v = wars[(size_t)a.war];
    const bool sa = std::find(v.a.begin(), v.a.end(), a.nation) != v.a.end();
    std::vector<std::pair<f32, int>> cand;
    f32 mine = 0;
    for (int i : a.men) mine += attackOf(i);
    for (int f : sa ? v.b : v.a)
        for (int c : N[(size_t)f].cities) {
            const City& q = C[(size_t)c];
            const f32 d = std::sqrt(dist2(a.pos, gate(q)));
            if (d < 150 + N[(size_t)a.nation].level * 12
                && (f32)(q.soldiers + q.adults / 14) * 11.f * (1.f + (f32)(q.level - 1) * .24f) < mine * 1.5f)
                cand.push_back({d - (c == v.goal ? 90.f : 0.f), c});
        }
    std::sort(cand.begin(), cand.end());
    for (size_t k = 0; k < cand.size() && k < 3; k++) {
        a.target = cand[k].second;
        if (planMarch(a, gate(C[(size_t)a.target]))) {
            a.state = AR_MARCH;
            return true;
        }
    }
    a.target = -1;
    return false;
}
void Sim::capture(int ci, int nn, int ai) {
    City& c = C[(size_t)ci];
    const int old = c.nation;
    if (old == nn || old < 0) return;
    const vec2 at{(f32)c.cx, (f32)c.cy};
    const int wi = warOf(nn, old), lc = rule(RU_LOSTCITY, old, c.race);
    const int gen = ai >= 0 && valid(armies[(size_t)ai].general) ? armies[(size_t)ai].general.i : -1;
    const u32 cause = wi >= 0 ? wars[(size_t)wi].log : 0;
    if (rule(RU_LOOT) == 0 && ai >= 0 && armies[(size_t)ai].city >= 0 && C[(size_t)armies[(size_t)ai].city].alive) {
        City& h = C[(size_t)armies[(size_t)ai].city];
        const f32 g = c.gold * .5f;
        c.gold -= g;
        h.gold += g;
        for (int r = 0; r < RES; r++) {
            const f32 k = c.res[r] * .15f;
            c.res[r] -= k;
            h.res[r] += k;
        }
    }
    if (wi >= 0) {
        War& v = wars[(size_t)wi];
        const bool sa = std::find(v.a.begin(), v.a.end(), nn) != v.a.end();
        const f32 k = N[(size_t)old].capital == ci ? 45.f : 18.f + (f32)tmin(20, c.pop / 60);
        v.score = clamp(v.score + (sa ? k : -k), -100.f, 100.f);
    }
    N[(size_t)nn].tired = tmax(0.f, N[(size_t)nn].tired - 6);
    N[(size_t)old].tired = tmin(100.f, N[(size_t)old].tired + 9);
    c.siege = 0;
    c.siegeBy = -1;
    if (gen >= 0) {
        X[(size_t)gen].renown = (u16)tmin(60000, X[(size_t)gen].renown + 25);
        remember(gen, Mem::Won, 40, (u32)nameN(old));
    }
    if (lc != 0) {
        if (lc == 1 && rule(RU_VASSAL) == 0) {
            vassal(old, nn, true);
            note(LK_VASSAL, 3, at, old, nn, ci, -1, -1, 0, cause);
        }
        if (wi >= 0) endWar(wi, std::find(wars[(size_t)wi].a.begin(), wars[(size_t)wi].a.end(), nn) != wars[(size_t)wi].a.end() ? 0 : 1, 1);
        return;
    }
    const bool back = c.founder == nn;
    note(LK_CAPTURE, c.pop >= 500 || N[(size_t)old].capital == ci ? 4 : 3, at, nn, old, ci, gen, -1, 0, cause);
    for (int i : c.folk)
        if (P[(size_t)i].act == (u8)Act::Fight && P[(size_t)i].at < 0 && P[(size_t)i].army < 0) {
            P[(size_t)i].act = (u8)Act::Rest;
            P[(size_t)i].phase = 1;
            P[(size_t)i].timer = 40;
            P[(size_t)i].flags &= (u16)~PF_MILITIA;
        }
    setCityNation(ci, nn);
    City& k = C[(size_t)ci];
    k.loyalty = back ? 78.f
                     : 34.f + (f32)(k.race == N[(size_t)nn].race) * 14.f + (f32)(k.culture == N[(size_t)nn].culture) * 8.f
            + (f32)(k.religion >= 0 && k.religion == N[(size_t)nn].religion) * 6.f;
    syncLevel(nn);
    if (N[(size_t)old].alive) {
        syncLevel(old);
        refreshNation(old);
    }
    refreshNation(nn);
    if (k.level > N[(size_t)nn].level || (N[(size_t)nn].capital >= 0 && k.level > C[(size_t)N[(size_t)nn].capital].level))
        learn(N[(size_t)nn].capital, C[(size_t)N[(size_t)nn].capital].level + 1, 4, old);
    emit(Ev::Ring, at, 1, 2.5f, N[(size_t)nn].col0);
}
void Sim::siegeTick(int ai) {  // 8 tick ごと: 守る人が少なければ、少しずつ街を押さえる
    Army& a = armies[(size_t)ai];
    const int ti = a.target;
    City& c = C[(size_t)ti];
    const vec2 m{(f32)c.cx + .5f, (f32)c.cy + .5f};
    int atk = 0, def = 0, giants = 0;
    nearPeople(m, 16.f + (f32)c.size * 2, [&](int i) {
        const Person& p = P[(size_t)i];
        const bool arm = p.job == (u8)Job::Soldier || p.job == (u8)Job::Guard || (p.flags & PF_MILITIA) || p.act == (u8)Act::Fight;
        if (!arm || p.stun) return;
        if (ally(p.nation, a.nation))
            atk++;
        else if (atWar(p.nation, a.nation))
            def++;
    });
    giants = c.dark > month() ? 0 : c.automa[7];
    if (atk > 0) {
        c.siegeBy = a.nation;
        if (c.keyBy >= 0 && ally(c.keyBy, a.nation)) {
            c.keyBy = -1;
            c.siege = tmax(c.siege, 45.f);
            emit(Ev::Ring, gate(c), 1, 1.6f, N[(size_t)a.nation].col0);
        }  // 門が内側から開く
        if ((f32)atk > (f32)def * 1.4f + (f32)giants * 5.f) {
            const f32 k =
                clamp((f32)atk / (8.f + (f32)c.pop * .025f), .35f, 2.6f) / (1.f + .12f * (f32)c.fac[F_TOWER]) / N[(size_t)c.nation].fxOf(FX_DEF);
            c.siege += k * mul(a.general.i >= 0 && valid(a.general) ? a.general.i : a.men[0], M_SIEGE);
        } else
            c.siege = tmax(0.f, c.siege - .5f);
    }
    if (c.siege >= 100) {
        capture(ti, a.nation, ai);
        return;
    }
    // 手のあいた兵は、塔や兵舎から順にこわす
    if (rule(RU_BREAK) == 2) return;
    for (int i : a.men) {
        Person& p = P[(size_t)i];
        if (p.act != (u8)Act::March || p.at >= 0 || ((i * 7 + (int)tick) & 127) >= 8 || !rng.chance(.5f)) continue;
        int best = -1;
        f32 bd = 1e9f;
        for (int g = 0; g < 8 && !c.bld.empty(); g++) {
            const int b = c.bld[rng.below((u32)c.bld.size())];
            const Building& q = B[(size_t)b];
            f32 d = std::sqrt(dist2(q.mid(), p.pos)) - (q.type == BT_FAC && (q.kind == F_TOWER || q.kind == F_BARRACKS) ? 14.f : 0.f)
                + (q.type == BT_HOUSE ? 6.f : 0.f) + (q.type == BT_WONDER ? 60.f : 0.f);
            if (d < bd) {
                bd = d;
                best = b;
            }
        }
        if (best >= 0 && bd < 20) {
            p.act = (u8)Act::Fight;
            p.tk = 2;
            p.target = best;
            p.timer = 260;
            p.phase = 1;
            stop(p);
        }
    }
}

void Sim::armyTick(int ai) {
    Army& a = armies[(size_t)ai];
    const int n = (int)a.men.size();
    const bool settle = a.state == AR_SETTLE;
    if (!n) {
        a.alive = false;
        if (settle && a.target >= 0 && C[(size_t)a.target].alive && C[(size_t)a.target].folk.empty()) razeCity(a.target);
        return;
    }
    const int phase = (int)((tick + ai * 5) & 15);
    int still = 0;
    for (int i : a.men) still += P[(size_t)i].stun > 0;
    if (still * 2 > n) return;        // 半分より多くがしびれていたら、動かずに待つ
    if (phase == 0 && a.mode == 2) {  // 船が足りなくなったら、乗りきれない人は海に投げ出される
        int ships = 0;
        for (int i : a.men) ships += P[(size_t)i].veh > 0;
        if (ships * SEAT < n) {
            std::vector<i32> over;
            int seat = ships * SEAT - ships;
            for (int i : a.men)
                if ((P[(size_t)i].flags & PF_ABOARD) && --seat < 0) over.push_back(i);
            if (!ships && !over.empty()) {
                P[(size_t)over.back()].flags &= (u16)~PF_ABOARD;
                P[(size_t)over.back()].veh = (u8)(1 + (int)Vehicle::Raft);
                over.pop_back();
            }
            for (int i : over)
                if (rng.chance(.5f)) kill(i, CA_WATER, -1, -1);
            if (a.men.empty()) return;
        }
    }
    if (phase == 0 && a.mode != 2 && !settle) {  // 敵が近ければ降りて戦い、遠ければトラックに乗る
        bool foe = false;
        nearPeople(a.pos, 15, [&](int i) {
            foe |= atWar(P[(size_t)i].nation, a.nation)
                && (P[(size_t)i].job == (u8)Job::Soldier || P[(size_t)i].act == (u8)Act::Fight || P[(size_t)i].job == (u8)Job::Guard);
        });
        if (!foe) nearAnimals(a.pos, 13, [&](int i) { foe |= hostile(A[(size_t)i], a.nation); });
        const bool goal = a.target >= 0 && dist2(a.pos, gate(C[(size_t)a.target])) < 34 * 34;
        if (a.mode == 1 && (foe || goal || a.state == AR_SIEGE))
            ride(a, 0);
        else if (a.mode == 0 && !foe && !goal && N[(size_t)a.nation].level >= 7 && (a.state == AR_MARCH || a.state == AR_BACK)
            && a.at < (i32)a.route.size() && !(a.at >= a.sea0 && a.at < a.sea1)) {
            int far = 0;
            for (int i : a.men) far += dist2(P[(size_t)i].pos, a.pos) > 15 * 15 || P[(size_t)i].act == (u8)Act::Fight;
            if (far * 6 < n) ride(a, 1);
        }
    }
    marchMen(a);
    if (a.state != AR_BACK && a.state != AR_SETTLE && (a.war < 0 || !wars[(size_t)a.war].alive)) {
        a.state = AR_BACK;
        a.route.clear();
        a.at = 0;
    }
    switch (a.state) {
        case AR_GATHER: {
            if (phase) break;
            int here = 0;
            for (int i : a.men) here += dist2(P[(size_t)i].pos, a.pos) < 90;
            a.wait += 16;
            if (here * 6 < n * 5 && a.wait < 420) break;
            a.wait = 0;
            if (a.target < 0 || !C[(size_t)a.target].alive || !planMarch(a, gate(C[(size_t)a.target]))) {
                disband(ai);
                return;
            }
            a.state = AR_MARCH;
            break;
        }
        case AR_MARCH: {
            if (a.target < 0 || !C[(size_t)a.target].alive
                || (C[(size_t)a.target].nation != a.nation && !atWar(C[(size_t)a.target].nation, a.nation))) {
                if (phase == 0 && !nextTarget(ai)) {
                    a.state = AR_BACK;
                    a.route.clear();
                    a.at = 0;
                }
                break;
            }
            if (phase == 0) {
                int busy = 0;
                for (int i : a.men) busy += P[(size_t)i].act == (u8)Act::Fight;
                a.wait = busy * 3 > n ? 1 : 0;
                const City& c = C[(size_t)a.target];
                if (c.nation != a.nation && dist2(a.pos, gate(c)) < 20 * 20 && ((tick >> 4) & 3) == 0) alarm(a.target, a.men[0]);
            }
            if (a.wait && a.mode != 2 && !(a.at >= a.sea0 && a.at < a.sea1)) break;
            int r = moveArmy(a);
            if (r < 0 && a.mode == 0 && dist2(a.pos, gate(C[(size_t)a.target])) < 30 * 30) r = 1;  // 門の前がふさがっていたら、そこから囲む
            if (r < 0) {
                if (a.mode == 2 || a.jam > 30 || !planMarch(a, gate(C[(size_t)a.target]))) {
                    a.state = AR_BACK;
                    a.route.clear();
                    a.at = 0;
                }
                break;
            }
            const City& c = C[(size_t)a.target];
            if (r == 1 || (a.mode == 0 && dist2(a.pos, {(f32)c.cx, (f32)c.cy}) < 8 * 8)) {
                a.state = c.nation == a.nation ? AR_BACK : AR_SIEGE;
                a.route.clear();
                a.at = 0;
                a.wait = 0;
                if (a.state == AR_SIEGE && a.size0 >= 20)
                    note(LK_BATTLE, 2, a.pos, a.nation, c.nation, a.target, valid(a.general) ? a.general.i : -1, -1, 0, wars[(size_t)a.war].log);
            }
            break;
        }
        case AR_SIEGE: {
            if (a.target < 0 || !C[(size_t)a.target].alive || C[(size_t)a.target].nation == a.nation
                || !atWar(C[(size_t)a.target].nation, a.nation)) {
                if (!nextTarget(ai)) {
                    a.state = AR_BACK;
                    a.route.clear();
                    a.at = 0;
                }
                break;
            }
            if ((phase & 7) == 0)
                siegeTick(ai);
            else if (phase == 4)
                siegeBomb(armies[(size_t)ai]);
            if (!armies[(size_t)ai].alive || armies[(size_t)ai].men.empty()) return;
            Army& q = armies[(size_t)ai];
            if (phase == 0 && ((tick >> 4) & 7) == 0 && q.target >= 0) alarm(q.target, q.men[0]);
            if (phase == 3 && q.state == AR_SIEGE && q.target >= 0 && (tick >> 4) % 5 == 0) {
                const City& c = C[(size_t)q.target];
                const vec2 t{(f32)c.cx + rng.range(-6, 6), (f32)c.oy + rng.range(-3, 0)};
                if (passable(0, (int)t.x, (int)t.y) && paths->clear(q.pos, t)) {
                    q.step = normalize(t - q.pos + vec2{1e-4f, 0});
                    q.pos = t;
                    q.trail.clear();
                }
            }  // 街の中で陣を動かす
            if (++q.wait > 5 * MONTH) {
                q.state = AR_BACK;
                q.route.clear();
                q.at = 0;
            }
            break;
        }
        case AR_BACK: {
            if (a.route.empty()) {
                if (phase) break;
                int hc = a.city;
                if (hc < 0 || !C[(size_t)hc].alive || C[(size_t)hc].nation != a.nation) {
                    hc = -1;
                    f32 bd = 1e18f;
                    for (int c : N[(size_t)a.nation].cities) {
                        const f32 d = dist2(gate(C[(size_t)c]), a.pos);
                        if (d < bd) {
                            bd = d;
                            hc = c;
                        }
                    }
                }
                if (hc < 0 || dist2(a.pos, gate(C[(size_t)hc])) < 25 || !planMarch(a, gate(C[(size_t)hc])) || a.route.empty()) {
                    disband(ai);
                    return;
                }
            }
            const int r = moveArmy(a);
            if (r) {
                if (a.mode == 2 && r < 0) {
                    a.route.clear();
                    a.at = 0;
                }
                disband(ai);
                return;
            }
            break;
        }
        case AR_SETTLE: {
            const int r = moveArmy(a);
            if (!r && a.target >= 0 && C[(size_t)a.target].alive) break;
            const int t = a.target;
            if (t < 0 || !C[(size_t)t].alive || r < 0) {
                disband(ai);
                if (t >= 0 && C[(size_t)t].alive && C[(size_t)t].folk.empty()) razeCity(t);
                return;
            }
            std::vector<i32> men;
            men.swap(a.men);
            a.alive = false;
            const u32 cn = (u32)nameC(t);
            bool first = C[(size_t)t].folk.empty();
            for (int i : men) {
                Person& p = P[(size_t)i];
                p.army = -1;
                p.veh = 0;
                p.flags &= (u16)~PF_ABOARD;
                joinCity(i, t);
                remember(i, Mem::Founded, 30, cn);
                if (C[(size_t)t].hall >= 0) goIn(i, C[(size_t)t].hall);
                refreshLook(i);
            }
            if (first) note(LK_CITY, 2, gate(C[(size_t)t]), C[(size_t)t].nation, -1, t);
            return;
        }
        default: break;
    }
    Army& q = armies[(size_t)ai];
    if (phase == 7 && q.alive && q.state != AR_BACK && q.state != AR_SETTLE && (i32)q.men.size() * 10 < q.size0 * 6) {
        q.state = AR_BACK;
        q.route.clear();
        q.at = 0;
        if (q.target >= 0 && C[(size_t)q.target].siegeBy == q.nation) {
            C[(size_t)q.target].siegeBy = -1;
            C[(size_t)q.target].siege *= .5f;
        }
    }  // 4 割を失ったら引きあげる
}

}  // namespace gb::sim
