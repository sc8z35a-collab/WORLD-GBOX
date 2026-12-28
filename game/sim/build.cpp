// 建物: 形と耐久度・材料・区画選び・道・工事・こわれ方。街と国の土地の出入りもここ
#include "game/sim/path.h"
#include "game/sim/sim.h"

namespace gb::sim {
using art::Ground;
using art::Prop;

// ------------------------------------------------------------ 形と材料
Cost buildCost(int stage, f32 people) {  // 1 人分の材料 x 人数
    //                                0    1    2    3    4    5    6    7     8    9    10   11   12
    static const f32 W[MAX_LEVEL + 1] = {2, 2, 3, 5, 3, 3, 2, 1.2f, .8f, .5f, .5f, .3f, .3f},
                                   S[MAX_LEVEL + 1] = {0, 0, .3f, 1, 5, 5, 6, 8, 8, 9, 10, 11, 12},
                                   M[MAX_LEVEL + 1] = {0, 0, 0, .1f, .3f, .5f, 1.5f, 3, 4, 5, 6, 7, 8};
    static const f32 G[MAX_LEVEL + 1] = {0, 0, 0, 0, .1f, .2f, .3f, .4f, .5f, .6f, .7f, .8f, 1},
                                   Q[MAX_LEVEL + 1] = {0, 0, 0, 0, 0, 0, 0, 0, 0, .1f, .3f, .6f, 1},
                                   R[MAX_LEVEL + 1] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, .05f, .2f};
    const int l = STAGE_DEF[stage].lv;
    return {W[l] * people, S[l] * people, M[l] * people, G[l] * people, Q[l] * people, R[l] * people};
}
f32 facPeople(int type, int kind, int stage) {
    const f32 cap = STAGE_DEF[stage].cap;
    return type == BT_WONDER ? cap * 2.5f + 60.f : (type == BT_FAC ? tmin(cap, 60.f + cap * .35f) * FAC_DEF[kind].size : cap);
}  // 材料の量を、同じ段階の家の何人分かで表す

void Sim::shape(Building& b, int stage) const {
    b.stage = (u8)stage;
    const int lv = STAGE_DEF[stage].lv, era = eraOf(stage);
    f32 k = 1;
    if (b.type == BT_HOUSE) {
        b.floors = STAGE_DEF[stage].floors;
        b.cap = STAGE_DEF[stage].cap;
    } else if (b.type == BT_FAC) {
        b.floors = (u8)ERA_FLOORS[era];
        b.cap = 0;
        if (b.kind == F_BARRACKS || b.kind == F_TOWER) k = 1.3f;
    } else {
        b.floors = tmax<u8>(3, FLOOR_MAX[lv]);
        b.cap = 0;
        k = 3;
    }
    b.hpMax = (u16)clamp((f32)HARD[b.type == BT_FAC ? tmin(lv, tmax(1, ERA_LV[era])) : lv] * (1.f + .1f * (f32)(b.floors - 1)) * k, 1.f, 65535.f);
}
std::string Sim::buildingName(const Building& b) const {
    return b.type == BT_HOUSE ? STAGE_DEF[b.stage].name
                              : (b.type == BT_FAC ? FAC_DEF[b.kind].name[eraOf(b.stage)] : (b.type == BT_WONDER ? WONDER_DEF[b.kind].name : ""));
}
int Sim::workers(const Building& b) const {
    return b.type == BT_WONDER ? 16 : tmax(2, 1 + (int)b.floors + (b.type == BT_HOUSE ? STAGE_DEF[b.next ? b.next : b.stage].cap / 90 : 0));
}  // 工事に要る大工の数

bool Sim::payFor(int ci, const Cost& k0) {  // 材料がそろっていれば払う。足りなければ planA に物の番号を残す
    City& c = C[(size_t)ci];
    const f32 metal = c.res[R_IRON] + c.res[R_COPPER];
    Cost k = k0;
    if (metal < k.metal && k.metal <= 60) {
        const f32 d = k.metal - metal;
        k.metal = metal;
        k.stone += d * 3;
        k.wood += d * 1.5f;
    }  // 少しの金具は、石と木の組み方で代える
    const int no = c.res[R_WOOD] < k.wood
        ? R_WOOD
        : (c.res[R_STONE] < k.stone
                  ? R_STONE
                  : (metal < k.metal
                            ? R_IRON
                            : (c.res[R_GOODS] < k.goods ? R_GOODS
                                                        : (c.res[R_PARTS] < k.parts ? R_PARTS : (c.res[R_MYTHRIL] < k.rare ? R_MYTHRIL : -1)))));
    if (no >= 0) {
        c.planA = no;
        return false;
    }
    c.res[R_WOOD] -= k.wood;
    c.res[R_STONE] -= k.stone;
    const f32 cu = tmin(c.res[R_COPPER], k.metal * .35f), fe = tmin(c.res[R_IRON], k.metal - cu);
    c.res[R_IRON] -= fe;
    c.res[R_COPPER] -= k.metal - fe;
    c.res[R_GOODS] -= k.goods;
    c.res[R_PARTS] -= k.parts;
    c.res[R_MYTHRIL] -= k.rare;
    return true;
}

