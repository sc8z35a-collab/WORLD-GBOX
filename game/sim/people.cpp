// 住民: 誕生・特性・所属・月ごとの暮らし (食事、健康、家族、気持ち、引っ越し)
#include "game/sim/sim.h"

namespace gb::sim {
using art::Prop;

const char* const ACT_NAME[ACTS] = {"建物の中", "家へ帰る", "散歩", "遊び", "おしゃべり", "想いを伝えに行く", "買い物", "祈り", "ひと休み", "畑仕事",
    "木の実集め", "漁", "狩り", "木を切る", "採掘", "建設", "荷運び", "見回り", "木を植える", "発掘", "学びに行く", "交易の旅", "引っ越し",
    "開拓の旅", "行軍", "戦い", "避難", "手当て", "弔い", "抗議", "祝宴", "操られている"};
const char* const CAUSE_NAME[CAUSES] = {"寿命", "病", "飢え", "戦い", "獣や魔物", "火", "事故", "水の事故", "寒さ", "神の力", "爆発", "事件", "毒",
    "行方知れず", "体の弱さ", "原因はわからない"};

// ------------------------------------------------------------ 特性
namespace {
struct Pool {
    std::vector<std::pair<u8, f32>> v;
    f32 sum = 0;
    void add(int t, f32 k) {
        v.push_back({(u8)t, k});
        sum += k;
    }
};
const Pool& birthPool() {  // 生まれつき現れる特性と、現れやすさ
    static const Pool p = [] {
        Pool q;
        for (int t = 1; t <= TRAITS; t++) {
            const TraitDef& d = trait(t);
            if (d.on && d.cls <= 8) q.add(t, (d.rare == 1 ? 10.f : (d.rare == 2 ? 2.5f : .25f)) * (d.cls == 8 ? .3f : 1.f));
        }
        return q;
    }();
    return p;
}
bool fits(const PersonX& x, int t) {
    for (u8 q : x.tr)
        if (q) {
            if (q == t) return false;
            for (u8 o : trait(t).opp)
                if (o == q) return false;
            for (u8 o : trait(q).opp)
                if (o == t) return false;
        }
    return true;
}
bool put(PersonX& x, int t) {
    if (!fits(x, t)) return false;
    for (u8& q : x.tr)
        if (!q) {
            q = (u8)t;
            return true;
        }
    return false;
}
}  // namespace

void Sim::rollTraits(int i, int mom, int dad) {
    PersonX& x = X[(size_t)i];
    const int her = rule(RU_HERIT, P[(size_t)i].nation, P[(size_t)i].race);
    int have = 0;
    for (int par : {mom, dad})
        if (par >= 0 && her != 2) {
            std::vector<u8> src(std::begin(X[(size_t)par].tr), std::end(X[(size_t)par].tr));
            if (rule(RU_GIFTHEIR) == 0)
                if (const Gift* g = gift(P[(size_t)par].uid)) src.insert(src.end(), g->traits.begin(), g->traits.end());
            for (u8 t : src) {
                if (!t) continue;
                int c = trait(t).cls;
                f32 k = c <= 4 || c == 7 ? .30f : (c == 5 ? .15f : 0.f);
                if (k > 0 && (her == 1 || rng.chance(k)) && put(x, t)) have++;
            }
        }
    int want = 1 + rng.chance(.55f) + rng.chance(.3f);
    const Pool& pool = birthPool();
    for (int g = 0; have < want && g < 12 && pool.sum > 0; g++) {
        f32 r = rng.f() * pool.sum;
        for (auto& e : pool.v)
            if ((r -= e.second) <= 0) {
                if (put(x, e.first)) have++;
                break;
            }
    }
    refreshMods(i);
}
bool Sim::addTrait(int i, int t) {
    if (!put(X[(size_t)i], t)) return false;
    refreshMods(i);
    refreshHp(i);
    return true;
}
void Sim::dropTrait(int i, int t) {
    for (u8& q : X[(size_t)i].tr)
        if (q == t) q = 0;
    refreshMods(i);
    refreshHp(i);
}
void Sim::refreshMods(int i) {  // 足し引きがあったときだけ、効果を 1 つの表にまとめる
    PersonX& x = X[(size_t)i];
    f32 m[MODS];
    for (int k = 0; k < MODS; k++) m[k] = k < MULS ? 256.f : 0.f;
    auto use = [&](int t) {
        for (auto& e : trait(t).fx)
            if (e.first < MULS)
                m[e.first] *= (f32)e.second / 256.f;
            else
                m[e.first] += e.second;
    };
    for (u8 t : x.tr)
        if (t) use(t);
    if (const Gift* g = gift(P[(size_t)i].uid))
        for (u8 t : g->traits) use(t);
    for (int k = 0; k < MODS; k++)
        x.mod[k] = (i16)clamp(m[k], k < MULS ? 26.f : -3000.f,
            k == M_SPEED ? 768.f : (k < MULS ? 5120.f : 3000.f));  // 神がいくつ授けても計算がこわれないように、速さは 3 倍、ほかは 20 倍まで
}
int Sim::axisOf(int i, int a) const {
    static const Mod M[AXES] = {M_AGGR, M_AMBI, M_SOCI, M_CURI, M_LOYA, M_DILI};
    return clamp((int)X[(size_t)i].axis[a] + (int)X[(size_t)i].mod[M[a]], -100, 100);
}

// ------------------------------------------------------------ 誕生
int Sim::spawnPerson(vec2 at, int race, int sex, i32 ageM, int city, int mom, int dad) {
    int i;
    if (!freeP.empty()) {
        i = freeP.back();
        freeP.pop_back();
        P[(size_t)i] = {};
        X[(size_t)i] = {};
    } else {
        if (P.size() >= P.capacity()) return -1;
        i = (int)P.size();
        P.emplace_back();
        X.emplace_back();
    }
    Person& p = P[(size_t)i];
    PersonX& x = X[(size_t)i];
    const RaceDef& rd = raceDef(race);
    const f32 age = (f32)ageM / YM;
    p.pos = p.prev = at;
    p.uid = uidNext++;
    p.race = (u8)race;
    p.sex = (u8)sex;
    p.flags = PF_ALIVE;
    p.born = month() - ageM;
    p.gx = (u16)at.x;
    p.gy = (u16)at.y;
    uidx_[p.uid] = i;
    if (city >= 0) p.nation = C[(size_t)city].nation;
    const PersonX *m = mom >= 0 ? &X[(size_t)mom] : nullptr, *d = dad >= 0 ? &X[(size_t)dad] : nullptr;
    // 体と心は、種族の中心と両親の間から少しずれる
    for (int s = 0; s < STATS; s++) {
        f32 v = 10.f + (f32)rd.stat[s];
        if (m && d) v = v * .35f + ((f32)m->stat[s] + (f32)d->stat[s]) * .325f;
        x.stat[s] = (u8)clamp((int)(v + rng.gauss() * 2.2f + .5f), 1, 40);
    }
    for (int a = 0; a < AXES; a++) {
        f32 v = (f32)rd.axis[a];
        if (m && d) v = v * .4f + ((f32)m->axis[a] + (f32)d->axis[a]) * .3f;
        x.axis[a] = (i8)clamp((int)(v + rng.gauss() * 22.f), -100, 100);
    }
    const f32 ad = (f32)rd.adult;
    for (int s = 0; s < SKILLS; s++)
        x.skill[s] = (u8)clamp((int)(4 + rng.f() * 12 + (s == rd.like ? 12 : 0) + tmax(0.f, age - ad) * rng.f() * 1.1f), 0, 90);
    x.name = rng.next();
    x.fam = d ? d->fam : (m ? m->fam : rng.next());
    x.money = (i32)(age > ad ? rng.irange(5, 40) : 0);
    if (m) {
        x.mother = P[(size_t)mom].uid;
        x.culture = m->culture;
        x.religion = m->religion;
    }
    if (d) x.father = P[(size_t)dad].uid;
    auto inh = [&](int k, int base, int n) {
        if (m && d && rng.chance(.86f)) return (int)P[(size_t)(rng.chance(.5f) ? mom : dad)].dye[k];
        return base + (int)rng.below((u32)n);
    };
    p.dye[0] = (u8)rng.below(32);
    p.dye[1] = (u8)rng.below(32);
    p.dye[2] = (u8)inh(2, rd.hair0, rd.hairN);
    p.dye[3] = (u8)inh(3, rd.skin0, rd.skinN);
    p.hair = (u8)rng.below(art::HAIR_BEARD);
    if (age >= ad) p.flags |= PF_ADULT;
    if (sex == 0 && age >= ad + 2 && rng.chance(race == (int)Race::Gard ? .8f : .28f)) p.beard = (u8)(art::HAIR_BEARD + rng.below(4));
    rollTraits(i, mom, dad);
    pop++;
    if (city >= 0) joinCity(i, city);
    refreshHp(i, true);
    refreshLook(i);
    remember(i, Mem::Born, 10, city >= 0 ? (u32)nameC(city) : 0);
    if (dad >= 0 || mom >= 0) births++;
    return i;
}
int Sim::byUid(u32 uid) const {
    if (!uid) return -1;
    auto it = uidx_.find(uid);
    return it == uidx_.end() ? -1 : it->second;
}

void Sim::refreshHp(int i, bool heal) {
    Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    f32 h = (50.f + (f32)x.stat[S_VIT] * 5.f + (f32)x.stat[S_STR] * 1.5f) * mul(i, M_HP);
    if (!p.adult()) h *= .5f;
    if (p.nation >= 0) h *= .9f + .1f * N[(size_t)p.nation].fxOf(FX_HEALTH);
    if (x.title == (u8)Title::Hero) h *= 1.8f;
    if (p.flags & PF_GIFT)
        if (const Gift* g = gift(p.uid)) {
            if (on(*g, ST_BIG)) h *= 3.f;
            if (on(*g, ST_SMALL)) h *= .6f;
            if (g->powers >> 10 & 1) h *= 1.f + (f32)g->grow * .02f;
            for (int k = 0; k < g->split; k++) h *= .7f;
        }
    p.hpMax = (i16)clamp(h, 10.f, 30000.f);
    if (heal || p.hp > p.hpMax) p.hp = p.hpMax;
}

// 装いを、職と住む街の時代に合わせる
void Sim::refreshLook(int i) {
    Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    const int lv = p.city >= 0 ? C[(size_t)p.city].level : 1;
    const JobDef& j = JOB_DEF[p.job];
    const Job job = (Job)p.job;
    const u32 h = x.name >> 8;
    auto O = [&](Outfit o) { p.outfit = (u8)o; };
    auto H = [&](Hat o) { p.hat = (u8)o; };
    auto T = [&](Held o) { p.held = (u8)o; };
    p.hat = p.held = p.back = 255;
    auto dress = [&] {  // 神が授けた服・帽子・背中の物・武器は、いつもの身なりより先に見せる
        const Gift* g = p.flags & PF_GIFT ? gift(p.uid) : nullptr;
        if (!g) return;
        if (g->wear[0] != 255 && p.adult()) p.outfit = g->wear[0];
        if (g->wear[1] != 255) p.hat = g->wear[1];
        if (g->wear[2] != 255) p.back = g->wear[2];
        if (p.carry || (p.act >= (u8)Act::Farm && p.act <= (u8)Act::Study)) return;
        if (const Item* q = armOf(*g, -1))
            p.held = (u8)weaponLook(q->kind);
        else if (g->shield && p.held == 255)
            p.held = (u8)Held::Shield;
    };
    if (!p.adult()) {
        O(lv >= 7 ? Outfit::ChildB : Outfit::ChildA);
        dress();
        return;
    }
    if (x.title == (u8)Title::Ruler) {
        O(lv <= 2 ? Outfit::Chief : (lv <= 5 ? Outfit::King : (lv <= 8 ? Outfit::President : Outfit::Overseer)));
        H(lv <= 2 ? Hat::Feather : (lv <= 6 ? (p.sex ? Hat::Tiara : Hat::Crown) : (lv <= 8 ? Hat::Fedora : Hat::Circlet)));
        if (lv >= 3 && lv <= 6) p.back = (u8)art::Back::Cape;
        T(lv <= 6 ? Held::Staff : Held::Briefcase);
    } else if (job == Job::Soldier || job == Job::Guard || (p.flags & PF_MILITIA)) {
        const bool far = (x.name & 3) == 0;
        if (x.title == (u8)Title::General) {
            O(lv <= 2 ? Outfit::Chief : Outfit::General);
            H(lv <= 2 ? Hat::SkullHelm : (lv <= 5 ? Hat::PlumeHelm : (lv <= 8 ? Hat::Beret : Hat::ExoHelm)));
            T(lv <= 5 ? Held::Sword : (lv <= 8 ? Held::Rifle : Held::EnergyBlade));
            if (lv <= 6) p.back = (u8)art::Back::Cape;
        } else if (p.flags & PF_MILITIA) {
            O(Outfit::Militia);
            H(Hat::LeatherCap);
            T(x.name & 4 ? Held::Spear : Held::Club);
        } else if (job == Job::Guard && lv >= 3 && lv <= 8) {
            O(Outfit::Guard);
            H(lv <= 5 ? Hat::ChainCoif : (lv == 6 ? Hat::Tricorn : Hat::Cap));
            T(lv <= 5 ? Held::Halberd : Held::Rifle);
        } else if (lv <= 4) {
            O(far ? Outfit::Archer : (lv <= 2 ? Outfit::Militia : Outfit::Swordsman));
            H(far ? Hat::Hood : (lv <= 2 ? Hat::LeatherCap : Hat::ChainCoif));
            T(far ? Held::Bow : (x.name & 4 ? Held::Spear : (lv <= 2 ? Held::Club : Held::Sword)));
            if (far) p.back = (u8)art::Back::Quiver;
        } else if (lv == 5) {
            O(far ? Outfit::Musketeer : Outfit::Knight);
            H(far ? Hat::Tricorn : (x.name & 8 ? Hat::PlumeHelm : Hat::KnightHelm));
            T(far ? Held::Musket : (x.name & 4 ? Held::Halberd : Held::Sword));
        } else if (lv == 6) {
            O(Outfit::Musketeer);
            H(Hat::Tricorn);
            T(Held::Musket);
        } else if (lv <= 8) {
            O(Outfit::Soldier);
            H(Hat::ArmyHelm);
            T(Held::Rifle);
            p.back = (u8)art::Back::Backpack;
        } else {
            O(Outfit::Exo);
            H(Hat::ExoHelm);
            T(x.name & 4 ? Held::EnergyBlade : Held::LaserGun);
            if (lv >= 10 && (x.name & 8)) p.back = (u8)art::Back::Jetpack;
        }
    } else if (job == Job::None || job == Job::Gatherer || job == Job::Lumber || job == Job::Hunter || job == Job::Artist || job == Job::Clerk) {
        const bool a = h & 1, clerk = job == Job::Clerk;
        if (lv <= 2)
            O(a ? Outfit::Hide : Outfit::Grass);
        else if (lv <= 5)
            O(clerk ? Outfit::Noble : (p.sex ? Outfit::Dress : Outfit::Tunic));
        else if (lv <= 7)
            O(clerk ? Outfit::Suit : (a ? Outfit::Shirt : (p.sex ? Outfit::Dress : Outfit::Coat)));
        else if (lv == 8)
            O(clerk ? Outfit::Suit : (a ? Outfit::Casual : Outfit::Shirt));
        else
            O(a ? Outfit::Tech : Outfit::HoloRobe);
        if (p.job && j.hat >= 0 && lv <= 8)
            p.hat = (u8)j.hat;
        else if ((h & 14) == 2)
            H(lv <= 2 ? Hat::Feather
                      : (lv <= 5 ? (p.sex ? Hat::Bonnet : Hat::Cap)
                                 : (lv <= 7 ? (p.sex ? Hat::Beret : Hat::Bowler) : (lv == 8 ? Hat::Headphones : Hat::Visor))));
        else if ((h & 30) == 4 && lv >= 6 && lv <= 8)
            H(Hat::Glasses);
    } else {
        O(lv <= 1 ? Outfit::Hide
                  : (lv >= 10 && (j.cloth == Outfit::Smith || j.cloth == Outfit::Builder || j.cloth == Outfit::Scholar) ? Outfit::Tech : j.cloth));
        if (j.hat >= 0 && lv >= 2) p.hat = (u8)(job == Job::Scholar && lv <= 4 ? (i8)Hat::Hood : j.hat);
    }
    if (x.title == (u8)Title::Prophet) H(Hat::Halo);
    if (x.title == (u8)Title::Hero && p.back == 255) p.back = (u8)art::Back::Cape;
    if (p.act >= (u8)Act::Farm && p.act <= (u8)Act::Study && p.job && j.tool != Held::COUNT) T(j.tool);
    if (p.carry) {
        p.held = 255;
        p.back = (u8)(lv >= 7 ? art::Back::Backpack : art::Back::Bundle);
    }
    dress();
}

// ------------------------------------------------------------ 名前と一生
std::string Sim::nameOf(int i) const {
    if (!nick.empty())
        if (auto it = nick.find(P[(size_t)i].uid); it != nick.end()) return it->second;
    return personName(P[(size_t)i].race, P[(size_t)i].sex, X[(size_t)i].name);
}
std::string Sim::fullName(int i) const {
    const PersonX& x = X[(size_t)i];
    std::string n = nameOf(i);
    if (x.epi) n = "「" + epithet(x.name, x.epi - 1) + "」" + n;
    return n + "・" + familyName(P[(size_t)i].race, x.fam);
}
std::string Sim::titleOf(int i) const {
    const Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    if (!p.adult()) return x.title == (u8)Title::Heir ? "跡つぎの子" : "子ども";
    switch ((Title)x.title) {
        case Title::Ruler: return p.nation >= 0 ? N[(size_t)p.nation].name + "の" + GOV_DEF[(int)N[(size_t)p.nation].gov].ruler : "元首";
        case Title::Mayor:
            return p.city >= 0
                ? C[(size_t)p.city].name + (C[(size_t)p.city].size >= 3 ? "の市長" : (C[(size_t)p.city].size == 2 ? "の町長" : "の村長"))
                : "村長";
        case Title::Heir: return "後継者";
        case Title::General: return "将軍";
        case Title::Hero: return "英雄";
        case Title::Prophet: return "預言者";
        default: break;
    }
    return p.job ? JOB_DEF[p.job].name : (p.flags & PF_OLD ? "隠居" : "仕事を探している");
}
f32 Sim::adultAge(const Person& p) const {
    static const f32 K[3] = {1.3f, 1.f, .7f};
    return (f32)raceDef(p.race).adult * K[clamp(rule(RU_GROW, p.nation, p.race), 0, 2)];
}
f32 Sim::lifespan(int i) const {
    const Person& p = P[(size_t)i];
    const u32 n = X[(size_t)i].name;
    f32 l = raceDef(p.race).life * (.76f + .24f * (h01(hash32(n ^ 77)) + h01(hash32(n ^ 1077)))) * mul(i, M_LIFE);
    if (p.nation >= 0) {
        const Nation& q = N[(size_t)p.nation];
        l *= 1.f + tmin(.18f, q.fx[FX_HEALTH] * .05f) + tmin(.35f, q.wfx[WX_LIFE] * .06f);
    }
    return rule(RU_AGING, p.nation, p.race) == 1 ? l * 2 : l;
}
void Sim::remember(int i, Mem m, int emo, u32 who) {
    PersonX& x = X[(size_t)i];
    for (int k = MEMS - 1; k > 0; k--) x.mem[k] = x.mem[k - 1];
    x.mem[0] = {(u8)m, (i8)clamp(emo, -127, 127), month(), who};
    P[(size_t)i].mood = (u8)clamp(P[(size_t)i].mood + emo / 2, 0, 255);
}

// ------------------------------------------------------------ 所属
void Sim::dropHome(int i) {
    Person& p = P[(size_t)i];
    if (p.home >= 0) {
        Building& b = B[(size_t)p.home];
        if (b.folk) b.folk--;
        p.home = -1;
    }
}
void Sim::dropWork(int i) {
    Person& p = P[(size_t)i];
    if (p.work >= 0) {
        Building& b = B[(size_t)p.work];
        if (b.staff) b.staff--;
        p.work = -1;
    }
    p.job = 0;
}
void Sim::moveIn(int i, int b) {
    dropHome(i);
    Person& p = P[(size_t)i];
    Building& h = B[(size_t)b];
    p.home = b;
    h.folk++;
    u32 f = X[(size_t)i].fam;
    for (u32 q : h.fam)
        if (q == f) return;
    for (int k = 4; k > 0; k--) h.fam[k] = h.fam[k - 1];  // 最近住んだ 5 家族を覚えておく
    h.fam[0] = f;
}
void Sim::joinCity(int i, int c) {
    Person& p = P[(size_t)i];
    if (p.city == c) return;
    leaveCity(i);
    City& t = C[(size_t)c];
    PersonX& x = X[(size_t)i];
    p.city = c;
    p.nation = t.nation;
    p.goal = -1;
    t.folk.push_back(i);
    t.pop++;
    if (x.culture < 0) x.culture = t.culture;
    if (x.religion < 0 && rng.chance(.5f)) x.religion = t.religion;
    if (p.at >= 0 && B[(size_t)p.at].city != c) {
        if (t.hall >= 0)
            goIn(i, t.hall);
        else {
            goOut(i, {(f32)t.cx + .5f, (f32)t.cy + .5f});
            p.last = 0;
            goHome(i);
        }
    }  // 前の街の建物に残らない
}
void Sim::leaveCity(int i) {
    Person& p = P[(size_t)i];
    dropHome(i);
    dropWork(i);
    if (p.city >= 0) {
        City& c = C[(size_t)p.city];
        for (size_t k = 0; k < c.folk.size(); k++)
            if (c.folk[k] == i) {
                c.folk[k] = c.folk.back();
                c.folk.pop_back();
                c.pop--;
                break;
            }
    }
    if (p.army >= 0) {
        std::erase(armies[(size_t)p.army].men, i);
        p.army = -1;
    }
    p.city = -1;
}

// ------------------------------------------------------------ 別れ
void Sim::bury(int i, int cause) {
    const Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    int fame = x.title == (u8)Title::Ruler ? 6
                                           : (x.title == (u8)Title::Hero || x.title == (u8)Title::Prophet
                                                     ? 5
                                                     : (x.title ? 3 : (p.flags & PF_FAV ? 7 : (x.renown > 60 ? 2 : (x.renown > 20 ? 1 : 0)))));
    log.bury({p.uid, x.father, x.mother, x.spouse, x.name, x.fam, p.born, (u16)clamp(month() - p.born, 0, 65535),
        graveBits(p.race, p.sex, cause, p.job, fame)});
}
void Sim::kill(int i, int cause, int byNation, int byPerson) {
    Person& p = P[(size_t)i];
    if (!p.alive()) return;
    if (cause != CA_VANISH && power(p, 12)) {
        gift(p.uid)->powers &= ~(1u << 12);
        refreshGift(p.uid);
        p.hp = p.hpMax;
        p.hunger = 0;
        emit(Ev::Heal, p.inside() ? B[(size_t)p.at].door() : p.pos, 1, 1.5f);
        return;
    }  // 生き物の力「一度だけよみがえる」
    if ((p.flags & PF_GIFT) && cause != CA_VANISH && cause != CA_OLD && cause != CA_SICK && cause != CA_HUNGER && splitPerson(i))
        return;  // 「分かれる」
    PersonX& x = X[(size_t)i];
    const int city = p.city, nation = p.nation;
    const vec2 at = p.inside() ? B[(size_t)p.at].door() : p.pos;
    const bool grown = p.adult();
    const i32 who = nameP(i);
    if (x.title == (u8)Title::Ruler && nation >= 0)
        note(LK_RULER_DEAD, 3, at, nation, -1, city, i, -1, cause);
    else if (x.title == (u8)Title::Hero)
        note(LK_HERO_DEAD, 3, at, nation, -1, city, i, -1, cause);
    bury(i, cause);
    if (int s = byUid(x.spouse); s >= 0) remember(s, Mem::LostSpouse, -90, (u32)who);
    for (u32 q : {x.mother, x.father})
        if (int k = byUid(q); k >= 0) remember(k, Mem::LostChild, -110, (u32)who);
    if (int f = byUid(x.buddy); f >= 0 && X[(size_t)f].buddy == p.uid) {
        remember(f, Mem::LostFriend, -45, (u32)who);
        X[(size_t)f].buddy = 0;
    }
    if (p.home >= 0 && x.kids && city >= 0)
        for (int j : C[(size_t)city].folk)
            if (P[(size_t)j].home == p.home && (X[(size_t)j].mother == p.uid || X[(size_t)j].father == p.uid)) {
                remember(j, Mem::LostParent, -80, (u32)who);
                X[(size_t)j].money += x.money / tmax<int>(1, x.kids);
            }
    if (byPerson >= 0 && P[(size_t)byPerson].alive()) {
        PersonX& k = X[(size_t)byPerson];
        if (k.kills < 60000) k.kills++;
        k.renown = (u16)tmin(60000, k.renown + 3);
        k.skill[K_FIGHT] = (u8)tmin(100, k.skill[K_FIGHT] + 1);
        if (k.kills == (rule(RU_HERO) == 1 ? 5 : 12) && rule(RU_HERO) != 2) crownHero(byPerson);
        if (rule(RU_LOOT) == 0 && itemPower(E_WEAPON, x.gear[0]) > itemPower(E_WEAPON, k.gear[0])) k.gear[0] = x.gear[0];
    }
    if (byNation >= 0 && nation >= 0 && atWar(byNation, nation))
        if (int q = warOf(byNation, nation); q >= 0) {
            War& v = wars[(size_t)q];
            bool a = std::find(v.a.begin(), v.a.end(), nation) != v.a.end();
            (a ? v.deadA : v.deadB)++;
        }
    Gift left;
    if (p.flags & PF_GIFT)
        if (const Gift* g = gift(p.uid)) left = *g;
    leaveCity(i);
    uidx_.erase(p.uid);
    gifts.erase(p.uid);
    p.flags = 0;
    p.at = -1;
    pop--;
    deaths++;
    dead_.push_back(i);
    if (left.armed()) dropArms(at, left, city);
    if (cause != CA_OLD || (hash32(p.uid) & 3) == 0) emit(Ev::Death, at, .4f, 1, nation >= 0 ? N[(size_t)nation].col0 : 0x888888);
    if (city >= 0 && grown && rng.chance(.06f)) {  // 墓は街のはずれに少しだけ増える
        const City& c = C[(size_t)city];
        for (int k = 0; k < 12; k++) {
            int gx = c.cx + rng.irange(-26, 26), gy = c.cy + rng.irange(-26, 26);
            if (!w.in(gx, gy)) continue;
            size_t t = (size_t)w.at(gx, gy);
            if (cityAt(gx, gy) == city && w.land((int)t) && !w.water((int)t) && !w.occ[t] && !w.obj[t] && !w.flags[t]) {
                w.obj[t] = objProp(Prop::Grave);
                w.mark(gx, gy, 2);
                break;
            }
        }
    }
}
void Sim::damage(int i, f32 d, int cause, int byNation, int byPerson) {
    Person& p = P[(size_t)i];
    if (!p.alive()) return;
    if (p.flags & PF_GIFT)
        if (const Gift* g = gift(p.uid)) {
            if (on(*g, ST_GUARD)) return;
            if (g->shield) d *= .5f;
            if (g->powers >> 13 & 1) d *= .4f;
        }  // 無敵, 盾, 硬い殻
    d /= mul(i, M_TOUGH);
    p.hp = (i16)(p.hp - (int)tmax(1.f, d));
    if (d > 4) emit(Ev::Hit, p.pos, .7f);
    if (p.hp <= 0) {
        const int bed = p.city < 0 ? -1 : (p.home >= 0 && B[(size_t)p.home].done && !B[(size_t)p.home].burning ? p.home : C[(size_t)p.city].hall);
        if ((cause != CA_WAR && cause != CA_BEAST) || bed < 0 || p.at >= 0 || rule(RU_HEAL, p.nation, p.race) == 2
            || !rng.chance((cause == CA_WAR ? .55f : .35f) + .03f * (f32)(C[(size_t)P[(size_t)i].city].level - 1))) {
            kill(i, cause, byNation, byPerson);
            return;
        }
        // 倒れたが、仲間に運ばれて家で手当てを受ける
        p.hp = (i16)tmax(1, p.hpMax / 12);
        if (p.army >= 0) {
            std::erase(armies[(size_t)p.army].men, i);
            p.army = -1;
        }
        if (X[(size_t)i].title == (u8)Title::General) X[(size_t)i].title = 0;
        remember(i, Mem::Wounded, -35, byNation >= 0 ? (u32)nameN(byNation) : 0u);
        goIn(i, bed);
        refreshLook(i);
        return;
    }
    if (byPerson >= 0 && p.act != (u8)Act::Fight && p.act != (u8)Act::Flee && P[(size_t)byPerson].alive()) {
        const bool brave = p.adult() && (p.job == (u8)Job::Soldier || p.job == (u8)Job::Guard || (p.flags & PF_MILITIA) || axisOf(i, X_AGGR) > 30);
        stop(p);
        p.tk = 0;
        p.target = byPerson;
        p.act = (u8)(brave ? Act::Fight : Act::Flee);
        p.phase = 0;
        p.timer = brave ? 200 : 1;
        X[(size_t)i].why = brave ? W_BRAVE : W_DANGER;
    }
}
void Sim::infect(int i, int months) {
    Person& p = P[(size_t)i];
    if (!p.alive() || (p.flags & PF_SICK) || p.race == (u8)Race::Automa || rule(RU_SICK, p.nation, p.race) == 2) return;
    if (X[(size_t)i].sick && !rng.chance(.04f)) return;                                            // 一度治ると、しばらくはかからない
    if (p.nation >= 0 && rng.chance(tmin(.85f, N[(size_t)p.nation].fx[FX_HEALTH] * .3f))) return;  // 医療が進むと、かかりにくい
    p.flags |= PF_SICK;
    X[(size_t)i].sick = (u8)clamp(months, 1, 60);
    remember(i, Mem::Sick, -30);
}
void Sim::crownHero(int i) {
    PersonX& x = X[(size_t)i];
    if (x.title == (u8)Title::Hero) return;
    x.renown = (u16)tmin(60000, x.renown + 100);
    if (!x.title || x.title == (u8)Title::General) x.title = (u8)Title::Hero;
    if (!x.epi) x.epi = 1;
    refreshHp(i, true);
    refreshLook(i);
    remember(i, Mem::Hero, 80);
    emit(Ev::Level, P[(size_t)i].pos, .5f, 1.5f, 0xffd860);
    note(LK_HERO, 3, P[(size_t)i].pos, P[(size_t)i].nation, -1, P[(size_t)i].city, i);
}

// ------------------------------------------------------------ 月ごとの暮らし
f32 Sim::workOf(int i, Job j) const {  // その仕事をどれだけこなせるか (1 = ふつうの大人)
    const Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    const JobDef& d = JOB_DEF[(int)j];
    if (!p.adult()) return 0;
    static const Mod M[JOBS] = {M_WORK, M_FOOD, M_FARM, M_FISH, M_HUNT, M_WORK, M_MINE, M_BUILD, M_CRAFT, M_CRAFT, M_TRADE, M_LORE, M_FAITH, M_MEDIC,
        M_CRAFT, M_WORK, M_CRAFT, M_GUARD, M_ATK};
    f32 k = (.66f + .010f * (f32)x.skill[d.skill]) * (.80f + .02f * (f32)x.stat[d.stat]) * (1.f + (f32)axisOf(i, X_DILI) * .0018f) * mul(i, M_WORK);
    if (M[(int)j] != M_WORK && M[(int)j] != M_FOOD) k *= mul(i, M[(int)j]);
    if (p.flags & PF_SICK) k *= .35f;
    if (p.flags & PF_OLD) k *= .75f;
    if (p.hunger >= 3) k *= .6f;
    return k * (.82f + .0011f * (f32)p.mood);
}
void Sim::growSkill(int i, int s, f32 k) {
    u8& v = X[(size_t)i].skill[s];
    if (v < 100 && rng.chance(k * .24f * mul(i, M_LEARN) * (.6f + .04f * (f32)X[(size_t)i].stat[S_INT]) * (1.f - (f32)v / 112.f)))
        if (++v == 95) addTrait(i, 140);
}  // 名匠

void Sim::personMonth(int i) {
    Person& p = P[(size_t)i];
    if (!p.alive()) return;
    PersonX& x = X[(size_t)i];
    const f32 age = ageY(p);
    if (!p.adult() && age >= adultAge(p)) ageUp(i);
    if (p.race != (u8)Race::Automa && rule(RU_AGING, p.nation, p.race) != 2) {
        f32 l = lifespan(i);
        if (age > l && (age < l + 1.5f || rng.chance(.03f))) {
            kill(i, CA_OLD);
            return;
        }  // 途中で「あり」に戻しても、数年に分かれる
        if (!(p.flags & PF_OLD) && age > l * .82f) {
            p.flags |= PF_OLD;
            if (p.job && p.job != (u8)Job::Scholar && p.job != (u8)Job::Priest && x.title != (u8)Title::Ruler) dropWork(i);
        }
    }
    feed(i);
    if (!p.alive()) return;
    healthOf(i);
    if (!p.alive()) return;
    moodOf(i);
    if (p.army >= 0) {
        growSkill(i, K_FIGHT, 1.2f);
        return;
    }
    family(i);
    if (p.adult() && p.job) {
        growSkill(i, JOB_DEF[p.job].skill, 1.f);
        int base = 2 + (p.city >= 0 ? C[(size_t)p.city].level : 1);
        x.money = clamp(x.money + (i32)((f32)base * (.4f + workOf(i, (Job)p.job))) - base, -50, 2000000);
    } else if (!p.adult() && age > 5 && p.city >= 0)
        growSkill(i, (int)(x.name >> 5) % SKILLS, .3f + C[(size_t)p.city].svc[SV_LEARN]);
    if (p.adult() && (!(p.flags & PF_OUT) || p.city < 0)) moveCity(i);  // 街のない人は、外にいても行き先をさがす
    planOuting(i);
}

void Sim::ageUp(int i) {
    Person& p = P[(size_t)i];
    PersonX& x = X[(size_t)i];
    p.flags |= PF_ADULT;
    if (p.sex == 0 && rng.chance(p.race == (u8)Race::Gard ? .8f : .28f)) p.beard = (u8)(art::HAIR_BEARD + rng.below(4));
    refreshHp(i, true);
    if (rule(RU_JOB, p.nation, p.race) == 1)
        for (u32 q : {x.father, x.mother})
            if (int k = byUid(q); k >= 0 && P[(size_t)k].job) {
                x.skill[JOB_DEF[P[(size_t)k].job].skill] = (u8)tmin(100, x.skill[JOB_DEF[P[(size_t)k].job].skill] + 15);
                break;
            }
    refreshLook(i);
}

void Sim::feed(int i) {  // 街の倉庫から食べる。届かない月が続くと弱っていく
    Person& p = P[(size_t)i];
    if (p.race == (u8)Race::Automa || rule(RU_HUNGER, p.nation, p.race) == 2) {
        p.hunger = 0;
        return;
    }
    bool ate;
    if (p.city >= 0) {
        f32 k = C[(size_t)p.city].fed;
        if (!p.adult()) k = tmin(1.f, k * 1.4f);
        ate = k >= 1 || rng.chance(k);
    } else
        ate = rng.chance(.55f);  // 旅の途中は野で探す
    if (ate) {
        if (p.hunger == 3 && p.adult() && rng.chance(.35f)) addTrait(i, 131);
        if (p.hunger) p.hunger--;
        return;
    }  // 飢えを知る
    if (p.hunger < 60) p.hunger++;
    if (p.hunger == 3) remember(i, Mem::Starved, -30);
    if (p.hunger < 3) return;
    if (rule(RU_HUNGER, p.nation, p.race) == 1) {
        p.hunger = tmin<u8>(p.hunger, 11);
        return;
    }
    if (p.hunger >= 12)
        kill(i, CA_HUNGER);
    else
        p.hp = (i16)tmax(1, p.hp - p.hpMax / 14);
}

void Sim::healthOf(int i) {
    Person& p = P[(size_t)i];
    PersonX& x = X[(size_t)i];
    const City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
    const f32 care = c ? c->svc[SV_HEALTH] : 0;
    const int hr = rule(RU_HEAL, p.nation, p.race);
    if (p.hp < p.hpMax && p.hunger < 3 && hr != 2 && !(hr == 1 && care <= 0))
        p.hp = (i16)tmin<int>(p.hpMax, p.hp + (int)((f32)p.hpMax * (.18f + .2f * care) * mul(i, M_HEALR)));
    if (!(p.flags & PF_SICK)) {
        if (x.sick) x.sick--;
        return;
    }
    if (c && rule(RU_SICK, p.nation, p.race) == 0) {  // 近くで暮らす人にうつる
        f32 k = (1.f - .5f * care) * (.7f + .3f * tmin(2.f, c->crowd));
        for (int g = 0; g < 2; g++)
            if (rng.chance(k * .26f) && !c->folk.empty()) infect(c->folk[rng.below((u32)c->folk.size())], rng.irange(3, 7));
    }
    f32 lv = p.nation >= 0 ? N[(size_t)p.nation].fx[FX_HEALTH] : 0.f,
        risk = .020f * (1.f - .7f * care) / (1.f + lv * 1.5f) / mul(i, M_TOUGH) * (p.flags & PF_OLD ? 2.5f : 1.f);
    if (rng.chance(risk)) {
        kill(i, CA_SICK);
        return;
    }
    if (x.sick <= 1 || rng.chance(care * .25f)) {
        x.sick = (u8)rng.irange(120, 250);
        p.flags &= (u16)~PF_SICK;
        remember(i, Mem::Cured, 24);
    } else
        x.sick--;
}

void Sim::moodOf(int i) {
    Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    const City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
    const bool wed = byUid(x.spouse) >= 0;
    auto to = [&](u8& v, f32 goal) { v = (u8)clamp((int)((f32)v * .82f + clamp(goal, 0.f, 255.f) * .18f + .5f), 0, 255); };
    to(p.social,
        90.f + (wed ? 70.f : 0.f) + (x.buddy ? 35.f : 0.f) + (c ? 45.f * tmin(1.f, (f32)c->pop / 60.f) : 0.f) - (f32)axisOf(i, X_SOCI) * .4f);
    to(p.fun, 80.f + (c ? 130.f * c->svc[SV_FUN] : 0.f));
    to(p.faith, 70.f + (c ? 130.f * c->svc[SV_FAITH] : 0.f) * mul(i, M_FAITH));
    f32 m = 96.f + (f32)add(i, M_MOOD) * 3.f + (f32)p.social * .10f + (f32)p.fun * .16f + (x.religion >= 0 ? (f32)p.faith * .07f : 8.f)
        - (f32)tmin<int>(p.hunger, 10) * 14.f - (p.flags & PF_SICK ? 26.f : 0.f);
    if (c) {
        m += p.home >= 0 ? 4.f + (f32)B[(size_t)p.home].lv() * 1.6f - (B[(size_t)p.home].folk > B[(size_t)p.home].cap ? 10.f : 0.f) : -34.f;
        m += (c->eat < 1 ? -14.f : 0.f) + (c->siegeBy >= 0 ? -30.f : 0.f) + c->svc[SV_SHOP] * 8.f + c->svc[SV_SAFE] * 6.f
            - (3.f - c->flowOk[0] - c->flowOk[1] - c->flowOk[2]) * 24.f;
        if (p.adult() && !p.job && !(p.flags & PF_OLD)) m -= 12.f;
    } else
        m -= 30.f;
    if (p.nation >= 0) {
        const Nation& n = N[(size_t)p.nation];
        m += tmin(20.f, n.fx[FX_JOY] * 14.f) + tmin(20.f, n.wfx[WX_JOY] * 3.f) - (n.tax - .2f) * 90.f - n.tired * .3f
            + (GOV_DEF[(int)n.gov].joy - 1.f) * 60.f;
    }
    m += AGE_DEF[(int)age].joy * 1.5f;
    if (p.flags & PF_GIFT) {
        if (status(p, ST_CHEER)) m += 45.f;
        if (status(p, ST_FEAR)) m -= 25.f;
    }
    if (rule(RU_WEALTH) != 2) m += clamp((f32)x.money * .01f, -8.f, 12.f);
    for (int k = 0; k < 3; k++)
        if (month() - x.mem[k].month <= 30) m += (f32)x.mem[k].emo * .3f;
    p.mood = (u8)clamp((int)((f32)p.mood * .75f + clamp(m, 0.f, 255.f) * .25f + .5f), 0, 255);
}

// ------------------------------------------------------------ 家族
bool Sim::related(int a, int b) const {
    const PersonX &x = X[(size_t)a], &y = X[(size_t)b];
    const u32 ua = P[(size_t)a].uid, ub = P[(size_t)b].uid;
    return x.mother == ub || x.father == ub || y.mother == ua || y.father == ua || (x.mother && x.mother == y.mother)
        || (x.father && x.father == y.father);
}
int Sim::pickSpouse(int i) {
    const Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    const City& c = C[(size_t)p.city];
    const f32 age = ageY(p) / raceDef(p.race).life;
    int best = -1;
    f32 bs = 0;
    for (int k = 0; k < 10; k++) {
        int j = c.folk[rng.below((u32)c.folk.size())];
        const Person& q = P[(size_t)j];
        const PersonX& y = X[(size_t)j];
        f32 aj = ageY(q) / raceDef(q.race).life;
        if (j == i || q.sex == p.sex || !q.adult() || q.army >= 0 || std::fabs(aj - age) > .17f || aj > .62f || byUid(y.spouse) >= 0 || related(i, j))
            continue;
        f32 s = 12.f + (f32)y.stat[S_CHA] - std::fabs((f32)(axisOf(j, X_SOCI) - axisOf(i, X_SOCI))) * .05f
            - std::fabs((f32)(axisOf(j, X_CURI) - axisOf(i, X_CURI))) * .04f + (x.buddy == q.uid ? 14.f : 0.f) - (q.race != p.race ? 9.f : 0.f);
        if (s > bs) {
            bs = s;
            best = j;
        }
    }
    return best;
}
void Sim::marry(int a, int b) {
    PersonX &x = X[(size_t)a], &y = X[(size_t)b];
    const u32 ua = P[(size_t)a].uid, ub = P[(size_t)b].uid;
    x.spouse = ub;
    y.spouse = ua;
    x.wed = y.wed = month();
    remember(a, Mem::Married, 70, (u32)nameP(b));
    remember(b, Mem::Married, 70, (u32)nameP(a));
    auto room = [&](int i) {
        int h = P[(size_t)i].home;
        return h >= 0 && B[(size_t)h].folk < B[(size_t)h].cap ? B[(size_t)h].cap - B[(size_t)h].folk : -1;
    };  // 空きのある方の家で暮らす
    int ra = room(a), rb = room(b);
    if (ra >= rb && ra >= 0)
        moveIn(b, P[(size_t)a].home);
    else if (rb >= 0)
        moveIn(a, P[(size_t)b].home);
    if (x.title == (u8)Title::Ruler || y.title == (u8)Title::Ruler) {
        int r = x.title == (u8)Title::Ruler ? a : b;
        note(LK_ROYAL_WED, 2, P[(size_t)r].pos, P[(size_t)r].nation, -1, P[(size_t)r].city, r, r == a ? b : a);
    }
    if (!P[(size_t)a].inside()) emit(Ev::Heart, P[(size_t)a].pos, 1.f, 1);
}
void Sim::family(int i) {
    Person& p = P[(size_t)i];
    PersonX& x = X[(size_t)i];
    if (!p.adult() || p.city < 0 || p.race == (u8)Race::Automa) return;
    const RaceDef& rd = raceDef(p.race);
    const City& c = C[(size_t)p.city];
    const f32 a = ageY(p), ad = adultAge(p), end = ad + (rd.life - ad) * .5f;
    const int s = byUid(x.spouse);
    if (s < 0) {
        if (a > ad + 1 && a < end + 10 && c.folk.size() > 1 && rng.chance(.085f)) {
            int j = pickSpouse(i);
            if (j >= 0) marry(i, j);
        }
        return;
    }
    if (p.sex != 1 || a > end || P[(size_t)s].army >= 0 || month() - x.lastKid < 15 || p.hunger >= 3 || rule(RU_BIRTH, p.nation, p.race) == 1)
        return;  // 母親の番だけで決める
    const int hb = rule(RU_HOMEBIRTH, p.nation, p.race);
    if (hb == 2 || (hb == 1 && (p.home < 0 || B[(size_t)p.home].folk >= B[(size_t)p.home].cap))) return;
    static const f32 URBAN[MAX_LEVEL + 1] = {1, 1, 1, 1, 1, 1, 1.05f, .92f, .78f, .70f, .66f, .64f, .62f};
    f32 r = .0240f * rd.fert * AGE_DEF[(int)age].birth * URBAN[c.level] * (x.kids >= 6 ? .4f : 1.f)
        * (c.fed < .95f ? .3f : clamp(.65f + .3f * c.foodMonths, .65f, 1.f)) * (c.eat < 1 ? .5f : 1.f);
    if (c.pop > c.beds) r *= .6f;
    if (c.pop < 60) r *= 1.35f;                                                            // 小さな村は子どもを大切にする
    if (c.peak > c.pop) r *= 1.f + .5f * clamp(.9f - (f32)c.pop / (f32)c.peak, 0.f, .6f);  // 災いや戦争のあとは、子どもが増える
    r *= clamp((1.f - (f32)pop / (f32)popCap) * 5.f, 0.f, 1.f);  // 上限の 8 割をこえたら、世界じゅう同じ割合でゆるやかに
    if (rng.chance(r)) birth(i, s);
}
void Sim::birth(int mom, int dad) {
    Person& m = P[(size_t)mom];
    const vec2 at = m.home >= 0 ? B[(size_t)m.home].door() : m.pos;
    int k = spawnPerson(at, P[(size_t)(rng.chance(.5f) ? mom : dad)].race, (int)rng.below(2), 0, m.city, mom, dad);
    if (k < 0) return;
    PersonX &x = X[(size_t)mom], &y = X[(size_t)dad];
    x.kids++;
    y.kids++;
    x.lastKid = y.lastKid = month();
    const u32 who = (u32)nameP(k);
    remember(mom, Mem::Child, 60, who);
    remember(dad, Mem::Child, 60, who);
    if (m.home >= 0) {
        moveIn(k, m.home);
        goIn(k, m.home);
    } else if (m.at >= 0)
        goIn(k, m.at);
    else
        goOut(k, m.pos);
    emit(Ev::Birth, at, .8f);
    if (m.city >= 0 && month() - C[(size_t)m.city].seen <= 1 && rule(RU_NOTICE) == 0 && rng.chance(.08f)) {
        addTrait(k, 124);
        remember(mom, Mem::Miracle, 60);
    }  // 神の力を見た直後に生まれた「奇跡の子」
    if (rule(RU_GIFTHEIR) == 0) {  // 授かった能力の一部が、子に伝わる
        Gift g;
        for (int q : {mom, dad})
            if (const Gift* o = gift(P[(size_t)q].uid)) {
                for (int b = 0; b < CREATURE_POWERS; b++)
                    if ((o->powers >> b & 1) && rng.chance(.25f)) g.powers |= 1u << b;
                for (u8 t : o->traits)
                    if (rng.chance(.25f) && std::find(g.traits.begin(), g.traits.end(), t) == g.traits.end()) g.traits.push_back(t);
            }
        if (!g.empty()) {
            const u32 uid = P[(size_t)k].uid;
            gifts[uid] = g;
            refreshGift(uid);
        }
    }
    if (x.title == (u8)Title::Ruler || y.title == (u8)Title::Ruler) {
        note(LK_ROYAL_BIRTH, 2, at, m.nation, -1, m.city, x.title == (u8)Title::Ruler ? mom : dad, k);
        if (m.nation >= 0) {
            Nation& n = N[(size_t)m.nation];
            if (!valid(n.heir) && GOV_DEF[(int)n.gov].tax >= 1.f) {
                n.heir = ref(k);
                X[(size_t)k].title = (u8)Title::Heir;
            }
        }
    }
}

// ------------------------------------------------------------ 引っ越し
void Sim::moveCity(int i) {
    Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    if (x.title && x.title != (u8)Title::Hero) return;
    const City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
    const int mv = rule(RU_MOVE, p.nation, p.race);
    if (mv == 2 && c) return;
    f32 push = !c ? 1.f
                  : .0012f + (p.home < 0 ? .02f : 0.f) + (!p.job && !(p.flags & PF_OLD) ? .012f : 0.f) + (p.hunger >= 2 ? .06f : 0.f)
            + (p.mood < 60 ? .012f : 0.f) + (c->level >= 7 ? .0015f : 0.f);
    push *= 1.f + (f32)axisOf(i, X_CURI) * .006f;
    if (!rng.chance(push)) return;
    int best = -1;
    f32 bs = c ? 6.f + (f32)c->level * 3.f + (f32)c->size * 4.f + (c->beds > c->pop ? 6.f : 0.f) + c->joy * .1f - (p.hunger >= 2 ? 30.f : 0.f)
            - (p.home < 0 ? 10.f : 0.f)
               : -1e9f;
    for (int g = 0; g < 8; g++) {
        int k = (int)rng.below((u32)C.size());
        const City& t = C[(size_t)k];
        if (!t.alive || k == p.city || atWar(t.nation, p.nation) || (mv == 1 && t.nation != p.nation && c)) continue;
        f32 d = std::sqrt(dist2(p.pos, {(f32)t.cx, (f32)t.cy})),
            s = (f32)t.level * 3.f + (f32)t.size * 4.f + (t.beds > t.pop + 2 ? 10.f : -12.f) + (t.jobless * 12 < t.pop ? 5.f : -5.f) + t.joy * .1f
            + tmin(6.f, t.foodMonths) - d * .07f + (t.nation == p.nation ? 8.f : R(tmax(0, t.nation), tmax(0, (int)p.nation)).op * .05f)
            + (t.race == p.race ? 6.f : -4.f);
        if (s > bs + 4 && sameLand(p.pos, {(f32)t.cx + .5f, (f32)t.oy - .5f})) {
            bs = s;
            best = k;
        }
    }
    if (best < 0) return;
    p.goal = best;
    X[(size_t)i].why = c ? (p.home < 0 ? W_NOHOME : (p.job ? W_CITY : W_JOBLESS)) : W_NOHOME;
}

// ------------------------------------------------------------ 説明文
std::string Sim::memText(int i, int k) const {
    const MemItem& m = X[(size_t)i].mem[k];
    const std::string n = log.nameOf((i32)m.who), w0 = n.empty() ? "大切な人" : n;
    switch ((Mem)m.kind) {
        case Mem::Born: return n.empty() ? "この世に生まれた" : n + "で生まれた";
        case Mem::Married: return w0 + "と結ばれた";
        case Mem::Child: return n + "が生まれた";
        case Mem::LostSpouse: return "伴侶の" + w0 + "と別れた";
        case Mem::LostChild: return "子の" + w0 + "と別れた";
        case Mem::LostParent: return "親の" + w0 + "と別れた";
        case Mem::LostFriend: return "親友の" + w0 + "と別れた";
        case Mem::Battle: return n + "との戦いに出た";
        case Mem::Won: return n + "との戦いに勝った";
        case Mem::Wounded: return "深い傷を負った";
        case Mem::Starved: return "食べ物がなく、苦しい日が続いた";
        case Mem::Moved: return n + "へ引っ越した";
        case Mem::Hired: return "新しい仕事についた";
        case Mem::Crowned: return n + "を任された";
        case Mem::Miracle: return "神のめぐみを見た";
        case Mem::Wrath: return "神の怒りを見た";
        case Mem::Friend: return w0 + "と親友になった";
        case Mem::Foe: return w0 + "を許せなくなった";
        case Mem::Learned: return "学びが実を結んだ";
        case Mem::Invented: return "大きな発明をした";
        case Mem::Conquered: return "街が" + n + "のものになった";
        case Mem::Founded: return n + "を開いた";
        case Mem::Sick: return "病にかかった";
        case Mem::Cured: return "病が治った";
        case Mem::Feast: return "祭りを楽しんだ";
        case Mem::Betrayed: return w0 + "に裏切られた";
        case Mem::Homeless: return "家を失った";
        case Mem::Slew: return "強い敵をしずめた";
        case Mem::Hero: return "英雄と呼ばれるようになった";
        case Mem::Gift: return "神から力を授かった";
        case Mem::Warp: return "時をこえた";
        case Mem::PlotWon: return "「" + plotDef((int)m.who).name + "」をやりとげた";
        case Mem::PlotLost: return "「" + plotDef((int)m.who).name + "」は実を結ばなかった";
        case Mem::Caught: return "「" + plotDef((int)m.who).name + "」が見つかり、とがめを受けた";
        default: return "";
    }
}
std::string Sim::thought(int i) const {
    const Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    const City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
    if (p.act == (u8)Act::March) {
        const Army* a = p.army >= 0 ? &armies[(size_t)p.army] : nullptr;
        return a && a->target >= 0 ? C[(size_t)a->target].name + "をめざして進む。"
                + (axisOf(i, X_AGGR) < -30 ? "本当は帰りたい…" : (axisOf(i, X_AGGR) > 30 ? "早く戦いたい" : "必ず生きて帰る"))
                                   : "隊列を整えて、命令を待っている";
    }
    if (p.inside() && x.why != W_NOHOME) {
        if (p.hunger >= 3) return "お腹がすいて力が出ない…";
        if (p.flags & PF_SICK) return "体がだるい。早く治ってほしい";
        if (p.mood < 70) return "このごろ、いいことがない";
        if (p.at == p.work && p.job) return std::string(JOB_DEF[p.job].name) + "の仕事に打ちこんでいる";
        if (!p.adult()) return "大きくなったら何になろうかな";
        return p.mood > 170 ? "おだやかで、いい暮らしだ" : "家でゆっくりしている";
    }
    switch (x.why) {
        case W_HUNGRY:
        case W_STARVE: return "食べ物を探さないと";
        case W_TIRED: return "少し休みたい";
        case W_NIGHT: return "もう暗い。家に帰ろう";
        case W_DUTY: return "今日も仕事をこなそう";
        case W_DILIGENT: return "働くのが好きだ。もうひと頑張り";
        case W_NEEDFOOD: return "街の食べ物が足りない。急いで集めなければ";
        case W_LONELY: return "誰かと話したい気分だ";
        case W_BORED: return "たいくつだ。気晴らしに行こう";
        case W_FAITH: return x.religion >= 0 ? religions[(size_t)x.religion].name + "の祈りの時間だ" : "祈りたい";
        case W_LOVE: return "気になる人に会いに行こう";
        case W_HURT: return "傷が痛む。手当てをしよう";
        case W_SICK: return "体がだるい…診てもらわないと";
        case W_RICH: return "お金がたまった。何を買おうかな";
        case W_CURIOUS: return "あの先には何があるんだろう";
        case W_DANGER: return "危ない！逃げなきゃ";
        case W_BRAVE: return "ここで食い止める！";
        case W_ANGRY: return c ? c->name + "の暮らしには、もう我慢できない" : "我慢できない";
        case W_NOHOME: return "帰る場所がない。落ち着ける街を探そう";
        case W_GRIEF: return "あの人のことを思い出している";
        case W_LEARN: return "もっと知りたい。学びに行こう";
        case W_KID: return "あそぼう！";
        case W_JOBLESS: return "ここには仕事がない。よその街へ行こう";
        case W_CITY: return "もっと大きな街で暮らしてみたい";
        case W_TRADE: return p.goal >= 0 ? C[(size_t)p.goal].name + "なら高く売れるはずだ" : "いい取り引きができた";
        case W_FEAST: return "めでたい日だ。みんなで祝おう";
        case W_NEEDBUILD: return "建てかけの家を仕上げよう";
        case W_FRONTIER: return "新しい土地で暮らしを始めるんだ";
        case W_HARVEST: return "実った畑を刈り取ろう";
        case W_CLEAN: return "がれきを片づけて、また使えるようにしよう";
        case W_DIG: return "土の下に、昔の人の暮らしが眠っている";
        case W_FADE: return "みんな、いなくなってしまった。人のいる街へ移ろう";
        case W_MISS: return "あの人は元気にしているかな";
        default: return "ぼんやりと空を見ている";
    }
}

}  // namespace gb::sim
