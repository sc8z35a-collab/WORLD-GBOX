// 世界の営み。1 tick ごとに住民・動物・都市・国家・自然を進める
#pragma once
#include <deque>
#include <mutex>
#include <unordered_map>

#include "engine/core/bytes.h"
#include "engine/core/jobs.h"
#include "game/sim/defs.h"

namespace gb::sim {

struct Ref { i32 i = -1; u32 uid = 0; };
constexpr int tierOf(int level) { return level >= 9 ? 3 : (level >= 6 ? 2 : (level >= 3 ? 1 : 0)); }   // 公共施設の 4 段階

// ---- 住民 ----
enum class Act : u8 { Idle, Stroll, Eat, Sleep, Work, Deliver, Chat, Court, Pray, Study, Play, Shop, Heal, Flee, Fight, March, Settle, Migrate, Trade, Mourn, Protest, Feast, Panic, Possessed, COUNT };
constexpr int ACTS = (int)Act::COUNT;
extern const char* const ACT_NAME[ACTS];
enum class Mem : u8 { None, Born, Married, Child, LostSpouse, LostChild, LostParent, LostFriend, Battle, Won, Wounded, Starved, Moved, Hired, Crowned, Miracle, Wrath, Friend, Foe, Learned, Invented, Conquered, Founded, Sick, Cured, Feast, Betrayed, Homeless, Slew, Hero, COUNT };
struct MemItem { u8 kind = 0; i8 emo = 0; i16 year = 0; u32 who = 0; };   // who: 名前の種 (人) や国番号+1
enum PFlag : u16 { PF_ALIVE = 1, PF_ADULT = 2, PF_INSIDE = 4, PF_ABOARD = 8, PF_SICK = 16, PF_FAV = 32, PF_SWIM = 64, PF_SHIELD = 128, PF_HASTE = 256, PF_FROZEN = 512, PF_BURN = 1024, PF_ZEALOT = 2048 };
enum class Title : u8 { None, Mayor, Ruler, Heir, General, Hero, Prophet };

struct Person {
    vec2 pos, prev;
    u32 uid = 0;
    i32 city = -1, nation = -1, home = -1, work = -1, target = -1, army = -1, born = 0;
    i16 hp = 100, hpMax = 100, timer = 0; u16 flags = 0;
    u8 act = 0, phase = 0, race = 0, sex = 0, job = 0, veh = 0, dir = 0, anim = 0;
    u8 hunger = 0, energy = 255, social = 200, faith = 120, fun = 200, mood = 160;   // hunger だけ大きいほど悪い
    u8 cool = 0, carryRes = 0, carryN = 0, pathN = 0, pathI = 0, status = 0;          // status: 効果の残り (x16 tick)
    u8 outfit = 0, hair = 0, hat = 255, held = 255, back = 255, beard = 255;
    u8 dye[4] = {};
    u16 px[12] = {}, py[12] = {}, gx = 0, gy = 0; u8 tries = 0, tk = 0;   // gx,gy: 最終目的地 / tk: 標的の種類 (0 人 1 動物 2 建物)
    bool alive() const { return flags & PF_ALIVE; }
    bool adult() const { return flags & PF_ADULT; }
};
struct PersonX {
    u64 traits = 0;
    u8 stat[STATS] = {}, skill[SKILLS] = {}; i8 axis[AXES] = {};
    Ref father, mother, spouse, buddy, foe;
    u32 name = 0, fam = 0; i32 money = 0, culture = -1, religion = -1;
    u16 kills = 0, kids = 0, renown = 0; u8 title = 0, epi = 0;
    Item gear[SLOTS]; MemItem mem[8];
    u8 opt[3] = {}, optS[3] = {}; u8 why = 0;       // 直前の判断: 候補と点数、理由
    bool has(Tr t) const { return traits >> (int)t & 1; }
};

// ---- 建物・都市 ----
enum BType : u8 { BT_NONE, BT_HOUSE, BT_CIVIC, BT_WONDER };
struct Building {
    u8 type = 0, kind = 0, lv = 0, race = 0, var = 0, size = 4, done = 0, next = 0, dye1 = 0, dye2 = 0, burning = 0, gone = 0;
    i32 x = 0, y = 0, city = -1; u32 uid = 0;
    i16 hp = 100, hpMax = 100; u16 prog = 0, need = 1, folk = 0, staff = 0; i32 born = 0;
    vec2 door() const { return {(f32)x + (f32)size * .5f, (f32)y - .45f}; }
    vec2 mid() const { return {(f32)x + (f32)size * .5f, (f32)y + (f32)size * .5f}; }
};
struct City {
    bool alive = false; u32 uid = 0; std::string name; i32 nation = -1, founder = -1, culture = -1, religion = -1; u8 race = 0;
    i32 cx = 0, cy = 0, ox = 0, oy = 0, founded = 0, hall = -1; Ref mayor;   // ox,oy: 区画格子の原点
    f32 res[RES] = {}, made[RES] = {}, gold = 0;
    std::vector<i32> bld, folk;
    int pop = 0, adults = 0, soldiers = 0, beds = 0, jobless = 0, homeless = 0, zones = 0, jobs[JOBS] = {}, want[JOBS] = {}, civ[art::CIVICS] = {};
    f32 joy = 60, loyalty = 80, health = 80, wealth = 0, defend = 0, lore = 0; u8 level = 1;
    std::vector<i32> trees, ores, ripe, soil, bush, fishing, land; int sites = 0, fields = 0;   // land: 領土の区画番号
    i32 siegeBy = -1; f32 siege = 0; i32 lastSettle = 0, rebel = 0, scan = 0; f32 plague = 0;
    std::string plan;
    f32 food() const { return res[0] + res[1] + res[2] + res[3]; }
};

// ---- 国家 ----
enum Pact : u8 { PA_MET = 1, PA_TRADE = 2, PA_PEACE = 4, PA_ALLY = 8, PA_VASSAL = 16, PA_WAR = 32 };  // VASSAL: a が b に従う
struct Rel { f32 op = 0; u8 pact = 0; i32 truce = 0; f32 grudge = 0; };
struct Why { std::string text; f32 v = 0; };
struct Nation {
    bool alive = false; u32 uid = 0; std::string name, base; u8 race = 0, banner = 0; u32 col0 = 0, col1 = 0;
    i32 capital = -1, culture = -1, religion = -1, founded = 0; Ref ruler, heir; u32 dynasty = 0; i32 rulerSince = 0; int rulers = 0;
    std::vector<i32> cities; Gov gov = Gov::Tribe; Strat strat = Strat::Welfare; Rank rank = Rank::CityState;
    u8 level = 1, curTech = 0; u64 techs = 0; f32 lore = 0, loreYear = 0; bool broken = false;   // broken: 限界突破
    f32 gold = 0, tax = .2f, draft = .12f; i8 order = -1; bool patron = false;                  // order: 神託で決めた方針
    int pop = 0, soldiers = 0, peak = 0; f32 power = 0, army = 0, econ = 0, share = 0, threat = 0, tired = 0, joy = 60; i32 threatBy = -1, lord = -1;
    f32 fx[FXS] = {}; std::vector<Why> why; std::string plan; i32 lastWar = -9999, nextThink = 0; u32 nukes = 0;
    std::vector<f32> hist;     // 年ごとの人口
    f32 fxOf(Fx f) const { return 1.f + fx[f]; }
};
struct War { bool alive = false; std::vector<i32> a, b; i32 start = 0, goal = -1, cause = 0; f32 score = 0; int deadA = 0, deadB = 0; std::string name; };
struct Army {
    bool alive = false; u32 uid = 0; i32 nation = -1, city = -1, target = -1, war = -1; Ref general; std::vector<i32> men;
    u8 state = 0; bool sail = false; vec2 pos, dir; std::vector<ivec2> route; int at = 0; i32 wait = 0, born = 0; f32 morale = 100;
};
struct Culture { bool alive = false; std::string name; u8 race = 0; u32 col = 0, bits = 0; i32 born = 0; int count = 0; };
struct Religion { bool alive = false; std::string name; u8 nature = 0; u32 col = 0, bits = 0; i32 born = 0, holy = -1; Ref founder; int count = 0; };

// ---- 生き物・飛び道具・災い ----
struct Animal {
    vec2 pos, prev, goal; u32 uid = 0; i32 born = 0, target = -1, owner = -1; i16 hp = 1, hpMax = 1, timer = 0; u16 flags = 0;
    u8 kind = 0, state = 0, dir = 0, anim = 0, hunger = 0, cool = 0, scale = 64, status = 0;   // owner: 国 (飼いならし・操られ)
    bool alive() const { return flags & PF_ALIVE; }
};
enum class Sk : u8 { Arrow, Bullet, Shell, Laser, Fireball, Missile, Rock, Ice, Holy, Bomb, Nuke, COUNT };
struct Shot { vec3 pos, vel; u8 kind = 0; u8 dmg = 0; i32 nation = -1, owner = -1; f32 life = 1, rad = 0; };
enum class Hz : u8 { Tornado, Meteor, Quake, BlackHole, Cloud, Storm, Laser, Tsunami, Volcano, Portal, Heal, Antimatter, Virus, Locust, Snow, Acid, Rain, Ash, Quell, COUNT };
struct Hazard { Hz kind = Hz::Cloud; vec2 pos, vel; f32 life = 0, r = 0, p = 0, z = 0; u32 seed = 0; i32 nation = -1; };

// 描画・音へ渡す出来事
enum class Ev : u8 { Hit, Blood, Smoke, Dust, Fire, Spark, Boom, BigBoom, Nuke, Splash, Heal, Magic, Curse, Bolt, Level, Build, Crumble, Chop, Mine, Coin, Heart, Note, Zzz, Pray, Snow, Beam, Ring, Birth, Death, Shot, Cheer, Harvest, COUNT };
struct FxEv { Ev kind; vec2 pos; f32 z = 0, p = 1; u32 col = 0xffffff; };

struct Chron { i32 tick = 0; u8 kind = 0, big = 0; i32 nation = -1; vec2 pos; std::string text; };  // kind: 記号の番号
struct Stat1 { i32 year = 0; int pop = 0, beasts = 0, cities = 0, nations = 0, houses = 0, wars = 0, deaths = 0, births = 0, level = 0; };

class Paths;

class Sim {
public:
    Sim(); ~Sim();
    World w; JobSystem* js = nullptr;
    std::vector<Person> P; std::vector<PersonX> X; std::vector<Building> B; std::vector<City> C; std::vector<Nation> N;
    std::vector<War> wars; std::vector<Army> armies; std::vector<Culture> cultures; std::vector<Religion> religions; std::vector<Animal> A;
    std::vector<Shot> shots; std::vector<Hazard> hazards; std::vector<FxEv> fx; std::deque<Chron> log; std::vector<Stat1> hist;
    std::vector<u16> zone; std::vector<Rel> rel; bool zoneDirty = true;
    i64 tick = 0; Rng rng; Age age = Age::Sun; i32 ageEnd = 0; bool law[LAWS] = {}; int fixedLight = -1; f32 rainK = 0, stormK = 0, snowK = 0;
    int pop = 0, beasts = 0, houses = 0, births = 0, deaths = 0, topLevel = 1; int popCap = 12000, beastCap = 4000; u32 uidNext = 1;
    f32 divine[5] = {};           // 神の行い (慈愛・畏怖・自然・理・戦)。信仰の性格を決める
    std::string worldName; GenParams gen; std::function<void()> yield;   // 長い処理の切れ目で呼ぶ

