// 計算側: 見える範囲の写しと、変わった区切りの作り直し
#include "game/view/snap.h"

#include "game/art/avg_colors.h"
#include "game/sim/powers.h"
#include "game/view/chunks.h"

namespace gb::view {
using namespace render;
using namespace sim;
using P_ = art::Prop;

namespace {
const Sim* gTint = nullptr;  // 遠景の色を決めるときに見る世界

art::Civic civicOf(int fac) {  // 専用の絵ができるまでは、似た建物の絵で代える
    if (fac < art::CIVICS) return (art::Civic)fac;
    return fac == F_STATION ? art::Civic::Market
                            : (fac == F_WATER ? art::Civic::Store : (fac == F_BATTERY ? art::Civic::Power : art::Civic::Workshop));
}
int spriteOf(const Building& q, int stage) {
    const int race = tmin<int>(q.race, art::RACES - 1), lv = STAGE_DEF[stage].lv;
    if (q.type == BT_HOUSE) return art::sprHouse(race, lv, (q.var + STAGE_DEF[stage].step) % art::HOUSE_VARIANTS);
    if (q.type == BT_FAC) return art::sprCivic(race, civicOf(q.kind), artTier(eraOf(stage)));
    return art::sprWonder((art::Wonder)tmin<int>(q.kind, art::WONDERS - 1));
}
f32 tallOf(const Building& q, int stage) {  // 絵のおおよその高さ (煙や足場の位置に使う)
    constexpr f32 H[13] = {0, 1.7f, 2.0f, 2.6f, 3.2f, 3.6f, 4.2f, 5.2f, 8.4f, 13.4f, 13.8f, 13.6f, 15.f};
    if (q.type == BT_HOUSE) return H[STAGE_DEF[stage].lv];
    if (q.type == BT_WONDER) return 12;
    constexpr f32 F[4] = {2.2f, 3.4f, 4.6f, 6.4f};
    const f32 h = F[artTier(eraOf(stage))];
    return q.kind == F_HALL ? h * 1.7f : h;
}

u32 tint(const World& w, int i) {  // 遠景: 建物は屋根の色、夜は窓の明かり
    const u32 o = w.occ[(size_t)i];
    if (!o || !gTint || o > gTint->B.size()) return 0;
    const Building& q = gTint->B[(size_t)o - 1];
    if (!q.type) return 0;
    const int race = tmin<int>(q.race, art::RACES - 1), lv = q.lv();
    const u32 c0 = q.type == BT_HOUSE
        ? art::AVG_HOUSE[race * 12 + lv - 1]
        : (q.type == BT_FAC ? art::AVG_CIVIC[(race * art::CIVICS + (int)civicOf(q.kind)) * art::CIVIC_TIERS + artTier(eraOf(q.stage))]
                            : art::AVG_WONDER[tmin<int>(q.kind, art::WONDERS - 1)]);
    const Color d = scaleColor(Color(c0), .80f);
    const u32 c = (u32)d.r << 16 | (u32)d.g << 8 | d.b;  // 屋根の色は明るいので、少し暗くして地面から見分ける
    const f32 a = q.burning ? .95f : (.46f + (lv >= 7 ? .05f : 0.f) + (lv >= 9 ? .06f : 0.f));
    return c | (u32)(a * 255.f) << 24;
}
}  // namespace

void Feeder::attach(Sim* s) {
    s_ = s;
    gTint = s;
    tileTint = s ? tint : nullptr;
    slow_.reset();
    lastSlow_ = lastSign_ = -1;
    round_ = 0;
    if (!s) return;
    const size_t n = (size_t)(s->w.cw * s->w.ch);
    stale_.assign(n, 1);
    sig_.assign(n, 0);
    sent_.assign(n, -1000);
    std::fill(s->w.tdirty.begin(), s->w.tdirty.end(), (u8)3);
    left_ = (int)n;
    s->zoneDirty = true;
}

// ------------------------------------------------------------ 区切りごとの建物
void Feeder::bins() {
    const World& w = s_->w;
    const size_t n = (size_t)(w.cw * w.ch);
    b0_.assign(n + 1, 0);
    auto cell = [&](const Building& q) { return (size_t)((clamp(q.y, 0, w.h - 1) >> 5) * w.cw + (clamp(q.x + q.size / 2, 0, w.w - 1) >> 5)); };
    for (auto& q : s_->B)
        if (q.type) b0_[cell(q) + 1]++;
    for (size_t i = 0; i < n; i++) b0_[i + 1] += b0_[i];
    bl_.resize((size_t)b0_[n]);
    std::vector<i32> at(b0_.begin(), b0_.end() - 1);
    for (size_t b = 0; b < s_->B.size(); b++)
        if (s_->B[b].type) bl_[(size_t)at[cell(s_->B[b])]++] = (i32)b;
}
u32 Feeder::sign(int c) const {
    u32 h = 7;
    for (i32 k = b0_[(size_t)c]; k < b0_[(size_t)c + 1]; k++) {
        const Building& q = s_->B[(size_t)bl_[(size_t)k]];
        const int na = q.city >= 0 ? s_->C[(size_t)q.city].nation : -1;
        h = hash32(h
            ^ (q.uid * 31u + q.stage + (u32)q.work * 64u + (u32)(q.prog * 12 / tmax<int>(1, q.need)) * 512u + (u32)s_->damageLevel(q) * 8192u
                + (u32)(na + 1) * 32768u + (q.burning ? 1u << 28 : 0u)));
    }
    return h;
}

void Feeder::house(const Building& q, int b, Statics& o) const {
    const World& w = s_->w;
    if (!w.in(q.x, q.y)) return;
    const int na = q.city >= 0 ? s_->C[(size_t)q.city].nation : -1, z16 = w.z16(w.at(q.x, q.y)), dmg = s_->damageLevel(q),
              cold = cold15(coldAt(w, q.x, q.y));
    const u32 h = hash32(q.uid * 977u + 5u);
    const bool fresh = !q.done && (q.work == WK_NEW || q.work == WK_REBUILD);
    const int stage = fresh && q.next ? q.next : q.stage;
    const f32 go = q.work ? (f32)q.prog / (f32)tmax<int>(1, q.need) : 1.f, tall = tallOf(q, stage), mx = (f32)q.x + (f32)q.size * .5f;
    Inst I;
    I.pos = {mx, (f32)q.y + .02f};
    I.z = (f32)z16 / 16.f;
    I.dye = (u32)q.dye1 | (u32)q.dye2 << 8;
    const int hide = hideAt(w, mx, (f32)q.y, z16);
    if (!fresh || go > .10f) {
        I.spr = (u32)spriteOf(q, stage);
        int cut = 255;
        if (fresh)
            cut = (int)(255.f * tmax(.08f, std::floor(go * 12.f) / 12.f * .92f));
        else if (dmg == 2)
            cut = 214 - (int)(h & 31);
        if (cut < 255) I.spr |= IF_CUT;
        I.team = packTeam(teamOf(na), hide, cut);
        I.fx = packFx(fresh ? 0 : cold, dmg == 2 ? 7 : (dmg == 1 ? 3 : 0), 0, 1, h);
        o.s.inst.push_back(I);
    }
    auto add = [&](P_ p, f32 x, f32 y, f32 z, f32 sc, u32 fl = 0) {
        Inst k;
        k.pos = {x, y};
        k.z = (f32)z16 / 16.f + z;
        k.spr = (u32)art::sprProp(p) | fl;
        k.dye = I.dye;
        k.team = packTeam(teamOf(na), z > 0 ? 0 : hide);
        k.fx = packFx(z > 0 ? 0 : cold, 0, 0, sc, hash32(h + (u32)(x * 16.f)));
        o.s.inst.push_back(k);
    };
    if (q.work && q.work != WK_RENEW) {  // 足場は、できた高さまで積む
        const bool big = q.size > 4;
        const f32 step = big ? 4.3f : 2.4f;
        const int n = clamp((int)std::ceil(tall * tmax(.12f, go) / step), 1, 6);
        for (int k = 0; k < n; k++) add(big ? P_::ScaffoldBig : P_::Scaffold, mx, (f32)q.y - .10f - .01f * (f32)k, (f32)k * step, 1);
        add(P_::Crate, (f32)q.x + .45f, (f32)q.y - .22f, 0, 1);
        if (h & 1) add(P_::Woodpile, (f32)(q.x + q.size) - .55f, (f32)q.y - .25f, 0, 1);
    } else if (q.work == WK_RENEW)
        add(q.size > 4 ? P_::ScaffoldBig : P_::Scaffold, mx, (f32)q.y - .10f, 0, 1);
    if (dmg == 2) {
        add((h >> 3) & 1 ? P_::Rubble0 : P_::Rubble2, (f32)q.x + 1.2f + (f32)(h % 7) * .2f, (f32)q.y - .30f, 0, .55f);
        o.em.push_back({{mx, (f32)q.y + 1.2f}, (f32)z16 / 16.f + tall * .5f, Em::Smoke, 90, 0x5a5650, h});
    }
    if (q.done && !q.burning) {  // 灯りと煙
        const int lv = STAGE_DEF[stage].lv, era = eraOf(stage);
        const f32 zt = (f32)z16 / 16.f;
        o.em.push_back({{mx, (f32)q.y - .5f}, zt, lv >= 9 ? Em::Neon : Em::Window, (u8)(q.type == BT_HOUSE ? 90 + lv * 8 : 200),
            lv >= 11 ? 0x9ad8ffu : (lv >= 9 ? (h & 2 ? 0x8fd0ffu : 0xffc890u) : 0xffb060u), h});
        if (q.type == BT_HOUSE && lv >= 2 && lv <= 7 && (h & 3) != 0)
            o.em.push_back(
                {{(f32)q.x + 1.1f + (f32)(h >> 8 & 7) * .25f, (f32)q.y + 1.6f}, zt + tall * .82f, Em::Smoke, (u8)(lv <= 5 ? 34 : 24), 0xc8c4c0, h});
        if (q.type == BT_FAC && (q.kind == F_WORKSHOP || q.kind == F_POWER) && era >= 1 && era <= 5)
            o.em.push_back({{mx + .8f, (f32)q.y + 2.f}, zt + tall * .95f, Em::Smoke, (u8)(era >= 2 ? 190 : 70), era >= 2 ? 0x8a8682u : 0xb8b4b0u, h});
        if (q.type == BT_FAC && q.kind == F_POWER && era >= 7) o.em.push_back({{mx, (f32)q.y + 1.6f}, zt + tall * .7f, Em::Magic, 160, 0x7ae0ff, h});
        if (q.type == BT_WONDER) o.em.push_back({{mx, (f32)q.y + 3.f}, zt + tall * .8f, Em::Magic, 120, 0xffe6a0, h});
    }
    (void)b;
}

void Feeder::yard(const Building& q, int b, Statics& o) const {  // 建物の前の小物。種類と時代で決まる
    if (!q.done || q.work || !q.type) return;
    const World& w = s_->w;
    const int fy = q.y - 1;
    if (!w.in(q.x, fy) || !w.in(q.x + q.size, fy)) return;
    const int t = w.at(q.x + q.size / 2, fy);
    if (w.water(t) || !w.land(t)) return;
    const int lv = q.lv(), z16 = w.z16(w.at(q.x, q.y)), na = q.city >= 0 ? s_->C[(size_t)q.city].nation : -1;
    if (std::abs(w.z16(t) - z16) > 3) return;
    const u32 h = hash32(q.uid * 131u + 9u);
    int slot = 0;
    const int cold = cold15(coldAt(w, q.x, fy));
    auto put = [&](P_ p, f32 sc = 1) {  // 左右の端から順に置く
        const f32 half = (f32)q.size * .5f, x = (f32)q.x + half + (slot & 1 ? 1.f : -1.f) * (half - .42f - (f32)(slot >> 1) * .85f);
        slot++;
        Inst k;
        k.pos = {x, (f32)q.y - .14f};
        k.z = (f32)z16 / 16.f;
        k.spr = (u32)art::sprProp(p) | (h >> slot & 1 ? IF_FLIP : 0u);
        k.dye = (u32)(hash32(h + (u32)slot) & 31) | (u32)q.dye2 << 8;
        k.team = packTeam(teamOf(na), 0);
        k.fx = packFx(cold, 0, 0, sc, hash32(h ^ (u32)slot));
        o.s.inst.push_back(k);
    };
    auto pick = [&](std::initializer_list<P_> l, int k) { return l.begin()[(h >> (k * 5 + 3)) % l.size()]; };
    if (q.type == BT_WONDER) {
        put(P_::Lantern);
        put(P_::Lantern);
        put(P_::Flagpole);
        put(P_::Flagpole);
        return;
    }
    if (q.type == BT_HOUSE) {
        const int n = (int)(h % 3);
        for (int k = 0; k < n; k++) {
            if (lv <= 2)
                put(pick({P_::Woodpile, P_::Barrel, P_::Laundry, P_::Crate}, k));
            else if (lv <= 5)
                put(pick({P_::FlowerBed, P_::Barrel, P_::Laundry, P_::Crate, P_::Woodpile, P_::Bench}, k));
            else if (lv <= 8)
                put(pick({P_::FlowerBed, P_::FlowerBed, P_::Bench, P_::TrashBin, P_::Hydrant, P_::Bollard}, k));
            else
                put(pick({P_::FlowerBed, P_::SolarLamp, P_::FlowerBed, P_::Bollard}, k));
        }
        return;
    }
    switch (q.kind) {
        case F_HALL:
            put(P_::Flagpole);
            put(P_::Flagpole);
            if (lv >= 3) {
                put(P_::FlowerBed);
                put(P_::FlowerBed);
            }
            break;
        case F_STORE:
            put(P_::Crate);
            put(P_::Barrel);
            break;
        case F_MARKET:
            put(P_::Stall);
            put(P_::Stall);
            if (lv <= 6) put(P_::Cart, .9f);
            break;
        case F_WORKSHOP:
            put(lv <= 5 ? P_::Anvil : P_::Crate);
            put(P_::Barrel);
            break;
        case F_BARRACKS:
            put(P_::Dummy);
            put(lv >= 5 && lv <= 8 ? P_::Cannon : P_::Banner);
            break;
        case F_TEMPLE:
            put(P_::Lantern);
            put(P_::Lantern);
            break;
        case F_SCHOOL:
            put(P_::Bench);
            put(P_::FlowerBed);
            break;
        case F_TAVERN:
            put(P_::Barrel);
            put(P_::Lantern);
            break;
        case F_CLINIC:
        case F_BANK:
            put(P_::FlowerBed);
            put(P_::Bench);
            break;
        case F_FARM:
            put(P_::HayBale);
            if (lv <= 7) put(P_::Scarecrow);
            break;
        case F_MINE:
            put(P_::Crate);
            put(P_::Boulder1);
            break;
        case F_LUMBER:
            put(P_::Woodpile);
            put(P_::Log);
            break;
        case F_DOCK:
            put(P_::Crate);
            put(P_::Barrel);
            break;
        case F_TOWER: put(P_::Banner); break;
        case F_PARK:
            put(P_::Bench);
            put(P_::FlowerBed);
            put(P_::Lantern);
            break;
        case F_STATION:
            put(P_::Signpost);
            put(lv >= 7 ? P_::BusStop : P_::Bench);
            break;
        default: break;
    }
    (void)b;
}

void Feeder::buildStatics(int c, Statics& o) const {
    const World& w = s_->w;
    const int cx = c % w.cw, cy = c / w.cw;
    o.s.cx = cx;
    o.s.cy = cy;
    o.s.inst.clear();
    o.em.clear();
    std::vector<Inst> nat;
    buildNature(w, cx, cy, nat);
    for (i32 k = b0_[(size_t)c]; k < b0_[(size_t)c + 1]; k++) {
        const int b = bl_[(size_t)k];
        house(s_->B[(size_t)b], b, o);
        yard(s_->B[(size_t)b], b, o);
    }
    o.s.inst.insert(o.s.inst.end(), nat.begin(), nat.end());
    if (o.s.inst.size() > (size_t)STATIC_CAP) o.s.inst.resize((size_t)STATIC_CAP);
    std::stable_sort(o.s.inst.begin(), o.s.inst.end(),
        [](const Inst& a, const Inst& b) { return a.pos.y < b.pos.y; });  // 手前から描くと、隠れた画素の計算を省ける
    for (int y = cy * CHUNK; y < (cy + 1) * CHUNK; y++)
        for (int x = cx * CHUNK; x < (cx + 1) * CHUNK; x++) {  // 自然と街角の、光る物・煙の出る物
            const int i = w.at(x, y);
            const size_t t = (size_t)i;
            const vec2 at{(f32)x + .5f, (f32)y + .5f};
            const u32 h = hash2(x, y, 4242);
            const u16 ob = w.obj[t];
            if ((w.flags[t] & TF_LAVA) && h % 5 == 0) o.em.push_back({at, w.z(x, y), Em::Lava, 150, 0xff7a28, h});
            if (isTree(ob) && treeGrow(ob) >= 2) {
                const art::Tree k = (art::Tree)treeType(ob);
                if (k == art::Tree::Crystal || k == art::Tree::Star)
                    o.em.push_back({at, w.z(x, y) + 1.4f, Em::Magic, 40, k == art::Tree::Star ? 0xc0b0ffu : 0x90e8ffu, h});
                else if (k == art::Tree::Ember)
                    o.em.push_back({at, w.z(x, y) + 1.2f, Em::Lava, 60, 0xff8030, h});
                continue;
            }
            if (!isProp(ob)) continue;
            const f32 z = w.z(x, y);
            switch (propOf(ob)) {
                case P_::Lamp0:
                case P_::Lantern: o.em.push_back({at, z + 1.1f, Em::Lamp, 200, 0xffc070, h}); break;
                case P_::Lamp1:
                case P_::SolarLamp: o.em.push_back({at, z + 1.2f, Em::Lamp, 230, 0xffe2b0, h}); break;
                case P_::Lamp2: o.em.push_back({at, z + 1.3f, Em::Lamp, 235, 0x9ae8ff, h}); break;
                case P_::HoloSign:
                case P_::Kiosk:
                case P_::Vending: o.em.push_back({at, z + 1.f, Em::Neon, 170, h & 1 ? 0x70d8ffu : 0xff90e0u, h}); break;
                case P_::TrafficLight: o.em.push_back({at, z + 1.3f, Em::Neon, 90, h & 1 ? 0x60ff90u : 0xff7060u, h}); break;
                case P_::Campfire: o.em.push_back({at, z, Em::Fire, 150, 0xffa040, h}); break;
                case P_::EmberVent:
                case P_::Volcano:
                    o.em.push_back({at, z + 1.f, Em::Lava, 220, 0xff7a28, h});
                    o.em.push_back({at + vec2{0, 2}, z + (propOf(ob) == P_::Volcano ? 3.2f : .6f), Em::Smoke, 160, 0x5a5250, h});
                    break;
                case P_::Geyser:
                case P_::HotSpring: o.em.push_back({at, z + .2f, Em::Steam, (u8)(propOf(ob) == P_::Geyser ? 200 : 110), 0xf0f6fa, h}); break;
                case P_::GlowPlant:
                case P_::CrystalShard:
                case P_::OreMythril:
                case P_::Monolith: o.em.push_back({at, z + .5f, Em::Magic, 70, propOf(ob) == P_::GlowPlant ? 0x80ffc0u : 0x90c8ffu, h}); break;
                case P_::Portal: o.em.push_back({at, z + 1.f, Em::Magic, 220, 0xa86aff, h}); break;
                case P_::Kelp:
                case P_::Coral0:
                case P_::Coral1:
                case P_::Coral2: o.em.push_back({at, 0, Em::Bubble, 30, 0xd8f4ff, h}); break;
                default: break;
            }
        }
}

// ------------------------------------------------------------ 変わった区切り
void Feeder::fresh(const ViewReq& q, Fresh& o, int maxTiles, int maxStatics) {
    Sim& s = *s_;
    World& w = s.w;
    round_++;
    std::vector<i32> job;
    const int n = w.cw * w.ch;
    for (size_t c = 0; c < (size_t)n; c++)
        if (w.tdirty[c] & 2) stale_[c] = 1;
    for (i32 c : q.shown)
        if ((int)job.size() < maxTiles && c >= 0 && c < n && w.tdirty[(size_t)c]) {
            job.push_back(c);
            w.tdirty[(size_t)c] |= 4;
        }
    if ((int)job.size() < maxTiles)
        for (int c = 0; c < n && (int)job.size() < maxTiles; c++)
            if ((w.tdirty[(size_t)c] & 7) && !(w.tdirty[(size_t)c] & 4)) {
                job.push_back(c);
                w.tdirty[(size_t)c] |= 4;
            }  // 見えていない所は、手の空いた分だけ
    o.tiles.resize(job.size());
    s.js->parallelFor((int)job.size(), 1, [&](int a, int b, int) {
        for (int k = a; k < b; k++) buildTiles(w, job[(size_t)k] % w.cw, job[(size_t)k] / w.cw, o.tiles[(size_t)k]);
    });
    for (i32 c : job) {
        w.tdirty[(size_t)c] = 0;
        if (left_ > 0) left_--;
    }
    // 物体
    const bool look = s.tick / 16 != lastSign_;
    if (look) lastSign_ = s.tick / 16;
    std::vector<i32> st;
    std::vector<u8> want((size_t)n, 0);
    for (i32 c : q.need)
        if (c >= 0 && c < n) want[(size_t)c] = 1;
    bool ready = false;
    auto bin = [&] {
        if (!ready) {
            bins();
            ready = true;
        }
    };
    if (look && !q.shown.empty()) {
        bin();
        for (i32 c : q.shown)
            if (c >= 0 && c < n)
                if (const u32 h = sign(c); h != sig_[(size_t)c]) {
                    sig_[(size_t)c] = h;
                    stale_[(size_t)c] = 1;
                }
    }
    for (i32 c : q.shown)
        if ((int)st.size() < maxStatics && c >= 0 && c < n && (stale_[(size_t)c] || (want[(size_t)c] && round_ - sent_[(size_t)c] > 40)))
            st.push_back(c);
    if (!st.empty()) {
        bin();
        o.statics.resize(st.size());
        s.js->parallelFor((int)st.size(), 1, [&](int a, int b, int) {
            for (int k = a; k < b; k++) buildStatics(st[(size_t)k], o.statics[(size_t)k]);
        });
        for (i32 c : st) {
            stale_[(size_t)c] = 0;
            sent_[(size_t)c] = round_;
            sig_[(size_t)c] = sign(c);
        }
    }
    if (s.zoneDirty) {
        s.zoneDirty = false;
        auto z = std::make_shared<std::vector<u16>>(s.zone.size());
        for (size_t i = 0; i < s.zone.size(); i++) {
            const int c = (int)s.zone[i] - 1;
            (*z)[i] = (u16)(c >= 0 && c < (int)s.C.size() && s.C[(size_t)c].alive ? teamOf(s.C[(size_t)c].nation) : 0);
        }
        o.owner = z;
    }
}

// ------------------------------------------------------------ 1 tick の写し
void Feeder::slow(Snap& o) {
    const i64 k = s_->tick / 10;
    if (slow_ && k == lastSlow_) {
        o.slow = slow_;
        return;
    }
    lastSlow_ = k;
    auto v = std::make_shared<Slow>();
    const Sim& s = *s_;
    v->world = s.worldName;
    for (size_t c = 0; c < s.C.size(); c++) {
        const City& q = s.C[c];
        if (!q.alive) continue;
        CityV x;
        x.id = (i32)c;
        x.name = q.name;
        x.pos = q.hall >= 0 ? s.B[(size_t)q.hall].mid() : vec2{(f32)q.cx, (f32)q.cy};
        x.z = s.w.z((int)x.pos.x, (int)x.pos.y);
        x.nation = (i16)q.nation;
        x.race = q.race;
        x.level = q.level;
        x.size = (u8)q.size;
        x.pop = q.pop;
        x.capital = q.nation >= 0 && s.N[(size_t)q.nation].capital == (i32)c;
        x.siege = q.siegeBy >= 0;
        x.dark = q.dark > s.month();
        x.famine = q.fed < .85f;
        x.plague = q.sick * 12 > q.pop && q.sick > 3;
        x.rebel = q.loyalty < 25;
        v->cities.push_back(std::move(x));
    }
    for (size_t n = 0; n < s.N.size(); n++) {
        const Nation& q = s.N[n];
        if (!q.alive) continue;
        NatV x;
        x.id = (i32)n;
        x.name = q.name;
        x.c0 = q.col0;
        x.c1 = q.col1;
        x.banner = q.banner;
        if (q.capital >= 0) x.at = {(f32)s.C[(size_t)q.capital].cx, (f32)s.C[(size_t)q.capital].cy};
        x.pop = q.pop;
        x.cities = (int)q.cities.size();
        x.level = q.level;
        x.race = q.race;
        x.tier = q.tier;
        v->nations.push_back(std::move(x));
    }
    slow_ = v;
    o.slow = v;
}

void Feeder::snap(const ViewReq& q, Snap& o) {
    Sim& s = *s_;
    const World& w = s.w;
    o.tick = s.tick;
    o.year = s.year();
    o.month = s.moy();
    o.pop = s.pop;
    o.beasts = s.beasts;
    o.automa = s.automaN;
    o.topLevel = s.topLevel;
    o.day = s.dayF();
    o.season = s.seasonF();
    o.age = s.age;
    o.ageLeft = tmax(0, s.ageEnd - s.month());
    o.rain = s.rainK;
    o.storm = s.stormK;
    o.smog = s.smog;
    o.cold = s.coldNow((int)q.mid.x, (int)q.mid.y);
    o.steer = s.steer.uid != 0;
    for (auto& x : s.wars) o.wars += x.alive;
    slow(o);
    o.cities = (int)o.slow->cities.size();
    o.nations = (int)o.slow->nations.size();
    const vec2 lo = q.lo - vec2{3, 3}, hi = q.hi + vec2{3, 3};
    auto see = [&](vec2 p) { return p.x > lo.x && p.y > lo.y && p.x < hi.x && p.y < hi.y; };
    auto ground = [&](vec2 p) { return w.z16(w.clampAt((int)p.x, (int)p.y)); };
    auto orbit = [&](const Gift& g) -> i16 {
        if (!g.all || g.arms.empty() || o.orbits.size() > 2000) return -1;
        Orbit r;
        for (const Item& t : g.arms)
            if (r.n < 8) r.held[r.n++] = (u8)weaponLook(t.kind);
        r.more = (u8)tmin<size_t>(255, g.arms.size() - r.n);
        o.orbits.push_back(r);
        return (i16)(o.orbits.size() - 1);
    };
    // 人
    std::vector<std::pair<f32, i32>> row;
    if (q.ppt >= 3.2f)
        for (i32 i : s.outside()) {
            const Person& p = s.P[(size_t)i];
            if (p.alive() && p.at < 0 && !(p.flags & PF_ABOARD) && see(p.pos)) row.push_back({p.pos.y, i});
        }
    std::sort(row.begin(), row.end());
    o.men.reserve(row.size());  // 手前から並べると、隠れた画素の計算を省ける
    for (auto [py, i] : row) {
        const Person& p = s.P[(size_t)i];
        Man m;
        m.a = dist2(p.prev, p.pos) < 9 ? p.prev : p.pos;
        m.b = p.pos;
        m.uid = p.uid;
        m.dye = (u32)p.dye[0] | (u32)p.dye[1] << 8 | (u32)p.dye[2] << 16 | (u32)p.dye[3] << 24;
        m.team = (u16)teamOf(p.nation);
        m.race = p.race;
        m.sex = p.sex;
        m.child = !p.adult();
        m.outfit = p.outfit;
        m.hair = p.hair;
        m.beard = p.beard;
        m.hat = p.hat;
        m.held = p.held;
        m.back = p.back;
        m.dir = p.dir;
        m.act = p.act;
        m.phase = p.phase;
        m.anim = p.anim;
        m.cool = p.cool;
        m.veh = p.veh;
        m.hp = (u8)clamp(p.hp * 255 / tmax<int>(1, p.hpMax), 0, 255);
        m.title = s.X[(size_t)i].title;
        if (p.act == (u8)Act::Rest && p.phase == 1 && s.X[(size_t)i].why == W_NIGHT) m.fl |= UF_SLEEP;
        const int ta = ground(m.a), tb = ground(m.b);
        m.za = (u16)ta;
        m.zb = (u16)tb;
        if (q.ppt >= 7) {
            m.ha = (u8)tmin(255, hideAt(w, m.a.x, m.a.y, ta));
            m.hb = (u8)tmin(255, hideAt(w, m.b.x, m.b.y, tb));
        }
        const bool fly = p.veh && p.veh - 1 >= (int)Vehicle::Airship;
        if (fly) {
            m.za += 80;
            m.zb += 80;
            m.ha = m.hb = 0;
        } else if (!p.veh && w.water(w.clampAt((int)m.b.x, (int)m.b.y)))
            m.fl |= UF_SWIM;
        if (p.flags & PF_BURN) m.fl |= UF_BURN;
        if (p.flags & PF_SICK) m.fl |= UF_SICK;
        if (p.flags & PF_FAV) m.fl |= UF_FAV;
        if (p.stun > 2) m.fl |= UF_STUN;
        if (p.flags & PF_GIFT)
            if (const Gift* g = s.gift(p.uid)) {
                m.fl |= UF_GOD;
                m.sc = (u16)clamp((int)(s.giftSize(p.uid) * 64.f), 16, 255);
                m.orbit = orbit(*g);
                if (s.on(*g, ST_SLEEP)) m.fl |= UF_SLEEP;
                if (s.unseen(p)) m.fl |= UF_HIDE;
                if ((g->powers & 1) && !p.veh) {
                    m.za += 20;
                    m.zb += 20;
                    m.fl &= (u8)~UF_SWIM;
                    m.ha = m.hb = 0;
                }
            }
        o.men.push_back(m);
        if (o.men.size() >= 12000) break;
    }
    // 動物
    if (q.ppt >= 3.2f)
        for (size_t i = 0; i < s.A.size(); i++) {
            const Animal& a = s.A[i];
            if (!a.alive() || !see(a.pos)) continue;
            const BeastDef& d = beastDef(a.kind);
            if (q.ppt < 6 && d.size < .7f) continue;
            Critter m;
            m.a = dist2(a.prev, a.pos) < 25 ? a.prev : a.pos;
            m.b = a.pos;
            m.uid = a.uid;
            m.team = (u16)teamOf(a.owner);
            m.kind = a.kind;
            m.dir = a.dir;
            m.state = a.state;
            m.anim = a.anim;
            m.cool = a.cool;
            m.sc = a.scale;
            m.hp = (u8)clamp(a.hp * 255 / tmax<int>(1, a.hpMax), 0, 255);
            const int ta = ground(m.a), tb = ground(m.b);
            m.za = (u16)ta;
            m.zb = (u16)tb;
            if (q.ppt >= 7 && !(d.flags & BF_AIR)) {
                m.ha = (u8)tmin(255, hideAt(w, m.a.x, m.a.y, ta));
                m.hb = (u8)tmin(255, hideAt(w, m.b.x, m.b.y, tb));
            }
            if (!(d.flags & (BF_AIR | BF_WATER)) && w.water(w.clampAt((int)m.b.x, (int)m.b.y))) m.fl |= UF_SWIM;
            if (a.flags & PF_BURN) m.fl |= UF_BURN;
            if (a.flags & PF_FAV) m.fl |= UF_FAV;
            if (a.stun > 2) m.fl |= UF_STUN;
            if (a.state == BS_SLEEP) m.fl |= UF_SLEEP;
            if (a.flags & PF_GIFT)
                if (const Gift* g = s.gift(a.uid)) {
                    m.fl |= UF_GOD;
                    m.sc = (u16)clamp((int)((f32)a.scale * s.giftSize(a.uid)), 12, 255);
                    m.orbit = orbit(*g);
                    if (s.unseen(a)) m.fl |= UF_HIDE;
                    if (g->mimic != 255) m.kind = (u8)tmin<int>(g->mimic, art::BEASTS - 1);
                    if ((g->powers & 1) && !(d.flags & BF_AIR)) {
                        m.za += 20;
                        m.zb += 20;
                        m.fl &= (u8)~UF_SWIM;
                        m.ha = m.hb = 0;
                    }
                }
            o.beastV.push_back(m);
            if (o.beastV.size() >= 12000) break;
        }
    for (const Shot& h : s.shots) {
        const vec2 at{h.pos.x, h.pos.y};
        if (!see(at)) continue;
        const f32 z = (f32)ground(at) / 16.f;
        Fly f;
        f.b = h.pos + vec3{0, 0, z};
        f.a = h.pos - h.vel + vec3{0, 0, z};
        f.kind = h.kind;
        f.team = (u16)teamOf(h.nation);
        o.flies.push_back(f);
        if (o.flies.size() >= 2500) break;
    }
    for (const Hazard& h : s.hazards) {
        if (h.life <= 0 || h.pos.x < lo.x - h.r - 12 || h.pos.y < lo.y - h.r - 30 || h.pos.x > hi.x + h.r + 12 || h.pos.y > hi.y + h.r + 12) continue;
        Peril m;
        m.kind = h.kind;
        m.a = h.pos - h.vel;
        m.b = h.pos;
        m.to = h.to;
        m.life = h.life;
        m.r = h.r;
        m.p = h.p;
        m.z = h.z;
        m.seed = h.seed;
        m.k = h.k;
        m.what = h.what;
        m.size = h.size;
        m.z16 = (u16)ground(h.pos);
        o.perils.push_back(m);
    }
    for (i32 e : s.flames()) {
        Flame f;
        if (e < 0) {
            const Building& b = s.B[(size_t)(-1 - e)];
            if (!b.type || !b.burning) continue;
            f.at = {b.mid().x, (f32)b.y};
            f.big = b.size;
            f.power = b.burning;
            if (!see(f.at)) continue;
            f.z16 = (u16)w.z16(w.clampAt(b.x, b.y));
        } else {
            const int x = e % w.w, y = e / w.w;
            f.at = {(f32)x + .5f, (f32)y + .5f};
            if (!see(f.at) || !w.fire[(size_t)e]) continue;
            f.power = w.fire[(size_t)e];
            f.z16 = (u16)w.z16(e);
        }
        o.flames.push_back(f);
        if (o.flames.size() >= 1200) break;
    }
    for (const Army& a : s.armies)
        if (a.alive) {
            Troop t;
            t.b = a.pos;
            t.a = a.pos;
            t.uid = a.uid;
            t.nation = (i16)a.nation;
            t.n = (u16)a.men.size();
            t.state = a.state;
            t.mode = a.mode;
            t.race = a.nation >= 0 ? s.N[(size_t)a.nation].race : 0;
            t.za = t.zb = (u16)ground(a.pos);
            o.troops.push_back(t);
        }
    // 追いかけている相手
    if (q.follow) {
        if (q.followBeast) {
            if (const int i = s.beastByUid(q.follow); i >= 0) {
                const Animal& a = s.A[(size_t)i];
                o.focus = {true, false, a.prev, a.pos, (f32)ground(a.prev) / 16.f, (f32)ground(a.pos) / 16.f};
            }
        } else if (const int i = s.byUid(q.follow); i >= 0) {
            const Person& p = s.P[(size_t)i];
            const bool in = p.at >= 0;
            const vec2 b = in ? s.B[(size_t)p.at].door() : p.pos, a = in ? b : p.prev;
            o.focus = {true, in, a, b, (f32)ground(a) / 16.f, (f32)ground(b) / 16.f};
        }
        if (o.focus.on && dist2(o.focus.a, o.focus.b) > 25) o.focus.a = o.focus.b;
    }
    // 出来事。遠くの大きな物だけは、音のために残す
    for (const FxEv& e : s.fx) {
        const bool big = e.kind == Ev::BigBoom || e.kind == Ev::Bolt || e.kind == Ev::Rocket || e.kind == Ev::Warp || (e.kind == Ev::Boom && e.p > 2)
            || (e.kind == Ev::Level && e.p > 2.5f);
        if (o.fx.size() < 700 && (big || (e.pos.x > lo.x - 6 && e.pos.y > lo.y - 12 && e.pos.x < hi.x + 6 && e.pos.y < hi.y + 6))) o.fx.push_back(e);
    }
    s.fx.clear();
    o.tell.swap(s.tell);
}

}  // namespace gb::view