// ------------------------------------------------------------ 土地と道
bool Sim::claim(int c, int zx, int zy) {
    const int zw = w.w / ZONE, zh = w.h / ZONE;
    if (zx < 0 || zy < 0 || zx >= zw || zy >= zh) return false;
    u16& z = zone[(size_t)(zy * zw + zx)];
    if (z) return z == c + 1;
    z = (u16)(c + 1);
    C[(size_t)c].land.push_back(zy * zw + zx);
    zoneDirty = true;
    return true;
}
void Sim::prepareGround(int x, int y, int s) {  // 敷地と周りをならす
    i64 sum = 0;
    int n = 0;
    for (int j = -1; j <= s; j++)
        for (int i = -1; i <= s; i++)
            if (w.in(x + i, y + j)) {
                int t = w.at(x + i, y + j);
                if (!w.water(t)) {
                    sum += w.height[(size_t)t];
                    n++;
                }
            }
    const int h = n ? clamp((int)(sum / n), w.sea + 4, H_HILL + 14) : w.sea + 6;
    bool shape = false;
    for (int j = -1; j <= s; j++)
        for (int i = -1; i <= s; i++)
            if (w.in(x + i, y + j)) {
                const int t = w.at(x + i, y + j);
                const size_t k = (size_t)t;
                const bool in = i >= 0 && j >= 0 && i < s && j < s;
                if (!in && (w.water(t) || (w.flags[k] & TF_ROAD))) continue;
                if (!w.land(t)) shape = true;
                w.height[k] = (u8)h;
                w.obj[k] = 0;
                if (in) {
                    w.flags[k] &= (u8) ~(TF_FARM | TF_ROAD | TF_LAVA);
                    w.over[k] = 0;
                }
                w.mark(x + i, y + j);
            }
    if (shape) regDirty = true;
}
u8 Sim::roadKind(const City& c) const {
    const Race r = (Race)c.race;
    Ground g;
    const bool wood = r == Race::Sylva || r == Race::Nerea;
    if (c.level <= 2)
        g = Ground::Dirt;
    else if (c.level <= 3)
        g = wood ? Ground::Boardwalk : Ground::Cobble;
    else if (c.level <= 5)
        g = wood ? Ground::Boardwalk : (r == Race::Huma || r == Race::Feria ? Ground::BrickRoad : (r == Race::Orga ? Ground::Dirt : Ground::Cobble));
    else if (c.level <= 6)
        g = c.step >= 2 ? Ground::Paved : Ground::BrickRoad;
    else
        g = c.level <= 8 ? Ground::Asphalt : Ground::Smart;
    return (u8)((int)g + 1);
}
void Sim::layRoad(int c, int x, int y) {
    if (!w.in(x, y)) return;
    const int t = w.at(x, y);
    const size_t k = (size_t)t;
    if (w.water(t) || w.occ[k] || w.height[k] >= H_MOUNT || (w.flags[k] & TF_LAVA)) return;
    w.flags[k] = (u8)((w.flags[k] | TF_ROAD) & ~TF_FARM);
    w.over[k] = roadKind(C[(size_t)c]);
    w.obj[k] = 0;
    w.mark(x, y);
}