    void create(const GenParams& p, JobSystem& j, const std::function<void(f32, const char*)>& prog);
    void step();
    f32 year() const { return (f32)tick / YEAR; }
    int yearI() const { return (int)(tick / YEAR) + 1; }
    f32 season() const { return std::fmod((f32)tick / YEAR * 4.f, 4.f); }
    bool L(Law l) const { return law[(int)l]; }
    f32 coldNow(int x, int y) const;    // いまの寒さ 0..1

    // 住民
    int spawnPerson(vec2 at, int race, int sex, f32 ageY, int city, int mom = -1, int dad = -1);
    void kill(int i, const char* cause, int byNation = -1, int byPerson = -1);
    f32 ageOf(const Person& p) const { return (f32)(tick - p.born) / YEAR; }
    f32 lifespan(int i) const;
    std::string nameOf(int i) const; std::string fullName(int i) const; std::string titleOf(int i) const;
    bool valid(Ref r) const { return r.i >= 0 && r.i < (int)P.size() && P[(size_t)r.i].uid == r.uid && P[(size_t)r.i].alive(); }
    Ref ref(int i) const { return {i, i >= 0 ? P[(size_t)i].uid : 0}; }
    void remember(int i, Mem m, int emo, u32 who = 0);
    void addTrait(int i, Tr t, bool on = true);
    void refreshLook(int i); void refreshHp(int i, bool heal = false);
    f32 statOf(int i, int s) const { return (f32)X[(size_t)i].stat[s]; }
    f32 attackOf(int i) const; f32 armorOf(int i) const; f32 rangeOf(int i) const; f32 speedOf(int i) const;
    void damage(int i, f32 d, const char* cause, int byNation = -1, int byPerson = -1);
    std::string thought(int i) const; std::string memText(int i, int k) const;
    bool go(int i, vec2 to, bool exact = false); void stop(Person& p) { p.pathN = p.pathI = 0; }
    void setAct(int i, Act a, int target, int why); void decide(int i);
    void joinCity(int i, int c); void leaveCity(int i); void dropHome(int i); void dropWork(int i);
    void infect(int i);

