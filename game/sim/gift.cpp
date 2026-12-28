// 神の手: 特性・生き物の力・武器・盾・装備・爆弾・状態を、どの生き物にも数の制限なく授ける
// 強さなどの数は授けたときに 1 回だけ計算する (refreshGift)。ふだんの計算は PF_GIFT の付いた者だけが見る
#include "game/sim/powers.h"

namespace gb::sim {
using art::Beast;
using art::Held;
using art::Prop;
using art::Race;

const SmallDef CREATURE_POWER[CREATURE_POWERS] = {
    {"空を飛ぶ", "cp_1", "山、海、城壁をこえて、まっすぐ進む"},
    {"水中で息をする", "cp_2", "海の中を歩いて渡る"},
    {"火を吹く", "cp_3", "前にいる敵と草木を燃やす"},
    {"氷の息", "cp_4", "水面と敵をこおらせる"},
    {"雷をまとう", "cp_5", "ふれた敵をしびれさせる"},
    {"毒の体", "cp_6", "かみついた相手が弱る"},
    {"地中を進む", "cp_7", "山や建物の下をくぐる"},
    {"分かれる", "cp_8", "倒れると小さな 2 体になる。3 回まで"},
    {"まねる", "cp_9", "近くの生き物の姿になり、敵に気づかれにくい"},
    {"かくれる", "cp_10", "動かないでいると見えない"},
    {"大きくなる", "cp_11", "食べるほど体が育ち、強くなる"},
    {"すぐに治る", "cp_12", "けががどんどん治る"},
    {"一度だけよみがえる", "cp_13", "倒れても、一度だけ起き上がる"},
    {"硬い殻", "cp_14", "攻撃をはじく"},
    {"大声", "cp_15", "近くの敵を逃げさせる"},
    {"群れを呼ぶ", "cp_16", "同じ種類の仲間が集まり、いっしょに戦う"},
    {"心を通わせる", "cp_17", "敵を、しばらくの間味方にする"},
    {"瞬間移動", "cp_18", "短い距離を一瞬で動く"},
    {"地面をゆらす", "cp_19", "まわりの敵を転ばせる"},
    {"花を咲かせる", "cp_20", "歩いた所に草木が育つ"},
    {"光を放つ", "cp_21", "夜を照らし、魔物を遠ざける"},
    {"物をひきよせる", "cp_22", "矢をそらし、落ちた材料を街へ集める"},
    {"言葉を話す", "cp_23", "動物でも人と話し、街に住める。人なら、よその国と仲よくなる"},
    {"考える力", "cp_24", "動物でも仕事を手伝う。人なら、学びがとても早い"},
};
const SmallDef STATUS_DEF[STATUSES] = {
    {"元気", "status_0", "1 年の間、気持ちが明るい"},
    {"眠り", "status_1", "2 か月の間、ぐっすり眠る"},
    {"勇気", "status_2", "1 年の間、どんな敵にも立ち向かう"},
    {"恐れ", "status_3", "3 か月の間、戦わずに逃げる"},
    {"透明", "status_4", "半年の間、だれにも見えない"},
    {"巨大", "status_5", "体が 2 倍ほどになり、とても強い"},
    {"小型", "status_6", "体が半分ほどになる"},
    {"無敵", "status_7", "1 年の間、傷つかない"},
};

namespace {
constexpr i32 LAST[STATUSES] = {12, 2, 12, 3, 6, -1, -1, 12};  // 状態の長さ (月)。-1 = ずっと
struct Arm {
    Held look;
    f32 reach;
    Sk shot;
};
const Arm ARM[WEAPONS] = {
    {Held::Club, 1.25f, Sk::Arrow},
    {Held::Spear, 1.7f, Sk::Arrow},
    {Held::Axe, 1.25f, Sk::Arrow},
    {Held::Sword, 1.25f, Sk::Arrow},
    {Held::Bow, 7.5f, Sk::Arrow},
    {Held::Halberd, 1.7f, Sk::Arrow},
    {Held::Mace, 1.25f, Sk::Arrow},
    {Held::Musket, 8, Sk::Bullet},
    {Held::Rifle, 9.5f, Sk::Bullet},
    {Held::LaserGun, 10.5f, Sk::Laser},
    {Held::EnergyBlade, 1.4f, Sk::Laser},
    {Held::Wand, 7, Sk::Fireball},
    {Held::Scythe, 1.7f, Sk::Arrow},
};
bool same(const Item& a, const Item& b) { return a.kind == b.kind && a.mat == b.mat && a.qual == b.qual && a.mod == b.mod; }
vec2 turn(vec2 v, f32 a) {
    const f32 c = std::cos(a), s = std::sin(a);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}
}  // namespace

art::Held weaponLook(int kind) { return ARM[clamp(kind, 0, WEAPONS - 1)].look; }
f32 weaponReach(int kind) { return ARM[clamp(kind, 0, WEAPONS - 1)].reach; }
Sk weaponShot(int kind) { return ARM[clamp(kind, 0, WEAPONS - 1)].shot; }

// ------------------------------------------------------------ さがす・見る
int Sim::beastByUid(u32 uid) const {
    if (!uid) return -1;
    if (const Gift* g = gift(uid); g && g->beast && g->i >= 0 && g->i < (int)A.size() && A[(size_t)g->i].uid == uid && A[(size_t)g->i].alive())
        return g->i;
    for (int i = 0; i < (int)A.size(); i++)
        if (A[(size_t)i].uid == uid && A[(size_t)i].alive()) return i;
    return -1;
}
std::string Sim::beastName(int i) const {
    const Animal& a = A[(size_t)i];
    if (auto it = nick.find(a.uid); it != nick.end()) return it->second;
    return beastDef(a.kind).name;
}
const Item* Sim::armOf(const Gift& g, f32 dist) const {  // 相手に一番合う 1 本
    if (g.arms.empty()) return nullptr;
    if (!g.far.has()) return &g.weapon;
    if (!g.weapon.has() || dist > 1.9f) return &g.far;
    return itemPower(E_WEAPON, g.weapon) * 2 >= itemPower(E_WEAPON, g.far) ? &g.weapon : &g.far;
}
int Sim::heldKind(int i, f32 dist) const {  // いま使う武器の絵の番号 (Held)
    const Person& p = P[(size_t)i];
    if (p.flags & PF_GIFT)
        if (const Gift* g = gift(p.uid))
            if (const Item* q = armOf(*g, dist)) return (int)weaponLook(q->kind);
    return p.held;
}
f32 Sim::giftSize(u32 uid) const {
    const Gift* g = gift(uid);
    if (!g) return 1;
    f32 s = on(*g, ST_BIG) ? 1.9f : 1.f;
    if (on(*g, ST_SMALL)) s *= .55f;
    if (g->powers >> 10 & 1) s *= 1.f + (f32)g->grow * .008f;
    return g->beast ? s : s * std::pow(.82f, (f32)g->split);
}
bool Sim::unseen(const Person& p) const {  // 敵から見えないか
    if (!(p.flags & PF_GIFT)) return false;
    const Gift* g = gift(p.uid);
    if (!g) return false;
    if (on(*g, ST_HIDE)) return true;
    if (p.act == (u8)Act::Fight) return false;
    return ((g->powers >> 9 & 1) && p.pathI >= p.pathN) || ((g->powers >> 8 & 1) && g->mimic != 255);
}
bool Sim::unseen(const Animal& a) const {
    if (!(a.flags & PF_GIFT)) return false;
    const Gift* g = gift(a.uid);
    if (!g) return false;
    if (on(*g, ST_HIDE)) return true;
    if (a.state == BS_CHASE || a.state == BS_STRIKE || a.state == BS_RAID) return false;
    return ((g->powers >> 9 & 1) && (a.state == BS_IDLE || a.state == BS_EAT || a.state == BS_SLEEP)) || ((g->powers >> 8 & 1) && g->mimic != 255);
}
bool Sim::warded(vec2 at) const {
    for (const Hazard& h : hazards)
        if (h.kind == Hz::Ward && dist2(h.pos, at) < h.r * h.r) return true;
    return false;
}

// ------------------------------------------------------------ 効果をまとめて計算する
void Sim::refreshGift(u32 uid) {
    auto it = gifts.find(uid);
    Gift* g = it == gifts.end() ? nullptr : &it->second;
    int i = byUid(uid);
    const bool beast = i < 0;
    if (beast) i = beastByUid(uid);
    if (i < 0) {
        gifts.erase(uid);
        return;
    }
    if (g && g->empty()) {
        gifts.erase(uid);
        g = nullptr;
    }
    u16& fl = beast ? A[(size_t)i].flags : P[(size_t)i].flags;
    if (g)
        fl |= PF_GIFT;
    else
        fl &= (u16)~PF_GIFT;
    if (g) {
        g->i = i;
        g->beast = beast;
        g->weapon = g->far = {};
        g->sum = g->reach = 0;
        f32 a = 0, b = 0;
        for (const Item& q : g->arms) {
            const f32 p = itemPower(E_WEAPON, q), r = weaponReach(q.kind);
            g->sum += p;
            g->reach = tmax(g->reach, r);
            if (r < 3) {
                if (p > a) {
                    a = p;
                    g->weapon = q;
                }
            } else if (p > b) {
                b = p;
                g->far = q;
            }
        }
        g->sum = tmin(g->sum, 12000.f);
        if (g->arms.empty()) g->all = false;
    }
    if (!beast) {
        Person& p = P[(size_t)i];
        const f32 k = (f32)p.hp / (f32)tmax<int>(1, p.hpMax);
        refreshMods(i);
        refreshHp(i);
        p.hp = (i16)clamp((int)(k * (f32)p.hpMax + .5f), 1, (int)p.hpMax);
        refreshLook(i);
        return;
    }
    Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    f32 spd = 1, atk = 1, def = 1, vit = 1;
    if (g) {
        for (u8 t : g->traits)
            for (auto& e : trait(t).fx) {
                const f32 v = (f32)e.second / 256.f;
                if (e.first == M_SPEED)
                    spd *= v;
                else if (e.first == M_ATK)
                    atk *= v;
                else if (e.first == M_DEF || e.first == M_TOUGH)
                    def *= v;
                else if (e.first == M_HP)
                    vit *= v;
            }
        if (on(*g, ST_BIG)) {
            vit *= 3;
            atk *= 2.5f;
        }
        if (on(*g, ST_SMALL)) {
            vit *= .6f;
            atk *= .5f;
        }
        if (on(*g, ST_BRAVE)) atk *= 1.3f;
        if (on(*g, ST_FEAR)) atk *= .6f;
        if (on(*g, ST_CHEER)) spd *= 1.12f;
        if (g->powers >> 10 & 1) {
            vit *= 1.f + (f32)g->grow * .02f;
            atk *= 1.f + (f32)g->grow * .012f;
        }
        for (u8 q : g->wear)
            if (q != 255) def *= 1.1f;
        g->spd = clamp(spd, .3f, 3.f);
        g->atk = clamp(atk, .1f, 20.f);
        g->def = clamp(def, .1f, 20.f);
        g->vit = clamp(vit, .2f, 20.f);
        vit = g->vit;  // 足し合わせても計算がこわれないように、上限を置く
    }
    const f32 base = a.scale >= 64 ? (f32)d.hp : tmax(8.f, (f32)d.hp * (f32)a.scale / 100.f), k = (f32)a.hp / (f32)tmax<int>(1, a.hpMax);
    a.hpMax = (i16)clamp(base * vit, 4.f, 32000.f);
    a.hp = (i16)clamp((int)(k * (f32)a.hpMax + .5f), 1, (int)a.hpMax);
}

// ------------------------------------------------------------ 授ける・取り上げる
bool Sim::give(u32 uid, bool beast, int cls, int id, bool forever) {
    const int i = beast ? beastByUid(uid) : byUid(uid);
    if (i < 0) return false;
    const bool had = gifts.count(uid) > 0;
    if (!had && (cls == GC_CLEAR || cls == GC_ALL)) return false;
    Undo u;
    u.uid = uid;
    u.beast = beast;
    u.had = had;
    if (had) u.before = gifts[uid];
    Gift& g = gifts[uid];
    bool ok = true, add = true;
    g.beast = beast;
    g.i = i;
    switch (cls) {
        case GC_TRAIT: {
            if (id < 1 || id > TRAITS) {
                ok = false;
                break;
            }
            if (auto it = std::find(g.traits.begin(), g.traits.end(), (u8)id); it != g.traits.end()) {
                g.traits.erase(it);
                add = false;
                break;
            }
            if (!beast)
                for (u8 q : X[(size_t)i].tr)
                    if (q == id) {
                        say("「" + trait(id).name + "」は、生まれつき持っています");
                        ok = false;
                    }
            if (ok) g.traits.push_back((u8)id);
            break;
        }
        case GC_POWER:
            if (id < 0 || id >= CREATURE_POWERS) {
                ok = false;
                break;
            }
            g.powers ^= 1u << id;
            add = g.powers >> id & 1;
            if (id == 8 && !add) g.mimic = 255;
            if (id == 10 && !add) g.grow = 0;
            break;
        case GC_ARM: {
            Item q;
            q.kind = (u8)(id & 255);
            q.mat = (u8)(id >> 8 & 255);
            q.qual = (u8)(id >> 16 & 255);
            q.mod = (u8)(id >> 24 & 255);
            if (q.kind >= WEAPONS || !q.mat || q.mat > 12 || q.qual > 9 || q.mod > 11) {
                ok = false;
                break;
            }
            size_t k = 0;
            while (k < g.arms.size() && !same(g.arms[k], q)) k++;
            if (k < g.arms.size()) {
                g.arms.erase(g.arms.begin() + (long)k);
                add = false;
            } else
                g.arms.push_back(q);
            break;
        }
        case GC_SHIELD:
            if (id < 1 || id > 12) {
                ok = false;
                break;
            }
            add = g.shield != id;
            g.shield = (u8)(add ? id : 0);
            break;
        case GC_WEAR: {
            const int s = id >> 8, q = id & 255, most[3] = {(int)art::Outfit::COUNT, (int)art::Hat::COUNT, (int)art::Back::COUNT};
            if (s < 0 || s > 2 || q >= most[s]) {
                ok = false;
                break;
            }
            add = g.wear[s] != q;
            g.wear[s] = (u8)(add ? q : 255);
            break;
        }
        case GC_BOMB: {
            const int k = id & 255, n = id >> 8;
            if (k < 1 || k > BOMBS) {
                ok = false;
                break;
            }
            add = g.bomb != k || !g.bombs;
            g.bomb = (u8)(add ? k : 0);
            g.bombs = (u16)(add ? clamp(n ? n : 10, 1, 9999) : 0);
            break;
        }
        case GC_STATUS: {
            if (id < 0 || id >= STATUSES) {
                ok = false;
                break;
            }
            add = !on(g, id);
            g.until[id] = !add ? 0 : (forever || LAST[id] < 0 ? -1 : month() + LAST[id]);
            if (add && id == ST_BIG) g.until[ST_SMALL] = 0;
            if (add && id == ST_SMALL) g.until[ST_BIG] = 0;  // 巨大と小型は、後から授けた方になる
            break;
        }
        case GC_ALL:
            if (g.arms.empty()) {
                say("先に武器を授けてください");
                ok = false;
                break;
            }
            g.all = !g.all;
            add = g.all;
            break;
        case GC_CLEAR:
            g = {};
            g.beast = beast;
            g.i = i;
            add = false;
            break;
        default: ok = false; break;
    }
    if (!ok) {
        if (!had) gifts.erase(uid);
        return false;
    }
    undo.push_back(std::move(u));
    if (undo.size() > 10) undo.erase(undo.begin());
    refreshGift(uid);
    const vec2 at = beast ? A[(size_t)i].pos : (P[(size_t)i].at >= 0 ? B[(size_t)P[(size_t)i].at].door() : P[(size_t)i].pos);
    emit(Ev::Magic, at, .6f, 1.2f, add ? 0xffe9a8 : 0x9098b0);
    if (!add) return true;
    if (beast)
        judge(i);
    else {
        PersonX& x = X[(size_t)i];
        bool again = false;
        for (const MemItem& m : x.mem) again |= m.kind == (u8)Mem::Gift && month() - m.month < 6;
        if (!again) {
            if (rule(RU_NOTICE) == 0) {
                remember(i, Mem::Gift, 60);
                P[(size_t)i].faith = (u8)tmin(255, P[(size_t)i].faith + 50);
            }
            if (rule(RU_CHOSEN) == 0) x.renown = (u16)tmin(60000, x.renown + 20);
        }
    }
    witness(at, 4, true, 0, .4f, -1, "");
    return true;
}
void Sim::undoGift() {  // 直前の 10 回まで。もういない相手の分は飛ばす
    while (!undo.empty()) {
        Undo u = std::move(undo.back());
        undo.pop_back();
        const int i = u.beast ? beastByUid(u.uid) : byUid(u.uid);
        if (i < 0) continue;
        if (u.had)
            gifts[u.uid] = std::move(u.before);
        else
            gifts.erase(u.uid);
        refreshGift(u.uid);
        emit(Ev::Magic, u.beast ? A[(size_t)i].pos : (P[(size_t)i].at >= 0 ? B[(size_t)P[(size_t)i].at].door() : P[(size_t)i].pos), .6f, 1, 0x9098b0);
        return;
    }
    say("元に戻せる物がありません");
}
void Sim::judge(int i) {  // 力を授かった動物を、近くの村がどう受けとめるか
    Animal& a = A[(size_t)i];
    Gift* g = gift(a.uid);
    if (!g || g->view || rule(RU_FEAR) != 0) return;
    const int ci = cityNear(a.pos, 45);
    if (ci < 0 || C[(size_t)ci].nation < 0) return;
    City& c = C[(size_t)ci];
    const BeastDef& d = beastDef(a.kind);
    f32 k = .5f + (d.flags & BF_GENTLE ? .3f : 0.f) + (d.flags & BF_HERB ? .15f : 0.f) - (d.flags & BF_CARN ? .1f : 0.f)
        - (d.flags & BF_MONSTER ? .35f : 0.f) - (d.flags & BF_BOSS ? .15f : 0.f) + (c.religion >= 0 ? .1f : 0.f)
        + (a.owner >= 0 && a.owner == c.nation ? .4f : 0.f);
    for (int q : {11, 16, 19, 20, 22})
        if (g->powers >> q & 1) k += .1f;
    for (int q : {2, 4, 5, 18})
        if (g->powers >> q & 1) k -= .08f;
    if (on(*g, ST_BIG)) k -= .08f;
    if (g->armed()) k -= .06f;
    const bool holy = rng.chance(clamp(k, .06f, .94f));
    g->view = holy ? 1 : 2;
    const int tame = rule(RU_TAME);
    if (holy) {
        c.loyalty = tmin(100.f, c.loyalty + 8);
        c.joy = tmin(100.f, c.joy + 5);
        for (int j : c.folk) P[(size_t)j].faith = (u8)tmin(255, P[(size_t)j].faith + 25);
        if (a.owner < 0 && !(d.flags & BF_BOSS) && (tame == 0 || (tame == 1 && !(d.flags & BF_MONSTER)))) {
            a.owner = c.nation;
            kindN_[a.kind]--;
        }
    } else {
        c.joy = tmax(0.f, c.joy - 4);
        if (a.owner >= 0) {
            a.owner = -1;
            kindN_[a.kind]++;
        }
    }
    noteW(LK_CUSTOM, 2, a.pos, c.nation, ci,
        c.name + "の人々は、力を授かった" + beastName(i) + (holy ? "を守り神とあがめはじめた" : "を怪物とおそれはじめた"));
}

// ------------------------------------------------------------ 分かれる・落とす
int Sim::splitPerson(int i) {  // 倒れるはずの人が、小さくなって 2 人で起き上がる
    Person& p = P[(size_t)i];
    Gift* g = gift(p.uid);
    if (!g || !(g->powers >> 7 & 1) || g->split >= 3) return 0;
    g->split++;
    const Gift copy = *g;
    const u32 uid = p.uid;
    refreshGift(uid);
    p.hp = p.hpMax;
    p.hunger = 0;
    const vec2 at = p.at >= 0 ? B[(size_t)p.at].door() : p.pos;
    emit(Ev::Magic, at, .5f, 1.6f, 0xa0f0b0);
    if (pop >= popCap) return 1;
    const int k = spawnPerson(at, p.race, p.sex, month() - p.born, p.city);
    if (k < 0) return 1;
    Person& q = P[(size_t)k];
    PersonX& y = X[(size_t)k];
    const PersonX& x = X[(size_t)i];
    std::copy(std::begin(x.stat), std::end(x.stat), y.stat);
    std::copy(std::begin(x.axis), std::end(x.axis), y.axis);
    std::copy(std::begin(x.skill), std::end(x.skill), y.skill);
    std::copy(std::begin(x.tr), std::end(x.tr), y.tr);
    y.name = x.name;
    y.fam = x.fam;
    y.culture = x.culture;
    y.religion = x.religion;
    std::copy(std::begin(p.dye), std::end(p.dye), q.dye);
    q.hair = p.hair;
    q.beard = p.beard;
    gifts[q.uid] = copy;
    refreshGift(q.uid);
    q.hp = q.hpMax;
    if (p.at >= 0)
        goIn(k, p.at);
    else {
        goOut(k, at + vec2{.6f, .2f});
        goHome(k);
    }
    return 1;
}
int Sim::splitBeast(int i) {
    Animal& a = A[(size_t)i];
    Gift* g = gift(a.uid);
    if (!g || !(g->powers >> 7 & 1) || g->split >= 3) return 0;
    g->split++;
    a.scale = (u8)tmax(16, a.scale * 8 / 10);
    const Gift copy = *g;
    const u8 scale = a.scale;
    refreshGift(a.uid);
    a.hp = a.hpMax;
    a.state = BS_IDLE;
    a.timer = 16;
    emit(Ev::Magic, a.pos, .5f, 1.6f, 0xa0f0b0);
    if (beasts >= beastCap) return 1;
    const int k = spawnAnimal(a.kind, a.pos + vec2{.7f, .3f}, (f32)(month() - a.born) / YM, a.owner);
    if (k < 0) return 1;
    Animal& b = A[(size_t)k];
    b.scale = scale;
    gifts[b.uid] = copy;
    refreshGift(b.uid);
    b.hp = b.hpMax;
    return 1;
}
void Sim::dropArms(vec2 at, const Gift& g, int city) {  // 授けた武器は、近くの人が拾って受けつぐ
    if (g.arms.empty() || rule(RU_PICK) != 0) return;
    std::vector<int> who;
    nearPeople(at, 9, [&](int i) {
        if (P[(size_t)i].adult()) who.push_back(i);
    });
    if (who.empty() && city >= 0 && C[(size_t)city].alive)
        for (int k = 0; k < 12 && !C[(size_t)city].folk.empty(); k++) {
            const int i = C[(size_t)city].folk[rng.below((u32)C[(size_t)city].folk.size())];
            if (P[(size_t)i].alive() && P[(size_t)i].adult()) who.push_back(i);
        }
    if (who.empty()) return;
    int n = 0;
    for (const Item& it : g.arms) {
        int best = -1;
        f32 bs = -1;
        for (int i : who) {
            const f32 s = (f32)X[(size_t)i].skill[K_FIGHT] + (P[(size_t)i].job == (u8)Job::Soldier || P[(size_t)i].job == (u8)Job::Guard ? 40.f : 0.f)
                + rng.f() * 30.f;
            if (s > bs) {
                bs = s;
                best = i;
            }
        }
        Person& p = P[(size_t)best];
        Gift& q = gifts[p.uid];
        q.beast = false;
        q.i = best;
        bool has = false;
        for (const Item& o : q.arms) has |= same(o, it);
        if (!has) q.arms.push_back(it);
        refreshGift(p.uid);
        if (!n++) noteW(LK_CUSTOM, 2, at, p.nation, p.city, nameOf(best) + "が、神の授けた「" + itemName(E_WEAPON, it) + "」を受けついだ");
        static const u8 MAT[13] = {1, 1, 2, 4, 5, 6, 6, 7, 9, 10, 10, 11, 12};
        if (p.city >= 0 && it.mat > MAT[C[(size_t)p.city].level] && rng.chance(.35f))
            learn(p.city, C[(size_t)p.city].level + 1, 6);  // 調べても、分かるのは 1 段階先まで
    }
}

bool Sim::throwBomb(u32 uid, vec2 from, vec2 to, int nation) {  // 持っている爆弾を 1 つ投げる。自分や自分の街が巻きこまれるときは投げない
    Gift* g = gift(uid);
    if (!g || !g->bombs || !g->bomb) return false;
    const int kind = g->bomb;
    const f32 d = length(to - from), r = tmax(1.f, bombDef(kind).r * BOMB_R[1]);
    if (d < tmax(3.f, r + .8f) || d > tmax(8.f, r + 4.f)) return false;
    if (nation >= 0)
        for (int b : buildsIn(to, r))
            if (C[(size_t)B[(size_t)b].city].nation == nation) return false;
    if (!--g->bombs) g->bomb = 0;
    const f32 T = d / .6f;
    fire({from.x, from.y, .9f}, to, .3f, Sk::Bomb, 0, nation, -1, 0);
    dropBomb(kind, to, 1, 1, T, nation < 0 ? -2 : nation);
    if (g->empty()) refreshGift(uid);
    return true;
}

// ------------------------------------------------------------ 生き物の力 (16 tick ごと)
void Sim::giftTick() {
    constexpr u32 FOE = 1u << 2 | 1u << 3 | 1u << 4 | 1u << 14 | 1u << 15 | 1u << 16 | 1u << 17 | 1u << 18;
    const bool dark = night() > .5f;
    std::vector<u32> key;
    key.reserve(gifts.size());
    for (const auto& e : gifts)
        if (e.second.powers || (e.second.beast && (e.second.far.has() || e.second.bombs))) key.push_back(e.first);
    std::vector<ivec2> foe;  // 途中で増え減りするので、先に一覧を写す
    for (u32 uid : key) {
        Gift* g = gift(uid);
        if (!g) continue;
        const bool beast = g->beast;
        const int i = beast ? beastByUid(uid) : byUid(uid);
        if (i < 0) continue;
        const u32 pw = g->powers;
        auto has = [&](int k) { return (pw >> k & 1) != 0; };
        if (!beast) {
            Person& p = P[(size_t)i];
            if (has(11) && p.hp < p.hpMax) p.hp = (i16)tmin<int>(p.hpMax, p.hp + p.hpMax / 40 + 1);
            if (p.at != -1 || (p.flags & PF_ABOARD) || p.stun) continue;
        } else if (A[(size_t)i].stun)
            continue;
        if (on(*g, ST_SLEEP)) continue;
        const vec2 at = beast ? A[(size_t)i].pos : P[(size_t)i].pos;
        const int nat = beast ? A[(size_t)i].owner : (int)P[(size_t)i].nation;
        const BeastDef* d = beast ? &beastDef(A[(size_t)i].kind) : nullptr;
        const f32 body = (beast ? d->size : 1.f) * giftSize(uid), might = beast ? 8.f + (f32)d->dmg * .8f * g->atk : 12.f + attackOf(i) * .6f;
        auto tile = [&](vec2 q) { return w.clampAt((int)q.x, (int)q.y); };
        auto posOf = [&](ivec2 f) { return f.y ? A[(size_t)f.x].pos : P[(size_t)f.x].pos; };
        auto live = [&](ivec2 f) { return f.y ? A[(size_t)f.x].alive() : (P[(size_t)f.x].alive() && P[(size_t)f.x].at < 0); };
        auto hurt = [&](ivec2 f, f32 dm, int cause) {
            if (f.y)
                damageAnimal(f.x, dm, beast ? -1 : i, nat);
            else
                damage(f.x, dm * 12.f / (12.f + armorOf(f.x)), cause, nat, beast ? -1 : i);
        };
        auto daze = [&](ivec2 f, int t) {
            if (!live(f)) return;
            if (f.y) {
                Animal& q = A[(size_t)f.x];
                if (beastStatus(q, ST_GUARD)) return;
                q.stun = (u8)tmax<int>(q.stun, beastDef(q.kind).flags & BF_BOSS ? t / 4 : t);
            } else {
                Person& q = P[(size_t)f.x];
                if (!status(q, ST_GUARD)) q.stun = (u8)tmax<int>(q.stun, t);
            }
        };
        if (dark && has(20))
            nearAnimals(at, 9, [&](int j) {
                if (!(beast && j == i) && hostile(A[(size_t)j], nat) && !(beastDef(A[(size_t)j].kind).flags & BF_BOSS)) fleeFrom(j, at);
            });
        if (has(19)) {
            const int t = tile(at);
            const size_t k = (size_t)t;
            if (w.land(t) && !w.water(t) && !w.occ[k] && !w.obj[k] && !(w.flags[k] & (TF_ROAD | TF_FARM | TF_BRIDGE))) {
                static const Prop F[8] = {Prop::FlowerRed, Prop::FlowerYellow, Prop::FlowerBlue, Prop::FlowerWhite, Prop::FlowerPurple, Prop::Tulip,
                    Prop::Clover, Prop::GrassTuft};
                w.burn[k] = 0;
                const u16 o = rng.chance(.12f) ? w.randomPlant(t, rng, true) : (u16)0;
                w.obj[k] = isTree(o) ? (u16)(o - treeGrow(o)) : objProp(F[rng.below(8)]);
                w.markI(t, 3);
            }
        }
        if (has(21))
            for (Remain& q : remains)
                if ((q.left[0] || q.left[1] || q.left[2]) && dist2({(f32)q.x + (f32)q.size * .5f, (f32)q.y + (f32)q.size * .5f}, at) < 49) {
                    const int ci = beast ? cityNear(at, 60) : (int)P[(size_t)i].city;
                    if (ci < 0) break;
                    City& c = C[(size_t)ci];
                    c.res[R_WOOD] += (f32)q.left[0];
                    c.res[R_STONE] += (f32)q.left[1];
                    c.res[R_IRON] += (f32)q.left[2];
                    q.left[0] = q.left[1] = q.left[2] = 0;
                    emit(Ev::Coin, at, 1, 1);
                    break;
                }
        // まわりの敵
        const bool guns = beast && (g->far.has() || g->bombs);
        const f32 look = guns ? tmax(8.f, g->reach) : 7.5f;
        foe.clear();
        if ((pw & FOE) || guns) {
            const Animal* a = beast ? &A[(size_t)i] : nullptr;
            const bool angry =
                           a && (a->state == BS_CHASE || a->state == BS_STRIKE || a->state == BS_RAID || (a->state == BS_POSSESS && steer.act == 1)),
                       wild = a && nat < 0 && g->view != 1 && ((d->flags & BF_MONSTER && !(d->flags & BF_GENTLE)) || g->view == 2);
            nearPeople(at, look, [&](int j) {
                if (!beast && j == i) return;
                const Person& q = P[(size_t)j];
                if (q.flags & PF_ABOARD || unseen(q)) return;
                const bool arms = q.job == (u8)Job::Soldier || (q.flags & PF_MILITIA) || q.act == (u8)Act::Fight;
                const bool bad = nat >= 0 ? atWar(nat, q.nation) && arms
                                          : (angry && wild)
                        || (beast && ((q.act == (u8)Act::Fight && q.tk == 1 && q.target == i) || (angry && a->tk == 0 && a->target == j)));
                if (bad) foe.push_back({j, 0});
            });
            nearAnimals(at, look, [&](int j) {
                if (beast && j == i) return;
                const Animal& q = A[(size_t)j];
                if (unseen(q)) return;
                const bool after = (q.state == BS_CHASE || q.state == BS_STRIKE) && q.tk == (beast ? 1 : 0) && q.target == i;
                if (after || (beast && angry && a->tk == 1 && a->target == j) || (!wild && hostile(q, nat))) foe.push_back({j, 1});
            });
            if (has(4))
                for (ivec2 f : foe)
                    if (live(f) && dist2(posOf(f), at) < sq(1.8f + body * .5f + (f.y ? beastDef(A[(size_t)f.x].kind).size * .4f : 0.f))) {
                        emit(Ev::Spark, posOf(f), .6f, 1, 0xfff080);
                        daze(f, 14);
                        hurt(f, 3 + might * .08f, CA_GOD);
                    }
            std::erase_if(foe, [&](ivec2 f) { return !live(f); });
            if (guns && !foe.empty() && !on(*g, ST_FEAR)) {  // 動物は、授かった銃や弓を自動で撃つ
                size_t best = 0;
                f32 bd = 1e9f;
                for (size_t q = 0; q < foe.size(); q++) {
                    const f32 e = dist2(posOf(foe[q]), at);
                    if (e < bd) {
                        bd = e;
                        best = q;
                    }
                }
                const ivec2 f = foe[best];
                const vec2 to = posOf(f);
                if (g->bombs && rng.chance(.2f) && throwBomb(uid, at, to, nat)) continue;
                f32 dm = 0;
                int n = 0;
                const f32 z = body * .7f + .3f;
                for (const Item& q : g->arms)
                    if (const f32 rc = weaponReach(q.kind); rc > 3 && rc * rc >= bd && (g->all || same(q, g->far))) {
                        dm += itemPower(E_WEAPON, q) * 2.f;
                        if (n < 6)
                            fire({at.x + std::cos((f32)n * 1.05f) * body * .4f, at.y, z + (f32)(n % 3) * .3f}, to, .5f, weaponShot(q.kind), 0, nat,
                                -1, 0);
                        n++;
                    }
                if (n) {
                    emit(Ev::Shot, at, z, .6f);
                    hurt(f, tmin(dm, 20000.f) * rng.range(.75f, 1.25f), CA_WAR);
                    if (!live(f)) {
                        if (A[(size_t)i].alive() && A[(size_t)i].target == f.x) {
                            Animal& a = A[(size_t)i];
                            a.hunger = 0;
                            a.state = BS_EAT;
                            a.timer = 60;
                            a.target = -1;
                        }
                        foe.erase(foe.begin() + (long)best);
                    }
                }
            }
        }
        g = gift(uid);
        if (!g || tick < g->cool) continue;
        int opt[8], n = 0;
        const bool walk = beast ? A[(size_t)i].state >= BS_FLEE || A[(size_t)i].state == BS_WALK : P[(size_t)i].pathI < P[(size_t)i].pathN;
        if (!foe.empty())
            for (int k : {2, 3, 14, 15, 16, 18}) {
                if (has(k)) opt[n++] = k;
            }
        else if (has(15) && rng.chance(.03f))
            opt[n++] = 15;
        if (has(17) && walk) opt[n++] = 17;
        if (!n) continue;
        const int k = opt[rng.below((u32)n)];
        int rest = 90;
        const ivec2 aim = foe.empty() ? ivec2{-1, 0} : foe[rng.below((u32)foe.size())];
        const vec2 u = foe.empty() ? vec2{1, 0} : normalize(posOf(aim) - at + vec2{.01f, 0});
        auto cone = [&](ivec2 f, f32 r) {
            const vec2 v = posOf(f) - at;
            const f32 l = length(v);
            return l < r + body * .5f && (l < 1.2f || dot(v / l, u) > .7f);
        };
        switch (k) {
            case 2:  // 火を吹く
                for (int q = 0; q < 6; q++) {
                    const vec2 to = at + turn(u, rng.range(-.35f, .35f)) * rng.range(1.5f, 5.5f);
                    const f32 T = tmax(2.f, length(to - at) / .7f);
                    if (shots.size() < 2900) {
                        Shot s;
                        s.pos = {at.x, at.y, .6f + body * .3f};
                        s.vel = {(to.x - at.x) / T, (to.y - at.y) / T, -(.4f + body * .3f) / T};
                        s.kind = (u8)Sk::Fireball;
                        s.nation = nat;
                        s.life = T;
                        shots.push_back(s);
                    }
                    const int t = tile(to);
                    const u32 o = w.occ[(size_t)t];
                    if (q < 3 && !(o && nat >= 0 && C[(size_t)B[(size_t)o - 1].city].nation == nat)) ignite(t, 46);
                }
                for (ivec2 f : foe)
                    if (live(f) && cone(f, 6)) hurt(f, might * .7f, CA_FIRE);
                rest = 80;
                break;
            case 3:  // 氷の息
                for (int q = 0; q < 26; q++) {
                    const vec2 to = at + turn(u, rng.range(-.45f, .45f)) * rng.range(1, 5.5f);
                    if (!w.in((int)to.x, (int)to.y)) continue;
                    const int t = tile(to);
                    if (w.water(t)) {
                        if (!(w.flags[(size_t)t] & TF_ICE)) {
                            w.flags[(size_t)t] |= TF_ICE;
                            w.markI(t, 1);
                            regDirty = true;
                        }
                    } else
                        extinguish(t);
                    if (q % 4 == 0) emit(Ev::Snow, to, .5f, .8f);
                }
                for (ivec2 f : foe)
                    if (live(f) && cone(f, 5.5f)) {
                        daze(f, 48);
                        hurt(f, might * .35f, CA_COLD);
                    }
                rest = 110;
                break;
            case 14:  // 大声
                emit(Ev::Ring, at, .8f, 3, 0xffe0b0);
                for (ivec2 f : foe) {
                    if (!live(f)) continue;
                    if (f.y) {
                        if (!(beastDef(A[(size_t)f.x].kind).flags & BF_BOSS)) fleeFrom(f.x, at);
                        continue;
                    }
                    Person& q = P[(size_t)f.x];
                    if (status(q, ST_BRAVE) || q.act == (u8)Act::Possessed) continue;
                    stop(q);
                    q.act = (u8)Act::Flee;
                    q.phase = 1;
                    q.timer = 24;
                    q.target = -1;
                    X[(size_t)f.x].why = W_DANGER;
                    const vec2 to = q.pos + normalize(q.pos - at + vec2{.01f, 0}) * 11.f;
                    if (passable(f.x, (int)to.x, (int)to.y)) go(f.x, to);
                }
                rest = 240;
                break;
            case 15:  // 群れを呼ぶ
                emit(Ev::Note, at, 1, 1.5f);
                if (beast) {
                    const int kind = A[(size_t)i].kind;
                    nearAnimals(at, 32, [&](int j) {
                        Animal& q = A[(size_t)j];
                        if (j == i || q.kind != kind || q.state > BS_EAT) return;
                        if (aim.x >= 0 && live(aim) && d->dmg > 0) {
                            chaseStart(j, aim.y, aim.x);
                            return;
                        }
                        q.state = BS_WALK;
                        q.tk = 0;
                        q.target = -1;
                        q.goal = at + vec2{rng.range(-3, 3), rng.range(-2, 2)};
                        q.timer = 500;
                    });
                } else
                    nearPeople(at, 18, [&](int j) {
                        Person& q = P[(size_t)j];
                        if (j == i || !q.adult() || !ally(q.nation, nat) || q.act == (u8)Act::Fight || q.act == (u8)Act::March
                            || q.act == (u8)Act::Possessed)
                            return;
                        if (aim.x < 0 || !live(aim)) {
                            q.mood = (u8)tmin(255, q.mood + 6);
                            return;
                        }
                        stop(q);
                        q.act = (u8)Act::Fight;
                        q.tk = (u8)aim.y;
                        q.target = aim.x;
                        q.phase = 1;
                        q.timer = 200;
                        X[(size_t)j].why = W_BRAVE;
                    });
                rest = 500;
                break;
            case 16: {  // 心を通わせる
                if (!live(aim)) break;
                emit(Ev::Heart, posOf(aim), 1, 1.2f);
                rest = 260;
                if (!aim.y) {
                    Person& q = P[(size_t)aim.x];
                    q.target = -1;
                    q.stun = (u8)tmax<int>(q.stun, 120);
                    if (q.army >= 0)
                        q.act = (u8)Act::March;
                    else if (q.act != (u8)Act::Possessed)
                        goHome(aim.x);
                    break;
                }
                Animal& q = A[(size_t)aim.x];
                const BeastDef& e = beastDef(q.kind);
                if (e.flags & BF_BOSS || e.size > 2.6f) break;
                q.state = BS_IDLE;
                q.target = -1;
                q.timer = 150;
                const int tame = rule(RU_TAME);
                if (nat < 0 || q.owner == nat || tame == 2 || (tame == 1 && (e.flags & BF_MONSTER))) break;
                bool have = false;
                for (Charm& z : charms)
                    if (z.uid == q.uid) {
                        z.until = month() + 8;
                        have = true;
                    }
                if (!have) charms.push_back({q.uid, month() + rng.irange(4, 9), q.owner});
                if (q.owner < 0) kindN_[q.kind]--;
                q.owner = nat;
                break;
            }
            case 17: {  // 瞬間移動
                rest = 30;
                if (beast) {
                    Animal& a = A[(size_t)i];
                    const vec2 v = a.goal - at;
                    const f32 l = length(v);
                    if (l < 5) break;
                    const vec2 q = at + v / l * tmin(l - .5f, 9.f);
                    if (!beastCan(a, *d, q)) break;
                    emit(Ev::Warp, at, .5f, 1);
                    emit(Ev::Warp, q, .5f, 1);
                    a.pos = a.prev = q;
                    rest = 130;
                    break;
                }
                Person& p = P[(size_t)i];
                const vec2 to{(f32)p.px[p.pathN - 1] + .5f, (f32)p.py[p.pathN - 1] + .5f}, v = to - at;
                const f32 l = length(v);
                if (l < 5) break;
                const vec2 q = l <= 9 ? to : at + v / l * 9.f;
                if (!passable(i, (int)q.x, (int)q.y) || w.occ[(size_t)tile(q)]) break;
                emit(Ev::Warp, at, .5f, 1);
                emit(Ev::Warp, q, .5f, 1);
                p.pos = p.prev = q;
                if (l <= 9)
                    p.pathI = p.pathN;
                else {
                    const vec2 end{(f32)p.gx + .5f, (f32)p.gy + .5f};
                    go(i, end);
                }
                rest = 130;
                break;
            }
            case 18:  // 地面をゆらす
                emit(Ev::Dust, at, .2f, 2.4f);
                emit(Ev::Ring, at, .1f, 2, 0xd0b890);
                for (ivec2 f : foe)
                    if (live(f) && dist2(posOf(f), at) < sq(5.f + body * .5f)) {
                        if (f.y && beastDef(A[(size_t)f.x].kind).flags & BF_AIR) continue;
                        daze(f, 40);
                        hurt(f, might * .3f, CA_FALL);
                    }
                rest = 200;
                break;
            default: break;
        }
        if (Gift* q = gift(uid)) q->cool = (i32)tick + rest;
    }
}

// ------------------------------------------------------------ 月に 1 回: 状態が切れる・育つ・まねる・人との関わり
void Sim::giftMonth() {
    for (size_t k = 0; k < charms.size();) {  // 通わせた心がほどけて、元の持ち主へ戻る
        const Charm c = charms[k];
        if (c.until > month()) {
            k++;
            continue;
        }
        charms[k] = charms.back();
        charms.pop_back();
        const int i = beastByUid(c.uid);
        if (i < 0) continue;
        Animal& a = A[(size_t)i];
        const int back = c.owner >= 0 && N[(size_t)c.owner].alive ? c.owner : -1;
        if (a.owner < 0 && back >= 0) kindN_[a.kind]--;
        if (a.owner >= 0 && back < 0) kindN_[a.kind]++;
        a.owner = back;
        a.state = BS_IDLE;
        a.target = -1;
    }
    std::vector<u32> key;
    key.reserve(gifts.size());
    for (const auto& e : gifts) key.push_back(e.first);
    for (u32 uid : key) {
        Gift* g = gift(uid);
        if (!g) continue;
        const bool beast = g->beast;
        const int i = beast ? beastByUid(uid) : byUid(uid);
        if (i < 0) {
            bool away = false;
            for (const Jump& j : jumps)
                for (const Person& p : j.p) away |= p.uid == uid;
            if (!away) gifts.erase(uid);
            continue;
        }  // 時をこえている人の分は残す
        auto has = [&](int k) { return (g->powers >> k & 1) != 0; };
        bool cut = false;
        for (i32& u : g->until)
            if (u > 0 && u <= month()) {
                u = 0;
                cut = true;
            }
        if (has(10) && g->grow < 100 && (beast ? A[(size_t)i].hunger < 4 : P[(size_t)i].hunger == 0)) {
            g->grow++;
            cut |= g->grow % 4 == 0;
        }
        if (cut) {
            refreshGift(uid);
            g = gift(uid);
            if (!g) continue;
        }
        const vec2 at = beast ? A[(size_t)i].pos : P[(size_t)i].pos;
        if (has(8) && (beast || P[(size_t)i].at == -1)) {
            int best = -1;
            f32 bd = 81;
            nearAnimals(at, 9, [&](int j) {
                if ((beast && (j == i || A[(size_t)j].kind == A[(size_t)i].kind)) || beastDef(A[(size_t)j].kind).flags & BF_BOSS) return;
                const f32 q = dist2(A[(size_t)j].pos, at);
                if (q < bd) {
                    bd = q;
                    best = A[(size_t)j].kind;
                }
            });
            if (beast)
                nearPeople(at, 9, [&](int j) {
                    const f32 q = dist2(P[(size_t)j].pos, at);
                    if (q < bd) {
                        bd = q;
                        best = 200 + P[(size_t)j].race;
                    }
                });
            if (best >= 0) g->mimic = (u8)best;
        }  // 200〜 = 人の姿 (種族)
        if (!beast) {
            Person& p = P[(size_t)i];
            if (has(23))
                for (int k = 0; k < 4; k++) growSkill(i, (int)rng.below(SKILLS), 6);
            if (has(22) && p.nation >= 0) {
                for (int k = 0; k < 6; k++) {
                    const int o = (int)rng.below((u32)N.size());
                    if (o != p.nation && N[(size_t)o].alive && (R(p.nation, o).pact & PA_MET) && !atWar(p.nation, o)) {
                        opinion(p.nation, o, 1.2f);
                        opinion(o, p.nation, 1.2f);
                        break;
                    }
                }
                p.social = (u8)tmin(255, p.social + 20);
            }
            continue;
        }
        if (!g->view) {
            judge(i);
            g = gift(uid);
            if (!g) continue;
        }
        Animal& a = A[(size_t)i];
        const BeastDef& d = beastDef(a.kind);
        const int ci = cityNear(at, 45);
        if (ci < 0) continue;
        City& c = C[(size_t)ci];
        if (c.nation < 0) continue;
        if (g->view == 1) {
            c.loyalty = tmin(100.f, c.loyalty + .5f);
            nearPeople(at, 8, [&](int j) {
                P[(size_t)j].faith = (u8)tmin(255, P[(size_t)j].faith + 6);
                P[(size_t)j].mood = (u8)tmin(255, P[(size_t)j].mood + 4);
            });
        } else if (g->view == 2)
            c.joy = tmax(0.f, c.joy - .6f);
        if (g->view == 2) continue;
        const int tame = rule(RU_TAME);
        const bool may = tame == 0 || (tame == 1 && !(d.flags & BF_MONSTER));
        if ((has(22) || has(23)) && a.owner < 0 && may && !(d.flags & BF_BOSS)) {
            a.owner = c.nation;
            kindN_[a.kind]--;
        }
        if (a.owner != c.nation) continue;
        if (has(22)) {
            int n = 0;
            nearPeople(at, 9, [&](int j) {
                Person& q = P[(size_t)j];
                q.social = (u8)tmin(255, q.social + 14);
                q.mood = (u8)tmin(255, q.mood + 6);
                n++;
            });
            if (n) emit(Ev::Note, at, d.size + .4f, 1);
            c.joy = tmin(100.f, c.joy + .5f);
        }
        if (has(23)) {  // 仕事を手伝い、街のくわだてにも手を貸す
            const f32 k = 3.f + d.size * 5.f;
            c.res[d.flags & BF_WATER ? R_FISH : (d.flags & BF_CARN ? R_MEAT : R_GRAIN)] += k;
            if (d.size >= 1.2f) {
                c.res[R_WOOD] += k * .3f;
                c.res[R_STONE] += k * .3f;
            }
            int left = 1 + (int)d.size;
            for (int b : c.bld) {
                Building& q = B[(size_t)b];
                if (q.work && q.prog < q.need) {
                    q.prog = (u16)tmin<int>(q.need, q.prog + 1);
                    if (--left <= 0) break;
                }
            }
            for (Plot& q : plots)
                if (q.alive && q.city == ci && rng.chance(.5f)) {
                    q.prog = tmin(100.f, q.prog + 1.5f);
                    break;
                }
        }
    }
}

// ------------------------------------------------------------ 動物の「今の様子と理由」
std::string Sim::beastText(int i) const {
    const Animal& a = A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    const Gift* g = a.flags & PF_GIFT ? gift(a.uid) : nullptr;
    if (g && on(*g, ST_SLEEP)) return "ぐっすり眠っている";
    if (a.stun) return "しびれて動けない";
    if (g && (g->powers >> 22 & 1)) {  // 言葉を話す動物は、自分で言う
        if (a.state == BS_FLEE) return "「こわいよ、助けて！」";
        if (a.state == BS_CHASE || a.state == BS_STRIKE) return "「ここは通さない！」";
        if (a.hunger >= 4) return "「お腹がすいたなあ」";
        if (a.hp * 2 < a.hpMax) return "「けがをした。少し休みたい」";
        static const char* const T[6] = {"「いい天気だね」", "「人の街って、にぎやかで楽しい」", "「今日はどこへ行こうかな」",
            "「みんな、元気にしてる？」", "「空のだれかが、力をくれたんだ」", "「おなかいっぱい。昼寝しよう」"};
        return T[hash32(a.uid + (u32)month()) % 6];
    }
    switch (a.state) {
        case BS_FLEE: return "危険を感じて逃げている";
        case BS_CHASE:
        case BS_STRIKE:
            return a.tk == 0
                ? "人を追っている"
                : (a.tk == 1 ? (a.target >= 0 && A[(size_t)a.target].alive() ? std::string(beastDef(A[(size_t)a.target].kind).name) + "を追っている"
                                                                             : "獲物を追っている")
                             : "建物をこわそうとしている");
        case BS_EAT: return "食べている";
        case BS_SLEEP: return d.flags & BF_BOSS ? "深く眠っている。やがて目をさます" : "眠っている";
        case BS_RAID: return a.owner >= 0 ? "敵の街へ向かっている" : "街の方へ向かっている";
        case BS_FOLLOW: return "人について歩いている";
        case BS_POSSESS: return "神が乗り移っている";
        case BS_WALK:
            return a.tk == 3 ? "畑の作物をねらっている"
                             : (a.hunger >= 4 ? "食べ物をさがしている" : (a.owner >= 0 ? "街のまわりを歩いている" : "すみかのまわりを歩いている"));
        default: break;
    }
    return a.hunger >= 6 ? "お腹をすかせている" : "のんびり休んでいる";
}

}  // namespace gb::sim