// 区画選び。cells=1 (4x4) か 2 (9x9)。kind: -1 家, -2 畑, 0.. 施設, 100 遺産
bool Sim::findLot(int ci, int cells, int& ox, int& oy, int kind) {
    static const std::vector<ivec2> SP = [] {
        std::vector<ivec2> v;
        for (int y = -20; y <= 20; y++)
            for (int x = -20; x <= 20; x++) v.push_back({x, y});
        std::sort(v.begin(), v.end(), [](ivec2 a, ivec2 b) {
            int p = sq(a.x) + sq(a.y), q = sq(b.x) + sq(b.y);
            return p != q ? p < q : (a.y != b.y ? a.y < b.y : a.x < b.x);
        });
        return v;
    }();
    if (freeB.empty() && B.size() >= 29000) return false;  // 予約した数 (30,000) をこえて動かさない
    const City& c = C[(size_t)ci];
    const int s = cells == 2 ? 9 : 4;
    int found = 0;
    f32 best = 1e9f;
    const f32 R = 2.f + std::sqrt((f32)c.bld.size()) * .62f;
    const bool sparse = c.level <= 3, store = kind == F_STORE || kind == F_WATER || kind == F_BATTERY || kind == F_GAS;
    std::vector<vec2> same;
    if (store && c.level >= 6)
        for (int b : c.bld)
            if (B[(size_t)b].type == BT_FAC && B[(size_t)b].kind == kind) same.push_back(B[(size_t)b].mid());  // 倉庫どうしは 12 マス以上はなす
    for (const ivec2& q : SP) {
        const f32 dc = std::sqrt((f32)(sq(q.x) + sq(q.y)));
        if (found >= (kind >= 0 ? 60 : 16) || dc > R + 10) break;
        const int x = c.ox + 1 + q.x * 5, y = c.oy + 1 + q.y * 5;
        if (!w.in(x - 1, y - 1) || !w.in(x + s, y + s)) continue;
        bool ok = true;
        int lo = 255, hi = 0, ringW = 0;
        f32 fert = 0;
        for (int j = -1; j <= s && ok; j++)
            for (int i = -1; i <= s; i++) {
                const int t = w.at(x + i, y + j);
                const size_t k = (size_t)t;
                const bool in = i >= 0 && j >= 0 && i < s && j < s;
                if (!in) {
                    if (w.water(t))
                        ringW++;
                    else if (w.occ[k]) {
                        ok = false;
                        break;
                    }
                    continue;
                }
                if (w.water(t) || w.occ[k] || w.height[k] >= H_MOUNT - 8 || (w.flags[k] & TF_LAVA)
                    || ((w.flags[k] & TF_FARM) && !(kind != -2 && c.level >= 6 && dc < R * .6f))) {
                    ok = false;
                    break;
                }
                const int z = zone[(size_t)(((y + j) / ZONE) * (w.w / ZONE) + (x + i) / ZONE)];
                if (z && z != ci + 1) {
                    ok = false;
                    break;
                }
                lo = tmin<int>(lo, w.height[k]);
                hi = tmax<int>(hi, w.height[k]);
                fert += biomeDef(w.biome[k]).fertility;
            }
        if (!ok || hi - lo > (kind == -2 ? 14 : 30)) continue;
        fert /= (f32)(s * s);
        f32 v = dc + h01(hash2(x, y, c.uid)) * (sparse ? 2.6f : .8f) + (f32)(hi - lo) * .05f + (hi >= H_HILL ? 2.f : 0.f);
        if (kind == -2) {
            if (fert < .22f) continue;
            v = std::fabs(dc - R * .95f) + h01(hash2(x, y, 5)) * 1.2f - fert * 2.2f;
        } else if (kind == F_DOCK) {
            bool sea = false;
            for (int a = 0; a < 40 && !sea; a++) {
                int X = x + (int)(hash2(a, x) % 17) - 6, Y = y + (int)(hash2(a, y, 3) % 17) - 6;
                sea = w.in(X, Y) && w.height[(size_t)w.at(X, Y)] < w.sea - 12;
            }
            if (!sea) continue;
            v -= (f32)tmin(ringW, 6) * .4f;
        } else if (kind == F_MINE || kind == F_LUMBER) {
            const auto& l = kind == F_MINE ? c.ores : c.trees;
            f32 m = 1e9f;
            for (size_t a = 0; a < l.size(); a += 1 + l.size() / 24) m = tmin(m, dist2({(f32)x, (f32)y}, {(f32)(l[a] % w.w), (f32)(l[a] / w.w)}));
            if (m < 1e8f) v = std::sqrt(m) * .2f + dc * .3f;
        } else if (kind == F_BARRACKS || kind == F_TOWER || kind == F_POWER || kind == F_STATION)
            v = std::fabs(dc - R * .8f) + h01(hash2(x, y, c.uid));
        else if (kind == F_FARM)
            v = std::fabs(dc - R * .7f) - fert;
        for (vec2 o : same)
            if (dist2(o, {(f32)x + 2, (f32)y + 2}) < 256) v += 6;
        found++;
        if (v < best) {
            best = v;
            ox = x;
            oy = y;
        }
    }
    return best < 1e8f;
}