    // 動物
    int spawnAnimal(int kind, vec2 at, f32 ageY = 2, int owner = -1);
    void killAnimal(int i, int byPerson = -1); void damageAnimal(int i, f32 d, int byPerson = -1, int byNation = -1);

    // 建物・都市・国家
    int addBuilding(int city, u8 type, u8 kind, u8 lv, int x, int y, bool instant); void removeBuilding(int b, bool rubble); void damageBuilding(int b, f32 d, bool fire = false);
    void finishBuilding(int b); const char* buildingName(const Building& b) const;
    int foundCity(int nation, int race, vec2 at, const std::vector<int>& folk); void razeCity(int c); void setCityNation(int c, int n, const char* how);
    int foundNation(int race, vec2 at, int people); int newNation(int race, int culture, int religion); void endNation(int n, const char* why);
    int cityAt(int x, int y) const { return w.in(x, y) ? (int)zone[(size_t)((y / ZONE) * (w.w / ZONE) + x / ZONE)] - 1 : -1; }
    int nationAt(int x, int y) const { int c = cityAt(x, y); return c >= 0 ? C[(size_t)c].nation : -1; }
    Rel& R(int a, int b) { return rel[(size_t)(a * MAXN + b)]; } const Rel& R(int a, int b) const { return rel[(size_t)(a * MAXN + b)]; }
    bool atWar(int a, int b) const { return a >= 0 && b >= 0 && a != b && (R(a, b).pact & PA_WAR); }
    bool ally(int a, int b) const { return a >= 0 && b >= 0 && (a == b || (R(a, b).pact & (PA_ALLY | PA_VASSAL)) || (R(b, a).pact & PA_VASSAL)); }
    void opinion(int a, int b, f32 d) { if (a < 0 || b < 0 || a == b) return; Rel& r = R(a, b); r.op = clamp(r.op + d, -100.f, 100.f); }
    bool declareWar(int a, int b, int goalCity, int cause); void endWar(int w, int winner, const char* how); void makePeace(int a, int b);
    void ally2(int a, int b, bool on); void vassal(int a, int lord, bool on);
    void grantTech(int n, int t, bool quiet = false); void refreshNation(int n); f32 winChance(int a, int b) const;
    void think(int n); void crown(int n, int person); int newCulture(int race, int from); int newReligion(int founder, int nature);
    static constexpr int MAXN = 256;
    std::string rankText(const Nation& n) const { return RANK_NAME[(int)n.rank]; }

