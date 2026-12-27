// 都市: 人口調査・職の割り当て・区画と道路・建設計画・交易・不満
#include "game/sim/path.h"
#include "game/sim/sim.h"

namespace gb::sim {
using art::Ground;
using art::Prop;

Cost houseCost(int lv) {
    static const Cost C[MAX_LEVEL + 1] = {{}, {4, 0, 0, 0, 0, 0}, {8, 0, 0, 0, 0, 0}, {14, 3, 0, 0, 0, 0}, {10, 15, 0, 0, 0, 0}, {11, 20, 1, 1, 0, 0}, {8, 26, 4, 3, 0, 0}, {6, 32, 7, 5, 0, 0}, {4, 40, 12, 7, 1, 0}, {0, 52, 20, 9, 4, 0}, {4, 60, 26, 10, 8, 0}, {0, 66, 30, 12, 13, 2}, {0, 76, 38, 14, 20, 5}};
    return C[clamp(lv, 1, MAX_LEVEL)];
}
Cost civicCost(int kind, int tier) { const CivicDef& d = CIVIC_DEF[kind]; constexpr f32 W[4] = {1, 1.3f, .8f, .4f}, S[4] = {.4f, 2.f, 3.4f, 4.6f}, M[4] = {0, .5f, 2.2f, 4.f}; return {d.wood * W[tier], d.stone * S[tier], d.metal * M[tier] + (tier >= 2 ? 5.f : 0.f), d.goods * (f32)(tier + 1), tier == 3 ? 6.f : 0.f, 0}; }
static bool canPay(const City& c, const Cost& k) { return c.res[R_WOOD] >= k.wood && c.res[R_STONE] >= k.stone && c.res[R_IRON] + c.res[R_COPPER] >= k.metal && c.res[R_GOODS] >= k.goods && c.res[R_PARTS] >= k.parts && c.res[R_MYTHRIL] >= k.myth; }
static void pay(City& c, const Cost& k) { c.res[R_WOOD] -= k.wood; c.res[R_STONE] -= k.stone; f32 i = tmin(c.res[R_IRON], k.metal); c.res[R_IRON] -= i; c.res[R_COPPER] -= k.metal - i; c.res[R_GOODS] -= k.goods; c.res[R_PARTS] -= k.parts; c.res[R_MYTHRIL] -= k.myth; }
static const char* lacking(const City& c, const Cost& k) { return c.res[R_WOOD] < k.wood ? "木材" : (c.res[R_STONE] < k.stone ? "石材" : (c.res[R_IRON] + c.res[R_COPPER] < k.metal ? "金属" : (c.res[R_GOODS] < k.goods ? "日用品" : (c.res[R_PARTS] < k.parts ? "部品" : "ミスリル")))); }

const char* Sim::buildingName(const Building& b) const { return b.type == BT_HOUSE ? HOUSE_NAME[b.lv] : (b.type == BT_CIVIC ? CIVIC_DEF[b.kind].names[b.lv] : WONDER_DEF[b.kind].name); }

// ------------------------------------------------------------ 土地
bool Sim::claim(int c, int zx, int zy) {
    int zw = w.w / ZONE, zh = w.h / ZONE; if (zx < 0 || zy < 0 || zx >= zw || zy >= zh) return false; u16& z = zone[(size_t)(zy * zw + zx)]; if (z == c + 1) return true; if (z) return false;
    z = (u16)(c + 1); C[(size_t)c].land.push_back(zy * zw + zx); C[(size_t)c].zones++; zoneDirty = true; return true;
}
void Sim::prepareGround(int x, int y, int s) {  // 敷地と周りの道をならす
    i64 sum = 0; int n = 0; for (int j = -1; j <= s; j++) for (int i = -1; i <= s; i++) if (w.in(x + i, y + j)) { int t = w.at(x + i, y + j); if (!w.water(t)) { sum += w.height[(size_t)t]; n++; } } int h = n ? clamp((int)(sum / n), w.sea + 4, H_HILL + 14) : w.sea + 6;
    for (int j = -1; j <= s; j++) for (int i = -1; i <= s; i++) if (w.in(x + i, y + j)) { int t = w.at(x + i, y + j); size_t k = (size_t)t; bool in = i >= 0 && j >= 0 && i < s && j < s; if (!in && (w.water(t) || (w.flags[k] & TF_ROAD))) continue; w.height[k] = (u8)h; w.obj[k] = 0; if (in) { w.flags[k] &= (u8)~(TF_FARM | TF_ROAD); w.over[k] = 0; } w.mark(x + i, y + j); }
}
u8 Sim::roadKind(const City& c) const {
    Race r = (Race)c.race; Ground g = c.level <= 2 ? Ground::Dirt : (c.level <= 3 ? (r == Race::Sylva || r == Race::Nerea ? Ground::Boardwalk : Ground::Cobble) : (c.level <= 5 ? (r == Race::Huma || r == Race::Feria ? Ground::BrickRoad : (r == Race::Sylva || r == Race::Nerea ? Ground::Boardwalk : (r == Race::Orga ? Ground::Dirt : Ground::Cobble))) : (c.level <= 6 ? Ground::Paved : (c.level <= 8 ? Ground::Asphalt : Ground::Smart)))); return (u8)((int)g + 1);
}
void Sim::layRoad(int c, int x, int y) { if (!w.in(x, y)) return; int t = w.at(x, y); size_t k = (size_t)t; if (w.water(t) || w.occ[k] || w.height[k] >= H_MOUNT || (w.flags[k] & TF_LAVA)) return; w.flags[k] = (u8)((w.flags[k] | TF_ROAD) & ~TF_FARM); w.over[k] = roadKind(C[(size_t)c]); if (w.obj[k]) w.obj[k] = 0; w.mark(x, y); }

// 区画選び。cells=1 (4x4) か 2 (9x9)。kind: -1 家, -2 畑, 0.. 公共施設, 100 遺産
bool Sim::findLot(int ci, int cells, int& ox, int& oy, int kind) {
    static const std::vector<ivec2> SP = [] { std::vector<ivec2> v; for (int y = -17; y <= 17; y++) for (int x = -17; x <= 17; x++) v.push_back({x, y}); std::sort(v.begin(), v.end(), [](ivec2 a, ivec2 b) { return sq(a.x) + sq(a.y) < sq(b.x) + sq(b.y); }); return v; }();
    City& c = C[(size_t)ci]; int s = cells == 2 ? 9 : 4, found = 0; f32 best = 1e9f; const f32 R = 2.f + std::sqrt((f32)c.bld.size()) * .62f; bool sparse = c.level <= 3;
    for (const ivec2& q : SP) {
        if (found >= (kind >= 0 ? 60 : 16)) break; f32 dc = std::sqrt((f32)(sq(q.x) + sq(q.y))); if (dc > R + 9) break; int x = c.ox + 1 + q.x * 5, y = c.oy + 1 + q.y * 5; if (!w.in(x - 1, y - 1) || !w.in(x + s, y + s)) continue;
        bool ok = true; int lo = 255, hi = 0, ringW = 0; f32 fert = 0;
        for (int j = -1; j <= s && ok; j++) for (int i = -1; i <= s; i++) { int t = w.at(x + i, y + j); size_t k = (size_t)t; bool in = i >= 0 && j >= 0 && i < s && j < s; if (in) { if (w.water(t) || w.occ[k] || w.height[k] >= H_MOUNT - 8 || (w.flags[k] & TF_LAVA) || ((w.flags[k] & TF_FARM) && !(kind >= 0 && c.level >= 6 && dc < R * .6f))) { ok = false; break; } int z = zone[(size_t)(((y + j) / ZONE) * (w.w / ZONE) + (x + i) / ZONE)]; if (z && z != ci + 1) { ok = false; break; } lo = tmin<int>(lo, w.height[k]); hi = tmax<int>(hi, w.height[k]); fert += biomeDef(w.biome[k]).fertility; } else if (w.water(t)) ringW++; else if (w.occ[k]) { ok = false; break; } }
        if (!ok || hi - lo > (kind == -2 ? 14 : 30)) continue; fert /= (f32)(s * s);
        f32 v = dc + h01(hash2(x, y, c.uid)) * (sparse ? 2.6f : .8f) + (f32)(hi - lo) * .05f + (hi >= H_HILL ? 2.f : 0.f);
        if (kind == -2) { if (fert < .22f) continue; v = std::fabs(dc - R * .95f) + h01(hash2(x, y, 5)) * 1.2f - fert * 2.2f; }
        else if (kind == (int)Civic::Dock) { bool sea = false; for (int a = 0; a < 40 && !sea; a++) { int X = x + (int)(hash2(a, x) % 17) - 6, Y = y + (int)(hash2(a, y, 3) % 17) - 6; sea = w.in(X, Y) && w.height[(size_t)w.at(X, Y)] < w.sea - 12; } if (!sea) continue; v -= (f32)tmin(ringW, 6) * .4f; }
        else if (kind == (int)Civic::Mine || kind == (int)Civic::Lumber) { const auto& l = kind == (int)Civic::Mine ? c.ores : c.trees; f32 m = 1e9f; for (size_t a = 0; a < l.size(); a += 1 + l.size() / 24) m = tmin(m, dist2({(f32)x, (f32)y}, {(f32)(l[a] % w.w), (f32)(l[a] / w.w)})); if (m < 1e8f) v = std::sqrt(m) * .2f + dc * .3f; }
        else if (kind == (int)Civic::Barracks || kind == (int)Civic::Tower) v = std::fabs(dc - R * .8f) + h01(hash2(x, y, c.uid)); else if (kind == (int)Civic::Farm) v = std::fabs(dc - R * .7f) - fert;
        found++; if (v < best) { best = v; ox = x; oy = y; }
    }
    return best < 1e8f;
}

// ------------------------------------------------------------ 建物
int Sim::addBuilding(int ci, u8 type, u8 kind, u8 lv, int x, int y, bool instant) {
    int b; if (!freeB.empty()) { b = freeB.back(); freeB.pop_back(); B[(size_t)b] = {}; } else { b = (int)B.size(); B.emplace_back(); }
    City& c = C[(size_t)ci]; Building& q = B[(size_t)b]; bool big = type == BT_WONDER || (type == BT_CIVIC && kind == (u8)Civic::Hall); q.type = type; q.kind = kind; q.lv = lv; q.race = c.race; q.size = big ? 9 : 4; q.x = x; q.y = y; q.city = ci; q.uid = uidNext++; q.born = (i32)tick; q.var = (u8)(hash2(x, y, c.uid) % 3);
    u32 h = hash2(x, y, 77), pal = c.uid * 7919u; q.dye1 = (u8)(48 + (hash32(pal + h % 3) & 15)); q.dye2 = (u8)(32 + (hash32(pal + 9 + (h >> 4) % 3) & 15));
    prepareGround(x, y, q.size); for (int j = 0; j < q.size; j++) for (int i = 0; i < q.size; i++) w.occ[(size_t)w.at(x + i, y + j)] = (u32)b + 1;
    for (int j = -1; j <= q.size; j++) for (int i = -1; i <= q.size; i++) { if (i < 0 || j < 0 || i == q.size || j == q.size) layRoad(ci, x + i, y + j); claim(ci, (x + i) / ZONE, (y + j) / ZONE); }
    if (c.hall >= 0 && b != c.hall) {  // 中心へ道をつなぐ
        int X = x - 1, Y = y - 1, sx = X > c.ox ? -1 : 1, sy = Y > c.oy ? -1 : 1; for (int g = 0; X != c.ox && g < 90; g++) { X += sx; layRoad(ci, X, Y); } for (int g = 0; Y != c.oy && g < 90; g++) { Y += sy; layRoad(ci, X, Y); }
    }
    Cost k = type == BT_HOUSE ? houseCost(lv) : (type == BT_CIVIC ? civicCost(kind, lv) : Cost{60, 240, 60, 20, 0, 0}); q.need = (u16)clamp(20.f + (k.wood + k.stone * 1.2f + k.metal * 1.5f + k.goods + k.parts * 2) * (type == BT_WONDER ? 9.f : 2.2f), 20.f, 60000.f);
    q.hpMax = (i16)clamp(80.f + (f32)(type == BT_HOUSE ? lv * 42 : (lv + 1) * 150) * (type == BT_WONDER ? 6.f : 1.f), 60.f, 30000.f); q.hp = q.hpMax; c.bld.push_back(b); if (type == BT_CIVIC && kind == (u8)Civic::Hall) c.hall = b; regDirty = regDirty || false;
    if (instant) { q.prog = q.need; finishBuilding(b); } return b;
}
void Sim::finishBuilding(int b) {
    Building& q = B[(size_t)b]; City& c = C[(size_t)q.city]; bool up = q.done && q.next; if (up) q.lv = q.next; q.next = 0; if (!q.done && q.type == BT_CIVIC) c.civ[q.kind]++; q.done = 1; q.prog = 0; q.hpMax = (i16)clamp(80.f + (f32)(q.type == BT_HOUSE ? q.lv * 42 : (q.lv + 1) * 150) * (q.type == BT_WONDER ? 6.f : 1.f), 60.f, 30000.f); q.hp = q.hpMax;
    w.mark(q.x + q.size / 2, q.y + q.size / 2, 3); w.mark(q.x, q.y, 3); emit(up ? Ev::Level : Ev::Dust, q.mid(), 1.f, up ? .9f : 1.4f, 0xffe9a8);
    if (q.type == BT_WONDER) { note(8, 1, c.nation, q.mid(), N[(size_t)c.nation].name + "の" + c.name + "に「" + WONDER_DEF[q.kind].name + "」が完成した"); for (int i : c.folk) remember(i, Mem::Feast, 25); N[(size_t)c.nation].lore += 60.f * (f32)c.level; refreshNation(c.nation); }
    if (q.type == BT_CIVIC && q.kind == (u8)Civic::Farm && !up) addField(q.city);
    if (q.type == BT_CIVIC && q.kind == (u8)Civic::Hall && up) note(7, 0, c.nation, q.mid(), c.name + "の" + CIVIC_DEF[0].names[q.lv - 1] + "が" + CIVIC_DEF[0].names[q.lv] + "へ建て替えられた");
}
void Sim::removeBuilding(int b, bool rubble) {
    Building& q = B[(size_t)b]; if (!q.type) return; int ci = q.city; City& c = C[(size_t)ci]; for (int i : c.folk) { Person& p = P[(size_t)i]; if (p.home == b) { p.home = -1; if (rubble && rng.chance(.3f)) remember(i, Mem::Homeless, -50); } if (p.work == b) p.work = -1; if (p.target == b && (p.act == (u8)Act::Eat || p.act == (u8)Act::Sleep || p.act == (u8)Act::Heal)) { p.target = -1; p.act = (u8)Act::Idle; p.phase = 1; p.timer = 5; } p.flags &= (u16)~PF_INSIDE; }
    for (Person& p : P) { if (p.home == b) p.home = -1; if (p.work == b) p.work = -1; if (p.tk == 2 && p.target == b) p.target = -1; }
    if (q.done && q.type == BT_CIVIC && c.civ[q.kind] > 0) c.civ[q.kind]--; if (c.hall == b) c.hall = -1; std::erase(c.bld, b);
    for (int j = 0; j < q.size; j++) for (int i = 0; i < q.size; i++) if (w.in(q.x + i, q.y + j)) { size_t k = (size_t)w.at(q.x + i, q.y + j); if (w.occ[k] == (u32)b + 1) w.occ[k] = 0; if (rubble && rng.chance(.22f)) w.obj[k] = objProp((Prop)((int)Prop::Rubble0 + (int)rng.below(3))); w.mark(q.x + i, q.y + j); }
    if (rubble) emit(Ev::Crumble, q.mid(), 1, (f32)q.size * .4f); q = {}; freeB.push_back(b);
}
void Sim::damageBuilding(int b, f32 d, bool fire) {
    Building& q = B[(size_t)b]; if (!q.type) return; if (fire && !q.burning && rng.chance(.4f)) { q.burning = 1; burning_.push_back(-1 - b); w.mark(q.x + 2, q.y + 2, 2); } q.hp = (i16)tmax(-30000.f, (f32)q.hp - tmax(1.f, d)); if (q.hp > 0) return;
    int ci = q.city; bool won = q.type == BT_WONDER; std::string nm = buildingName(q); vec2 at = q.mid(); removeBuilding(b, true); if (won) note(8, 1, C[(size_t)ci].nation, at, "「" + nm + "」が崩れ落ちた");
}
bool Sim::addField(int ci) {
    int x, y; if (!findLot(ci, 1, x, y, -2)) return false; City& c = C[(size_t)ci]; prepareGround(x, y, 4); bool wet = biomeDef(w.biome[(size_t)w.at(x, y)]).moist > .55f; int crop = wet && (hash2(x, y) & 1) ? 1 : (int)(hash2(x, y, 4) % 4);
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { size_t k = (size_t)w.at(x + i, y + j); w.flags[k] |= TF_FARM; w.over[k] = (u8)((int)(crop == 1 ? Ground::Paddy : Ground::Farmland) + 1); w.obj[k] = objCrop(crop, 0); w.mark(x + i, y + j); claim(ci, (x + i) / ZONE, (y + j) / ZONE); } c.fields++;
    int X = x - 1, Y = y - 1, sx = X > c.ox ? -1 : 1, sy = Y > c.oy ? -1 : 1; for (int g = 0; X != c.ox && g < 90; g++) { layRoad(ci, X, Y); X += sx; } for (int g = 0; Y != c.oy && g < 90; g++) { layRoad(ci, X, Y); Y += sy; }
    if (rng.chance(.35f)) { int t = w.at(x + rng.irange(0, 3), y + rng.irange(0, 3)); w.obj[(size_t)t] = objProp(Prop::Scarecrow); } return true;
}

// ------------------------------------------------------------ 建国と滅亡
int Sim::foundCity(int nation, int race, vec2 at, const std::vector<int>& folk) {
    int ci = -1; for (size_t k = 0; k < C.size(); k++) if (!C[k].alive && C[k].folk.empty() && tick - C[k].founded > YEAR * 4) { ci = (int)k; break; } if (ci < 0) { if (C.size() >= 1000) return -1; ci = (int)C.size(); C.emplace_back(); } C[(size_t)ci] = City{}; City& c = C[(size_t)ci];
    c.alive = true; c.uid = uidNext++; c.race = (u8)race; c.nation = nation; c.founder = nation; c.name = cityName(race, c.uid * 131u); c.cx = (int)at.x; c.cy = (int)at.y; c.ox = c.cx - 5; c.oy = c.cy - 5; c.founded = (i32)tick; c.lastSettle = (i32)tick; Nation& n = N[(size_t)nation]; n.cities.push_back(ci); if (n.capital < 0) n.capital = ci; c.culture = n.culture; c.religion = n.religion; c.level = (u8)tmin<int>(n.level, 2);
    addBuilding(ci, BT_CIVIC, (u8)Civic::Hall, (u8)0, c.ox + 1, c.oy + 1, true); int zx = c.cx / ZONE, zy = c.cy / ZONE; for (int j = -5; j <= 5; j++) for (int i = -5; i <= 5; i++) if (i * i + j * j <= 27) claim(ci, zx + i, zy + j);
    c.res[R_GRAIN] = 26; c.res[R_FRUIT] = 14; c.res[R_WOOD] = 34; c.res[R_STONE] = 8; c.gold = 12; for (int i : folk) joinCity(i, ci); cityScan(ci); zoneDirty = true; return ci;
}
void Sim::razeCity(int ci) {
    City& c = C[(size_t)ci]; if (!c.alive) return; note(6, 1, c.nation, {(f32)c.cx, (f32)c.cy}, c.name + "は廃墟となった"); std::vector<i32> f = c.folk; for (int i : f) leaveCity(i); std::vector<i32> bl = c.bld; for (int b : bl) removeBuilding(b, true); for (int z : c.land) if (zone[(size_t)z] == ci + 1) zone[(size_t)z] = 0;
    if (c.nation >= 0) { Nation& n = N[(size_t)c.nation]; std::erase(n.cities, ci); if (n.capital == ci) n.capital = n.cities.empty() ? -1 : n.cities[0]; if (n.cities.empty()) endNation(c.nation, "すべての町を失った"); } for (auto& a : armies) if (a.alive && a.target == ci) a.target = -1;
    c.alive = false; c.founded = (i32)tick; c.land.clear(); c.folk.clear(); c.bld.clear(); zoneDirty = true;
}
void Sim::setCityNation(int ci, int nn, const char* how) {
    City& c = C[(size_t)ci]; int old = c.nation; if (old == nn) return; if (old >= 0) { Nation& o = N[(size_t)old]; std::erase(o.cities, ci); if (o.capital == ci) { o.capital = -1; int bp = -1; for (int k : o.cities) if (C[(size_t)k].pop > bp) { bp = C[(size_t)k].pop; o.capital = k; } } }
    c.nation = nn; N[(size_t)nn].cities.push_back(ci); if (N[(size_t)nn].capital < 0) N[(size_t)nn].capital = ci; c.siegeBy = -1; c.siege = 0; c.rebel = 0; c.loyalty = 45; for (int i : c.folk) { Person& p = P[(size_t)i]; if (p.army >= 0) { std::erase(armies[(size_t)p.army].men, i); p.army = -1; p.act = 0; p.phase = 1; p.timer = 5; p.flags &= (u16)~PF_ABOARD; p.veh = 0; } p.nation = nn; if (X[(size_t)i].title == (u8)Title::Ruler || X[(size_t)i].title == (u8)Title::Heir || X[(size_t)i].title == (u8)Title::General) X[(size_t)i].title = 0; if (rng.chance(.5f)) remember(i, Mem::Conquered, -30, (u32)nn + 1); refreshLook(i); }
    zoneDirty = true; note(4, 1, nn, {(f32)c.cx, (f32)c.cy}, c.name + "は" + N[(size_t)nn].name + how); if (old >= 0 && N[(size_t)old].alive && N[(size_t)old].cities.empty()) endNation(old, "すべての町を失った");
}

// ------------------------------------------------------------ 調査
void Sim::cityScan(int ci) {
    City& c = C[(size_t)ci]; c.trees.clear(); c.ores.clear(); c.ripe.clear(); c.soil.clear(); c.bush.clear(); c.fishing.clear(); int zw = w.w / ZONE, zh = w.h / ZONE; if (zstamp_.size() != zone.size()) zstamp_.assign(zone.size(), 0); zgen_++;
    std::vector<i32> zs = c.land; for (int z : zs) zstamp_[(size_t)z] = zgen_; size_t own = zs.size(), lo = 0;
    for (int ring = 0; ring < 3; ring++) { size_t hi = zs.size(); for (size_t k = lo; k < hi; k++) { int zx = zs[k] % zw, zy = zs[k] / zw; for (int d = 0; d < 4; d++) { int X = zx + (d == 0) - (d == 1), Y = zy + (d == 2) - (d == 3); if (X < 0 || Y < 0 || X >= zw || Y >= zh) continue; size_t q = (size_t)(Y * zw + X); if (zstamp_[q] == zgen_ || zone[q]) continue; zstamp_[q] = zgen_; zs.push_back((i32)q); } } lo = hi; }
    f32 rainK2 = AGE_DEF[(int)age].farm; int fieldTiles = 0; int lane = (int)(tick / 60);
    for (size_t k = 0; k < zs.size(); k++) { int x0 = zs[k] % zw * ZONE, y0 = zs[k] / zw * ZONE; for (int y = y0; y < y0 + ZONE; y++) for (int x = x0; x < x0 + ZONE; x++) {
        int t = w.at(x, y); size_t z = (size_t)t; u16 o = w.obj[z]; if (w.water(t)) { continue; }
        if (w.flags[z] & TF_FARM) { if (k >= own) continue; fieldTiles++; if (isCrop(o)) { int st = (o - 1024) & 3; if (st < 3) { f32 cold = coldNow(x, y); f32 pr = (cold < .58f ? .92f : (cold < .70f ? .45f : .04f)) * (.6f + .4f * rainK2); if (h01(hash2(t, lane)) < pr) { w.obj[z]++; w.mark(x, y, 2); if (st == 2) c.ripe.push_back(t); } } else c.ripe.push_back(t); } else if (!o) c.soil.push_back(t); continue; }
        if (isTree(o)) c.trees.push_back(t); else if (isProp(o)) { Prop p = propOf(o); if (p >= Prop::OreStone && p <= Prop::OreUranium) c.ores.push_back(t); else if (p == Prop::BerryBushRipe || p == Prop::MushroomCluster) c.bush.push_back(t); }
        if (w.height[z] < w.sea + 6 && k < own + 200 && ((x + y) & 1) == 0) { for (int d = 0; d < 4; d++) { int X = x + ((d == 0) - (d == 1)) * 2, Y = y + ((d == 2) - (d == 3)) * 2; if (w.in(X, Y) && w.water(w.at(X, Y))) { c.fishing.push_back(t); break; } } }
    } }
    c.fields = fieldTiles / 16;
}

// ------------------------------------------------------------ 都市の 1 周期 (30 tick)
void Sim::cityTick(int ci) {
    City& c = C[(size_t)ci]; if (!c.alive) return; if (((tick / 30) & 1) == (ci & 1)) cityScan(ci);
    c.pop = (int)c.folk.size(); c.adults = c.soldiers = c.jobless = c.homeless = 0; std::fill(std::begin(c.jobs), std::end(c.jobs), 0); f32 mood = 0; int sick = 0;
    if (c.pop == 0) { if (tick - c.founded > YEAR * 3) razeCity(ci); return; }
    std::vector<i32> open; c.beds = 0; for (int b : c.bld) { const Building& q = B[(size_t)b]; if (q.type == BT_HOUSE && q.done) { c.beds += HOUSE_CAP[q.lv]; if (q.folk < HOUSE_CAP[q.lv]) open.push_back(b); } }
    for (int i : c.folk) {
        Person& p = P[(size_t)i]; PersonX& x = X[(size_t)i]; mood += p.mood; if (p.flags & PF_SICK) sick++; if (p.adult()) { c.adults++; if (p.job) c.jobs[p.job]++; else c.jobless++; if (p.job == (u8)Job::Soldier) c.soldiers++; } p.nation = c.nation;
        if (p.home < 0 && !open.empty()) { int b = -1; if (valid(x.spouse) && P[(size_t)x.spouse.i].city == ci && P[(size_t)x.spouse.i].home >= 0 && B[(size_t)P[(size_t)x.spouse.i].home].folk < HOUSE_CAP[B[(size_t)P[(size_t)x.spouse.i].home].lv]) b = P[(size_t)x.spouse.i].home; else if (!p.adult() && valid(x.mother) && P[(size_t)x.mother.i].home >= 0 && P[(size_t)x.mother.i].city == ci && B[(size_t)P[(size_t)x.mother.i].home].folk < HOUSE_CAP[B[(size_t)P[(size_t)x.mother.i].home].lv]) b = P[(size_t)x.mother.i].home; else b = open[rng.below((u32)open.size())]; Building& q = B[(size_t)b]; if (q.folk < HOUSE_CAP[q.lv]) { q.folk++; p.home = b; } if (q.folk >= HOUSE_CAP[q.lv]) std::erase(open, b); }
        if (p.home < 0) c.homeless++;
    }
    c.joy = mood / (f32)c.pop / 2.55f; c.health = 100.f - 100.f * (f32)sick / (f32)c.pop; c.plague = (f32)sick; Nation& n = N[(size_t)c.nation]; c.level = (u8)clamp(2 + c.pop / 20, 1, (int)n.level);
    f32 cap = storeCap(c); for (int r = 0; r < RES; r++) { f32 l = r < FOODS ? cap * .7f : (r == R_WOOD || r == R_STONE ? cap * .8f : cap * .4f); if (c.res[r] > l) c.res[r] = lerp(c.res[r], l, .1f); c.made[r] *= .93f; } for (int r = 0; r < FOODS; r++) c.res[r] *= .997f;
    c.wealth = lerp(c.wealth, (c.gold * .4f + c.res[R_GOODS] * 3 + c.res[R_PARTS] * 9 + c.res[R_GEM] * 12) / (f32)tmax(10, c.pop), .1f); f32 tx = c.gold * n.tax * .10f; c.gold -= tx; n.gold += tx; c.gold = tmin(c.gold, 4000.f + (f32)c.pop * 40);
    c.sites = 0; for (int b : c.bld) { Building& q = B[(size_t)b]; if (!q.done || q.next) c.sites++; else if (q.hp < q.hpMax && !q.burning && rng.chance(.2f)) q.hp = (i16)tmin<int>(q.hpMax, q.hp + q.hpMax / 40 + 1); }
    if (!valid(c.mayor) || P[(size_t)c.mayor.i].city != ci) { int bi = -1; f32 bs = 0; for (int i : c.folk) { const PersonX& x = X[(size_t)i]; if (!P[(size_t)i].adult() || (x.title && x.title != (u8)Title::Hero)) continue; f32 s = (f32)x.stat[S_CHA] * 2 + (f32)x.stat[S_INT] + (f32)x.skill[K_LEAD] * .5f + (f32)x.axis[X_AMBI] * .3f + rng.f() * 12; if (s > bs) { bs = s; bi = i; } } if (bi >= 0) { c.mayor = ref(bi); if (n.capital != ci || !valid(n.ruler)) { X[(size_t)bi].title = (u8)Title::Mayor; remember(bi, Mem::Hired, 40); refreshLook(bi); } } }
    cityJobs(ci); cityPlan(ci); cityGrow(ci); cityUnrest(ci); citySettle(ci);
}

void Sim::cityJobs(int ci) {
    City& c = C[(size_t)ci]; Nation& n = N[(size_t)c.nation]; const StratDef& st = STRAT_DEF[(int)n.strat]; f32 P0 = (f32)c.pop, A0 = (f32)c.adults; int left = c.adults; std::fill(std::begin(c.want), std::end(c.want), 0);
    auto want = [&](Job j, f32 v) { int k = clamp((int)(v + .5f), 0, left); c.want[(int)j] += k; left -= k; }; auto jobsOf = [&](Civic k) { return (f32)(c.civ[(int)k] * CIVIC_DEF[(int)k].jobs) * (c.level >= 6 ? 1.5f : 1.f); };
    f32 fy = c.food() / tmax(4.f, P0), hungry = fy < .4f ? 1.6f : (fy < .9f ? 1.15f : (fy < 1.8f ? .9f : .55f)); want(Job::Builder, tmin(A0 * .22f, 1.f + (f32)c.sites * 1.8f));
    f32 foodN = P0 / (4.6f * n.fxOf(FX_FARM)) * hungry; f32 fish = tmin(foodN * .4f, c.fishing.empty() ? 0.f : 1.f + jobsOf(Civic::Dock) + A0 * .05f); want(Job::Fisher, fish); f32 g = tmin(foodN * .5f, (f32)c.bush.size() * .14f); want(Job::Gatherer, g); want(Job::Hunter, c.level <= 4 ? tmin(3.f, A0 * .05f) : 0.f); want(Job::Farmer, tmin((f32)c.fields * 16.f * .28f + 1.f, tmax(1.f, foodN - fish * .8f - g * .6f)));
    f32 wd = 30.f + P0 * .5f, sd = 24.f + P0 * .7f * (c.level >= 3 ? 1.f : .3f); want(Job::Lumber, c.trees.empty() && !c.civ[(int)Civic::Lumber] ? 0.f : A0 * .16f * clamp(1.5f - c.res[R_WOOD] / wd, .12f, 1.5f)); f32 mt = c.res[R_IRON] + c.res[R_COPPER]; want(Job::Miner, c.ores.empty() && !c.civ[(int)Civic::Mine] ? 0.f : A0 * .15f * clamp(1.6f - tmin(c.res[R_STONE] / sd, (c.level >= 3 ? mt / (8.f + P0 * .22f) : 9.f)), .10f, 1.6f));
    bool danger = c.siegeBy >= 0 || n.threat > 1.2f; want(Job::Soldier, L(Law::War) ? A0 * n.draft * st.army * GOV_DEF[(int)n.gov].army * (danger ? 1.5f : 1.f) : 0); want(Job::Guard, A0 * .02f + (f32)c.civ[(int)Civic::Tower] * .6f); want(Job::Clerk, 1 + jobsOf(Civic::Bank)); want(Job::Crafter, tmin(jobsOf(Civic::Workshop), A0 * .16f * st.econ)); want(Job::Smith, c.civ[(int)Civic::Workshop] ? 1.f + (f32)c.soldiers * .06f : 0.f);
    want(Job::Scholar, tmin(jobsOf(Civic::School), A0 * .15f * st.lore)); want(Job::Merchant, tmin(jobsOf(Civic::Market), A0 * .10f * st.econ)); want(Job::Priest, L(Law::Religion) ? tmin(jobsOf(Civic::Temple), A0 * .05f * st.faith) : 0); want(Job::Doctor, tmin(jobsOf(Civic::Clinic), A0 * .05f + c.plague * .2f)); want(Job::Artist, tmin(jobsOf(Civic::Tavern), A0 * .05f)); want(Job::Engineer, jobsOf(Civic::Power));
    if (left > 0) { f32 r = (f32)left; want(Job::Crafter, r * .3f); want(Job::Lumber, r * .2f); want(Job::Miner, r * .25f); want(Job::Scholar, c.civ[(int)Civic::School] ? r * .15f : 0); }
    std::vector<i32> idle; for (int i : c.folk) { Person& p = P[(size_t)i]; if (!p.adult() || p.army >= 0) continue; if (!p.job) idle.push_back(i); else if (c.jobs[p.job] > c.want[p.job] + 1 + c.want[p.job] / 8 && rng.chance(.35f) && p.act != (u8)Act::Fight && p.act != (u8)Act::Trade) { c.jobs[p.job]--; dropWork(i); idle.push_back(i); } }
    for (int i : idle) {
        Person& p = P[(size_t)i]; const PersonX& x = X[(size_t)i]; int best = 0; f32 bs = 0;
        for (int j = 1; j < JOBS; j++) { int gap = c.want[j] - c.jobs[j]; if (gap <= 0) continue; const JobDef& d = JOB_DEF[j]; f32 s = 10.f + (f32)x.skill[d.skill] * .5f + (f32)x.stat[d.stat] * 1.2f + tmin((f32)gap, 8.f) * 2.5f + rng.f() * 6.f; if (j == (int)Job::Soldier) s += (f32)x.axis[X_AGGR] * .2f + (x.has(Tr::Pacifist) ? -60.f : 0.f) + (x.has(Tr::Coward) ? -20.f : 0.f) - (ageOf(p) > 50 ? 30.f : 0.f); if (j == (int)Job::Scholar) s += (f32)x.axis[X_CURI] * .2f; if (j == (int)Job::Merchant || j == (int)Job::Artist) s += (f32)x.axis[X_SOCI] * .15f; if (j == (int)Job::Priest) s += x.has(Tr::Devout) ? 25.f : (x.has(Tr::Skeptic) ? -30.f : 0.f); if (s > bs) { bs = s; best = j; } }
        if (!best) continue; p.job = (u8)best; c.jobs[best]++; c.jobless--; for (int b : c.bld) { Building& q = B[(size_t)b]; if (q.type == BT_CIVIC && q.done && CIVIC_DEF[q.kind].job == (Job)best && q.staff < CIVIC_DEF[q.kind].jobs * 2) { q.staff++; p.work = b; break; } } refreshLook(i);
    }
}

void Sim::cityPlan(int ci) {
    City& c = C[(size_t)ci]; Nation& n = N[(size_t)c.nation]; if (c.siegeBy >= 0) { c.plan = "敵に囲まれている。守りに徹する"; return; } if (c.sites >= 1 + c.pop / 36 || c.sites >= 8) { c.plan = fmt("%d か所で建設中", c.sites); return; }
    const StratDef& st = STRAT_DEF[(int)n.strat]; struct Pj { f32 s; int type, kind, lv, up; Cost k; }; std::vector<Pj> v; int pend = 0; for (int b : c.bld) if (B[(size_t)b].type == BT_HOUSE && !B[(size_t)b].done) pend++;
    int tier = tierOf(c.level), hl = clamp((int)c.level - (c.wealth < 1.f && c.level > 3 ? 1 : 0), 1, MAX_LEVEL); f32 shortBeds = (f32)(c.pop + 5 - c.beds - pend * HOUSE_CAP[hl]);
    if (shortBeds > 0 && c.pop < 2600) v.push_back({62.f + tmin(shortBeds, 30.f) * 1.5f, BT_HOUSE, 0, hl, -1, houseCost(hl)});
    f32 need = ((f32)c.pop * .62f / n.fxOf(FX_FARM) + 12.f) / 16.f; if ((f32)c.fields < need && c.civ[(int)Civic::Farm] > 0 && c.level < 11) { if (addField(ci)) { c.plan = "畑を広げている"; return; } }
    constexpr f32 W0[art::CIVICS] = {0, 40, 38, 44, 34, 30, 46, 28, 30, 66, 34, 30, 40, 26, 44, 20, 24}; int have[art::CIVICS] = {}, pendC[art::CIVICS] = {}; for (int b : c.bld) { const Building& q = B[(size_t)b]; if (q.type == BT_CIVIC) { have[q.kind]++; if (!q.done) pendC[q.kind]++; } }
    for (int k = 1; k < art::CIVICS; k++) {
        const CivicDef& d = CIVIC_DEF[k]; if (c.level < d.minLv || pendC[k]) continue; int cap = tmin<int>(d.maxN, (c.pop * 10 / d.popPer + 7) / 10); if (have[k] >= cap) continue; if (k == (int)Civic::Dock && c.fishing.empty()) continue; if (k == (int)Civic::Temple && !L(Law::Religion)) continue; f32 s = W0[k] * (have[k] ? .8f : 1.25f);
        if (k == (int)Civic::Barracks || k == (int)Civic::Tower) s *= L(Law::War) ? st.army * (n.threat > 1 ? 1.4f : .9f) : .2f; if (k == (int)Civic::Market || k == (int)Civic::Workshop || k == (int)Civic::Bank) s *= st.econ; if (k == (int)Civic::School) s *= st.lore; if (k == (int)Civic::Temple) s *= st.faith; if (k == (int)Civic::Store && c.food() + c.res[R_WOOD] + c.res[R_STONE] < storeCap(c) * .9f) s *= .5f; if (k == (int)Civic::Mine && c.ores.size() > 8) s *= .5f; v.push_back({s, BT_CIVIC, k, tier, -1, civicCost(k, tier)});
    }
    int lowH = -1, lowV = 99; for (int b : c.bld) { const Building& q = B[(size_t)b]; if (!q.done || q.next || q.burning) continue; if (q.type == BT_CIVIC && q.lv < tier) { f32 s = (q.kind == 0 ? 60.f : 27.f + W0[q.kind] * .25f); v.push_back({s, BT_CIVIC, q.kind, q.lv + 1, b, civicCost(q.kind, q.lv + 1)}); } else if (q.type == BT_HOUSE && q.lv < hl) { int d = q.lv * 100 + (std::abs(q.x - c.cx) + std::abs(q.y - c.cy)) / 2; if (lowH < 0 || d < lowV) { lowV = d; lowH = b; } } }
    if (lowH >= 0) { int to = tmin<int>(hl, B[(size_t)lowH].lv + (c.level >= 7 ? 2 : 1)); Cost k = houseCost(to); k.wood *= .7f; k.stone *= .7f; v.push_back({44.f + (f32)(hl - B[(size_t)lowH].lv) * 3.f + (shortBeds > 0 ? 16.f : 0.f), BT_HOUSE, 0, to, lowH, k}); }
    if (c.pop >= 110 && c.level >= 3) { bool hasW[art::WONDERS] = {}; for (auto& q : B) if (q.type == BT_WONDER) hasW[q.kind] = true; bool mine = false; for (int b : c.bld) if (B[(size_t)b].type == BT_WONDER) mine = true; if (!mine || c.pop > 420) for (int k = 0; k < art::WONDERS; k++) if (!hasW[k] && c.level >= WONDER_DEF[k].minLv) { v.push_back({26.f + c.wealth * 2 + (c.nation >= 0 && n.rank >= Rank::Great ? 12.f : 0.f), BT_WONDER, k, 0, -1, {60, 130, 20, 14, 0, 0}}); break; } }
    if (v.empty()) { c.plan = "満ち足りている。様子を見よう"; return; } std::sort(v.begin(), v.end(), [](const Pj& a, const Pj& b) { return a.s > b.s; });
    for (size_t k = 0; k < v.size() && k < 5; k++) {
        const Pj& j = v[k]; const char* nm = j.type == BT_HOUSE ? HOUSE_NAME[j.lv] : (j.type == BT_CIVIC ? CIVIC_DEF[j.kind].names[j.lv] : WONDER_DEF[j.kind].name); if (!canPay(c, j.k)) { if (k == 0) c.plan = std::string(nm) + "を建てたいが" + lacking(c, j.k) + "が足りない"; if (j.type == BT_HOUSE && j.up < 0 && j.lv > 1) { int lv = j.lv; while (lv > 1 && !canPay(c, houseCost(lv))) lv--; if (lv >= 1 && canPay(c, houseCost(lv)) && lv >= j.lv - 3) { int x, y; if (findLot(ci, 1, x, y, -1)) { pay(c, houseCost(lv)); addBuilding(ci, BT_HOUSE, 0, (u8)lv, x, y, false); c.plan = std::string(HOUSE_NAME[lv]) + "を建てている (人口が増えたため)"; return; } } } if (k == 0 && j.s > 60) return; continue; }
        if (j.up >= 0) { Building& q = B[(size_t)j.up]; pay(c, j.k); q.next = (u8)j.lv; q.prog = 0; q.need = (u16)clamp(20.f + (j.k.wood + j.k.stone * 1.2f + j.k.metal * 1.5f + j.k.goods + j.k.parts * 2) * 1.8f, 20.f, 60000.f); w.mark(q.x + 2, q.y + 2, 2); c.plan = std::string(buildingName(q)) + "を" + nm + "へ建て替えている"; return; }
        int x, y; if (!findLot(ci, j.type == BT_WONDER ? 2 : 1, x, y, j.type == BT_HOUSE ? -1 : (j.type == BT_WONDER ? 100 : j.kind))) { if (j.type == BT_HOUSE) c.plan = "家を建てる土地がない"; continue; }
        pay(c, j.k); addBuilding(ci, (u8)j.type, (u8)j.kind, (u8)(j.type == BT_WONDER ? 0 : j.lv), x, y, false); c.plan = std::string(nm) + "を建てている" + (j.type == BT_HOUSE ? " (住む場所が足りないため)" : (j.type == BT_WONDER ? " (国の威信をかけて)" : "")); if (j.type == BT_WONDER) note(8, 0, c.nation, {(f32)x, (f32)y}, c.name + "が「" + nm + "」の建設を始めた"); return;
    }
}

void Sim::cityGrow(int ci) {
    City& c = C[(size_t)ci]; int zw = w.w / ZONE, zh = w.h / ZONE; int goal = 95 + (int)((f32)c.pop * 1.6f * STRAT_DEF[(int)N[(size_t)c.nation].strat].expand); goal = tmin(goal, 1100);
    if (c.zones < goal && !c.land.empty()) { int best = -1; f32 bd = 1e9f; for (int k = 0; k < 26; k++) { int z = c.land[rng.below((u32)c.land.size())], d = (int)rng.below(4), X = z % zw + (d == 0) - (d == 1), Y = z / zw + (d == 2) - (d == 3); if (X < 0 || Y < 0 || X >= zw || Y >= zh || zone[(size_t)(Y * zw + X)]) continue; int t = w.at(X * ZONE + 2, Y * ZONE + 2); if (w.height[(size_t)t] < w.sea - 8) continue; f32 q = dist2({(f32)X * ZONE, (f32)Y * ZONE}, {(f32)c.cx, (f32)c.cy}) * (w.water(t) ? 2.f : (w.mountain(t) ? 1.6f : 1.f)); if (q < bd) { bd = q; best = Y * zw + X; } } if (best >= 0 && bd < 95.f * 95.f) claim(ci, best % zw, best / zw); }
    u8 rk = roadKind(c); for (int k = 0; k < 10 && !c.land.empty(); k++) {  // 道の舗装と街角の小物
        int z = c.land[rng.below((u32)c.land.size())], x0 = z % zw * ZONE, y0 = z / zw * ZONE; for (int y = y0; y < y0 + ZONE; y++) for (int x = x0; x < x0 + ZONE; x++) { size_t t = (size_t)w.at(x, y); if (!(w.flags[t] & TF_ROAD)) continue; if (w.over[t] != rk) { w.over[t] = rk; w.mark(x, y, 1); }
            bool cross = (x - c.ox) % 5 == 0 && (y - c.oy) % 5 == 0; if (w.obj[t] || !rng.chance(cross ? .10f : .006f)) continue; Prop p = cross ? (c.level <= 2 ? Prop::Campfire : (c.level <= 5 ? Prop::Lamp0 : (c.level <= 8 ? Prop::Lamp1 : Prop::Lamp2))) : (c.level <= 3 ? (rng.chance(.5f) ? Prop::Woodpile : Prop::Barrel) : (c.level <= 5 ? (Prop)((int)Prop::Bench + 0) : (c.level <= 6 ? Prop::FlowerBed : (rng.chance(.3f) ? Prop::Vending : (rng.chance(.4f) ? Prop::TrashBin : (rng.chance(.5f) ? Prop::Bench : Prop::Bollard)))))); if (cross && c.level <= 2 && !rng.chance(.12f)) continue; if (cross && c.level >= 7 && rng.chance(.2f)) p = c.level >= 9 ? Prop::HoloSign : Prop::TrafficLight; w.obj[t] = objProp(p); w.mark(x, y, 2); }
    }
    if (L(Law::Decay) && rng.chance(.04f) && c.beds > c.pop * 2 + 30) for (int b : c.bld) { Building& q = B[(size_t)b]; if (q.type == BT_HOUSE && q.done && !q.folk && !q.next && q.lv < c.level) { damageBuilding(b, 9999); break; } }
}

void Sim::cityUnrest(int ci) {
    City& c = C[(size_t)ci]; Nation& n = N[(size_t)c.nation]; f32 t = 42.f + c.joy * .42f; if (n.capital == ci) t += 22; else if (n.capital >= 0) { const City& k = C[(size_t)n.capital]; t -= std::sqrt(dist2({(f32)k.cx, (f32)k.cy}, {(f32)c.cx, (f32)c.cy})) * .07f / n.fxOf(FX_SPEED); }
    t += (c.race == n.race ? 9.f : -10.f) + (c.culture == n.culture ? 6.f : -7.f) + (c.religion == n.religion ? 4.f : -5.f) - (n.tax - .2f) * 70.f - n.tired * .25f + (c.food() < (f32)c.pop * .2f ? -14.f : 0.f); if (c.founder != c.nation && c.founder >= 0 && N[(size_t)c.founder].alive) t -= 12; if (valid(n.ruler)) t += ((f32)X[(size_t)n.ruler.i].stat[S_CHA] - 11.f) * .8f; for (int b : c.bld) if (B[(size_t)b].type == BT_WONDER && B[(size_t)b].kind == (u8)Wonder::SunColossus) t += 14;
    c.loyalty += (clamp(t, 0.f, 100.f) - c.loyalty) * .05f; c.rebel = tmax(0, c.rebel - 1); if (!L(Law::Rebellion) || n.capital == ci || n.cities.size() < 2 || c.pop < 24 || c.loyalty > 17 || !rng.chance(.05f)) return;
    if ((int)std::count_if(N.begin(), N.end(), [](const Nation& q) { return q.alive; }) >= MAXN - 8) return; int nn = newNation(c.race, c.culture, c.religion); Nation& m = N[(size_t)nn]; Nation& o = N[(size_t)c.nation]; int old = c.nation; m.level = o.level; m.techs = o.techs; m.curTech = o.curTech; m.broken = o.broken; std::string on = o.name; std::vector<int> join{ci}; for (int k : o.cities) if (k != ci && k != o.capital && C[(size_t)k].loyalty < 28 && dist2({(f32)C[(size_t)k].cx, (f32)C[(size_t)k].cy}, {(f32)c.cx, (f32)c.cy}) < 120 * 120) join.push_back(k);
    for (int k : join) { setCityNation(k, nn, "として独立を宣言した"); C[(size_t)k].loyalty = 78; C[(size_t)k].founder = nn; } refreshNation(nn); if (valid(C[(size_t)ci].mayor)) crown(nn, C[(size_t)ci].mayor.i); m.gov = rng.chance(.5f) ? Gov::Republic : Gov::Council; m.name = m.base + GOV_DEF[(int)m.gov].suffix; note(5, 1, nn, {(f32)c.cx, (f32)c.cy}, m.name + "が" + on + "から独立した"); opinion(old, nn, -70); opinion(nn, old, -60); if (L(Law::War)) declareWar(old, nn, ci, 3);
}

std::vector<ivec2> Sim::sitesFor(int race, int n) {
    std::vector<std::pair<f32, ivec2>> v; u32 like = raceDef(race).biomes; if (regDirty) paths->rebuild(); std::vector<ivec2> out;
    for (int k = 0; k < 3400; k++) { int x = rng.irange(16, w.w - 17), y = rng.irange(16, w.h - 17), t = w.at(x, y); if (!w.land(t) || w.water(t) || w.hill(t) || zone[(size_t)((y / ZONE) * (w.w / ZONE) + x / ZONE)]) continue; int land = 0, fit = 0; f32 fe = 0; for (int q = 0; q < 40; q++) { int X = x + (int)(hash2(q, 1) % 33) - 16, Y = y + (int)(hash2(q, 2) % 33) - 16; if (!w.in(X, Y)) continue; int z = w.at(X, Y); if (w.land(z) && !w.water(z) && !w.hill(z)) { land++; fe += biomeDef(w.biome[(size_t)z]).fertility; if (like >> w.biome[(size_t)z] & 1) fit++; } } if (land < 26) continue; v.push_back({(f32)land * .5f + (f32)fit * .8f + fe * .5f + rng.f() * 8, {x, y}}); }
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; }); for (auto& e : v) { bool ok = true; for (auto& o : out) if (sq(o.x - e.second.x) + sq(o.y - e.second.y) < 70 * 70) ok = false; for (auto& c : C) if (c.alive && sq(c.cx - e.second.x) + sq(c.cy - e.second.y) < 48 * 48) ok = false; if (ok) { out.push_back(e.second); if ((int)out.size() >= n) break; } } return out;
}