// ------------------------------------------------------------ 建てる
int Sim::addBuilding(int ci, u8 type, u8 kind, u8 stage, int x, int y, bool instant) {
    {
        const int s = type == BT_WONDER || (type == BT_FAC && kind == F_HALL) ? 9 : 4;
        for (int j = 0; j < s; j++)
            for (int i = 0; i < s; i++)
                if (const u32 o = w.occ[(size_t)w.at(x + i, y + j)]) removeBuilding((int)o - 1, false);
    }  // となりの街の建物と重なるときは、先に片づける
    int b;
    if (!freeB.empty()) {
        b = freeB.back();
        freeB.pop_back();
        B[(size_t)b] = {};
    } else {
        b = (int)B.size();
        B.emplace_back();
    }
    City& c = C[(size_t)ci];
    Building& q = B[(size_t)b];
    q.type = type;
    q.kind = kind;
    q.race = c.race;
    q.size = type == BT_WONDER || (type == BT_FAC && kind == F_HALL) ? 9 : 4;
    q.x = x;
    q.y = y;
    q.city = ci;
    q.uid = uidNext++;
    q.born = q.fixed = month();
    q.var = (u8)(hash2(x, y, c.uid) % 3);
    shape(q, stage);
    q.hp = q.hpMax;
    const u32 h = hash2(x, y, 77), pal = c.uid * 7919u;
    q.dye1 = (u8)(48 + (hash32(pal + h % 3) & 15));
    q.dye2 = (u8)(32 + (hash32(pal + 9 + (h >> 4) % 3) & 15));
    prepareGround(x, y, q.size);
    for (int j = 0; j < q.size; j++)
        for (int i = 0; i < q.size; i++) w.occ[(size_t)w.at(x + i, y + j)] = (u32)b + 1;
    for (int j = -1; j <= q.size; j++)
        for (int i = -1; i <= q.size; i++) {
            if (i < 0 || j < 0 || i == q.size || j == q.size) layRoad(ci, x + i, y + j);
            claim(ci, (x + i) / ZONE, (y + j) / ZONE);
        }
    if (c.hall >= 0 && b != c.hall) {  // 中心へ道をつなぐ
        int X = x - 1, Y = y - 1;
        const int sx = X > c.ox ? -1 : 1, sy = Y > c.oy ? -1 : 1;
        for (int g = 0; X != c.ox && g < 110; g++) {
            X += sx;
            layRoad(ci, X, Y);
        }
        for (int g = 0; Y != c.oy && g < 110; g++) {
            Y += sy;
            layRoad(ci, X, Y);
        }
    }
    c.bld.push_back(b);
    if (type == BT_FAC && kind == F_HALL) c.hall = b;
    const Cost k = buildCost(stage, facPeople(type, kind, stage));
    q.left[0] = (u16)tmin(65535.f, k.wood);
    q.left[1] = (u16)tmin(65535.f, k.stone);
    q.left[2] = (u16)tmin(65535.f, k.metal);
    startWork(b, WK_NEW, stage);
    if (instant) {
        q.prog = q.need;
        finishWork(b);
    }
    return b;
}
void Sim::startWork(int b, u8 work, int stage) {
    Building& q = B[(size_t)b];
    q.work = work;
    q.next = (u8)stage;
    q.prog = 0;
    f32 m;
    if (work == WK_RENEW)
        m = 6;
    else if (work == WK_FLOOR)
        m = 12;
    else
        m = q.type == BT_WONDER ? 120.f : (f32)STAGE_DEF[stage].months * (q.type == BT_FAC ? .8f : 1.f);
    q.need = (u16)tmax(16.f, m * 16.f);
    if (work == WK_NEW || work == WK_REBUILD) q.done = 0;
    w.mark(q.x + q.size / 2, q.y + q.size / 2, 2);
}
void Sim::finishWork(int b) {
    Building& q = B[(size_t)b];
    City& c = C[(size_t)q.city];
    const u8 wk = q.work;
    const int from = q.stage, to = q.next ? q.next : q.stage;
    q.work = 0;
    q.next = 0;
    q.prog = 0;
    q.fixed = month();
    if (wk == WK_RENEW && q.type == BT_HOUSE) {
        const u8 fl = q.floors;
        const u16 cap = q.cap, hm = q.hpMax;
        shape(q, to);
        q.floors = fl;
        q.cap = cap;
        q.hpMax = hm;
    }  // 改修: 階と定員と強さは建てたときのまま
    else if (wk == WK_FLOOR) {
        q.floors++;
        const f32 k = (f32)q.floors / (f32)(q.floors - 1);
        q.cap = (u16)tmin<int>(STAGE_DEF[to].cap, (int)((f32)q.cap * k + .5f));
        q.stage = (u8)to;
        q.hpMax = (u16)tmin(65535.f, (f32)HARD[q.lv()] * (1.f + .1f * (f32)(q.floors - 1)));
    } else {
        shape(q, to);
        if (wk != WK_RENEW) q.born = month();
    }
    q.hp = q.hpMax;
    const bool fresh = !q.done;
    q.done = 1;
    if (q.type == BT_FAC && fresh) c.fac[q.kind]++;
    if (q.type == BT_FAC && q.store < 0 && (q.kind == F_STORE || q.kind == F_WATER || q.kind == F_BATTERY || q.kind == F_GAS)) {
        int s;
        if (!freeS.empty()) {
            s = freeS.back();
            freeS.pop_back();
            S[(size_t)s] = {};
        } else {
            s = (int)S.size();
            S.emplace_back();
        }
        S[(size_t)s].b = b;
        q.store = s;
    }
    if (q.store >= 0) {
        const int lv = q.lv();
        S[(size_t)q.store].cap =
            (u32)(q.kind == F_STORE ? STORE_CAP[lv] : (q.kind == F_WATER ? WATER_CAP[lv] : (q.kind == F_BATTERY ? ELEC_CAP[lv] : GAS_CAP[lv])));
    }
    w.mark(q.x + q.size / 2, q.y + q.size / 2, 3);
    w.mark(q.x, q.y, 3);
    emit(wk == WK_NEW ? Ev::Dust : Ev::Level, q.mid(), 1.f, wk == WK_RENEW ? .5f : 1.2f, 0xffe9a8);
    if (q.type == BT_FAC && q.kind == F_FARM && fresh && q.lv() < 9) {
        const int n = q.lv() <= 6 ? 3 : 2;
        for (int k = 0; k < n; k++) addField(q.city);
    }
    if (tick == 0 || c.founded == month()) return;
    if (q.type == BT_WONDER) {
        note(LK_WONDER, 5, q.mid(), c.nation, -1, q.city, -1, -1, q.kind);
        for (int i : c.folk) remember(i, Mem::Feast, 25);
        if (c.nation >= 0) refreshNation(c.nation);
    } else if (q.type == BT_HOUSE && q.lv() == 12) {
        note(LK_CORE, 5, q.mid(), c.nation, -1, q.city, -1, -1, q.stage);
        for (int i : c.folk) remember(i, Mem::Feast, 25);
        emit(Ev::Firework, q.mid(), 8, 3);
    } else if (q.type == BT_FAC && q.kind == F_HALL && eraOf(from) != eraOf(q.stage))
        note(LK_HALL, 2, q.mid(), c.nation, -1, q.city, -1, -1, eraOf(q.stage));
    else if (q.type == BT_FAC && q.kind == F_STATION && fresh)
        note(LK_STATION, 2, q.mid(), c.nation, -1, q.city, -1, -1, eraOf(q.stage));
}