    // 自然と災い
    void ignite(int tile, int power = 40); void extinguish(int tile); void explode(vec2 at, f32 r, f32 dmg, int byNation = -1, bool fire = true, f32 dig = 0);
    void clearTile(int tile); void setBiome(int tile, Biome b); void setLand(int tile, int h); void addLava(int tile); void shove(vec2 at, f32 r, f32 k);
    void hazard(Hz k, vec2 at, f32 life, f32 r, f32 p = 1, vec2 vel = {}, int nation = -1); void changeAge(Age a);
    void emit(Ev k, vec2 p, f32 z = 0, f32 v = 1, u32 col = 0xffffff) { if (fx.size() < 4000) fx.push_back({k, p, z, v, col}); }
    void note(int kind, int big, int nation, vec2 at, std::string t);
    template <class F> void nearPeople(vec2 at, f32 r, F f) { scanGrid(gridP, nextP, at, r, [&](int i) { if (P[(size_t)i].alive() && dist2(P[(size_t)i].pos, at) <= r * r) f(i); }); }
    template <class F> void nearAnimals(vec2 at, f32 r, F f) { scanGrid(gridA, nextA, at, r, [&](int i) { if (A[(size_t)i].alive() && dist2(A[(size_t)i].pos, at) <= r * r) f(i); }); }
    int pickPerson(vec2 at, f32 r) const; int pickAnimal(vec2 at, f32 r) const;
    void rebuildGrid(); void terrainChanged(int x, int y) { regDirty = true; w.mark(x, y); }
    void crownHero(int i); void breakLimit(int n);
    f32 night() const;                // 夜の深さ 0..1
    bool passable(int i, int x, int y) const;
    f32 storeCap(const City& c) const { return 160.f + (f32)c.civ[(int)Civic::Store] * 260.f * (f32)(1 + tierOf(c.level)); }
    f32 warmth = 0;                   // 時代による気温のずれ
    bool sameLand(vec2 a, vec2 b);    // 歩いて行けるか
    bool findRoute(vec2 a, vec2 b, bool water, std::vector<ivec2>& out);
    ivec2 shoreNear(vec2 a, int r, bool landSide);
    bool save(ByteWriter& o) const; bool load(ByteReader& r);
    void labelZones(); void census();
    std::vector<ivec2> sitesFor(int race, int n);  // 住みやすい場所