void Sim::citySettle(int ci) {
    City& c = C[(size_t)ci]; Nation& n = N[(size_t)c.nation]; const StratDef& st = STRAT_DEF[(int)n.strat]; if (!L(Law::Expansion) || c.pop < 36 || c.siegeBy >= 0 || tick - c.lastSettle < (i64)((f32)YEAR * 5.f / st.expand) || c.food() < (f32)c.pop * .7f || pop > popCap * 9 / 10) return; if (!rng.chance(.10f * st.expand)) return;
    int lim = 3 + n.level * 2 + (int)((f32)w.w / 200.f); if ((int)n.cities.size() >= lim) return; ivec2 best{-1, -1}; f32 bs = 14; u32 like = raceDef(c.race).biomes; bool sea = c.civ[(int)Civic::Dock] > 0 && n.level >= 3; f32 R = 60.f + (f32)n.level * 11.f; if (regDirty) paths->rebuild();
    for (int k = 0; k < 90; k++) { f32 a = rng.f() * TAU, d = rng.range(34, R * (sea ? 1.8f : 1.f)); int x = c.cx + (int)(std::cos(a) * d), y = c.cy + (int)(std::sin(a) * d); if (x < 14 || y < 14 || x >= w.w - 14 || y >= w.h - 14) continue; int t = w.at(x, y); if (!w.land(t) || w.water(t) || w.hill(t) || zone[(size_t)((y / ZONE) * (w.w / ZONE) + x / ZONE)]) continue; bool near = false; for (auto& q : C) if (q.alive && sq(q.cx - x) + sq(q.cy - y) < 34 * 34) { near = true; break; } if (near) continue; bool same = sameLand({(f32)c.cx + .5f, (f32)c.oy - .5f}, {(f32)x + .5f, (f32)y + .5f}); if (!same && !sea) continue; int land = 0; f32 s = 0; for (int q = 0; q < 26; q++) { int X = x + (int)(hash2(q, 1) % 27) - 13, Y = y + (int)(hash2(q, 2) % 27) - 13; if (!w.in(X, Y)) continue; int z = w.at(X, Y); if (w.land(z) && !w.water(z) && !w.hill(z)) { land++; s += biomeDef(w.biome[(size_t)z]).fertility * .5f + ((like >> w.biome[(size_t)z] & 1) ? .4f : 0.f); } } if (land < 16) continue; s += (f32)land * .4f - d * .03f - (same ? 0 : 3) + rng.f() * 3; if (s > bs) { bs = s; best = {x, y}; } }
    if (best.x < 0) { c.lastSettle = (i32)tick - YEAR * 2; return; } std::vector<int> go2; for (int k = 0; k < (int)c.folk.size() * 2 && go2.size() < 12; k++) { int i = c.folk[rng.below((u32)c.folk.size())]; const Person& p = P[(size_t)i]; const PersonX& x = X[(size_t)i]; if (!p.adult() || p.army >= 0 || x.title || ageOf(p) > 46 || std::find(go2.begin(), go2.end(), i) != go2.end()) continue; if (x.axis[X_CURI] + x.axis[X_AMBI] + rng.irange(-40, 60) < 0) continue; go2.push_back(i); if (valid(x.spouse) && P[(size_t)x.spouse.i].city == ci && P[(size_t)x.spouse.i].army < 0 && !X[(size_t)x.spouse.i].title) go2.push_back(x.spouse.i); }
    c.lastSettle = (i32)tick; if (go2.size() < 8) return; int nc = foundCity(c.nation, c.race, {(f32)best.x, (f32)best.y}, {}); if (nc < 0) return; City& q = C[(size_t)nc]; City& me = C[(size_t)ci]; q.culture = me.culture; q.religion = me.religion; f32 fd = tmin(20.f, me.res[R_GRAIN] * .25f); me.res[R_GRAIN] -= fd; q.res[R_GRAIN] += fd;
    Army a; a.alive = true; a.uid = uidNext++; a.nation = me.nation; a.city = ci; a.target = nc; a.state = 6; a.pos = {(f32)me.cx + .5f, (f32)me.oy - .5f}; a.born = (i32)tick; int ai = -1; for (size_t k = 0; k < armies.size(); k++) if (!armies[k].alive) { ai = (int)k; break; } if (ai < 0) { ai = (int)armies.size(); armies.emplace_back(); } for (int i : go2) { Person& p = P[(size_t)i]; if (p.army >= 0 || p.city != ci) continue; dropHome(i); dropWork(i); p.army = ai; p.act = (u8)Act::March; p.phase = 1; stop(p); p.flags &= (u16)~PF_INSIDE; a.men.push_back(i); remember(i, Mem::Founded, 30, (u32)nc + 1); } armies[(size_t)ai] = a; note(3, 0, me.nation, {(f32)best.x, (f32)best.y}, me.name + "から" + q.name + "へ開拓団が旅立った");
}

}  // namespace gb::sim