bool Sim::addField(int ci) {
    int x, y;
    if (!findLot(ci, 1, x, y, -2)) return false;
    City& c = C[(size_t)ci];
    prepareGround(x, y, 4);
    const bool wet = biomeDef(w.biome[(size_t)w.at(x, y)]).moist > .55f;
    const int crop = wet && (hash2(x, y) & 1) ? 1 : (int)(hash2(x, y, 4) % 4);
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
            const size_t k = (size_t)w.at(x + i, y + j);
            w.flags[k] |= TF_FARM;
            w.over[k] = (u8)((int)(crop == 1 ? Ground::Paddy : Ground::Farmland) + 1);
            w.obj[k] = objCrop(crop, 0);
            w.mark(x + i, y + j);
            claim(ci, (x + i) / ZONE, (y + j) / ZONE);
        }
    c.fields++;
    int X = x - 1, Y = y - 1;
    const int sx = X > c.ox ? -1 : 1, sy = Y > c.oy ? -1 : 1;
    for (int g = 0; X != c.ox && g < 110; g++) {
        layRoad(ci, X, Y);
        X += sx;
    }
    for (int g = 0; Y != c.oy && g < 110; g++) {
        layRoad(ci, X, Y);
        Y += sy;
    }
    if (rng.chance(.3f)) {
        const int t = w.at(x + rng.irange(0, 3), y + rng.irange(0, 3));
        w.obj[(size_t)t] = objProp(Prop::Scarecrow);
    }
    return true;
}

// ------------------------------------------------------------ こわれる・片づける
int Sim::spareBeds(int ci, int except) const {
    int n = 0;
    for (int b : C[(size_t)ci].bld) {
        const Building& q = B[(size_t)b];
        if (b != except && q.type == BT_HOUSE && q.done && q.work != WK_FLOOR && q.lv() >= 2) n += tmax(0, (int)q.cap - q.folk);
    }
    return n;
}
void Sim::moveOut(int b) {  // 建て替えの前に、住民がほかの家の空きへ移る
    Building& q = B[(size_t)b];
    const City& c = C[(size_t)q.city];
    size_t at = 0;
    std::vector<i32> open;
    for (int k : c.bld) {
        const Building& h = B[(size_t)k];
        if (k != b && h.type == BT_HOUSE && h.done && h.folk < h.cap && h.work != WK_FLOOR) open.push_back(k);
    }
    std::sort(open.begin(), open.end(),
        [&](int l, int r) { return B[(size_t)l].stage != B[(size_t)r].stage ? B[(size_t)l].stage > B[(size_t)r].stage : l < r; });
    std::vector<i32> who;
    for (int i : c.folk)
        if (P[(size_t)i].home == b) who.push_back(i);
    std::stable_sort(who.begin(), who.end(), [&](int l, int r) { return X[(size_t)l].fam < X[(size_t)r].fam; });  // 家族はまとまって移る
    for (int i : who) {
        while (at < open.size() && B[(size_t)open[at]].folk >= B[(size_t)open[at]].cap) at++;
        if (at >= open.size())
            dropHome(i);
        else
            moveIn(i, open[at]);
        Person& p = P[(size_t)i];
        if (p.at == b) {
            if (p.home >= 0)
                goIn(i, p.home);
            else {
                goOut(i, q.door());
                goHome(i);
            }
        }
    }
}