    struct Perf { f32 people = 0, animals = 0, city = 0, nation = 0, env = 0, total = 0; } perf;
    Paths* paths = nullptr; bool regDirty = true;
private:
    friend class Paths;
    static constexpr int GC = 8; int gw = 0, gh = 0; std::vector<i32> gridP, nextP, gridA, nextA, freeP, freeA, freeB;
    template <class F> void scanGrid(const std::vector<i32>& g, const std::vector<i32>& nx, vec2 at, f32 r, F f) {
        if (g.empty()) return; int x0 = tmax(0, (int)((at.x - r) / GC)), x1 = tmin(gw - 1, (int)((at.x + r) / GC)), y0 = tmax(0, (int)((at.y - r) / GC)), y1 = tmin(gh - 1, (int)((at.y + r) / GC));
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) for (int i = g[(size_t)(y * gw + x)]; i >= 0;) { int n = nx[(size_t)i]; f(i); i = n; }
    }
    void movePeople(); void updatePeople(); void needs(int i); void finish(int i); void arrive(int i); void fight(int i); void workStart(int i); void workDone(int i); void deliver(int i); int nearestCivic(int city, Civic k, vec2 at, bool random = false);
    void updateAnimals(); void animalThink(int i); void updateShots(); void updateHazards(); void updateFire(); void updateLand(); void updateWeather(); void naturalEvents();
    void cityTick(int c); void cityPlan(int c); void cityJobs(int c); void cityScan(int c); void cityTrade(int c); void citySettle(int c); void cityGrow(int c); void cityUnrest(int c); bool findLot(int c, int cells, int& x, int& y, int kind);
    void nationTick(int n); void research(int n); void chooseStrategy(int n); void diplomacy(int n); void raiseArmy(int n, int war); void armyTick(int a); void disband(int a); void updateWars(); void succession(int n); void faithTick(int n);
    void yearly(); void capture(int c, int nation, int army); int threatNear(int i, f32 r); void shoot(int i, vec2 to, f32 z, f32 dmg); void forge(int i, int city); void repath(int i);
    bool claim(int c, int zx, int zy); bool addField(int c); void layRoad(int c, int x, int y); u8 roadKind(const City& c) const; void prepareGround(int x, int y, int s);
    std::vector<i32> burning_; std::vector<i32> lava_; bool lastRoad_ = false; std::vector<u32> zstamp_; u32 zgen_ = 0;
};

u32 nationColor(int k);
constexpr bool nearDoor(vec2 p, vec2 d) { return (p.x - d.x) * (p.x - d.x) + (p.y - d.y) * (p.y - d.y) < 2.2f; }
struct Cost { f32 wood = 0, stone = 0, metal = 0, goods = 0, parts = 0, myth = 0; };
Cost houseCost(int lv); Cost civicCost(int kind, int tier);

}  // namespace gb::sim
