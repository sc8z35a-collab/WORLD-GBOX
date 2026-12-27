// 住民: 誕生・成長・欲求・判断・移動・仕事・戦い
#include "game/sim/path.h"
#include "game/sim/sim.h"

namespace gb::sim {
using art::Prop;

const char* const ACT_NAME[ACTS] = {"休んでいる", "散歩", "食事", "眠っている", "仕事", "荷を運んでいる", "おしゃべり", "想いを伝えに行く", "祈り", "勉強", "遊び", "買い物", "治療", "逃げている", "戦っている", "行軍", "開拓の旅", "引っ越し", "交易の旅", "弔い", "抗議", "祝宴", "恐慌", "操られている"};

enum WhyId : u8 { W_NONE, W_HUNGRY, W_STARVE, W_TIRED, W_NIGHT, W_DUTY, W_DILIGENT, W_NEEDFOOD, W_LONELY, W_BORED, W_FAITH, W_LOVE, W_HURT, W_SICK, W_RICH, W_CURIOUS, W_DANGER, W_BRAVE, W_ANGRY, W_NOHOME, W_ORDER, W_GRIEF, W_LEARN, W_KID, W_JOBLESS, W_FRONTIER, W_TRADE, W_FEAST, W_MAD, W_NEEDBUILD, W_FEAR };

// ------------------------------------------------------------ 誕生
int Sim::spawnPerson(vec2 at, int race, int sex, f32 ageY, int city, int mom, int dad) {
    int i; if (!freeP.empty()) { i = freeP.back(); freeP.pop_back(); P[(size_t)i] = {}; X[(size_t)i] = {}; } else { if (P.size() >= 60000) return -1; i = (int)P.size(); P.emplace_back(); X.emplace_back(); }
    Person& p = P[(size_t)i]; PersonX& x = X[(size_t)i]; const RaceDef& rd = raceDef(race);
    p.pos = p.prev = at; p.uid = uidNext++; p.race = (u8)race; p.sex = (u8)sex; p.flags = PF_ALIVE; p.born = (i32)tick - (i32)(ageY * YEAR); p.timer = (i16)rng.irange(1, 40);
    p.hunger = (u8)rng.irange(0, 90); p.energy = (u8)rng.irange(160, 255); p.gx = (u16)at.x; p.gy = (u16)at.y;
    const PersonX *m = mom >= 0 ? &X[(size_t)mom] : nullptr, *d = dad >= 0 ? &X[(size_t)dad] : nullptr;
    for (int s = 0; s < STATS; s++) { f32 v = 10.f + (f32)rd.stat[s]; if (m && d) v = v * .35f + ((f32)m->stat[s] + (f32)d->stat[s]) * .325f; x.stat[s] = (u8)clamp((int)(v + rng.gauss() * 2.2f + .5f), 1, 40); }
    for (int a = 0; a < AXES; a++) { f32 v = (f32)rd.axis[a]; if (m && d) v = v * .4f + ((f32)m->axis[a] + (f32)d->axis[a]) * .3f; x.axis[a] = (i8)clamp((int)(v + rng.gauss() * 22.f), -100, 100); }
    u64 tr = 0;
    for (int t = 0; t < TRAITS; t++) { const TraitDef& td = traitDef(t); bool has = rng.chance(td.spawn * .55f); if (!has && ((m && (m->traits >> t & 1)) || (d && (d->traits >> t & 1)))) has = rng.chance(td.inherit); if (has) tr |= 1ull << t; }
    auto excl = [&](Tr a, Tr b) { if ((tr & trb(a)) && (tr & trb(b))) tr &= ~trb(rng.chance(.5f) ? a : b); };
    excl(Tr::Strong, Tr::Frail); excl(Tr::Giant, Tr::Tiny); excl(Tr::Tough, Tr::Frail); excl(Tr::Fertile, Tr::Barren); excl(Tr::Genius, Tr::Dull); excl(Tr::Bright, Tr::Dull); excl(Tr::Diligent, Tr::Lazy); excl(Tr::Gentle, Tr::Hothead); excl(Tr::Calm, Tr::Hothead); excl(Tr::Brave, Tr::Coward); excl(Tr::Greedy, Tr::Generous); excl(Tr::Honest, Tr::Cunning); excl(Tr::Social, Tr::Loner); excl(Tr::Devout, Tr::Skeptic); excl(Tr::Optimist, Tr::Gloomy); excl(Tr::Pacifist, Tr::Warlike); excl(Tr::Lucky, Tr::Unlucky); excl(Tr::Genius, Tr::Bright);
    for (int t = 0; t < TRAITS; t++) if (tr >> t & 1) addTrait(i, (Tr)t);
    for (int s = 0; s < SKILLS; s++) x.skill[s] = (u8)clamp((int)(4 + rng.f() * 14 + (s == rd.like ? 14 : 0) + tmax(0.f, ageY - 14) * rng.f() * .9f), 0, 100);
    x.name = rng.next(); x.fam = d ? d->fam : (m ? m->fam : rng.next()); x.money = (i32)(ageY > 14 ? rng.irange(5, 40) : 0);
    if (m) { x.mother = ref(mom); x.culture = m->culture; x.religion = m->religion; } if (d) x.father = ref(dad);
    auto inh = [&](int k, int base, int n) { if (m && d && rng.chance(.86f)) return (int)P[(size_t)(rng.chance(.5f) ? mom : dad)].dye[k]; return base + (int)rng.below((u32)n); };
    p.dye[0] = (u8)rng.below(32); p.dye[1] = (u8)rng.below(32); p.dye[2] = (u8)inh(2, rd.hair0, rd.hairN); p.dye[3] = (u8)inh(3, rd.skin0, rd.skinN);
    p.hair = (u8)rng.below(art::HAIR_BEARD); if (sex == 0 && ageY >= 14 && rng.chance(race == (int)Race::Gard ? .8f : .28f)) p.beard = (u8)(art::HAIR_BEARD + rng.below(4));
    if (ageY >= 14) p.flags |= PF_ADULT;
    refreshHp(i, true); refreshLook(i); pop++; if (city >= 0) joinCity(i, city);
    remember(i, Mem::Born, 20, city >= 0 ? (u32)city + 1 : 0);
    return i;
}

void Sim::addTrait(int i, Tr t, bool on) {
    PersonX& x = X[(size_t)i]; const TraitDef& d = traitDef((int)t); if (x.has(t) == on && on && tick > 0 && x.name) return;
    int k = on ? 1 : -1; if (!on && !x.has(t)) return;
    if (on) x.traits |= trb(t); else x.traits &= ~trb(t);
    for (int s = 0; s < STATS; s++) x.stat[s] = (u8)clamp(x.stat[s] + k * d.stat[s], 1, 60);
    for (int a = 0; a < AXES; a++) x.axis[a] = (i8)clamp(x.axis[a] + k * d.axis[a], -100, 100);
    if (t == Tr::Plague) { if (on) P[(size_t)i].flags |= PF_SICK; else P[(size_t)i].flags &= (u16)~PF_SICK; }
}
void Sim::refreshHp(int i, bool heal) {
    Person& p = P[(size_t)i]; const PersonX& x = X[(size_t)i]; f32 h = 50.f + (f32)x.stat[S_VIT] * 5.f + (f32)x.stat[S_STR] * 1.5f; if (!p.adult()) h *= .5f;
    if (p.nation >= 0) h *= .8f + .2f * N[(size_t)p.nation].fxOf(FX_HEALTH); if (x.has(Tr::Hero)) h *= 2.f; if (x.has(Tr::Chosen)) h *= 2.5f; if (x.has(Tr::Blessed)) h *= 1.3f; if (x.has(Tr::Giant)) h *= 1.4f;
    p.hpMax = (i16)clamp(h, 10.f, 30000.f); if (heal || p.hp > p.hpMax) p.hp = p.hpMax;
}
// 装いを職と時代に合わせる
void Sim::refreshLook(int i) {
    Person& p = P[(size_t)i]; const PersonX& x = X[(size_t)i]; int lv = p.nation >= 0 ? N[(size_t)p.nation].level : 1; auto O = [&](Outfit o) { p.outfit = (u8)o; };
    p.hat = p.held = p.back = 255; const JobDef& j = JOB_DEF[p.job];
    if (!p.adult()) { O(lv >= 7 ? Outfit::ChildB : Outfit::ChildA); return; }
    if (x.title == (u8)Title::Ruler) { O(lv <= 2 ? Outfit::Chief : (lv <= 5 ? Outfit::King : (lv <= 8 ? Outfit::President : Outfit::Overseer))); p.hat = (u8)(lv <= 2 ? Hat::Feather : (lv <= 6 ? (p.sex ? Hat::Tiara : Hat::Crown) : (lv <= 8 ? Hat::Fedora : Hat::Circlet))); if (lv >= 3 && lv <= 6) p.back = (u8)art::Back::Cape; p.held = (u8)(lv <= 6 ? Held::Staff : Held::Briefcase); }
    else if (p.job == (u8)Job::Soldier || p.job == (u8)Job::Guard) {
        bool ranged = (x.name & 3) == 0; int e = lv;
        if (x.title == (u8)Title::General) { O(e <= 2 ? Outfit::Chief : Outfit::General); p.hat = (u8)(e <= 2 ? Hat::SkullHelm : (e <= 5 ? Hat::PlumeHelm : (e <= 8 ? Hat::Beret : Hat::ExoHelm))); p.held = (u8)(e <= 5 ? Held::Sword : (e <= 8 ? Held::Rifle : Held::EnergyBlade)); if (e <= 6) p.back = (u8)art::Back::Cape; }
        else if (p.job == (u8)Job::Guard && e >= 3 && e <= 8) { O(Outfit::Guard); p.hat = (u8)(e <= 5 ? Hat::ChainCoif : (e == 6 ? Hat::Tricorn : Hat::Cap)); p.held = (u8)(e <= 5 ? Held::Halberd : Held::Rifle); }
        else if (e <= 2) { O(ranged ? Outfit::Archer : Outfit::Militia); p.hat = (u8)(ranged ? Hat::Hood : Hat::LeatherCap); p.held = (u8)(ranged ? Held::Bow : (x.name & 4 ? Held::Spear : Held::Club)); if (ranged) p.back = (u8)art::Back::Quiver; }
        else if (e <= 4) { O(ranged ? Outfit::Archer : Outfit::Swordsman); p.hat = (u8)(ranged ? Hat::Hood : Hat::ChainCoif); p.held = (u8)(ranged ? Held::Bow : (x.name & 4 ? Held::Spear : Held::Sword)); if (ranged) p.back = (u8)art::Back::Quiver; }
        else if (e == 5) { O(ranged ? Outfit::Musketeer : Outfit::Knight); p.hat = (u8)(ranged ? Hat::Tricorn : (x.name & 8 ? Hat::PlumeHelm : Hat::KnightHelm)); p.held = (u8)(ranged ? Held::Musket : (x.name & 4 ? Held::Halberd : Held::Sword)); }
        else if (e == 6) { O(Outfit::Musketeer); p.hat = (u8)Hat::Tricorn; p.held = (u8)Held::Musket; }
        else if (e <= 8) { O(Outfit::Soldier); p.hat = (u8)Hat::ArmyHelm; p.held = (u8)Held::Rifle; p.back = (u8)art::Back::Backpack; }
        else { O(Outfit::Exo); p.hat = (u8)Hat::ExoHelm; p.held = (u8)(x.name & 4 ? Held::EnergyBlade : Held::LaserGun); if (e >= 10 && (x.name & 8)) p.back = (u8)art::Back::Jetpack; }
        if (x.has(Tr::Mage) && e <= 9) { O(Outfit::Mage); p.hat = (u8)Hat::WizardHat; p.held = (u8)Held::Wand; p.back = 255; }
    } else if (p.job == (u8)Job::None || p.job == (u8)Job::Gatherer || p.job == (u8)Job::Lumber || p.job == (u8)Job::Hunter || p.job == (u8)Job::Artist || p.job == (u8)Job::Clerk) {
        u32 h = x.name >> 8; bool a = h & 1;
        if (lv <= 2) O(a ? Outfit::Hide : Outfit::Grass); else if (lv <= 5) O(p.job == (u8)Job::Clerk ? Outfit::Noble : (p.sex ? Outfit::Dress : Outfit::Tunic)); else if (lv <= 7) O(p.job == (u8)Job::Clerk ? Outfit::Suit : (a ? Outfit::Shirt : (p.sex ? Outfit::Dress : Outfit::Coat))); else if (lv == 8) O(p.job == (u8)Job::Clerk ? Outfit::Suit : (a ? Outfit::Casual : Outfit::Shirt)); else O(a ? Outfit::Tech : Outfit::HoloRobe);
        if (p.job && j.hat >= 0 && lv <= 8) p.hat = (u8)j.hat; else if ((h & 14) == 2) p.hat = (u8)(lv <= 2 ? Hat::Feather : (lv <= 5 ? (p.sex ? Hat::Bonnet : Hat::Cap) : (lv <= 7 ? (p.sex ? Hat::Beret : Hat::Bowler) : (lv == 8 ? Hat::Headphones : Hat::Visor)))); else if ((h & 30) == 4 && lv >= 6 && lv <= 8) p.hat = (u8)Hat::Glasses;
    } else { O(lv <= 1 ? Outfit::Hide : (lv >= 10 && (j.cloth == Outfit::Smith || j.cloth == Outfit::Builder || j.cloth == Outfit::Scholar) ? Outfit::Tech : j.cloth)); if (j.hat >= 0 && lv >= 2) p.hat = (u8)(p.job == (u8)Job::Scholar && lv <= 4 ? (i8)Hat::Hood : j.hat); }
    if (x.has(Tr::Seer) && p.hat == 255) p.hat = (u8)Hat::Halo; if (x.has(Tr::Hero) && p.back == 255) p.back = (u8)art::Back::Cape; if (x.has(Tr::Chosen)) p.back = (u8)art::Back::Wings;
    if (p.act == (u8)Act::Work && p.job && j.tool != Held::COUNT) p.held = (u8)j.tool;
    if (p.carryN) { p.held = 255; p.back = (u8)(lv >= 7 ? art::Back::Backpack : art::Back::Bundle); }
}

std::string Sim::nameOf(int i) const { return personName(P[(size_t)i].race, P[(size_t)i].sex, X[(size_t)i].name); }
std::string Sim::fullName(int i) const { const PersonX& x = X[(size_t)i]; std::string n = nameOf(i); if (x.epi) n = "「" + epithet(x.name, x.epi - 1) + "」" + n; return n + "・" + familyName(P[(size_t)i].race, x.fam); }
std::string Sim::titleOf(int i) const {
    const Person& p = P[(size_t)i]; const PersonX& x = X[(size_t)i]; if (!p.adult()) return "子ども";
    switch ((Title)x.title) { case Title::Ruler: return p.nation >= 0 ? N[(size_t)p.nation].name + "の" + GOV_DEF[(int)N[(size_t)p.nation].gov].ruler : "元首"; case Title::Mayor: return p.city >= 0 ? C[(size_t)p.city].name + "の町長" : "町長"; case Title::Heir: return "後継者"; case Title::General: return "将軍"; case Title::Hero: return "英雄"; case Title::Prophet: return "預言者"; default: break; }
    return p.job ? JOB_DEF[p.job].name : (ageOf(p) > lifespan(i) * .8f ? "隠居" : "無職");
}
f32 Sim::lifespan(int i) const {
    const PersonX& x = X[(size_t)i]; f32 l = raceDef(P[(size_t)i].race).life * (.82f + .36f * h01(hash32(x.name ^ 77)));
    for (int t = 0; t < TRAITS; t++) if (x.traits >> t & 1) l += traitDef(t).life; if (P[(size_t)i].nation >= 0) l *= 1.f + tmin(1.6f, N[(size_t)P[(size_t)i].nation].fx[FX_HEALTH] * .22f); return tmax(20.f, l);
}
void Sim::remember(int i, Mem m, int emo, u32 who) { PersonX& x = X[(size_t)i]; for (int k = 7; k > 0; k--) x.mem[k] = x.mem[k - 1]; x.mem[0] = {(u8)m, (i8)clamp(emo, -127, 127), (i16)yearI(), who}; P[(size_t)i].mood = (u8)clamp(P[(size_t)i].mood + emo / 2, 0, 255); }

// ------------------------------------------------------------ 所属
void Sim::dropHome(int i) { Person& p = P[(size_t)i]; if (p.home >= 0) { Building& b = B[(size_t)p.home]; if (b.folk) b.folk--; p.home = -1; } }
void Sim::dropWork(int i) { Person& p = P[(size_t)i]; if (p.work >= 0) { Building& b = B[(size_t)p.work]; if (b.staff) b.staff--; p.work = -1; } p.job = 0; }
void Sim::joinCity(int i, int c) { Person& p = P[(size_t)i]; if (p.city == c) return; leaveCity(i); City& t = C[(size_t)c]; p.city = c; p.nation = t.nation; t.folk.push_back(i); PersonX& x = X[(size_t)i]; if (x.culture < 0) x.culture = t.culture; if (x.religion < 0 && rng.chance(.5f)) x.religion = t.religion; refreshLook(i); }
void Sim::leaveCity(int i) { Person& p = P[(size_t)i]; dropHome(i); dropWork(i); if (p.city >= 0) { auto& f = C[(size_t)p.city].folk; for (size_t k = 0; k < f.size(); k++) if (f[k] == i) { f[k] = f.back(); f.pop_back(); break; } } if (p.army >= 0) { auto& m = armies[(size_t)p.army].men; std::erase(m, i); p.army = -1; } p.city = -1; }

void Sim::kill(int i, const char* cause, int byNation, int byPerson) {
    Person& p = P[(size_t)i]; if (!p.alive()) return; PersonX& x = X[(size_t)i];
    if (x.has(Tr::Undying) && std::strcmp(cause, "神の手")) { p.hp = p.hpMax; return; }
    int city = p.city, nation = p.nation; f32 age = ageOf(p); vec2 at = p.pos; bool rot = x.has(Tr::Rotting);
    if (x.title == (u8)Title::Ruler && nation >= 0) { Nation& n = N[(size_t)nation]; note(1, 1, nation, at, n.name + "の" + GOV_DEF[(int)n.gov].ruler + nameOf(i) + "が" + fmt("%d歳", (int)age) + "で世を去った (" + cause + ")"); }
    else if (x.title >= (u8)Title::General || x.kills >= 10) note(1, 0, nation, at, titleOf(i) + nameOf(i) + "が倒れた (" + cause + ")");
    if (valid(x.spouse)) { remember(x.spouse.i, Mem::LostSpouse, -90, x.name); X[(size_t)x.spouse.i].spouse = {}; if (byNation >= 0) P[(size_t)x.spouse.i].flags |= PF_ZEALOT; }
    for (Ref r : {x.mother, x.father}) if (valid(r)) remember(r.i, Mem::LostChild, -110, x.name);
    if (valid(x.buddy) && X[(size_t)x.buddy.i].buddy.i == i) remember(x.buddy.i, Mem::LostFriend, -45, x.name);
    if (byPerson >= 0 && P[(size_t)byPerson].alive()) { PersonX& k = X[(size_t)byPerson]; if (k.kills < 60000) k.kills++; k.renown = (u16)tmin(60000, k.renown + 3); k.skill[K_FIGHT] = (u8)tmin(100, k.skill[K_FIGHT] + 1); if (k.kills == 12 && L(Law::Heroes)) crownHero(byPerson); if (itemPower(E_WEAPON, x.gear[0]) > itemPower(E_WEAPON, k.gear[0])) k.gear[0] = x.gear[0]; }
    leaveCity(i); p.flags = 0; pop--; deaths++; freeP.push_back(i); emit(Ev::Death, at, .4f, 1, nation >= 0 ? N[(size_t)nation].col0 : 0x888888);
    if (rot) { spawnAnimal((int)Beast::Zombie, at); return; }
    if (city >= 0 && age > 14 && rng.chance(.10f)) { const City& c = C[(size_t)city]; for (int k = 0; k < 12; k++) { int gx = c.cx + rng.irange(-26, 26), gy = c.cy + rng.irange(-26, 26); if (!w.in(gx, gy)) continue; int t = w.at(gx, gy); if (cityAt(gx, gy) == city && w.land(t) && !w.water(t) && !w.occ[(size_t)t] && !w.obj[(size_t)t] && !w.flags[(size_t)t]) { w.obj[(size_t)t] = objProp(Prop::Grave); w.mark(gx, gy, 2); break; } } }
}
void Sim::damage(int i, f32 d, const char* cause, int byNation, int byPerson) {
    Person& p = P[(size_t)i]; if (!p.alive()) return; if (p.flags & PF_SHIELD) d *= .15f; p.hp = (i16)(p.hp - (int)tmax(1.f, d)); p.flags &= (u16)~PF_INSIDE; if (d > 4) emit(Ev::Hit, p.pos, .7f);
    if (p.hp <= 0) kill(i, cause, byNation, byPerson);
    else if (byPerson >= 0 && p.act != (u8)Act::Fight && P[(size_t)byPerson].alive() && p.adult()) { PersonX& x = X[(size_t)i]; bool br = p.job == (u8)Job::Soldier || p.job == (u8)Job::Guard || x.has(Tr::Brave) || x.axis[X_AGGR] > 30; if (!x.has(Tr::Coward) && br) { p.tk = 0; setAct(i, Act::Fight, byPerson, W_BRAVE); } else setAct(i, Act::Flee, byPerson, W_DANGER); }
}
void Sim::infect(int i) { Person& p = P[(size_t)i]; PersonX& x = X[(size_t)i]; if (!p.alive() || (p.flags & PF_SICK) || p.race == (u8)Race::Automa || x.has(Tr::Blessed)) return; f32 res = p.nation >= 0 ? N[(size_t)p.nation].fx[FX_HEALTH] : 0; if (rng.chance(tmin(.85f, res * .4f))) return; addTrait(i, Tr::Plague); remember(i, Mem::Sick, -40); }
void Sim::crownHero(int i) { PersonX& x = X[(size_t)i]; if (x.has(Tr::Hero)) return; addTrait(i, Tr::Hero); x.renown = (u16)tmin(60000, x.renown + 100); if (!x.title) x.title = (u8)Title::Hero; if (!x.epi) x.epi = 1; refreshHp(i, true); refreshLook(i); remember(i, Mem::Hero, 80); emit(Ev::Level, P[(size_t)i].pos, .5f, 1.5f, 0xffd860); note(12, 1, P[(size_t)i].nation, P[(size_t)i].pos, "英雄 " + fullName(i) + " が現れた"); }

// ------------------------------------------------------------ 移動
f32 Sim::night() const { if (fixedLight == 0) return 0; if (fixedLight == 1) return 1; f32 d = std::fmod((f32)(tick % DAY) / DAY + .30f, 1.f); return smoothstep(.27f, .42f, std::fabs(d - .5f)); }
f32 Sim::speedOf(int i) const {
    const Person& p = P[(size_t)i]; const PersonX& x = X[(size_t)i]; f32 s = (.150f + (f32)x.stat[S_DEX] * .0032f) * raceDef(p.race).speed;
    if (x.has(Tr::Swift)) s *= 1.35f; if (!p.adult()) s *= .92f; if (p.flags & PF_SICK) s *= .7f; if (p.flags & PF_HASTE) s *= 1.9f; if (p.flags & PF_FROZEN) return 0; if (p.nation >= 0) s *= 1.f + N[(size_t)p.nation].fx[FX_SPEED] * .35f;
    if (p.veh) { constexpr f32 V[art::VEHICLES] = {.8f, 1.1f, 1.3f, 1.2f, 1.6f, 1.6f, 1.5f, 2.2f, 1.6f, 1.1f, 2.5f, 1.9f, 1.8f, 1.35f, 3.f, 2.f, 1.f, .75f, 1.2f, 1.7f, 4.6f, 3.6f, 2.8f, 2.6f, 5.f, 5.f}; s = .21f * V[p.veh - 1]; }
    if (p.act == (u8)Act::Flee || p.act == (u8)Act::Panic) s *= 1.3f;
    int t = w.clampAt((int)p.pos.x, (int)p.pos.y); size_t z = (size_t)t; bool fly = p.veh && p.veh - 1 >= (int)Vehicle::Airship; if (!fly) { if (w.flags[z] & TF_ROAD) s *= 1.35f; else if (w.water(t)) { if (!(p.veh && p.veh - 1 <= (int)Vehicle::Submarine)) s *= p.race == (u8)Race::Nerea ? .95f : .5f; } else if (w.height[z] >= H_HILL) s *= .72f; }
    return s;
}
bool Sim::passable(int, int x, int y) const { return w.in(x, y) && w.land(w.at(x, y)); }

void Sim::movePeople() {
    js->parallelFor((int)P.size(), 1024, [&](int a, int b, int) {
        for (int i = a; i < b; i++) {
            Person& p = P[(size_t)i]; p.prev = p.pos; if (!(p.flags & PF_ALIVE) || p.pathI >= p.pathN || (p.flags & (PF_INSIDE | PF_ABOARD))) continue;
            f32 s = speedOf(i); u32 h = p.uid * 2654435761u; vec2 lane{(f32)(h >> 28) * .032f + .26f, (f32)((h >> 24) & 15) * .032f + .26f};
            for (int g = 0; g < 3 && p.pathI < p.pathN; g++) {
                vec2 t = vec2{(f32)p.px[p.pathI], (f32)p.py[p.pathI]} + lane, d = t - p.pos; f32 l = length(d);
                if (l <= s) { p.pos = t; s -= l; p.pathI++; } else { vec2 v = d / l; p.pos += v * s; if (std::fabs(v.x) > std::fabs(v.y) * .8f) p.dir = v.x > 0 ? 2 : 3; else p.dir = v.y > 0 ? 1 : 0; break; }
            }
        }
    });
}

bool Sim::go(int i, vec2 to, bool) {
    Person& p = P[(size_t)i]; lastRoad_ = false; p.pathI = p.pathN = 0; to = {clamp(to.x, .5f, (f32)w.w - .5f), clamp(to.y, .5f, (f32)w.h - .5f)}; p.gx = (u16)to.x; p.gy = (u16)to.y; p.flags &= (u16)~PF_INSIDE;
    if (dist2(p.pos, to) < .8f) return true;
    auto put = [&](vec2 v) { if (p.pathN < 12) { p.px[p.pathN] = (u16)v.x; p.py[p.pathN] = (u16)v.y; p.pathN++; } };
    bool ship = p.veh && p.veh - 1 <= (int)Vehicle::Submarine, fly = p.veh && p.veh - 1 >= (int)Vehicle::Airship; if (fly) { put(to); return true; }
    f32 d2 = dist2(p.pos, to);
    if (!ship) {
        if (p.city >= 0 && d2 > 45 && C[(size_t)p.city].level >= 2) {  // 町の中は道に沿って歩く
            const City& c = C[(size_t)p.city]; auto snap = [](f32 v, int o) { return (f32)(o + 5 * (int)std::floor((v - (f32)o) / 5.f + .5f)) + .5f; };
            if (std::fabs(p.pos.x - (f32)c.cx) < 70 && std::fabs(p.pos.y - (f32)c.cy) < 70 && std::fabs(to.x - (f32)c.cx) < 70 && std::fabs(to.y - (f32)c.cy) < 70) {
                f32 ya = snap(p.pos.y - .3f, c.oy), yb = snap(to.y, c.oy);
                for (int k = 0; k < 2; k++) { f32 xc = snap(k ? to.x : p.pos.x + (to.x > p.pos.x ? 1.5f : -1.5f), c.ox); vec2 a{p.pos.x, ya}, b{xc, ya}, e{xc, yb}, f{to.x, yb}; if (paths->clear(p.pos, a) && paths->clear(a, b) && paths->clear(b, e) && paths->clear(e, f) && paths->clear(f, to)) { put(a); put(b); put(e); put(f); put(to); lastRoad_ = true; return true; } }
            }
        }
        if (d2 < 3600 && paths->clear(p.pos, to)) { put(to); return true; }
    }
    vec2 sub = to;
    if (d2 > 50 * 50) {
        std::vector<ivec2> rt; if (!paths->regions(p.pos, to, ship, rt)) return false;
        for (auto& q : rt) { vec2 v{(f32)q.x + .5f, (f32)q.y + .5f}; if (dist2(v, p.pos) > 34 * 34) { sub = v; break; } }
    } else if (!ship && !sameLand(p.pos, to)) return false;
    int n = paths->local(p.pos, sub, ship, p.px, p.py, 12); p.pathN = (u8)n; return n > 0;
}
void Sim::repath(int i) { Person& p = P[(size_t)i]; if (++p.tries > 24 || !go(i, {(f32)p.gx + .5f, (f32)p.gy + .5f})) { p.phase = 1; p.timer = 1; p.tries = 0; p.target = -1; p.act = (u8)Act::Idle; } }

int Sim::nearestCivic(int city, Civic k, vec2 at, bool random) {
    if (city < 0) return -1; int best = -1, n = 0; f32 bd = 1e9f;
    for (int b : C[(size_t)city].bld) { const Building& q = B[(size_t)b]; if (q.type != BT_CIVIC || q.kind != (u8)k || !q.done) continue; if (random) { if (rng.below((u32)++n) == 0) best = b; } else { f32 d = dist2(at, q.door()); if (d < bd) { bd = d; best = b; } } }
    return best;
}
int Sim::threatNear(int i, f32 r) {  // 敵の兵 (0以上) / 魔物 (-2-番号) / なし -1
    const Person& p = P[(size_t)i]; int best = -1; f32 bd = r * r; bool mad = X[(size_t)i].has(Tr::Mad);
    nearPeople(p.pos, r, [&](int j) { if (j == i) return; const Person& q = P[(size_t)j]; bool foe = mad || X[(size_t)j].has(Tr::Mad) || (atWar(p.nation, q.nation) && (q.job == (u8)Job::Soldier || q.act == (u8)Act::Fight || p.job == (u8)Job::Soldier)); if (!foe || (q.flags & (PF_INSIDE | PF_ABOARD))) return; f32 d = dist2(p.pos, q.pos) * (q.job == (u8)Job::Soldier ? .5f : 1.f); if (d < bd) { bd = d; best = j; } });
    nearAnimals(p.pos, r, [&](int j) { const Animal& a = A[(size_t)j]; const BeastDef& bdx = beastDef(a.kind); if (!(bdx.flags & BF_MONSTER) || (bdx.flags & BF_GENTLE)) return; if (a.owner >= 0 && !atWar(a.owner, p.nation)) return; f32 d = dist2(p.pos, a.pos); if (d < bd) { bd = d; best = -2 - j; } });
    return best;
}

// ------------------------------------------------------------ 判断
void Sim::setAct(int i, Act a, int target, int why) {
    Person& p = P[(size_t)i]; PersonX& x = X[(size_t)i]; Act old = (Act)p.act; p.act = (u8)a; p.phase = 0; p.target = target; p.tries = 0; x.why = (u8)why; p.flags &= (u16)~PF_INSIDE; stop(p); if (p.veh && p.army < 0) { p.veh = 0; }
    City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr; auto around = [&](f32 r) { return p.pos + vec2{rng.range(-r, r), rng.range(-r, r)}; }; auto toB = [&](int b) { if (b < 0) return false; p.target = b; return go(i, B[(size_t)b].door()); };
    bool ok = true;
    switch (a) {
        case Act::Idle: p.phase = 1; p.timer = (i16)rng.irange(20, 60); break;
        case Act::Stroll: case Act::Mourn: { vec2 t = around(x.has(Tr::Adventurer) ? 26.f : 11.f); if (c && dist2(t, {(f32)c->cx, (f32)c->cy}) > 2500) t = {(f32)c->cx + rng.range(-9, 9), (f32)c->cy + rng.range(-9, 9)}; ok = passable(i, (int)t.x, (int)t.y) && !w.water(w.clampAt((int)t.x, (int)t.y)) && go(i, t); if (!ok) { p.phase = 1; p.timer = 30; ok = true; } break; }
        case Act::Eat: {
            int b = -1; if (c) { if (c->food() < 1) { a = Act::Work; ok = false; break; } f32 bd = 1e9f; auto tr = [&](int k, f32 bias) { if (k < 0) return; f32 d = dist2(p.pos, B[(size_t)k].door()) * bias; if (d < bd) { bd = d; b = k; } }; tr(p.home, .5f); tr(nearestCivic(p.city, Civic::Tavern, p.pos), .8f); tr(nearestCivic(p.city, Civic::Market, p.pos), .9f); tr(nearestCivic(p.city, Civic::Store, p.pos), 1.f); if (b < 0) b = c->hall; }
            if (!toB(b)) { p.phase = 1; p.timer = 20; } break; }
        case Act::Sleep: if (p.home < 0 || !toB(p.home)) { p.phase = 1; p.timer = 60; p.target = -1; } break;
        case Act::Work: workStart(i); break;
        case Act::Deliver: { int b = nearestCivic(p.city, Civic::Store, p.pos); if (c && (b < 0 || (c->hall >= 0 && dist2(p.pos, B[(size_t)c->hall].door()) < dist2(p.pos, B[(size_t)b].door())))) b = c->hall; if (!toB(b)) { deliver(i); p.phase = 1; p.timer = 5; } break; }
        case Act::Chat: case Act::Court: if (target < 0 || !go(i, P[(size_t)target].pos + vec2{.7f, 0})) { p.phase = 1; p.timer = 20; p.act = (u8)Act::Idle; } break;
        case Act::Pray: { int b = nearestCivic(p.city, Civic::Temple, p.pos); if (b < 0 && c) b = c->hall; if (!toB(b)) { p.phase = 1; p.timer = 40; } break; }
        case Act::Study: if (!toB(nearestCivic(p.city, Civic::School, p.pos))) { p.phase = 1; p.timer = 50; } break;
        case Act::Play: { int b = p.adult() ? nearestCivic(p.city, rng.chance(.55f) ? Civic::Tavern : Civic::Park, p.pos, true) : nearestCivic(p.city, Civic::Park, p.pos); if (b >= 0) ok = toB(b); if (b < 0 || !ok) { ok = true; vec2 t = around(6); if (!passable(i, (int)t.x, (int)t.y) || !go(i, t)) { p.phase = 1; p.timer = 40; } } break; }
        case Act::Shop: if (!toB(nearestCivic(p.city, Civic::Market, p.pos))) { p.phase = 1; p.timer = 10; } break;
        case Act::Heal: { int b = nearestCivic(p.city, Civic::Clinic, p.pos); if (b < 0) b = p.home; if (!toB(b)) { p.phase = 1; p.timer = 60; } break; }
        case Act::Flee: case Act::Panic: { vec2 from = target >= 0 ? P[(size_t)target].pos : (target <= -2 ? A[(size_t)(-2 - target)].pos : p.pos + vec2{rng.range(-1, 1), rng.range(-1, 1)}); vec2 d = normalize(p.pos - from); vec2 t = p.pos + d * 12.f + vec2{rng.range(-3, 3), rng.range(-3, 3)}; if (c && c->hall >= 0 && dist2(p.pos, {(f32)c->cx, (f32)c->cy}) > 900) t = {(f32)c->cx, (f32)c->cy - 6}; if (!passable(i, (int)t.x, (int)t.y) || !go(i, t)) { p.phase = 1; p.timer = 12; } break; }
        case Act::Fight: p.phase = 1; p.timer = 200; break;
        case Act::Migrate: case Act::Settle: case Act::Trade: { if (target < 0 || !C[(size_t)target].alive || !go(i, {(f32)C[(size_t)target].cx + rng.range(-3, 3), (f32)C[(size_t)target].oy - .5f})) { p.phase = 1; p.timer = 30; p.act = (u8)Act::Idle; } break; }
        case Act::Protest: case Act::Feast: if (c) { vec2 t{(f32)c->cx + rng.range(-6, 6), (f32)c->oy - rng.range(0, 4)}; if (!go(i, t)) { p.phase = 1; p.timer = 50; } } break;
        default: p.phase = 1; p.timer = 40; break;
    }
    if (a == Act::Work && (Act)p.act == Act::Eat) {  // 食べ物がない: 自分で探す
        p.act = (u8)Act::Work; workStart(i);
    }
    if (lastRoad_ && c && c->level >= 7 && p.adult() && !p.veh && p.army < 0 && (a == Act::Work || a == Act::Shop || a == Act::Play || a == Act::Deliver) && p.phase == 0 && (X[(size_t)i].name & 7) < 4) p.veh = (u8)(1 + (int)(c->level >= 9 ? Vehicle::HoverCar : ((X[(size_t)i].name >> 5 & 15) == 0 ? Vehicle::Bus : (a == Act::Deliver ? Vehicle::Truck : Vehicle::Car))));
    lastRoad_ = false; if (old == Act::Work || a == Act::Work || p.carryN) refreshLook(i);
}

void Sim::decide(int i) {
    Person& p = P[(size_t)i]; PersonX& x = X[(size_t)i]; const f32 nt = night(), age = ageOf(p);
    if (p.army >= 0) { p.act = (u8)Act::March; p.phase = 1; p.timer = 10; return; }
    if (x.has(Tr::Mad)) { int t = threatNear(i, 9); if (t != -1) { p.tk = t >= 0 ? 0 : 1; setAct(i, Act::Fight, t >= 0 ? t : -2 - t, W_MAD); return; } }
    if (p.carryN && p.city >= 0) { setAct(i, Act::Deliver, -1, W_DUTY); return; }
    struct Opt { Act a; f32 s; int why; int t; }; Opt o[16]; int n = 0; auto add = [&](Act a, f32 s, int why, int t = -1) { if (s > 1 && n < 16) o[n++] = {a, s, why, t}; };
    f32 soc = 1.f + (f32)x.axis[X_SOCI] * .008f, dil = (f32)x.axis[X_DILI], cur = (f32)x.axis[X_CURI];
    const City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
    if (!c) {  // 町を失った人: 近い町へ
        int best = -1; f32 bd = 1e18f; for (size_t k = 0; k < C.size(); k++) if (C[k].alive) { if (C[k].nation != p.nation && atWar(C[k].nation, p.nation)) continue; f32 d = dist2(p.pos, {(f32)C[k].cx, (f32)C[k].cy}) * (C[k].race == p.race ? 1.f : 2.5f) * (C[k].nation == p.nation ? .5f : 1.f); if (d < bd && sameLand(p.pos, {(f32)C[k].cx + .5f, (f32)C[k].oy - .5f})) { bd = d; best = (int)k; } }
        if (best >= 0) { setAct(i, Act::Migrate, best, W_NOHOME); return; }
        if (p.hunger > 140) { p.hunger = (u8)(p.hunger - 60); } setAct(i, Act::Stroll, -1, W_NOHOME); return;
    }
    f32 hun = p.hunger > 90 ? std::pow((f32)(p.hunger - 90) / 165.f, 1.4f) * 150.f : 0; if (c->food() >= 1) add(Act::Eat, hun, p.hunger > 215 ? W_STARVE : W_HUNGRY);
    add(Act::Sleep, sq((255.f - (f32)p.energy) / 255.f) * 120.f + (p.energy < 215 ? nt * 26.f : 0), nt > .5f ? W_NIGHT : W_TIRED);
    if (p.flags & PF_SICK) add(Act::Heal, 64, W_SICK); else if (p.hp < p.hpMax * 6 / 10) add(Act::Heal, 30.f + 50.f * (1.f - (f32)p.hp / (f32)p.hpMax), W_HURT);
    if (p.adult()) {
        if (p.job) { f32 s = 47.f + dil * .20f - nt * 20.f + (f32)c->loyalty * .06f; int why = dil > 25 ? W_DILIGENT : W_DUTY; bool foodJob = p.job >= (u8)Job::Gatherer && p.job <= (u8)Job::Hunter; if (foodJob && c->food() < (f32)c->pop * .5f) { s += 22; why = W_NEEDFOOD; } if (p.job == (u8)Job::Builder && c->sites) { s += 8; why = W_NEEDBUILD; } add(Act::Work, s, why); }
        else if (p.hunger > 150 && c->food() < 1) add(Act::Work, hun, W_STARVE);
        if (!valid(x.spouse) && age >= 18 && age < 50 && L(Law::Births)) {  // 相手を探す
            int best = -1; f32 bs = 0; for (int k = 0; k < 7 && !c->folk.empty(); k++) { int j = c->folk[rng.below((u32)c->folk.size())]; const Person& q = P[(size_t)j]; const PersonX& y = X[(size_t)j]; f32 aj = ageOf(q); if (j == i || q.sex == p.sex || q.race != p.race || !q.adult() || aj < 18 || aj > 50 || std::fabs(aj - age) > 14 || valid(y.spouse) || (y.fam == x.fam) || q.army >= 0 || (q.flags & PF_INSIDE)) continue; f32 s = 12.f + (f32)y.stat[S_CHA] - std::fabs((f32)(y.axis[X_SOCI] - x.axis[X_SOCI])) * .05f - std::fabs((f32)(y.axis[X_CURI] - x.axis[X_CURI])) * .04f - (atWar(q.nation, p.nation) ? 50 : 0) + (x.buddy.i == j ? 14 : 0); if (s > bs) { bs = s; best = j; } }
            if (best >= 0) add(Act::Court, 34.f + bs, W_LOVE, best);
        }
        if (x.money > 45 && c->civ[(int)Civic::Market]) add(Act::Shop, 16.f + tmin(30.f, (f32)x.money * .12f), W_RICH);
        if (L(Law::Rebellion) && p.mood < 70 && c->loyalty < 35) add(Act::Protest, 52.f - (f32)p.mood * .3f + (f32)x.axis[X_AGGR] * .15f, W_ANGRY);
    } else { add(Act::Study, c->civ[(int)Civic::School] && age > 5 ? 38.f + cur * .1f - nt * 25 : 0, W_LEARN); add(Act::Play, 34.f + (255.f - (f32)p.fun) * .1f - nt * 25, W_KID); }
    add(Act::Chat, (255.f - (f32)p.social) / 255.f * 58.f * soc - nt * 12, W_LONELY); add(Act::Play, (255.f - (f32)p.fun) / 255.f * 52.f * (1.f - dil * .005f), W_BORED);
    if (x.religion >= 0 && L(Law::Religion)) add(Act::Pray, (255.f - (f32)p.faith) / 255.f * (x.has(Tr::Devout) ? 72.f : (x.has(Tr::Skeptic) ? 14.f : 44.f)), W_FAITH);
    if (cur > 20 && c->civ[(int)Civic::School] && p.adult()) add(Act::Study, cur * .32f, W_LEARN);
    if (x.mem[0].kind >= (u8)Mem::LostSpouse && x.mem[0].kind <= (u8)Mem::LostParent && yearI() - x.mem[0].year < 1) add(Act::Mourn, 50, W_GRIEF);
    add(Act::Stroll, 13.f + tmax(0.f, cur) * .10f, W_CURIOUS);
    for (int k = 0; k < n; k++) o[k].s += rng.f() * 9.f;
    std::sort(o, o + n, [](const Opt& a, const Opt& b) { return a.s > b.s; });
    for (int k = 0; k < 3; k++) { x.opt[k] = k < n ? (u8)o[k].a : 0; x.optS[k] = k < n ? (u8)clamp(o[k].s, 0.f, 255.f) : 0; }
    if (!n) { setAct(i, Act::Idle, -1, W_NONE); return; }
    int t = o[0].t; if (o[0].a == Act::Chat) { f32 bd = 1e9f; nearPeople(p.pos, 11, [&](int j) { if (j == i || (P[(size_t)j].flags & PF_INSIDE) || atWar(P[(size_t)j].nation, p.nation)) return; f32 d = dist2(p.pos, P[(size_t)j].pos) * (x.buddy.i == j ? .1f : 1.f) + rng.f() * 12.f; if (d < bd) { bd = d; t = j; } }); if (t < 0) { setAct(i, Act::Stroll, -1, W_LONELY); return; } }
    setAct(i, o[0].a, t, o[0].why);
}

// ------------------------------------------------------------ 仕事
void Sim::workStart(int i) {
    Person& p = P[(size_t)i]; PersonX& x = X[(size_t)i]; if (p.city < 0) { p.phase = 1; p.timer = 30; return; } City& c = C[(size_t)p.city]; p.target = -1;
    auto fail = [&](int t = 40) { p.phase = 1; p.timer = (i16)t; p.act = (u8)Act::Idle; };
    auto pickTile = [&](std::vector<i32>& v, auto ok) { int best = -1; f32 bd = 1e18f; size_t bk = 0; for (int k = 0; k < 14 && !v.empty(); k++) { size_t q = rng.below((u32)v.size()); int t = v[q]; if (!ok(t)) { v[q] = v.back(); v.pop_back(); continue; } f32 d = dist2(p.pos, {(f32)(t % w.w), (f32)(t / w.w)}); if (d < bd) { bd = d; best = t; bk = q; } } if (best >= 0 && bk < v.size() && v[bk] == best) { v[bk] = v.back(); v.pop_back(); } return best; };
    auto goTile = [&](int t) { p.target = t; vec2 at{(f32)(t % w.w) + .5f, (f32)(t / w.w) + .5f}; if (!go(i, at)) { fail(); return false; } return true; };
    auto atB = [&](Civic k) { int b = p.work >= 0 && B[(size_t)p.work].done ? p.work : nearestCivic(p.city, k, p.pos, true); if (b < 0) b = c.hall; if (b < 0 || !go(i, B[(size_t)b].door())) { fail(); return; } p.target = -2 - b; };
    Job j = (Job)p.job; if (j == Job::None) j = Job::Gatherer;
    switch (j) {
        case Job::Gatherer: { int t = pickTile(c.bush, [&](int k) { u16 o = w.obj[(size_t)k]; return o == objProp(Prop::BerryBushRipe) || (isTree(o) && treeType(o) == (int)art::Tree::Apple) || o == objProp(Prop::MushroomCluster); }); if (t >= 0) goTile(t); else { t = pickTile(c.trees, [&](int k) { return isTree(w.obj[(size_t)k]); }); if (t >= 0) goTile(t); else fail(); } break; }
        case Job::Farmer: { int t = pickTile(c.ripe, [&](int k) { return isCrop(w.obj[(size_t)k]) && ((w.obj[(size_t)k] - 1024) & 3) == 3; }); if (t < 0) t = pickTile(c.soil, [&](int k) { return (w.flags[(size_t)k] & TF_FARM) && !w.obj[(size_t)k]; }); if (t >= 0) goTile(t); else atB(Civic::Farm); break; }
        case Job::Fisher: { int d = nearestCivic(p.city, Civic::Dock, p.pos); if (d >= 0 && N[(size_t)c.nation].level >= 2 && rng.chance(.6f)) { p.target = -2 - d; if (go(i, B[(size_t)d].door())) break; } int t = c.fishing.empty() ? -1 : c.fishing[rng.below((u32)c.fishing.size())]; if (t >= 0) goTile(t); else fail(80); break; }
        case Job::Hunter: { int best = -1; f32 bd = 1e9f; nearAnimals(p.pos, 34, [&](int k) { const Animal& a = A[(size_t)k]; const BeastDef& d = beastDef(a.kind); if (!d.meat || (d.flags & (BF_WATER | BF_AIR | BF_BOSS)) || (a.owner >= 0 && a.owner == p.nation)) return; f32 q = dist2(p.pos, a.pos) + (f32)d.dmg * 6.f; if (q < bd) { bd = q; best = k; } }); if (best >= 0) { p.target = best; p.tk = 1; if (!go(i, A[(size_t)best].pos)) fail(); } else { vec2 t = p.pos + vec2{rng.range(-18, 18), rng.range(-18, 18)}; if (!passable(i, (int)t.x, (int)t.y) || !go(i, t)) fail(); } break; }
        case Job::Lumber: { int t = pickTile(c.trees, [&](int k) { return isTree(w.obj[(size_t)k]) && treeGrow(w.obj[(size_t)k]) >= 2; }); if (t >= 0) goTile(t); else atB(Civic::Lumber); break; }
        case Job::Miner: { int t = pickTile(c.ores, [&](int k) { u16 o = w.obj[(size_t)k]; return o >= objProp(Prop::OreStone) && o <= objProp(Prop::OreUranium); }); if (t >= 0) goTile(t); else atB(Civic::Mine); break; }
        case Job::Builder: { int best = -1; f32 bd = 1e9f; for (int b : c.bld) { const Building& q = B[(size_t)b]; if (q.done && !q.next && q.hp >= q.hpMax) continue; f32 d = dist2(p.pos, q.door()) + (f32)(q.born & 1023) * .1f; if (d < bd) { bd = d; best = b; } } if (best >= 0) { p.target = -2 - best; if (!go(i, B[(size_t)best].door())) fail(); } else atB(Civic::Workshop); break; }
        case Job::Merchant: {
            if (L(Law::Trade) && rng.chance(.45f)) { int best = -1; f32 bs = 0; for (size_t k = 0; k < C.size(); k++) { const City& t = C[k]; if (!t.alive || (int)k == p.city || atWar(t.nation, p.nation) || t.siegeBy >= 0) continue; f32 d = std::sqrt(dist2({(f32)t.cx, (f32)t.cy}, p.pos)); if (d > 240) continue; bool own = t.nation == p.nation; if (!own && !(R(p.nation, t.nation).pact & (PA_TRADE | PA_ALLY))) continue; f32 s = (own ? 24.f : 44.f) + (f32)t.pop * .12f - d * .28f + rng.f() * 34.f; if (s > bs && sameLand(p.pos, {(f32)t.cx + .5f, (f32)t.oy - .5f})) { bs = s; best = (int)k; } }
                if (best >= 0) { int e = N[(size_t)p.nation].level; setAct(i, Act::Trade, best, W_TRADE); p.veh = (u8)(1 + (int)(e <= 5 ? Vehicle::Cart : (e <= 6 ? Vehicle::Cart : (e <= 8 ? Vehicle::Truck : Vehicle::HoverCar)))); if (e < 3) p.veh = 0; p.back = (u8)art::Back::Backpack; return; } }
            atB(Civic::Market); break; }
        case Job::Crafter: case Job::Smith: atB(Civic::Workshop); break;
        case Job::Scholar: atB(Civic::School); break; case Job::Priest: atB(Civic::Temple); break; case Job::Doctor: atB(Civic::Clinic); break; case Job::Artist: atB(Civic::Tavern); break; case Job::Clerk: atB(Civic::Hall); break; case Job::Engineer: atB(Civic::Power); break;
        case Job::Guard: { int b = nearestCivic(p.city, Civic::Tower, p.pos, true); vec2 t = b >= 0 && rng.chance(.5f) ? B[(size_t)b].door() : vec2{(f32)c.cx + rng.range(-22, 22), (f32)c.cy + rng.range(-22, 22)}; if (!passable(i, (int)t.x, (int)t.y) || !go(i, t)) fail(20); break; }
        case Job::Soldier: if (rng.chance(.6f)) atB(Civic::Barracks); else { vec2 t{(f32)c.cx + rng.range(-16, 16), (f32)c.cy + rng.range(-16, 16)}; if (!passable(i, (int)t.x, (int)t.y) || !go(i, t)) fail(20); } break;
        default: fail();
    }
    (void)x;
}

void Sim::arrive(int i) {
    Person& p = P[(size_t)i]; PersonX& x = X[(size_t)i]; p.phase = 1; p.tries = 0; if (p.veh && p.army < 0 && p.act != (u8)Act::Trade) p.veh = 0; auto skill = [&](int k) { return 1.f + (f32)x.skill[k] * .008f + (f32)x.stat[JOB_DEF[p.job].stat] * .010f; };
    switch ((Act)p.act) {
        case Act::Eat: p.timer = (i16)rng.irange(16, 30); break;
        case Act::Sleep: p.timer = (i16)(70 + (255 - p.energy) / 4); if (p.home >= 0 && p.target == p.home) p.flags |= PF_INSIDE; break;
        case Act::Chat: case Act::Court: p.timer = 26; if (p.target >= 0) { p.dir = P[(size_t)p.target].pos.x > p.pos.x ? 2 : 3; emit(p.act == (u8)Act::Court ? Ev::Heart : Ev::Note, p.pos, 1.1f, .6f); } break;
        case Act::Pray: p.timer = 34; break; case Act::Study: p.timer = 60; p.flags |= PF_INSIDE; break; case Act::Play: p.timer = 44; break; case Act::Shop: p.timer = 20; break; case Act::Heal: p.timer = 80; if (p.target >= 0) p.flags |= PF_INSIDE; break;
        case Act::Deliver: p.timer = 4; break; case Act::Protest: p.timer = 90; break; case Act::Feast: p.timer = 110; break; case Act::Trade: p.timer = 40; break; case Act::Settle: case Act::Migrate: p.timer = 4; break; case Act::Mourn: p.timer = 80; break;
        case Act::Work: {
            f32 base = 60; switch ((Job)p.job) { case Job::Farmer: base = 24; break; case Job::Lumber: base = 58; break; case Job::Miner: base = 72; break; case Job::Builder: base = 34; break; case Job::Fisher: base = 70; break; case Job::Gatherer: base = 34; break; case Job::Hunter: base = 6; break; case Job::Guard: base = 26; break; default: base = 84; break; }
            p.timer = (i16)tmax(6.f, base / skill(JOB_DEF[p.job].skill));
            if (p.job == (u8)Job::Fisher && p.target <= -2) {  // 船を出す
                const Building& b = B[(size_t)(-2 - p.target)]; ivec2 s = shoreNear(b.mid(), 9, false); if (s.x >= 0) { vec2 sea{(f32)s.x + .5f, (f32)s.y + .5f}; for (int k = 0; k < 10; k++) { int gx = s.x + rng.irange(-16, 16), gy = s.y + rng.irange(-16, 16); if (w.in(gx, gy) && w.water(w.at(gx, gy)) && w.height[(size_t)w.at(gx, gy)] < w.sea - 8 && sq(gx - s.x) + sq(gy - s.y) > 36) { u8 old = p.veh; vec2 back = p.pos; p.pos = sea; p.veh = (u8)(1 + (int)(N[(size_t)p.nation].level <= 2 ? Vehicle::Raft : Vehicle::FishBoat)); if (go(i, {(f32)gx + .5f, (f32)gy + .5f})) { p.prev = p.pos; p.phase = 2; p.target = -1; return; } p.veh = old; p.pos = back; } } }
            }
            if (p.target <= -2 && p.job != (u8)Job::Builder && p.job != (u8)Job::Farmer && p.job != (u8)Job::Merchant && p.job != (u8)Job::Priest && p.job != (u8)Job::Soldier) p.flags |= PF_INSIDE;
            break; }
        default: p.timer = 30; break;
    }
}

void Sim::deliver(int i) {
    Person& p = P[(size_t)i]; if (p.city >= 0 && p.carryN) { City& c = C[(size_t)p.city]; c.res[p.carryRes] += (f32)p.carryN; c.made[p.carryRes] += (f32)p.carryN; X[(size_t)i].money += (i32)tmax(1.f, (f32)p.carryN * RES_DEF[p.carryRes].price * .4f); if (rng.chance(.25f)) emit(Ev::Coin, p.pos, 1.f, .4f); }
    p.carryN = 0; refreshLook(i);
}

void Sim::forge(int i, int city) {  // 鍛冶: いちばん装備の貧しい兵に一品を作る
    City& c = C[(size_t)city]; int lv = N[(size_t)c.nation].level; Res m = lv >= 9 && c.res[R_MYTHRIL] >= 1 ? R_MYTHRIL : (lv >= 4 ? R_IRON : (lv >= 3 ? R_COPPER : R_STONE)); if (c.res[m] < 1 || c.folk.empty()) return;
    int best = -1, slot = 0; f32 low = 1e9f; for (int k = 0; k < 16; k++) { int j = c.folk[rng.below((u32)c.folk.size())]; const Person& q = P[(size_t)j]; if (!q.adult()) continue; f32 pr = (q.job == (u8)Job::Soldier || q.job == (u8)Job::Guard ? 0.f : 30.f) - (X[(size_t)j].title ? 14.f : 0.f); for (int s = 0; s < SLOTS; s++) { f32 v = itemPower(s, X[(size_t)j].gear[s]) + pr + (f32)s * .5f; if (v < low) { low = v; best = j; slot = s; } } }
    if (best < 0) return; PersonX& x = X[(size_t)i]; Item it; constexpr u8 MAT[13] = {1, 1, 2, 4, 5, 6, 6, 7, 9, 10, 10, 11, 12}; it.mat = MAT[clamp(lv, 0, 12)]; if (m == R_MYTHRIL && rng.chance(.3f)) it.mat = 8;
    f32 q = (f32)x.skill[K_CRAFT] * .03f + (x.has(Tr::Artisan) ? 2.f : 0.f) + rng.gauss(); it.qual = (u8)clamp((int)q, 0, 9); it.kind = (u8)(slot == E_WEAPON ? (lv <= 1 ? 0 : (lv <= 2 ? rng.irange(1, 2) : (lv <= 5 ? rng.irange(1, 6) : (lv == 6 ? 7 : (lv <= 8 ? 8 : rng.irange(9, 10)))))) : (slot == E_BODY ? (lv <= 2 ? 0 : (lv <= 3 ? 1 : (lv == 4 ? 2 : (lv <= 6 ? 3 : (lv <= 8 ? 4 : 5))))) : rng.irange(0, 3))); if (q > 3 && rng.chance(.35f)) it.mod = (u8)rng.irange(1, 11);
    if (itemPower(slot, it) <= itemPower(slot, X[(size_t)best].gear[slot])) return; X[(size_t)best].gear[slot] = it; c.res[m] -= 1; refreshHp(best);
    if (it.qual >= 6 && it.mod) note(9, 0, c.nation, P[(size_t)i].pos, "名匠" + nameOf(i) + "が「" + itemName(slot, it) + "」を打ち上げた");
}

void Sim::workDone(int i) {
    Person& p = P[(size_t)i]; PersonX& x = X[(size_t)i]; if (p.city < 0) { decide(i); return; } City& c = C[(size_t)p.city]; Nation& n = N[(size_t)c.nation]; const JobDef& jd = JOB_DEF[p.job]; f32 sk = .7f + (f32)x.skill[jd.skill] * .006f + (f32)x.stat[jd.stat] * .02f; if (c.res[R_TOOLS] > (f32)c.adults * .1f) sk *= 1.15f;
    if (rng.chance(.16f) && x.skill[jd.skill] < 100) x.skill[jd.skill]++; if (p.energy > 12) p.energy = (u8)(p.energy - 12); int t = p.target; p.held = 255;
    auto carry = [&](int r, f32 v) { int q = (int)v + (rng.chance(v - std::floor(v)) ? 1 : 0); if (q <= 0) return; p.carryRes = (u8)r; p.carryN = (u8)tmin(q, 250); }; auto clearObj = [&](int k, u16 o) { w.obj[(size_t)k] = o; w.markI(k, 3); };
    vec2 tp = t >= 0 ? vec2{(f32)(t % w.w) + .5f, (f32)(t / w.w) + .5f} : p.pos; Job j = (Job)p.job; if (j == Job::None) j = Job::Gatherer;
    switch (j) {
        case Job::Gatherer: if (t >= 0) { u16 o = w.obj[(size_t)t]; if (o == objProp(Prop::BerryBushRipe)) { clearObj(t, objProp(Prop::BerryBush)); carry(R_FRUIT, 3.f * sk * n.fxOf(FX_FARM)); } else if (o == objProp(Prop::MushroomCluster)) { clearObj(t, 0); carry(R_FRUIT, 2.5f * sk); } else if (isTree(o)) carry(rng.chance(.6f) ? R_WOOD : R_FRUIT, 1.4f * sk); emit(Ev::Harvest, tp, .4f); } break;
        case Job::Farmer: if (t >= 0) { size_t k = (size_t)t; if (isCrop(w.obj[k])) { f32 f = biomeDef(w.biome[k]).fertility; clearObj(t, 0); carry(R_GRAIN, 5.2f * sk * tmax(.35f, f) * n.fxOf(FX_FARM) * AGE_DEF[(int)age].farm * (x.has(Tr::GreenThumb) ? 1.4f : 1.f)); emit(Ev::Harvest, tp, .3f, 1, 0xe8c850); c.soil.push_back(t); } else if (w.flags[k] & TF_FARM) { clearObj(t, objCrop((int)(hash32((u32)(t / w.w / 6 * 31 + t % w.w / 6)) % 4), 0)); emit(Ev::Dust, tp, 0, .3f); } } else { int lv = tierOf(n.level); if (lv >= 3) carry(R_GRAIN, 5.f * sk); } break;
        case Job::Fisher: carry(R_FISH, (p.phase == 2 || p.veh ? 4.2f : 2.4f) * sk * n.fxOf(FX_FISH) * n.fxOf(FX_FARM)); emit(Ev::Splash, p.pos, 0, .6f); break;
        case Job::Hunter: if (t >= 0 && t < (int)A.size() && A[(size_t)t].alive() && dist2(A[(size_t)t].pos, p.pos) < 60) { Animal& a = A[(size_t)t]; f32 dm = attackOf(i) * 1.4f; shoot(i, a.pos, .4f, 1); p.dir = a.pos.x > p.pos.x ? 2 : 3; int meat = beastDef(a.kind).meat; damageAnimal(t, dm, i); if (!a.alive()) carry(R_MEAT, (f32)meat * (.8f + sk * .4f)); else if (rng.chance(.9f)) { p.timer = 16; p.phase = 1; p.held = (u8)jd.tool; if (dist2(a.pos, p.pos) > 20) { go(i, a.pos); p.phase = 0; } return; } } break;
        case Job::Lumber: if (t >= 0 && isTree(w.obj[(size_t)t])) { bool replant = n.level >= 7 || p.race == (u8)Race::Sylva; u16 o = w.obj[(size_t)t]; clearObj(t, replant ? objTree(treeType(o), (int)rng.below(4), 0) : (rng.chance(.3f) ? objProp(Prop::Stump) : 0)); carry(R_WOOD, 4.2f * sk * n.fxOf(FX_WOOD)); emit(Ev::Chop, tp, .8f); } else if (t < 0) carry(R_WOOD, 2.f * sk * n.fxOf(FX_WOOD)); break;
        case Job::Miner: { f32 y = sk * n.fxOf(FX_MINE); if (t >= 0) { u16 o = w.obj[(size_t)t]; if (isProp(o)) { constexpr Res RR[8] = {R_STONE, R_COPPER, R_IRON, R_COAL, R_GOLD, R_GEM, R_MYTHRIL, R_URANIUM}; int q = o - objProp(Prop::OreStone); if (q >= 0 && q < 8) { carry(RR[q], (q == 0 ? 4.6f : (q <= 3 ? 3.2f : 1.7f)) * y); if (rng.chance(.09f)) clearObj(t, 0); else c.ores.push_back(t); } } emit(Ev::Mine, tp, .4f); } else { f32 q = rng.f(); int tr = tierOf(n.level); Res r = q < .5f ? R_STONE : (q < .66f ? R_COPPER : (q < .84f ? R_IRON : (q < .93f ? R_COAL : (q < .97f ? R_GOLD : (q < .99f ? R_GEM : (tr >= 2 ? (rng.chance(.5f) ? R_MYTHRIL : R_URANIUM) : R_STONE)))))); carry(r, 2.4f * y * (r >= R_GOLD ? .5f : 1.f)); } break; }
        case Job::Builder: if (t <= -2) { int b = -2 - t; Building& q = B[(size_t)b]; if (q.type && q.city == p.city) { f32 pw = 9.f * sk * n.fxOf(FX_BUILD); if (!q.done || q.next) { q.prog = (u16)tmin(65000.f, (f32)q.prog + pw); emit(Ev::Build, p.pos + vec2{0, .4f}, .8f); if (q.prog >= q.need) finishBuilding(b); } else if (q.hp < q.hpMax) q.hp = (i16)tmin<int>(q.hpMax, q.hp + (int)(pw * 3)); x.money += 1; } } break;
        case Job::Crafter: { int lv = n.level; f32 y = sk * n.fxOf(FX_CRAFT); auto use = [&](Res r, f32 v) { if (c.res[r] < v) return false; c.res[r] -= v; return true; }; auto put = [&](Res r, f32 v) { c.res[r] += v; c.made[r] += v; }; f32 pp = (f32)tmax(1, c.pop);
            if (lv >= 8 && c.res[R_PARTS] < pp * .5f && use(R_COPPER, .6f)) { use(R_GOLD, .15f); put(R_PARTS, 1.1f * y); } else if (c.res[R_TOOLS] < pp * .22f && (use(lv >= 4 ? R_IRON : R_STONE, .5f) || use(R_WOOD, 1))) put(R_TOOLS, 1.1f * y); else if (c.res[R_MEDICINE] < pp * .12f && lv >= 3 && use(R_FRUIT, .6f)) put(R_MEDICINE, .8f * y); else if (c.res[R_ALE] < pp * .2f && c.food() > pp && use(R_GRAIN, .8f)) put(R_ALE, 1.4f * y); else if (use(R_WOOD, .8f)) put(R_GOODS, 1.5f * y); else if (use(R_STONE, .8f)) put(R_GOODS, 1.1f * y); x.money += 2; emit(Ev::Smoke, p.pos + vec2{0, 2}, 3.f, .5f); break; }
        case Job::Smith: forge(i, p.city); x.money += 3; emit(Ev::Spark, p.pos + vec2{0, .6f}, .8f, .6f); break;
        case Job::Merchant: { f32 g = (1.2f + (f32)x.stat[S_CHA] * .06f + (x.has(Tr::Trader) ? 1.2f : 0.f)) * sk * n.fxOf(FX_TRADE); c.gold += g; x.money += 1 + (int)(g * .3f); if (rng.chance(.3f)) emit(Ev::Coin, p.pos, 1); break; }
        case Job::Scholar: { f32 g = (.30f + (f32)x.stat[S_INT] * .055f) * sk * n.fxOf(FX_LORE) * AGE_DEF[(int)age].lore * (x.has(Tr::Inventor) ? 1.6f : 1.f) * STRAT_DEF[(int)n.strat].lore; n.lore += g; c.lore += g; x.money += 2; x.renown = (u16)tmin(60000, x.renown + (rng.chance(.05f) ? 1 : 0)); break; }
        case Job::Priest: nearPeople(p.pos, 9, [&](int k) { Person& q = P[(size_t)k]; q.faith = (u8)tmin(255, q.faith + 50); PersonX& y = X[(size_t)k]; if (y.religion != x.religion && x.religion >= 0 && !y.has(Tr::Skeptic) && rng.chance(.05f * STRAT_DEF[(int)n.strat].faith)) y.religion = x.religion; }); emit(Ev::Pray, p.pos, 1.2f, .6f); x.money += 1; break;
        case Job::Doctor: { int k = 0; for (int q : c.folk) if ((P[(size_t)q].flags & PF_SICK) && k < 3 && rng.chance(.5f + (f32)x.skill[K_HEAL] * .004f)) { addTrait(q, Tr::Plague, false); remember(q, Mem::Cured, 40, x.name); k++; emit(Ev::Heal, P[(size_t)q].pos, .8f, .6f); if (c.res[R_MEDICINE] > .5f) c.res[R_MEDICINE] -= .5f; } x.money += 3; break; }
        case Job::Artist: nearPeople(p.pos, 10, [&](int k) { Person& q = P[(size_t)k]; q.fun = (u8)tmin(255, q.fun + 70); }); emit(Ev::Note, p.pos, 1.3f, 1); x.money += 2; break;
        case Job::Clerk: c.gold += .8f * sk; c.loyalty = tmin(100.f, c.loyalty + .10f * sk); x.money += 3; break;
        case Job::Engineer: { bool f = false; if (n.level >= 8 && c.res[R_URANIUM] >= .1f) { c.res[R_URANIUM] -= .1f; f = true; } else if (c.res[R_COAL] >= .5f) { c.res[R_COAL] -= .5f; f = true; } c.wealth += f ? .5f * sk : .15f; x.money += 3; break; }
        case Job::Guard: case Job::Soldier: if (rng.chance(.25f) && x.skill[K_FIGHT] < 70) x.skill[K_FIGHT]++; x.money += 1; break;
        default: break;
    }
    if (p.veh && p.job == (u8)Job::Fisher) { int d = nearestCivic(p.city, Civic::Dock, p.pos); if (d >= 0) { p.pos = p.prev = B[(size_t)d].door(); } else { ivec2 s = shoreNear(p.pos, 30, true); if (s.x >= 0) p.pos = p.prev = {(f32)s.x + .5f, (f32)s.y + .5f}; } p.veh = 0; }
    decide(i);
}

// ------------------------------------------------------------ 行動の終わり
void Sim::finish(int i) {
    Person& p = P[(size_t)i]; PersonX& x = X[(size_t)i]; City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr; p.flags &= (u16)~PF_INSIDE; Act a = (Act)p.act;
    switch (a) {
        case Act::Eat: if (c && c->food() >= .5f) { int best = 0; f32 bv = -1; for (int r = 0; r < FOODS; r++) { f32 v = c->res[r] * (rng.f() * .6f + .4f); if (c->res[r] >= .5f && v > bv) { bv = v; best = r; } } f32 need = x.has(Tr::Glutton) ? 1.5f : 1.f; c->res[best] = tmax(0.f, c->res[best] - need); p.hunger = 0; p.fun = (u8)tmin(255, p.fun + 12); if (x.money > 0) { x.money--; c->gold += .5f; } if (c->res[R_ALE] > .3f && p.adult() && ageOf(p) >= 20) { c->res[R_ALE] -= .3f; p.fun = (u8)tmin(255, p.fun + 25); } } break;
        case Act::Sleep: p.energy = (u8)(p.target >= 0 ? 255 : 210); p.hp = (i16)tmin<int>(p.hpMax, p.hp + p.hpMax / 5); break;
        case Act::Work: workDone(i); return;
        case Act::Deliver: deliver(i); break;
        case Act::Chat: if (p.target >= 0 && P[(size_t)p.target].alive() && dist2(P[(size_t)p.target].pos, p.pos) < 25) { int j = p.target; Person& q = P[(size_t)j]; PersonX& y = X[(size_t)j]; p.social = (u8)tmin(255, p.social + 120); q.social = (u8)tmin(255, q.social + 70); f32 fit = 60.f - std::fabs((f32)(x.axis[X_AGGR] - y.axis[X_AGGR])) * .4f - std::fabs((f32)(x.axis[X_CURI] - y.axis[X_CURI])) * .25f + (f32)y.stat[S_CHA] * 1.5f + rng.gauss() * 26.f; if (fit > 62 && !valid(x.buddy)) { x.buddy = ref(j); if (!valid(y.buddy)) y.buddy = ref(i); remember(i, Mem::Friend, 24, y.name); } else if (fit < -4 && !valid(x.foe)) { x.foe = ref(j); remember(i, Mem::Foe, -20, y.name); }
                if (y.religion != x.religion && y.religion >= 0 && !x.has(Tr::Skeptic) && rng.chance(.02f + (f32)y.stat[S_CHA] * .002f)) x.religion = y.religion; if (y.culture != x.culture && rng.chance(.05f)) x.culture = y.culture; int k = (int)rng.below(SKILLS); if (y.skill[k] > x.skill[k] + 10) x.skill[k]++; } break;
        case Act::Court: if (p.target >= 0) { int j = p.target; Person& q = P[(size_t)j]; PersonX& y = X[(size_t)j]; if (q.alive() && !valid(x.spouse) && !valid(y.spouse) && dist2(q.pos, p.pos) < 25 && rng.chance(.34f + (f32)x.stat[S_CHA] * .012f)) { x.spouse = ref(j); y.spouse = ref(i); remember(i, Mem::Married, 70, y.name); remember(j, Mem::Married, 70, x.name); emit(Ev::Heart, p.pos, 1.2f, 2); if (p.home < 0 && q.home >= 0) std::swap(i, j); if (P[(size_t)i].home >= 0 && P[(size_t)j].city == P[(size_t)i].city) { Building& b = B[(size_t)P[(size_t)i].home]; if (b.folk < HOUSE_CAP[b.lv]) { dropHome(j); P[(size_t)j].home = P[(size_t)i].home; b.folk++; } } decide(i); return; } } break;
        case Act::Pray: p.faith = 255; if (x.religion >= 0) { divine[religions[(size_t)x.religion].nature] += .002f; emit(Ev::Pray, p.pos, 1.2f, .5f); } p.mood = (u8)tmin(255, p.mood + 6); break;
        case Act::Study: if (rng.chance(.7f)) { int k = p.adult() ? (int)rng.below(SKILLS) : K_LORE; x.skill[k] = (u8)tmin(100, x.skill[k] + (x.has(Tr::Bright) || x.has(Tr::Genius) ? 3 : 2)); } if (rng.chance(.05f) && x.stat[S_INT] < 30) { x.stat[S_INT]++; remember(i, Mem::Learned, 20); } p.fun = (u8)tmax(0, p.fun - 8); break;
        case Act::Play: p.fun = 255; p.social = (u8)tmin(255, p.social + 40); break;
        case Act::Shop: if (c && x.money >= 20) { int sp = tmin(x.money - 10, 60); x.money -= sp; c->gold += (f32)sp * .5f; if (c->res[R_GOODS] >= 1) { c->res[R_GOODS] -= 1; p.mood = (u8)tmin(255, p.mood + 18); } p.fun = (u8)tmin(255, p.fun + 40); emit(Ev::Coin, p.pos, 1); } break;
        case Act::Heal: { f32 q = p.target >= 0 && B[(size_t)p.target].type == BT_CIVIC ? .5f : .15f; p.hp = (i16)tmin<int>(p.hpMax, p.hp + (int)((f32)p.hpMax * q)); if ((p.flags & PF_SICK) && rng.chance(q)) { addTrait(i, Tr::Plague, false); remember(i, Mem::Cured, 30); } break; }
        case Act::Migrate: if (p.target >= 0 && C[(size_t)p.target].alive) { int t = p.target; joinCity(i, t); remember(i, Mem::Moved, 10, (u32)t + 1); } break;
        case Act::Settle: if (p.target >= 0 && C[(size_t)p.target].alive) joinCity(i, p.target); break;
        case Act::Trade: if (p.target >= 0 && C[(size_t)p.target].alive && c) {
                City& t = C[(size_t)p.target]; f32 val = 0; for (int r = 0; r < RES; r++) { f32 a1 = c->res[r] / (f32)tmax(1, c->pop), b1 = t.res[r] / (f32)tmax(1, t.pop); f32 mv = clamp((a1 - b1) * 5.f, -14.f, 14.f); if (std::fabs(mv) < 1) continue; if (mv > 0) mv = tmin(mv, c->res[r] * .3f); else mv = tmax(mv, -t.res[r] * .3f); c->res[r] -= mv; t.res[r] += mv; val += std::fabs(mv) * RES_DEF[r].price; }
                f32 g = (4.f + val * .5f) * N[(size_t)c->nation].fxOf(FX_TRADE) * GOV_DEF[(int)N[(size_t)c->nation].gov].trade; c->gold += g; t.gold += g * .6f; x.money += 4 + (int)(g * .2f); if (t.nation != c->nation) { opinion(c->nation, t.nation, .7f); opinion(t.nation, c->nation, .7f); if (rng.chance(.12f)) { Nation &na = N[(size_t)c->nation], &nb = N[(size_t)t.nation]; if (nb.level > na.level) na.lore += nb.loreYear * .05f + 2; else nb.lore += na.loreYear * .05f + 2; } if (rng.chance(.1f)) x.culture = t.culture; }
                emit(Ev::Coin, p.pos, 1.2f, 1.6f); p.veh = 0; int home = p.city; p.target = home; p.act = (u8)Act::Migrate; p.phase = 0; if (!go(i, {(f32)c->cx, (f32)c->oy - .5f})) { p.pos = p.prev = {(f32)c->cx + .5f, (f32)c->oy - .5f}; p.phase = 1; p.timer = 5; } p.act = (u8)Act::Stroll; return; } break;
        case Act::Protest: if (c) { c->loyalty = tmax(0.f, c->loyalty - .25f); c->rebel++; } p.mood = (u8)tmin(255, p.mood + 12); break;
        case Act::Feast: p.fun = 255; p.social = 255; p.hunger = 0; p.mood = (u8)tmin(255, p.mood + 40); break;
        case Act::Mourn: p.mood = (u8)tmin(255, p.mood + 10); break;
        default: break;
    }
    decide(i);
}

// ------------------------------------------------------------ 戦い
f32 Sim::attackOf(int i) const { const Person& p = P[(size_t)i]; const PersonX& x = X[(size_t)i]; f32 a = 3.f + (f32)x.stat[S_STR] * .35f + (f32)x.skill[K_FIGHT] * .09f + itemPower(E_WEAPON, x.gear[0]) + itemPower(E_CHARM, x.gear[3]); if (p.nation >= 0) { const Nation& n = N[(size_t)p.nation]; a *= n.fxOf(FX_ATK) * (p.job == (u8)Job::Soldier ? 1.f + (f32)(n.level - 1) * .22f : .75f); } if (p.veh) { constexpr f32 V[art::VEHICLES] = {1, 1, 1, 2.f, 2.f, 5.f, 4.f, 5.f, 4.f, 1, 1.2f, 1, 1, 4.f, 1, 6.f, 5.f, 3.f, 8.f, 3.f, 5.f, 6.f, 4.f, 3.f, 4.f, 1}; a *= V[p.veh - 1]; } if (x.has(Tr::Hero)) a *= 1.6f; if (x.has(Tr::Chosen)) a *= 2.f; if (x.has(Tr::Mage)) a *= 1.4f; if (!p.adult()) a *= .3f; return a; }
f32 Sim::armorOf(int i) const { const Person& p = P[(size_t)i]; const PersonX& x = X[(size_t)i]; f32 a = itemPower(E_BODY, x.gear[1]) + itemPower(E_HEAD, x.gear[2]) + (f32)x.stat[S_VIT] * .12f; if (p.nation >= 0) a *= N[(size_t)p.nation].fxOf(FX_DEF); if (p.veh) { constexpr f32 V[art::VEHICLES] = {0, 0, 2, 8, 12, 40, 34, 40, 30, 1, 3, 4, 4, 34, 4, 48, 10, 6, 70, 10, 16, 20, 14, 6, 10, 10}; a += V[p.veh - 1]; } return a; }
f32 Sim::rangeOf(int i) const { const Person& p = P[(size_t)i]; if (p.veh) { constexpr f32 V[art::VEHICLES] = {2, 2, 2, 7, 9, 14, 16, 13, 10, 1, 1, 1, 1, 9, 2, 10, 17, 14, 9, 8, 8, 3, 8, 7, 20, 1}; return V[p.veh - 1]; } switch ((Held)p.held) { case Held::Bow: return 7.5f; case Held::Musket: return 8; case Held::Rifle: return 9.5f; case Held::LaserGun: return 10.5f; case Held::Wand: return 7; case Held::Spear: case Held::Halberd: return 1.7f; default: return 1.25f; } }
void Sim::shoot(int i, vec2 to, f32 z, f32 dmg) {
    const Person& p = P[(size_t)i]; if (shots.size() > 3000) return; f32 r = rangeOf(i); if (r < 3) return; Sk k = Sk::Arrow; if (p.veh) { Vehicle v = (Vehicle)(p.veh - 1); k = v == Vehicle::Catapult ? Sk::Rock : (v == Vehicle::Bomber ? Sk::Bomb : (v == Vehicle::Rocket || v == Vehicle::Fighter || v == Vehicle::Helicopter ? Sk::Missile : (v == Vehicle::HoverTank || v == Vehicle::Mech || v == Vehicle::HoverShip || v == Vehicle::Drone ? Sk::Laser : (v <= Vehicle::WarGalley ? Sk::Arrow : Sk::Shell)))); } else switch ((Held)p.held) { case Held::Musket: case Held::Rifle: k = Sk::Bullet; break; case Held::LaserGun: k = Sk::Laser; break; case Held::Wand: k = Sk::Fireball; break; default: break; }
    vec3 a{p.pos.x, p.pos.y, p.veh - 1 >= (int)Vehicle::Airship ? 5.f : .7f}; vec2 d = to - p.pos; f32 l = tmax(.3f, length(d)); constexpr f32 V[(int)Sk::COUNT] = {.95f, 2.6f, 1.5f, 5.f, .8f, 1.2f, .75f, .9f, 1.4f, .6f, .6f}; f32 v = V[(int)k], T = l / v; bool arc = k == Sk::Arrow || k == Sk::Rock || k == Sk::Shell; Shot s; s.pos = a; s.vel = {d.x / T, d.y / T, (z - a.z) / T + (arc ? .018f * T : 0)}; s.kind = (u8)k; s.dmg = (u8)clamp(dmg, 0.f, 255.f); s.nation = p.nation; s.owner = i; s.life = T; s.rad = k == Sk::Shell || k == Sk::Missile || k == Sk::Bomb || k == Sk::Rock ? 1.6f : 0; shots.push_back(s);
    if (k == Sk::Bullet || k == Sk::Shell) emit(Ev::Shot, p.pos, a.z, k == Sk::Shell ? 2.f : .7f);
}
void Sim::fight(int i) {
    Person& p = P[(size_t)i]; if (p.cool) p.cool--; vec2 tp; bool ok = false; f32 rad = .4f;
    if (p.tk == 0) { ok = p.target >= 0 && p.target < (int)P.size() && P[(size_t)p.target].alive() && !(P[(size_t)p.target].flags & PF_ABOARD); if (ok) tp = P[(size_t)p.target].pos; }
    else if (p.tk == 1) { ok = p.target >= 0 && p.target < (int)A.size() && A[(size_t)p.target].alive(); if (ok) { tp = A[(size_t)p.target].pos; rad = beastDef(A[(size_t)p.target].kind).size * .5f; } }
    else { ok = p.target >= 0 && B[(size_t)p.target].type && B[(size_t)p.target].hp > 0; if (ok) { tp = B[(size_t)p.target].mid(); rad = (f32)B[(size_t)p.target].size * .6f; } }
    f32 r = rangeOf(i) + rad, d2 = ok ? dist2(tp, p.pos) : 1e9f;
    if (!ok || d2 > 900 || --p.timer <= 0) { int t = threatNear(i, 13); if (t == -1) { p.act = (u8)Act::Idle; p.phase = 1; p.timer = 3; if (p.army >= 0) p.act = (u8)Act::March; return; } p.tk = t >= 0 ? 0 : 1; p.target = t >= 0 ? t : -2 - t; p.timer = 120; return; }
    if (d2 > r * r) { vec2 d = normalize(tp - p.pos); f32 s = speedOf(i) * 1.15f; vec2 q = p.pos + d * s; bool fly = p.veh - 1 >= (int)Vehicle::Airship; int ti = w.clampAt((int)q.x, (int)q.y); bool boat = p.veh && p.veh - 1 <= (int)Vehicle::Submarine; if (fly || (boat ? w.water(ti) : w.land(ti))) p.pos = q; else { d = {-d.y, d.x}; q = p.pos + d * s; ti = w.clampAt((int)q.x, (int)q.y); if (boat ? w.water(ti) : w.land(ti)) p.pos = q; else p.timer = (i16)tmin<int>(p.timer, 2); } p.dir = std::fabs(d.x) > std::fabs(d.y) ? (d.x > 0 ? 2 : 3) : (d.y > 0 ? 1 : 0); p.anim = 0; return; }
    p.dir = std::fabs(tp.x - p.pos.x) > std::fabs(tp.y - p.pos.y) ? (tp.x > p.pos.x ? 2 : 3) : (tp.y > p.pos.y ? 1 : 0);
    if (p.cool) { p.anim = p.cool > 8 ? 2 : 0; return; }
    p.anim = 1; p.cool = (u8)(p.veh ? 26 : (rangeOf(i) > 3 ? 20 : 14)); const PersonX& x = X[(size_t)i]; f32 dm = attackOf(i) * (.75f + rng.f() * .5f) * (x.has(Tr::Tactician) ? 1.15f : 1.f); if (rng.chance(.05f + (f32)x.stat[S_DEX] * .004f + (x.has(Tr::Lucky) ? .1f : 0.f))) dm *= 2;
    if (rangeOf(i) > 3) { shoot(i, tp, p.tk == 2 ? 1.f : .5f, 1); if (p.veh || rng.chance(.2f)) {} }
    if (p.tk == 0) damage(p.target, dm * 12.f / (12.f + armorOf(p.target)), "戦い", p.nation, i); else if (p.tk == 1) damageAnimal(p.target, dm, i, p.nation); else damageBuilding(p.target, dm * (p.veh ? 1.6f : .7f), x.has(Tr::Mage));
    if (p.veh && p.veh - 1 != (int)Vehicle::Drone && p.tk != 2) nearPeople(tp, 1.8f, [&](int k) { if (k != p.target && atWar(P[(size_t)k].nation, p.nation)) damage(k, dm * .35f, "砲撃", p.nation, i); });
}

// ------------------------------------------------------------ 欲求 (16 tick ごと)
void Sim::needs(int i) {
    Person& p = P[(size_t)i]; PersonX& x = X[(size_t)i]; const f32 age = ageOf(p); City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
    auto dec = [&](u8& v, int k) { v = (u8)tmax(0, v - k); }; bool bot = p.race == (u8)Race::Automa;
    if (p.status) { if (--p.status == 0) p.flags &= (u16)~(PF_SHIELD | PF_HASTE | PF_FROZEN); }
    if (L(Law::Hunger) && p.act != (u8)Act::Sleep) p.hunger = (u8)tmin(255, p.hunger + (bot ? 7 : (x.has(Tr::Glutton) ? 16 : 11)));
    if (p.act != (u8)Act::Sleep) dec(p.energy, bot ? 4 : 7); dec(p.social, x.has(Tr::Loner) ? 2 : 4); dec(p.fun, 4); dec(p.faith, 3);
    if (p.hunger >= 250) { p.hp = (i16)(p.hp - tmax(1, p.hpMax / 20)); if (rng.chance(.1f)) remember(i, Mem::Starved, -30); if (p.hp <= 0) { kill(i, "飢え"); return; } } else if (p.hp < p.hpMax && p.hunger < 190) p.hp = (i16)tmin<int>(p.hpMax, p.hp + (x.has(Tr::Regen) ? p.hpMax / 8 : 1 + p.hpMax / 90));
    if (p.energy == 0 && p.act != (u8)Act::Sleep && p.army < 0 && p.act != (u8)Act::Fight) { setAct(i, Act::Sleep, -1, W_TIRED); return; }
    if (!p.adult() && age >= 14) { p.flags |= PF_ADULT; if (p.sex == 0 && rng.chance(.25f)) p.beard = (u8)(art::HAIR_BEARD + rng.below(4)); refreshHp(i); refreshLook(i); }
    if (L(Law::Aging) && age > lifespan(i) && !x.has(Tr::Ageless)) { kill(i, bot ? "部品の寿命" : "老衰"); return; }
    if (p.flags & PF_SICK) { p.hp = (i16)(p.hp - tmax(1, p.hpMax / 38)); if (p.hp <= 0) { kill(i, "疫病"); return; } if (L(Law::Plague) && rng.chance(.35f)) nearPeople(p.pos, 2.4f, [&](int j) { if (j != i && rng.chance(.16f)) infect(j); }); if (rng.chance(.012f)) { addTrait(i, Tr::Plague, false); remember(i, Mem::Cured, 20); } }
    if (p.flags & PF_BURN) { p.hp = (i16)(p.hp - tmax(3, p.hpMax / 10)); emit(Ev::Fire, p.pos, .5f, .5f); if (p.hp <= 0) { kill(i, "炎"); return; } if (rng.chance(.4f)) p.flags &= (u16)~PF_BURN; }
    int t = w.clampAt((int)p.pos.x, (int)p.pos.y); bool flyer = p.veh && p.veh - 1 >= (int)Vehicle::Airship, boat = p.veh && p.veh - 1 <= (int)Vehicle::Submarine;
    if (!flyer && !(p.flags & PF_ABOARD)) {
        if (w.flags[(size_t)t] & TF_LAVA) { if (!x.has(Tr::FireProof)) { damage(i, 60, "溶岩"); if (!P[(size_t)i].alive()) return; } } else if (w.fire[(size_t)t] && !x.has(Tr::FireProof)) p.flags |= PF_BURN;
        if (!boat && w.deep(t)) { p.flags |= PF_SWIM; if (p.race != (u8)Race::Nerea) { dec(p.energy, 16); if (p.energy < 20) { damage(i, (f32)p.hpMax * .16f, "おぼれた"); if (!P[(size_t)i].alive()) return; } } if (p.pathI >= p.pathN && p.act != (u8)Act::March) { ivec2 s = shoreNear(p.pos, 26, true); if (s.x >= 0) { p.pathN = 1; p.pathI = 0; p.px[0] = (u16)s.x; p.py[0] = (u16)s.y; p.gx = p.px[0]; p.gy = p.py[0]; p.phase = 0; p.act = (u8)Act::Stroll; } } } else p.flags &= (u16)~PF_SWIM;
        if (p.home < 0 && !x.has(Tr::FrostProof) && !bot && coldNow((int)p.pos.x, (int)p.pos.y) > .93f && rng.chance(.12f)) { damage(i, (f32)p.hpMax * .10f, "寒さ"); if (!P[(size_t)i].alive()) return; }
    }
    // 気分
    f32 m = 60.f + (f32)(255 - p.hunger) * .22f + (f32)p.energy * .10f + (f32)p.social * .13f + (f32)p.fun * .15f + (x.religion >= 0 ? (f32)p.faith * .06f : 6.f); if (c) m += (f32)(p.home >= 0 ? B[(size_t)p.home].lv * 3 + 4 : -26) + (c->siegeBy >= 0 ? -30.f : 0.f); if (p.nation >= 0) { const Nation& n = N[(size_t)p.nation]; m += (n.fx[FX_JOY]) * 26.f - (n.tax - .2f) * 90.f - n.tired * .3f + (GOV_DEF[(int)n.gov].joy - 1.f) * 60.f; }
    m += AGE_DEF[(int)this->age].joy * 1.5f + (x.has(Tr::Optimist) ? 24.f : 0.f) - (x.has(Tr::Gloomy) ? 24.f : 0.f); if (p.job == 0 && p.adult() && age < 60) m -= 10; for (int k = 0; k < 3; k++) if (yearI() - x.mem[k].year <= 3) m += (f32)x.mem[k].emo * .25f;
    p.mood = (u8)clamp((int)((f32)p.mood * .9f + clamp(m, 0.f, 255.f) * .1f), 0, 255);
    // 子どもが生まれる (母親側だけで判定)
    if (p.sex == 1 && c && p.home >= 0 && L(Law::Births) && age >= 18 && age < 18 + raceDef(p.race).life * .36f && valid(x.spouse) && !x.has(Tr::Barren) && p.hunger < 200) {
        int cap = c->beds + 3; if (c->pop < cap + 2 && pop < popCap) { f32 r = .030f * raceDef(p.race).fert * AGE_DEF[(int)this->age].birth * (x.has(Tr::Fertile) ? 1.8f : 1.f) * (x.kids >= 4 ? .35f : 1.f) * (c->food() > (f32)c->pop * .6f ? 1.f : .25f) * (c->level >= 7 ? .62f : 1.f) * (c->pop < 40 ? 1.7f : 1.f); if (rng.chance(r)) { int dad = x.spouse.i; int k = spawnPerson(B[(size_t)p.home].door(), p.race, (int)rng.below(2), 0, p.city, i, dad); if (k >= 0) { PersonX& me = X[(size_t)i]; me.kids++; X[(size_t)dad].kids++; births++; remember(i, Mem::Child, 60, X[(size_t)k].name); remember(dad, Mem::Child, 60, X[(size_t)k].name); Building& b = B[(size_t)P[(size_t)i].home]; P[(size_t)k].home = P[(size_t)i].home; b.folk++; emit(Ev::Birth, P[(size_t)k].pos, .8f); if (X[(size_t)dad].title == (u8)Title::Ruler || me.title == (u8)Title::Ruler) addTrait(k, Tr::Royal); } } }
    }
}

// ------------------------------------------------------------ 毎 tick
void Sim::updatePeople() {
    const int n = (int)P.size(), slot = (int)(tick & 15);
    for (int i = 0; i < n; i++) {
        Person& p = P[(size_t)i]; if (!(p.flags & PF_ALIVE)) continue;
        if ((i & 15) == slot) { needs(i); if (!P[(size_t)i].alive()) continue; if (!(p.flags & (PF_INSIDE | PF_ABOARD)) && p.act != (u8)Act::Fight && p.act != (u8)Act::Flee && p.adult() && !(p.flags & PF_FROZEN)) { bool arm = p.job == (u8)Job::Soldier || p.job == (u8)Job::Guard; int t = threatNear(i, arm ? 11.f : 6.f); if (t != -1) { const PersonX& x = X[(size_t)i]; bool brave = arm || x.has(Tr::Brave) || x.has(Tr::Hero) || x.axis[X_AGGR] > 45; if (x.has(Tr::Coward) || x.has(Tr::Pacifist)) brave = arm && rng.chance(.5f); if (brave) { p.tk = t >= 0 ? 0 : 1; setAct(i, Act::Fight, t >= 0 ? t : -2 - t, W_BRAVE); } else setAct(i, Act::Flee, t, W_DANGER); } } }
        if (p.flags & (PF_FROZEN | PF_ABOARD)) continue;
        if (p.act == (u8)Act::Fight) { fight(i); continue; } if (p.act == (u8)Act::March) continue;
        if (p.phase != 1) {  // 移動中
            if (p.pathI < p.pathN) { if ((p.act == (u8)Act::Chat || p.act == (u8)Act::Court) && p.target >= 0 && dist2(P[(size_t)p.target].pos, p.pos) < 2.2f) { stop(p); arrive(i); } continue; }
            vec2 g{(f32)p.gx + .5f, (f32)p.gy + .5f}; if (dist2(p.pos, g) > 3.2f) { if (((i + (int)tick) & 3) == 0) repath(i); continue; }
            if (p.phase == 2) { p.phase = 1; p.timer = 60; continue; } arrive(i); continue;
        }
        if (--p.timer <= 0) finish(i);
    }
}

// ------------------------------------------------------------ 説明文
std::string Sim::memText(int i, int k) const {
    const MemItem& m = X[(size_t)i].mem[k]; auto nm = [&] { return personName(P[(size_t)i].race, (int)(m.who >> 3) & 1, m.who); }; auto cn = [&] { return m.who && m.who - 1 < C.size() ? C[m.who - 1].name : std::string("どこか"); }; auto nn = [&] { return m.who && m.who - 1 < N.size() ? N[m.who - 1].name : std::string("敵国"); };
    switch ((Mem)m.kind) {
        case Mem::Born: return m.who ? cn() + "で生まれた" : "この世に生まれた"; case Mem::Married: return "結婚した"; case Mem::Child: return "子どもが生まれた"; case Mem::LostSpouse: return "伴侶を失った"; case Mem::LostChild: return "子を失った"; case Mem::LostParent: return "親を失った"; case Mem::LostFriend: return "親友を失った"; case Mem::Battle: return nn() + "との戦いに出た"; case Mem::Won: return nn() + "との戦いに勝った"; case Mem::Wounded: return "深手を負った"; case Mem::Starved: return "ひどい空腹に苦しんだ"; case Mem::Moved: return cn() + "へ引っ越した"; case Mem::Hired: return "新しい仕事についた"; case Mem::Crowned: return "国を任された"; case Mem::Miracle: return "神の奇跡を見た"; case Mem::Wrath: return "神の怒りを見た"; case Mem::Friend: return "親友ができた"; case Mem::Foe: return "許せない相手ができた"; case Mem::Learned: return "学びが実を結んだ"; case Mem::Invented: return "大きな発明をした"; case Mem::Conquered: return nn() + "に町を奪われた"; case Mem::Founded: return cn() + "を築いた"; case Mem::Sick: return "疫病にかかった"; case Mem::Cured: return "病が治った"; case Mem::Feast: return "祝宴を楽しんだ"; case Mem::Betrayed: return "裏切られた"; case Mem::Homeless: return "家を失った"; case Mem::Slew: return "強敵を倒した"; case Mem::Hero: return "英雄と呼ばれるようになった"; default: return ""; }
    (void)nm;
}
std::string Sim::thought(int i) const {
    const Person& p = P[(size_t)i]; const PersonX& x = X[(size_t)i]; const City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr; std::string t;
    if (p.act == (u8)Act::March) { const Army* a = p.army >= 0 ? &armies[(size_t)p.army] : nullptr; return a && a->target >= 0 ? C[(size_t)a->target].name + "を目指して進む。" + (x.has(Tr::Coward) ? "本当は帰りたい…" : (x.axis[X_AGGR] > 30 ? "早く戦いたい" : "必ず生きて帰る")) : "隊列を整えて命令を待っている"; }
    switch (x.why) {
        case W_HUNGRY: t = "お腹が空いてきた。何か食べよう"; break; case W_STARVE: t = "空腹で倒れそうだ…食べ物を探さないと"; break; case W_TIRED: t = "くたくただ。ひと眠りしたい"; break; case W_NIGHT: t = "もう暗い。家に帰って休もう"; break; case W_DUTY: t = "今日も仕事をこなそう"; break; case W_DILIGENT: t = "働くのが好きだ。もうひと頑張り"; break; case W_NEEDFOOD: t = "町の食べ物が足りない。急いで集めなければ"; break; case W_LONELY: t = "誰かと話したい気分だ"; break; case W_BORED: t = "退屈だ。気晴らしに行こう"; break; case W_FAITH: t = x.religion >= 0 ? religions[(size_t)x.religion].name + "の祈りの時間だ" : "祈りたい"; break; case W_LOVE: t = "気になる人に会いに行こう"; break; case W_HURT: t = "傷が痛む。手当てをしよう"; break; case W_SICK: t = "体がだるい…診てもらわないと"; break; case W_RICH: t = "お金がたまった。何を買おうかな"; break; case W_CURIOUS: t = "あの先には何があるんだろう"; break; case W_DANGER: t = "危ない！逃げなきゃ"; break; case W_BRAVE: t = "ここで食い止める！"; break; case W_ANGRY: t = c ? c->name + "の暮らしにはもう我慢できない" : "我慢できない"; break; case W_NOHOME: t = "帰る場所がない。落ち着ける町を探そう"; break; case W_GRIEF: t = "あの人のことを思い出している"; break; case W_LEARN: t = "もっと知りたい。学びに行こう"; break; case W_KID: t = "あそぼう！"; break; case W_TRADE: t = p.target >= 0 && p.act == (u8)Act::Trade ? C[(size_t)p.target].name + "なら高く売れるはずだ" : "いい取引ができた"; break; case W_FEAST: t = "めでたい日だ。みんなで祝おう"; break; case W_MAD: t = "……ウウ……"; break; case W_NEEDBUILD: t = "建てかけの家を仕上げよう"; break; case W_FRONTIER: t = "新しい土地で暮らしを始めるんだ"; break; default: t = "ぼんやりと空を見ている"; break;
    }
    return t;
}

}  // namespace gb::sim