void Sim::removeBuilding(int b, bool rubble, int cause) {
    Building& q = B[(size_t)b];
    if (!q.type) return;
    const int ci = q.city;
    City& c = C[(size_t)ci];
    const vec2 door = q.door();
    Evac ev;
    ev.city = ci;
    ev.pos = door;
    ev.byNation = cause > 0 ? cause - 1 : -1;
    for (int i : c.folk) {
        Person& p = P[(size_t)i];
        if (p.home == b) {
            p.home = -1;
            if (!rubble) p.last = 0;
        }
        if (p.work == b) {
            p.work = -1;
            p.job = 0;
        }
        if (p.at == b) {
            if (rubble) {
                p.at = -2;
                ev.who.push_back(i);
            } else {
                goOut(i, door);
                p.last = 0;
                goHome(i);
            }
        } else if (p.target == b
            && (p.act == (u8)Act::Home || p.act == (u8)Act::Heal || p.act == (u8)Act::Study || p.act == (u8)Act::Market || p.act == (u8)Act::Haul
                || p.act == (u8)Act::Pray))
            p.target = -1;
    }
    if (rubble && !ev.who.empty()) {
        ev.harm = tmin(.6f, .10f + .010f * (f32)q.floors);
        evac_.push_back(std::move(ev));
    }
    if (q.done && q.type == BT_FAC && c.fac[q.kind] > 0) c.fac[q.kind]--;
    if (c.hall == b) c.hall = -1;
    std::erase(c.bld, b);
    int spark = -1;      // 火は片づけた後に付ける (先に付けると、この建物をもう一度こわしてしまう)
    if (q.store >= 0) {  // こわれると、中のたくわえも全部なくなる
        Store& s = S[(size_t)q.store];
        if (rubble) {
            if (q.kind == F_STORE) {
                f32 lost = 0;
                for (int r = 0; r < RES; r++) {
                    c.res[r] = tmax(0.f, c.res[r] - (f32)s.amt[r]);
                    lost += (f32)s.amt[r];
                }
                if (lost > (f32)c.pop * .5f) note(LK_STORELOST, 2, q.mid(), c.nation, -1, ci, -1, -1, (i32)lost);
            } else {
                const int f = q.kind == F_WATER ? FL_WATER : (q.kind == F_BATTERY ? FL_ELEC : FL_GAS);
                const bool full = s.amt[0] * 5 > s.cap;
                c.flow[f] = tmax(0.f, c.flow[f] - (f32)s.amt[0]);
                if (full) {
                    if (f == FL_WATER)
                        hazard(Hz::Rain, q.mid(), 60, 4);
                    else if (f == FL_GAS)
                        hazard(Hz::Boom, q.mid(), 6, 5, 160);
                    else
                        spark = w.clampAt(q.x + 2, q.y + 2);
                }
            }
        }
        s = {};
        freeS.push_back(q.store);
        q.store = -1;
    }
    for (int j = 0; j < q.size; j++)
        for (int i = 0; i < q.size; i++)
            if (w.in(q.x + i, q.y + j)) {
                const size_t k = (size_t)w.at(q.x + i, q.y + j);
                if (w.occ[k] == (u32)b + 1) w.occ[k] = 0;
                w.mark(q.x + i, q.y + j);
            }
    if (rubble) {
        emit(Ev::Crumble, q.mid(), 1, (f32)q.size * .4f + (f32)q.floors * .05f);
        const Rm k = q.type == BT_WONDER ? Rm::Ruin : (q.floors >= 8 ? Rm::Big : (STAGE_DEF[q.stage].lv <= 2 ? Rm::Wood : Rm::Rubble));
        remain(k, q.x, q.y, q.size, q.stage, q.left, q.burning > 0, ci);
    } else {  // ていねいな解体: 材料の一部が戻る
        const int lv = STAGE_DEF[q.stage].lv;
        const f32 back = lv <= 2 ? .2f : (lv == 3 ? .4f : (lv <= 5 ? .5f : (lv <= 7 ? .45f : (lv <= 9 ? .4f : .35f))));
        c.res[R_WOOD] += (f32)q.left[0] * back;
        c.res[R_STONE] += (f32)q.left[1] * back;
        c.res[R_IRON] += (f32)q.left[2] * back;
    }
    q = {};
    freeB.push_back(b);
    if (spark >= 0) ignite(spark, 60);
}

void Sim::evacuate(int b, f32 harm) {  // 火が出たら、中の人は外へ逃げる
    const Building& q = B[(size_t)b];
    Evac ev;
    ev.city = q.city;
    ev.pos = q.door();
    ev.harm = harm;
    for (int i : C[(size_t)q.city].folk)
        if (P[(size_t)i].at == b) {
            P[(size_t)i].at = -2;
            ev.who.push_back(i);
        }
    if (!ev.who.empty()) evac_.push_back(std::move(ev));
}
void Sim::damageBuilding(int b, f32 d, bool fire, bool low, int byNation) {
    Building& q = B[(size_t)b];
    if (!q.type) return;
    if (q.type == BT_WONDER && rule(RU_RELIC) == 1) return;
    if (fire && !q.burning && rng.chance(q.lv() >= 9 ? .1f : .4f)) {
        q.burning = 1;
        burning_.push_back(-1 - b);
        w.mark(q.x + 2, q.y + 2, 2);
        evacuate(b, .02f);
        int n = 0;
        for (int k : C[(size_t)q.city].bld) n += B[(size_t)k].burning > 0;
        if (n == 4) note(LK_FIRE, 2, q.mid(), C[(size_t)q.city].nation, -1, q.city);
    }
    if (low && q.floors >= 8) d *= 1.5f;  // 高い建物は、下の 3 階への攻撃に弱い
    const int was = damageLevel(q);
    const int hp = (int)q.hp - (int)tmax(1.f, d + .5f);
    if (hp > 0) {
        q.hp = (u16)hp;
        if (damageLevel(q) != was) {
            w.mark(q.x + 2, q.y + 2, 2);
            emit(Ev::Dust, q.mid(), 1, .8f);
        }
        return;
    }
    const int ci = q.city;
    City& c = C[(size_t)ci];
    const u8 type = q.type, kind = q.kind, stage = q.stage;
    const vec2 at = q.mid();
    if (type == BT_WONDER)
        note(LK_WONDER_LOST, 4, at, c.nation, byNation, ci, -1, -1, kind);
    else if (type == BT_HOUSE && STAGE_DEF[stage].cap >= 300)
        note(LK_BIGLOST, STAGE_DEF[stage].lv == 12 ? 5 : 3, at, c.nation, byNation, ci, -1, -1, stage);
    if (type == BT_WONDER && byNation >= 0 && c.nation >= 0) opinion(c.nation, byNation, -40);
    removeBuilding(b, true, byNation + 1);
}

// ------------------------------------------------------------ 街を開く・失う・国が変わる
int Sim::foundCity(int nation, int race, vec2 at, const std::vector<int>& folk) {
    int ci = -1;
    for (size_t k = 0; k < C.size(); k++)
        if (!C[k].alive && C[k].folk.empty() && month() - C[k].founded > YM * 10) {
            ci = (int)k;
            break;
        }
    if (ci < 0) {
        if (C.size() >= 4096) return -1;
        ci = (int)C.size();
        C.emplace_back();
    }
    C[(size_t)ci] = City{};
    City& c = C[(size_t)ci];
    Nation& n = N[(size_t)nation];
    c.alive = true;
    c.uid = uidNext++;
    c.race = (u8)race;
    c.nation = nation;
    c.founder = nation;
    c.name = cityName(race, c.uid * 131u);
    c.cx = (int)at.x;
    c.cy = (int)at.y;
    c.ox = c.cx - 5;
    c.oy = c.cy - 5;
    c.founded = c.lastSettle = month();
    c.culture = n.culture;
    c.religion = n.religion;
    n.cities.push_back(ci);
    if (n.capital < 0) n.capital = ci;
    int lv = 1;
    if (!n.cities.empty() && n.capital != ci) {
        const City& k = C[(size_t)n.capital];
        lv = tmax(1, tmin<int>(k.level, 7) - 1);
    }  // 開拓団は、国で広まった技術を少し持っていく
    c.level = (u8)lv;
    c.know = 255;
    addBuilding(ci, BT_FAC, F_HALL, (u8)stageOf(lv, 0), c.ox + 1, c.oy + 1, true);
    const int zx = c.cx / ZONE, zy = c.cy / ZONE;
    for (int j = -5; j <= 5; j++)
        for (int i = -5; i <= 5; i++)
            if (i * i + j * j <= 27) claim(ci, zx + i, zy + j);
    for (int i : folk) joinCity(i, ci);
    c.res[R_WOOD] = 24;
    c.res[R_STONE] = 6;
    c.gold = 12;
    cityScan(ci);
    zoneDirty = true;
    return ci;
}
void Sim::razeCity(int ci) {
    City& c = C[(size_t)ci];
    if (!c.alive) return;
    const vec2 at{(f32)c.cx, (f32)c.cy};
    note(LK_CITY_END, c.peak >= 500 ? 4 : 2, at, c.nation, -1, ci);
    const int sz = c.peak, lv = c.level;
    const i32 cn = nameC(ci), nn = c.nation >= 0 ? nameN(c.nation) : 0;
    std::vector<i32> f = c.folk;
    for (int i : f) {
        Person& p = P[(size_t)i];
        if (p.at != -1) {
            goOut(i, at);
            p.act = (u8)Act::Rest;
            p.phase = 1;
            p.timer = 100;
        }
        leaveCity(i);
    }
    std::vector<i32> bl = c.bld;
    for (int b : bl) removeBuilding(b, true);
    for (auto& e : evac_)
        if (e.city == ci)
            for (int i : e.who)
                if (P[(size_t)i].alive() && P[(size_t)i].at == -2) {
                    goOut(i, at);
                    goHome(i);
                }  // もう別の街の人になっていた人も出す
    evac_.erase(std::remove_if(evac_.begin(), evac_.end(), [&](const Evac& e) { return e.city == ci; }), evac_.end());
    for (int z : c.land)
        if (zone[(size_t)z] == ci + 1) zone[(size_t)z] = 0;
    for (auto& a : armies)
        if (a.alive && a.target == ci) a.target = -1;
    for (auto& p : P)
        if (p.alive() && p.goal == ci) p.goal = -1;
    const int nat = c.nation;
    c.alive = false;
    c.founded = month();
    c.land.clear();
    c.folk.clear();
    c.bld.clear();
    c.orders.clear();
    std::fill(std::begin(c.ord0), std::end(c.ord0), 0u);
    c.pop = 0;
    zoneDirty = true;
    if (nat >= 0) {
        Nation& n = N[(size_t)nat];
        std::erase(n.cities, ci);
        if (n.capital == ci) {
            n.capital = -1;
            int bp = -1;
            for (int k : n.cities)
                if (C[(size_t)k].pop > bp) {
                    bp = C[(size_t)k].pop;
                    n.capital = k;
                }
        }
        if (n.cities.empty()) endNation(nat, 0);
    }
    if (rule(RU_GHOST) == 0 && rule(RU_RUIN) == 0 && sz >= 20) {  // 5 年たつと遺跡になる (updateRemains)
        size_t k = 0;
        while (k < ruins.size() && ruins[k].alive) k++;
        if (k == ruins.size() && ruins.size() < 200) ruins.push_back({});
        if (k < ruins.size()) ruins[k] = {true, false, (i32)at.x, (i32)at.y, month(), cn, nn, (u8)lv, c.race, 0, 0};
    }
}
void Sim::setCityNation(int ci, int nn) {
    City& c = C[(size_t)ci];
    const int old = c.nation;
    if (old == nn) return;
    if (old >= 0) {
        Nation& o = N[(size_t)old];
        std::erase(o.cities, ci);
        if (o.capital == ci) {
            o.capital = -1;
            int bp = -1;
            for (int k : o.cities)
                if (C[(size_t)k].pop > bp) {
                    bp = C[(size_t)k].pop;
                    o.capital = k;
                }
        }
    }
    c.nation = nn;
    N[(size_t)nn].cities.push_back(ci);
    if (N[(size_t)nn].capital < 0) N[(size_t)nn].capital = ci;
    c.siegeBy = -1;
    c.siege = 0;
    c.loyalty = 45;
    const u32 who = (u32)nameN(nn);
    for (int i : c.folk) {
        Person& p = P[(size_t)i];
        PersonX& x = X[(size_t)i];
        p.nation = nn;
        if (p.army >= 0) {
            std::erase(armies[(size_t)p.army].men, i);
            p.army = -1;
            p.flags &= (u16)~PF_ABOARD;
            p.veh = 0;
            goHome(i);
        }
        if (x.title == (u8)Title::Ruler || x.title == (u8)Title::Heir || x.title == (u8)Title::General) x.title = 0;
        if (rng.chance(.5f)) remember(i, Mem::Conquered, -30, who);
        refreshLook(i);
    }
    zoneDirty = true;
    if (old >= 0 && N[(size_t)old].alive && N[(size_t)old].cities.empty()) endNation(old, nn + 1);
}

}  // namespace gb::sim
