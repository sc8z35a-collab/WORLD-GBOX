// 世界の営み。1 tick ごとに外の人・動物・災いを、月 1 回ずつ住民・街・国を進める
// 絵・音・画面のことは何も知らない。同じ種と同じ神の操作なら、どの速さでも同じ世界になる
#pragma once
#include <deque>
#include <map>

#include "engine/core/bytes.h"
#include "engine/core/jobs.h"
#include "game/sim/data.h"
#include "game/sim/defs.h"
#include "game/sim/log.h"

namespace gb::sim {

struct Ref {
    i32 i = -1;
    u32 uid = 0;
};

// ------------------------------------------------------------ 住民
enum class Act : u8 {
    Inside,  // 建物の中 (まとめた計算)
    Home,
    Stroll,
    Play,
    Chat,
    Court,
    Market,
    Pray,
    Rest,  // 帰り道と用事
    Farm,
    Gather,
    Fish,
    Hunt,
    Chop,
    Mine,
    Build,
    Haul,
    Patrol,
    Plant,
    Dig,
    Study,  // 仕事
    Trade,
    Migrate,
    Settle,
    March,  // 旅
    Fight,
    Flee,
    Heal,
    Mourn,
    Protest,
    Feast,
    Possessed,
    COUNT
};
constexpr int ACTS = (int)Act::COUNT;
extern const char* const ACT_NAME[ACTS];

enum WhyId : u8 {  // 行動の理由。文は thought() で作る
    W_NONE,
    W_HUNGRY,
    W_STARVE,
    W_TIRED,
    W_NIGHT,
    W_DUTY,
    W_DILIGENT,
    W_NEEDFOOD,
    W_LONELY,
    W_BORED,
    W_FAITH,
    W_LOVE,
    W_HURT,
    W_SICK,
    W_RICH,
    W_CURIOUS,
    W_DANGER,
    W_BRAVE,
    W_ANGRY,
    W_NOHOME,
    W_ORDER,
    W_GRIEF,
    W_LEARN,
    W_KID,
    W_JOBLESS,
    W_FRONTIER,
    W_TRADE,
    W_FEAST,
    W_NEEDBUILD,
    W_FEAR,
    W_MISS,
    W_CITY,
    W_HARVEST,
    W_CLEAN,
    W_DIG,
    W_FADE,
    WHYN
};
enum class Mem : u8 {
    None,
    Born,
    Married,
    Child,
    LostSpouse,
    LostChild,
    LostParent,
    LostFriend,
    Battle,
    Won,
    Wounded,
    Starved,
    Moved,
    Hired,
    Crowned,
    Miracle,
    Wrath,
    Friend,
    Foe,
    Learned,
    Invented,
    Conquered,
    Founded,
    Sick,
    Cured,
    Feast,
    Betrayed,
    Homeless,
    Slew,
    Hero,
    Gift,
    Warp,
    PlotWon,
    PlotLost,
    Caught,
    COUNT
};
struct MemItem {
    u8 kind = 0;
    i8 emo = 0;
    i32 month = 0;
    u32 who = 0;
};  // who: 人の名前の種、または台帳の番号

enum PFlag : u16 {
    PF_ALIVE = 1,
    PF_ADULT = 2,
    PF_OUT = 4,
    PF_ABOARD = 8,
    PF_SICK = 16,
    PF_FAV = 32,
    PF_SWIM = 64,
    PF_BURN = 128,
    PF_GIFT = 256,
    PF_MILITIA = 512,
    PF_TRAVEL = 1024,
    PF_PLOT = 2048,
    PF_OLD = 4096,
    PF_NOTED = 8192  // GIFT: 神が授けた物がある / NOTED: 台帳にのっている
};
enum class Title : u8 { None, Mayor, Ruler, Heir, General, Hero, Prophet };

struct Person {  // 毎 tick さわる分
    vec2 pos, prev;
    u32 uid = 0;  // 一生変わらない番号
    i32 city = -1, nation = -1, home = -1, work = -1;
    i32 at = -1;  // いまいる建物 (-1 = 外)
    i32 target = -1, army = -1;
    i32 born = 0;   // 生まれた月
    i32 goal = -1;  // 旅の行き先の街
    i16 hp = 100, hpMax = 100, timer = 0;
    u16 flags = 0, last = 0;  // last: 出てきた建物の番号+1
    u8 act = 0, phase = 0, race = 0, sex = 0, job = 0, veh = 0, dir = 0, anim = 0;
    u8 hunger = 0, social = 180, faith = 120, fun = 180, mood = 160;  // hunger は食べていない月数
    u8 cool = 0, carry = 0, pathN = 0, pathI = 0, tries = 0, tk = 0;  // carry: 資源+1 / tk: 標的の種類 (0 人 1 動物 2 建物)
    u8 outfit = 0, hair = 0, hat = 255, held = 255, back = 255, beard = 255, dye[4] = {}, stun = 0;  // stun: しびれて動けない残り (tick)
    u16 px[12] = {}, py[12] = {}, gx = 0, gy = 0;                                                    // 道の折れ点と最終目的地
    bool alive() const { return flags & PF_ALIVE; }
    bool adult() const { return flags & PF_ADULT; }
    bool inside() const { return at >= 0; }
};
constexpr int MEMS = 8, WHYS = 3;
struct PersonX {              // 月 1 回さわる分
    u8 tr[TRAIT_SLOTS] = {};  // 自然に持つ特性 (0 = 空き)
    i16 mod[MODS] = {};       // 特性の効果の合計 (変わったときだけ計算)
    u8 stat[STATS] = {}, skill[SKILLS] = {};
    i8 axis[AXES] = {};
    u32 father = 0, mother = 0, spouse = 0, buddy = 0, foe = 0;  // 住民の番号 (亡くなっても残る)
    u32 name = 0, fam = 0;
    i32 money = 0, culture = -1, religion = -1, plot = -1;
    i32 wed = 0, lastKid = 0;  // 結婚した月, 最後に子が生まれた月
    u16 kills = 0, kids = 0, renown = 0;
    u8 title = 0, epi = 0, sick = 0, why = 0, fights = 0;  // sick: 病の残りの月。治った後は、かからない残りの月 / why: いまの行動の理由
    Item gear[SLOTS];
    MemItem mem[MEMS];
    u8 opt[WHYS] = {}, optS[WHYS] = {};  // 考えた行動と点数 (上位 3 つ)
    bool has(int t) const {
        for (u8 q : tr)
            if (q == t) return true;
        return false;
    }
};

// 神の手で授けた物。住民と動物の番号ごとに、授かった分だけ持つ
enum Status : u8 { ST_CHEER, ST_SLEEP, ST_BRAVE, ST_FEAR, ST_HIDE, ST_BIG, ST_SMALL, ST_GUARD, STATUSES };
constexpr int CREATURE_POWERS = 24;
struct Gift {
    std::vector<u8> traits;    // 授けた特性 (数の上限なし)
    std::vector<Item> arms;    // 授けた武器 (何本でも)
    u32 powers = 0;            // 生き物の力 24 種
    i32 until[STATUSES] = {};  // 状態が切れる月 (0 = なし, -1 = ずっと)
    i32 i = -1;
    bool beast = false, all = false;  // i: 番号の手がかり (使う前に uid で確かめる) / all: 武器を全部同時に使う
    u8 shield = 0, bomb = 0, wear[3] = {255, 255, 255};
    u16 bombs = 0;  // shield: 材料 / bomb: 爆弾の種類 1..31 / wear: 服・帽子・背中 (255 = なし)
    u8 split = 0, mimic = 255, view = 0;
    u16 grow = 0;
    i32 cool =
        0;  // split: 分かれた回数 / mimic: まねている姿 / view: 村の受けとめ (0 まだ 1 守り神 2 怪物) / grow: 育った大きさ / cool: 次に力を使える tick
    // 授けたときに 1 回だけ計算しておく物 (refreshGift)
    Item weapon, far;
    f32 sum = 0, reach = 0;                  // 近い相手・遠い相手に一番合う 1 本 / 全部同時のときの力の合計と届く距離
    f32 spd = 1, atk = 1, def = 1, vit = 1;  // 動物の速さ・攻撃・守り・体力の倍率
    bool armed() const { return !arms.empty(); }
    bool empty() const {
        if (!traits.empty() || !arms.empty() || powers || shield || bombs) return false;
        for (u8 q : wear)
            if (q != 255) return false;
        for (i32 u : until)
            if (u) return false;
        return true;
    }
};
struct Undo {
    u32 uid = 0;
    bool beast = false, had = false;
    Gift before;
};  // 神の手を元に戻すための写し (10 回分)
struct Charm {
    u32 uid = 0;
    i32 until = 0, owner = -1;
};  // 心を通わせた魔物。until の月に元の持ち主へ戻る
struct Steer {
    u32 uid = 0;
    bool beast = false;
    u8 act = 0;
    vec2 dir;
};  // 乗り移って動かしている相手。act: 1 = 攻撃
struct GodMark {
    i32 month = -99999;
    vec2 at;
};  // 同じ力の記録を続けて書かないための目印

// ------------------------------------------------------------ 建物と街
enum BType : u8 { BT_NONE, BT_HOUSE, BT_FAC, BT_WONDER };
enum Work : u8 { WK_NONE, WK_NEW, WK_RENEW, WK_FLOOR, WK_REBUILD };  // 工事: 新築, 改修, 増築, 建て替え
struct Building {
    u8 type = 0, kind = 0, stage = 1, race = 0, var = 0, size = 4, done = 0, dye1 = 0, dye2 = 0, burning = 0;
    u8 floors = 1, work = 0, next = 0, look = 0;  // look: 国の性格の飾り (0 なし 1 交易 2 自然 3 軍事)
    u16 cap = 0, folk = 0, hp = 1, hpMax = 1, staff = 0;
    u16 prog = 0, need = 1;  // 工事の進み (1/16 か月)
    i32 x = 0, y = 0, city = -1, born = 0, fixed = 0, store = -1;
    u32 uid = 0;       // born: 建てた月 / fixed: 最後に手入れした月
    u16 left[3] = {};  // 木・石・金属の材料
    u32 fam[5] = {};   // 最近住んだ 5 家族
    vec2 door() const { return {(f32)x + (f32)size * .5f, (f32)y - .45f}; }
    vec2 mid() const { return {(f32)x + (f32)size * .5f, (f32)y + (f32)size * .5f}; }
    int lv() const { return STAGE_DEF[stage].lv; }
};
struct Store {
    i32 b = -1;
    u32 amt[RES] = {};
    u32 cap = 0;
};  // 倉庫 1 つの中身。水・電気・ガスの施設は amt[0] だけを使う

enum class Ok : u8 { Chop, Mine, Farm, Fish, Gather, Hunt, Build, Haul, Plant, Clean, Dig, COUNT };
struct Order {
    u8 kind = 0, need = 1, taken = 0, done = 0;
    i32 at = 0;
};  // 今月の仕事の注文。at: タイル、建物、動物の番号

enum PlanId : u8 {
    PL_NONE,
    PL_REST,
    PL_SIEGE,
    PL_WORK,
    PL_HOUSE,
    PL_FIELD,
    PL_FAC,
    PL_LACK,
    PL_NOLOT,
    PL_REBUILD,
    PL_RENEW,
    PL_WONDER,
    PL_CORE,
    PL_CROWD,
    PL_FIX
};  // 街の方針
enum Flow : u8 { FL_WATER, FL_ELEC, FL_GAS, FLOWS };
enum Svc : u8 { SV_FUN, SV_FAITH, SV_HEALTH, SV_LEARN, SV_SHOP, SV_SAFE, SVCS };  // 街の行き届き具合 0..1
struct City {
    bool alive = false;
    u32 uid = 0;
    std::string name;
    u8 race = 0;
    i32 nation = -1, founder = -1, culture = -1, religion = -1;
    i32 cx = 0, cy = 0, ox = 0, oy = 0, founded = 0, hall = -1;
    Ref mayor;  // ox, oy: 区画の格子の原点
    // 文明レベル: 街ごとに持ち、街の中と国の中で別々に広まる
    u8 level = 1, step = 0, know = 255, hear = 0, learn = 0;      // learn: 次の Lv を学んでいる
    f32 res[RES] = {}, made[RES] = {}, used[RES] = {}, gold = 0;  // made / used: 先月の量
    f32 flow[FLOWS] = {}, flowIn[FLOWS] = {}, flowOut[FLOWS] = {},
        flowOk[FLOWS] = {1, 1, 1};         // 水・電気・ガスのたくわえ, 作った量, 使う量, 届いた割合
    f32 eat = 1, fed = 1, svc[SVCS] = {};  // eat: 食べる量の割合 (足りないと減らす) / fed: 先月食べられた人の割合
    std::vector<i32> bld, folk, land;      // land: 領土の区画番号
    int pop = 0, adults = 0, kids = 0, soldiers = 0, beds = 0, jobless = 0, homeless = 0, sick = 0, outN = 0;
    int jobs[JOBS] = {}, want[JOBS] = {}, fac[FACS] = {};
    f32 pow[JOBS] = {};  // pow: 職ごとの働く力の合計
    f32 joy = 60, loyalty = 80, wealth = 0, foodMonths = 1, lore = 0, crowd = 0;
    std::vector<i32> trees, ores, bush, shore, soil;
    std::vector<Order> orders;
    u32 ord0[(int)Ok::COUNT + 1] = {};  // ord0: 種類ごとの始まり
    u16 oreN[8] = {}, game = 0;         // 近くの鉱石の数 (石 銅 鉄 石炭 金 宝石 ミスリル ウラン), 狩れる動物の数
    int sites = 0, fields = 0, size = 0, peak = 0;  // size: 0 集落 1 村 2 町 3 都市 4 大都市 5 巨大都市
    i32 siegeBy = -1, keyBy = -1, lastSettle = 0, lastRebel = 0, plan = 0, planA = 0, famine = 0, plague = 0;
    f32 siege = 0;  // plan: いまの方針 (文は見せるときに作る)
    f32 quota12 = 0, quotaR = 0;
    u16 called = 0;               // 今年の建て替えと改修の残り枠 (軒)
    u16 automa[8] = {};           // オートマの型ごとの数
    i32 dark = 0, seen = -99999;  // dark: 電気が止まっている月 (この月まで) / seen: 神の力を最後に見た月
    f32 food() const { return res[0] + res[1] + res[2] + res[3]; }
};

// ------------------------------------------------------------ 国
enum Pact : u8 { PA_MET = 1, PA_TRADE = 2, PA_PEACE = 4, PA_ALLY = 8, PA_VASSAL = 16, PA_WAR = 32 };  // VASSAL: a が b に従う
struct Rel {
    f32 op = 0, grudge = 0;
    u8 pact = 0;
    i32 truce = 0, since = 0;
};
struct Why {
    u8 kind = 0;
    f32 v = 0;
    i32 a = 0;
};  // 判断の理由。文は見せるときに作る
struct Nation {
    bool alive = false;
    u32 uid = 0;
    std::string name, base;
    u8 race = 0, banner = 0;
    u32 col0 = 0, col1 = 0;
    i32 capital = -1, culture = -1, religion = -1, founded = 0, rulerSince = 0;
    Ref ruler, heir;
    u32 dynasty = 0;
    int rulers = 0;
    std::vector<i32> cities;
    Gov gov = Gov::Tribe;
    Strat strat = Strat::Welfare;
    Rank rank = Rank::CityState;
    // 研究: 5 つの技術で次の Lv を見つける。12 の後は中間の段階、12-5 の後は道と段
    u8 level = 1, step = 0, curTech = 0;
    u64 techs = 0;
    f32 study = 0, pace = 1;  // study: いまの研究の進み 0..1 / pace: 先月の速さ (1 = 標準)
    u8 road = 0;
    u32 tier = 0;
    std::vector<u8> ways;
    f32 wfx[WXS] = {};  // 選んだ道, 段, 分かれ道で選んだ枝の並び, 効果の合計
    f32 gold = 0, tax = .2f, draft = .06f;
    i8 order = -1;
    bool patron = false;
    i32 orderEnd = 0;  // order: 神託で決めた方針 (orderEnd の月まで)
    int pop = 0, soldiers = 0, peak = 0;
    f32 power = 0, army = 0, econ = 0, share = 0, threat = 0, tired = 0, joy = 60;
    i32 threatBy = -1, lord = -1, prey = -1, lost = -1;  // prey: 勝てそうな国 / lost: 失った街
    f32 fx[FXS] = {};
    std::vector<Why> why;
    std::vector<f32> hist;  // hist: 年ごとの人口
    u8 alt[3] = {}, altS[3] = {};
    i32 stratSince = 0, lastWar = -99999, lastArmy = -99999, nextThink = 0, lastVote = 0;
    f32 freeLand = 0;         // 時刻はすべて月
    i32 plotAt[PLOTS + 1];    // くわだての種類ごとに、最後に決着した月。すぐには同じことをくり返さない
    u8 rule[RULE_LOCAL + 1];  // 国だけのルール (255 = 世界と同じ)
    Nation() {
        std::fill(std::begin(rule), std::end(rule), RULE_UNSET);
        std::fill(std::begin(plotAt), std::end(plotAt), -99999);
    }
    f32 fxOf(Fx f) const { return 1.f + fx[f]; }
    int way() const { return ways.empty() ? 0 : ways.back(); }
};
struct War {
    bool alive = false;
    std::vector<i32> a, b;
    i32 start = 0, goal = -1, cause = 0;
    u32 log = 0;
    f32 score = 0;
    int deadA = 0, deadB = 0;
    std::string name;
};
enum ArmySt : u8 { AR_GATHER, AR_MARCH, AR_SIEGE, AR_BACK, AR_SETTLE };
struct Army {  // 軍と開拓団。先頭が道を進み、兵はその足あとをたどる
    bool alive = false;
    u8 state = 0, mode = 0, heavy = 0;
    u32 uid = 0;
    i32 nation = -1, city = -1, target = -1, war = -1;
    Ref general;
    std::vector<i32> men;  // mode: 0 歩き 1 トラック 2 船 / heavy: 大砲や戦車の数
    vec2 pos, step;
    std::vector<vec2> trail;
    std::vector<ivec2> route;
    i32 at = 0, sea0 = 0, sea1 = 0;  // route[sea0..sea1) は海の上
    u8 pn = 0, pi = 0, tries = 0, rest = 0, jam = 0;
    u16 px[24] = {}, py[24] = {};
    i32 wait = 0, hold = 0, born = 0, size0 = 0;
    f32 pace = .17f;  // wait: 集まる・足止め・包囲の長さ / hold: 岸で待った長さ / rest: 次に道をさがすまで / jam: 道が見つからなかった回数
};

struct CultDef {
    const char* name;
    const char* note;
    Fx fx, fx2;
    f32 v, v2;
};
constexpr int CULTS = 8, FAITHS = 6;
extern const CultDef CULT_DEF[CULTS], FAITH_DEF[FAITHS];  // 文化 8 種, 宗教 6 系統
struct Culture {
    bool alive = false;
    std::string name;
    u8 race = 0, kind = 0;
    u32 col = 0;
    i32 born = 0;
    int count = 0;
};
struct Religion {
    bool alive = false;
    std::string name;
    u8 kind = 0;
    u32 col = 0;
    i32 born = 0, holy = -1, from = -1;
    int count = 0;
};

enum PlotWhy : u8 { PW_AMBI, PW_RULER, PW_LIFE, PW_HOMELAND, PW_FEAR, PW_WAR, PW_ENVY, PW_CURIO, PW_KIN, PW_GRUDGE, PW_GOD, PWS };  // 始めた理由
extern const char* const PLOT_WHY[PWS];
struct Plot {  // 進行中のくわだて。aim: 種類ごとに、国か街の番号
    bool alive = false;
    u8 kind = 0, why = 0;
    bool god = false, ready = false;
    f32 prog = 0, leak = 0;
    u32 uid = 0;
    i32 nation = -1, city = -1, aim = -1, start = 0;
    Ref lead;
    std::vector<u32> who;
};

// ------------------------------------------------------------ 終わらない文明
struct Colony {
    bool alive = false;
    u32 uid = 0;
    std::string name;
    i32 nation = -1, born = 0;
    u8 kind = 0, level = 1;
    u32 far = 0;
    f32 pop = 0, tie = 1;
};  // 星の街。tie: 国とのつながり
struct Jump {
    i32 back = 0, city = -1, nation = -1;
    vec2 pos;
    std::vector<Person> p;
    std::vector<PersonX> x;
};  // 未来へ跳んだ人。back の月に、年を取らずに現れる

// ------------------------------------------------------------ 生き物・飛び道具・災い・残骸
enum BeastSt : u8 {
    BS_IDLE,
    BS_WALK,
    BS_EAT,
    BS_FLEE,
    BS_CHASE,
    BS_STRIKE,
    BS_SLEEP,
    BS_RAID,
    BS_FOLLOW,
    BS_POSSESS
};  // 休む 歩く 食べる 逃げる 追う おそう 眠る 街へ向かう ついて行く 乗り移られ
constexpr u16 PF_REBORN = PF_PLOT;  // 動物だけの印: 一度よみがえった
struct Animal {
    vec2 pos, prev, goal;
    u32 uid = 0;
    i32 born = 0, target = -1, owner = -1;
    i16 hp = 1, hpMax = 1, timer = 0;
    u16 flags = 0, run = 0;  // run: 追いかけた長さ
    u8 kind = 0, state = 0, dir = 0, anim = 0, hunger = 0, cool = 0, scale = 64, tk = 0,
       stun = 0;  // owner: 国 (飼いならし・操られ) / tk: 標的の種類 (0 人 1 動物 2 建物 3 地面) / scale: 64 = 1 倍
    bool alive() const { return flags & PF_ALIVE; }
};
enum class Sk : u8 { Arrow, Bullet, Shell, Laser, Fireball, Missile, Rock, Ice, Holy, Bomb, COUNT };
struct Shot {
    vec3 pos, vel;
    u8 kind = 0;
    f32 dmg = 0;
    i32 nation = -1, owner = -1;
    f32 life = 1, rad = 0;
};
enum class Hz : u8 {
    Tornado,
    Meteor,
    Quake,
    BlackHole,
    Cloud,
    Storm,
    Laser,
    Tsunami,
    Volcano,
    Portal,
    Heal,
    Virus,
    Locust,
    Snow,
    Acid,
    Rain,
    Ash,
    Quell,
    Fuse,
    Boom,
    Mine,
    Barrel,
    Mist,
    Still,
    Ward,
    COUNT
};  // ふれると爆発, 転がるたる, 毒の霧, 止まった時間, 守りの結界
struct Hazard {
    Hz kind = Hz::Cloud;
    vec2 pos, vel;
    f32 life = 0, r = 0, p = 0, z = 0;
    u32 seed = 0, cause = 0;
    i32 nation = -1, k = 0;
    u8 what = 0, size = 3;
    vec2 to;
};  // what: 爆弾の種類 (0 = ただの爆発) / to: もう 1 つの場所

enum class Rm : u8 { Stump, Burnt, Wood, Rubble, Ruin, Big, Bone, COUNT };  // 切り株, 焼けた幹, 木くず, がれき, 廃墟, 高い建物の跡, 骨
struct Remain {
    Rm kind = Rm::Rubble;
    u8 n = 1, size = 1, stage = 1;
    bool burnt = false, digging = false;
    i32 x = 0, y = 0, born = 0, city = -1;
    u16 left[3] = {};
};
struct Ruin {
    bool alive = false, dug = false;
    i32 x = 0, y = 0, born = 0, city = 0, nation = 0;
    u8 level = 1, race = 0, prog = 0;
    u32 log = 0;
};  // city, nation: 台帳の番号

// ------------------------------------------------------------ 描画・音へ渡す出来事
enum class Ev : u8 {
    Hit,
    Smoke,
    Dust,
    Fire,
    Spark,
    Boom,
    BigBoom,
    Splash,
    Heal,
    Magic,
    Curse,
    Bolt,
    Level,
    Build,
    Crumble,
    Chop,
    Mine,
    Coin,
    Heart,
    Note,
    Zzz,
    Pray,
    Snow,
    Beam,
    Ring,
    Birth,
    Death,
    Shot,
    Cheer,
    Harvest,
    Rocket,
    Warp,
    Firework,
    COUNT
};
struct FxEv {
    Ev kind;
    vec2 pos;
    f32 z = 0, p = 1;
    u32 col = 0xffffff;
};

struct Stat1 {
    i32 year = 0;
    int pop = 0, beasts = 0, cities = 0, nations = 0, houses = 0, wars = 0, deaths = 0, births = 0, level = 0;
};

// 神の操作と設定の変更。受け取った tick の先頭で適用し、同じ物を操作の記録へ書く
struct Cmd {
    i64 tick = 0;
    u16 op = 0;
    i32 a = 0, b = 0, c = 0;
    f32 x = 0, y = 0, r = 0, x2 = 0, y2 = 0;
    std::string s;
};  // 中身の決まりは powers.h

class Paths;
struct Cost {
    f32 wood = 0, stone = 0, metal = 0, goods = 0, parts = 0, rare = 0;
    Cost operator*(f32 k) const { return {wood * k, stone * k, metal * k, goods * k, parts * k, rare * k}; }
};
Cost buildCost(int stage, f32 people);  // その段階で people 人分の建物を建てる材料
f32 facPeople(int type, int kind, int stage);

class Sim {
public:
    Sim();
    ~Sim();
    World w;
    JobSystem* js = nullptr;
    std::vector<Person> P;
    std::vector<PersonX> X;
    std::vector<Building> B;
    std::vector<City> C;
    std::vector<Nation> N;
    std::vector<Store> S;
    std::vector<War> wars;
    std::vector<Army> armies;
    std::vector<Culture> cultures;
    std::vector<Religion> religions;
    std::vector<Animal> A;
    std::vector<Shot> shots;
    std::vector<Hazard> hazards;
    std::vector<Remain> remains;
    std::vector<Ruin> ruins;
    std::vector<Plot> plots;
    std::vector<Colony> colonies;
    std::vector<Jump> jumps;
    std::map<u32, Gift> gifts;
    std::map<u32, std::string> nick;  // nick: 神がつけた名前
    std::vector<Undo> undo;
    std::vector<Charm> charms;
    Steer steer;
    GodMark mark_[160];
    std::vector<u16> zone;
    std::vector<Rel> rel;
    std::vector<Stat1> hist;
    History log;
    std::vector<FxEv> fx;
    bool zoneDirty = true;

    i64 tick = 0, skyEnd = 0;
    Rng rng;
    u64 seed = 1;
    Pace pace = Pace::Normal;
    Age age = Age::Sun;
    i32 ageEnd = 0;
    u8 ruleW[RULES] = {}, ruleR[art::RACES][RULE_LOCAL + 1];
    f32 rainK = 0, rainTo = 0, stormK = 0, warmth = 0, smog = 0,
        divine[FAITHS] =
            {};  // rainTo: 雨の強さが近づく先 / warmth: 季節と時代の暖かさ / smog: 世界の汚れ 0..100 / divine: 神の行いの積み重ね。信仰の系統を決める
    int pop = 0, beasts = 0, houses = 0, births = 0, deaths = 0, topLevel = 1, automaN = 0, popCap = 30000, beastCap = 20000;
    u32 uidNext = 1;
    std::string worldName;
    GenParams gen;
    std::function<void()> yield;  // yield: 長い処理の切れ目で呼ぶ

    // ---- 進める
    void create(const GenParams& p, JobSystem& j, const std::function<void(f32, const char*)>& prog, Pace pc = Pace::Normal, int startLv = 1,
        int people = 300);
    void step();
    void push(const Cmd& c) { queue.push_back(c); }
    void flush();  // たまった命令を今すぐ使う。止めている間に呼んでも、次の step() の先頭で使うのと同じ結果になる
    u64 hash() const;  // 世界の中身の指紋。1 倍と 5 倍、保存の前後を比べる
    void save(ByteWriter& o) const;
    bool load(ByteReader& r, JobSystem& j);  // 保存は tick が 32 の倍数の所で行う (safePoint)
    bool safePoint() const { return tick % 32 == 0 && queue.empty(); }
    std::vector<Cmd> queue, done;  // done: 操作の記録

    // ---- 時間
    i32 month() const { return (i32)(tick / MONTH); }
    i64 year() const { return tick / YEAR; }
    int moy() const { return (int)(tick / MONTH % YM); }  // 0 = 春の初め
    int season() const {
        int s = ruleW[RU_SEASON];
        return s ? s - 1 : moy() / 3;
    }
    f32 seasonF() const {
        int s = ruleW[RU_SEASON];
        return s ? (f32)(s - 1) + .5f : std::fmod((f32)(tick % YEAR) / (YEAR / 4.f), 4.f);
    }
    f32 dayF() const { return (f32)((tick + MONTH * 3 / 10) % MONTH) / MONTH; }  // 0 真夜中 .25 夜明け .5 正午 .75 日暮れ。世界は朝から始まる
    f32 night() const;                                                           // 夜の深さ 0..1
    f32 lenK() const { return PACE_K[(int)pace]; }
    bool myTurn(int i) const { return (int)(tick % MONTH) == i % MONTH; }
    f32 coldNow(int x, int y) const;  // いまの寒さ 0..1

    // ---- ルール: 国 → 種族 → 世界の順に、狭い範囲を優先する
    int rule(int r) const { return ruleW[r]; }
    int rule(int r, int nation, int race = -1) const {
        if (r <= RULE_LOCAL) {
            if (nation >= 0 && N[(size_t)nation].rule[r] != RULE_UNSET) return N[(size_t)nation].rule[r];
            if (race < 0 && nation >= 0) race = N[(size_t)nation].race;
            if (race >= 0 && ruleR[race][r] != RULE_UNSET) return ruleR[race][r];
        }
        return ruleW[r];
    }
    void setRule(int r, int v, int nation = -1, int race = -1);

    // ---- 歴史
    i32 nameN(int n);
    i32 nameC(int c);
    i32 nameP(int i);  // 台帳に入れて番号をもらう
    u32 note(Lk k, int big, vec2 at, int na = -1, int nb = -1, int city = -1, int pa = -1, int pb = -1, i32 v = 0, u32 cause = 0);
    u32 noteW(Lk k, int big, vec2 at, int na, int city, const std::string& a, const std::string& b = "", i32 v = 0,
        u32 cause = 0);  // 名前のない物 (信仰、発明など) の言葉を入れる

    // ---- 住民
    int spawnPerson(vec2 at, int race, int sex, i32 ageM, int city, int mom = -1, int dad = -1);
    void kill(int i, int cause, int byNation = -1, int byPerson = -1);
    int ageM(const Person& p) const { return month() - p.born; }
    f32 ageY(const Person& p) const { return (f32)(month() - p.born) / YM; }
    f32 adultAge(const Person& p) const;
    f32 lifespan(int i) const;
    std::string nameOf(int i) const;
    std::string fullName(int i) const;
    std::string titleOf(int i) const;
    bool valid(Ref r) const { return r.i >= 0 && r.i < (int)P.size() && P[(size_t)r.i].uid == r.uid && P[(size_t)r.i].alive(); }
    Ref ref(int i) const { return {i, i >= 0 ? P[(size_t)i].uid : 0}; }
    int byUid(u32 uid) const;  // 生きている住民の番号 (-1 = いない)
    void remember(int i, Mem m, int emo, u32 who = 0);
    bool addTrait(int i, int t);
    void dropTrait(int i, int t);
    void refreshMods(int i);
    f32 mul(int i, Mod m) const { return (f32)X[(size_t)i].mod[m] / 256.f; }
    int add(int i, Mod m) const { return X[(size_t)i].mod[m]; }
    int axisOf(int i, int a) const;  // 気質 + 特性
    void refreshLook(int i);
    void refreshHp(int i, bool heal = false);
    f32 attackOf(int i, f32 dist = -1) const;
    f32 armorOf(int i) const;
    f32 rangeOf(int i) const;
    f32 speedOf(int i) const;
    f32 workOf(int i, Job j) const;
    void damage(int i, f32 d, int cause, int byNation = -1, int byPerson = -1);
    void joinCity(int i, int c);
    void leaveCity(int i);
    void dropHome(int i);
    void dropWork(int i);
    void moveIn(int i, int b);
    void goOut(int i, vec2 at);
    void goIn(int i, int b);
    bool go(int i, vec2 to, bool exact = false);
    void stop(Person& p) { p.pathN = p.pathI = 0; }
    void infect(int i, int months = 4);
    void crownHero(int i);
    Gift* gift(u32 uid) {
        auto it = gifts.find(uid);
        return it == gifts.end() ? nullptr : &it->second;
    }
    const Gift* gift(u32 uid) const {
        auto it = gifts.find(uid);
        return it == gifts.end() ? nullptr : &it->second;
    }
    bool power(const Person& p, int k) const {
        if (!(p.flags & PF_GIFT)) return false;
        const Gift* g = gift(p.uid);
        return g && (g->powers >> k & 1);
    }
    bool status(const Person& p, int s) const {
        if (!(p.flags & PF_GIFT)) return false;
        const Gift* g = gift(p.uid);
        return g && (g->until[s] < 0 || g->until[s] > month());
    }
    std::string thought(int i) const;
    std::string memText(int i, int k) const;

    // ---- 動物
    int spawnAnimal(int kind, vec2 at, f32 ageY = 2, int owner = -1);
    void killAnimal(int i, int byPerson = -1);
    void damageAnimal(int i, f32 d, int byPerson = -1, int byNation = -1);

    // ---- 建物・街・国
    int addBuilding(int city, u8 type, u8 kind, u8 stage, int x, int y, bool instant);
    void removeBuilding(int b, bool rubble, int cause = 0);
    void damageBuilding(int b, f32 d, bool fire = false, bool low = false, int byNation = -1);
    void finishWork(int b);
    void shape(Building& b, int stage) const;
    std::string buildingName(const Building& b) const;
    int damageLevel(const Building& b) const { return b.hp * 10 >= b.hpMax * 7 ? 0 : (b.hp * 10 >= b.hpMax * 3 ? 1 : 2); }
    int foundCity(int nation, int race, vec2 at, const std::vector<int>& folk);
    void razeCity(int c);
    void setCityNation(int c, int n);
    int foundNation(int race, vec2 at, int people, int level = 1);
    int newNation(int race, int culture, int religion);
    void endNation(int n, int why);
    int cityAt(int x, int y) const { return w.in(x, y) ? (int)zone[(size_t)((y / ZONE) * (w.w / ZONE) + x / ZONE)] - 1 : -1; }
    int nationAt(int x, int y) const {
        int c = cityAt(x, y);
        return c >= 0 ? C[(size_t)c].nation : -1;
    }
    static constexpr int MAXN = 256;
    Rel& R(int a, int b) { return rel[(size_t)(a * MAXN + b)]; }
    const Rel& R(int a, int b) const { return rel[(size_t)(a * MAXN + b)]; }
    bool atWar(int a, int b) const { return a >= 0 && b >= 0 && a != b && (R(a, b).pact & PA_WAR); }
    bool ally(int a, int b) const { return a >= 0 && b >= 0 && (a == b || (R(a, b).pact & (PA_ALLY | PA_VASSAL)) || (R(b, a).pact & PA_VASSAL)); }
    void opinion(int a, int b, f32 d) {
        if (a < 0 || b < 0 || a == b) return;
        Rel& r = R(a, b);
        r.op = clamp(r.op + d, -100.f, 100.f);
    }
    bool declareWar(int a, int b, int goalCity, int cause);
    void endWar(int w, int winner, int how);
    void makePeace(int a, int b);
    void ally2(int a, int b, bool on);
    void vassal(int a, int lord, bool on);
    void joinWar(int w, int n, bool sideA);
    int warOf(int a, int b) const;
    void refreshNation(int n);
    f32 winChance(int a, int b) const;
    void think(int n);
    void crown(int n, int person, int how = 0);  // how: 0 血筋と推薦 1 選挙 2 力
    int newCulture(int race, int kind, int from = -1);
    int newReligion(int kind, int city, int from = -1);
    f32 cityNeed(int stage) const;        // その段階を建てるのに要る街の人口
    int buildStage(const City& c) const;  // いま建てられる一番上の段階
    void learn(int city, int lv, int how, int from = -1);  // よその国 (from) から次の Lv を学ぶ。how: 0 出会い 1 交易 2 留学 3 写し 4 占領 5 遺跡
    void setLevel(int city, int lv, u32 cause = 0);
    void gainTech(int n, int t);
    int techProgress(int n) const { return (int)(N[(size_t)n].study * 100); }
    std::string rankText(const Nation& n) const { return RANK_NAME[(int)n.rank]; }
    std::string plotText(const Plot& q) const;
    std::string planText(const City& c) const;
    std::string whyText(const Why& y) const;
    std::string goalText(const Nation& n) const;
    Gov faithlessGov(Gov g) const { return g; }

    // ---- 自然と災い
    void ignite(int tile, int power = 40);
    void extinguish(int tile);
    void explode(vec2 at, f32 r, f32 dmg, int byNation = -1, bool fire = true, f32 dig = 0, bool low = false);
    void clearTile(int tile);
    void setBiome(int tile, Biome b);
    void setLand(int tile, int h);
    void addLava(int tile, int heat = 255);
    void shove(vec2 at, f32 r, f32 k);
    void hazard(Hz k, vec2 at, f32 life, f32 r, f32 p = 1, vec2 vel = {}, int nation = -1, u32 cause = 0);
    void changeAge(Age a);

    // ---- 神の力 (powers.cpp, gift.cpp, bombs.cpp)
    void apply(const Cmd& c);
    void setSea(int h);
    int dropPeople(int race, vec2 at, int n);
    int dropBeasts(int kind, vec2 at, int n);
    vec2 landSpot(vec2 at, int r) const;
    bool roomFor(vec2 at) const;
    std::vector<std::string> tell;
    void say(const std::string& s) {
        if (tell.size() < 8) tell.push_back(s);
    }  // 画面に短く出す言葉 (力が使えなかった理由など)。世界の計算には使わない
    void witness(
        vec2 at, f32 r, bool good, int faith, f32 weight, int id, const std::string& name, int big = 0);  // まわりの人の受けとめと、歴史への記録
    void blast(int kind, vec2 at, int size, int nation = -1, vec2 to = {});
    void dropBomb(
        int kind, vec2 at, int size, int mode, f32 wait, int nation = -1, vec2 to = {});  // 爆弾 1..31。mode: 0 すぐ 1 時間を決めて 2 ふれたら
    bool give(u32 uid, bool beast, int cls, int id, bool forever = false);
    void undoGift();
    void refreshGift(u32 uid);  // cls: GiftClass
    int beastByUid(u32 uid) const;
    const Item* armOf(const Gift& g, f32 dist) const;
    int heldKind(int i, f32 dist) const;  // armOf: 相手までの距離に合う 1 本 / heldKind: いま使う武器の絵 (Held)
    bool on(const Gift& g, int s) const { return g.until[s] < 0 || g.until[s] > month(); }  // その状態が続いているか
    f32 giftSize(u32 uid) const;
    bool unseen(const Person& p) const;
    bool unseen(const Animal& a) const;  // 体の大きさの倍率 / 敵から見えないか
    std::string beastName(int i) const;
    std::string beastText(int i) const;  // 動物の名前と「今の様子と理由」
    std::string audit() const;           // つじつまの検査。おかしな所を文で返す (空 = 問題なし)

    void emit(Ev k, vec2 p, f32 z = 0, f32 v = 1, u32 col = 0xffffff) {
        if (fx.size() < 4000) fx.push_back({k, p, z, v, col});
    }
    void remain(Rm k, int x, int y, int size, int stage, const u16* left, bool burnt, int city);
    template<class Fn> void nearPeople(vec2 at, f32 r, Fn f) {
        scanGrid(gridP, nextP, at, r, [&](int i) {
            const Person& p = P[(size_t)i];
            if (p.alive() && !p.inside() && dist2(p.pos, at) <= r * r) f(i);
        });
    }
    template<class Fn> void nearAnimals(vec2 at, f32 r, Fn f) {
        scanGrid(gridA, nextA, at, r, [&](int i) {
            if (A[(size_t)i].alive() && dist2(A[(size_t)i].pos, at) <= r * r) f(i);
        });
    }
    int pickPerson(vec2 at, f32 r) const;
    int pickAnimal(vec2 at, f32 r) const;
    void rebuildGrid();
    bool passable(int i, int x, int y) const;
    bool sameLand(vec2 a, vec2 b);
    bool findRoute(vec2 a, vec2 b, bool water, std::vector<ivec2>& out);
    ivec2 shoreNear(vec2 a, int r, bool landSide, int comp = -1);  // comp: つながった水域の番号
    void census();
    std::vector<ivec2> sitesFor(int race, int n);

    const std::vector<i32>& outside() const { return out_; }
    const std::vector<i32>& flames() const { return burning_; }  // 外にいる人の番号 / 燃えているタイル (負 = 建物 -1-番号)

    struct Perf {
        f32 people = 0, monthly = 0, animals = 0, city = 0, nation = 0, env = 0, path = 0, total = 0;
        int out = 0, paths = 0;
        f32 worst = 0, part[7] = {};  // 一番重かった回と、その内訳 (順は step() のとおり)
        i64 worstAt = 0;
        u32 slain[art::BEASTS] = {};
    } perf;
    Paths* paths = nullptr;
    bool regDirty = true;

private:
    friend class Paths;
    friend struct SaveIO;
    void reserveAll();
    void worldTick(int m);
    void sweep();
    static constexpr int GC = 8;
    int gw = 0, gh = 0;
    std::vector<i32> gridP, nextP, gridA, nextA, freeP, freeA, freeB, freeS;
    std::vector<i32> out_, dead_, burning_, lava_;
    std::vector<u8> need_;
    std::vector<std::vector<i32>> wake_{(size_t)MONTH};  // out_: 外にいる人 / dead_: 空きにする番号 / wake_: 何 tick 目に家を出るか
    std::vector<i32> req_;
    std::vector<u8> danger_;
    bool road_ = false;  // req_: 道を探す人。tick の終わりにまとめて探す / danger_: 敵のいるチャンク
    struct Evac {
        i32 city = -1;
        vec2 pos;
        f32 harm = 0;
        int byNation = -1;
        std::vector<i32> who;
    };
    std::vector<Evac> evac_;
    std::unordered_map<u32, i32> uidx_;
    std::vector<u32> zstamp_;
    u32 zgen_ = 0;
    int envAt_ = 0;

    template<class Fn> void scanGrid(const std::vector<i32>& g, const std::vector<i32>& nx, vec2 at, f32 r, Fn f) {
        if (g.empty()) return;
        int x0 = tmax(0, (int)((at.x - r) / GC)), x1 = tmin(gw - 1, (int)((at.x + r) / GC)), y0 = tmax(0, (int)((at.y - r) / GC)),
            y1 = tmin(gh - 1, (int)((at.y + r) / GC));
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++)
                for (int i = g[(size_t)(y * gw + x)]; i >= 0;) {
                    int n = nx[(size_t)i];
                    f(i);
                    i = n;
                }
    }
    Rng at(u32 a, u32 b = 0) const {
        Rng r;
        r.reseed((u64)hash3((i32)(tick & 0x7fffffff), (i32)a, (i32)b, (u32)seed) << 20 ^ (u64)tick ^ seed);
        return r;
    }  // 並列の所で使う、番号ごとの乱数

    // 住民 (people.cpp)
    void personMonth(int i);
    void feed(int i);
    void family(int i);
    void moodOf(int i);
    void growSkill(int i, int s, f32 k);
    void healthOf(int i);
    void moveCity(int i);
    void birth(int mom, int dad);
    void marry(int a, int b);
    void rollTraits(int i, int mom, int dad);
    void ageUp(int i);
    int pickSpouse(int i);
    void bury(int i, int cause);
    bool related(int a, int b) const;
    int outCap(const City& c) const { return tmax((int)((f32)c.pop * .2f), tmin(24, c.pop * 3 / 5)); }  // 小さな村だけは 24 人まで外に出る
    // 外の人 (outside.cpp)
    void updateOut();
    void movePerson(int i);
    void doPaths();
    void planOuting(int i);
    void startOuting(int i);
    void arrive(int i);
    void doneWork(int i);
    void goHome(int i);
    bool pickOrder(int i, Ok kind);
    void runOrder(const Order& o, int city, bool shown);
    int nearestFac(int city, int fac, vec2 at) const;
    void repath(int i);
    void updateEvac();
    void dangerPass();
    bool startAct(int i, Act a);
    bool goShip(vec2 from, vec2 to, Person& p);
    // 戦い (fight.cpp)
    int threatNear(int i, f32 r);
    bool canWin(int i, int beast) const;
    void fight(int i);  // canWin: まわりの仲間と合わせて、その獣に勝てそうか
    void shoot(int i, vec2 to, f32 z, f32 dmg);
    void fire(vec3 a, vec2 to, f32 z, Sk k, f32 dmg, int nation, int owner, f32 rad);
    void updateShots();
    void forge(int i);
    void towers();
    // 街 (city.cpp, build.cpp)
    void cityMonth(int c);
    void cityCensus(int c);
    void cityMake(int c);
    void cityStore(int c);
    void cityFlow(int c);
    void cityJobs(int c);
    void cityOrders(int c);
    void cityWorks(int c);
    int houseStage(const City& c, int need) const;
    f32 facNeed(const City& c, int kind) const;
    int coresOf(int nation) const;
    f32 storeGoal(const City& c, int r) const;
    f32 pileOf(const City& c, int r) const;
    f32 farmFeed(const Building& q, int lv) const;
    void cityPlan(int c);
    void cityScan(int c);
    void cityFields(int c);
    void cityLand(int c);
    void cityMood(int c);
    void cityTrade(int c);
    void citySettle(int c);
    void cityYear(int c);
    void cityHome(int c);
    void cityPlague(int c);
    void cityFade(int c);
    bool findLot(int c, int cells, int& x, int& y, int kind);
    bool claim(int c, int zx, int zy);
    bool addField(int c);
    void layRoad(int c, int x, int y);
    u8 roadKind(const City& c) const;
    void prepareGround(int x, int y, int s);
    bool payFor(int c, const Cost& k);
    void startWork(int b, u8 work, int stage);
    int spareBeds(int c, int except) const;
    void moveOut(int b);
    int workers(const Building& b) const;
    // 学びと広まり (spread.cpp)
    void cityLearn(int c);
    void research(int n);
    int pickTech(int n) const;
    f32 studyYears(const Nation& n) const;
    void chooseRoad(int n);
    void chooseWay(int n);
    void addTier(int n);
    void roadEvent(int n, RoadEv e, u32 cause);
    void updateColonies();
    void updateJumps();
    void sendAhead(int city, int people, int years, u32 cause);
    void oldTown(int n, u32 cause);
    void oldHero(int n, u32 cause);
    void syncLevel(int n);
    void futures();
    int backToWorld(Person p, PersonX x, vec2 at, int city);
    int nationsAlive() const;
    int nationRoom() const { return tmin(MAXN - 8, 10 + w.w / 24); }  // nationRoom: この広さの世界に無理なく入る国の数
    // 国 (nation.cpp, army.cpp)
    void nationMonth(int n);
    void nationYear(int n);
    void chooseStrategy(int n);
    void diplomacy(int n);
    void succession(int n);
    void updateWars();
    void yearly();
    void faithMonth(int n);
    int readyTown(int n, int race, vec2 at, int people, int level);
    struct Gap {
        f32 d = 1e9f;
        i32 a = -1, b = -1;
    };
    void gapsOf(int n, std::vector<Gap>& out) const;
    int landCulture(vec2 at, int race) const;
    void raiseArmy(int n, int war, int defend = -1);
    bool planMarch(Army& a, vec2 dest);
    int moveArmy(Army& a);
    void marchMen(Army& a);
    void ride(Army& a, int mode);
    void siegeTick(int a);
    bool nextTarget(int a);
    void armyTick(int a);
    void disband(int a);
    void capture(int c, int nation, int army);
    void alarm(int c, int foe = -1);
    bool reach(vec2 a, vec2 b, bool ships, ivec2* port);  // reach: 陸か船で行けるか
    // 物語 (plots.cpp)
    void updatePlots();
    void startPlot(int n);
    void endPlot(int k, int how);
    bool plotMonth(int k);
    int plotAim(int lead, int kind, f32& wish, u8& why);
    int pickPlot(int lead, u8& why, int& aim, f32 low);
    bool beginPlot(int lead, int kind, int aim, u8 why, bool god);
    void plotWin(Plot q, bool great, u32 id);
    int secede(int city, u32 cause);
    int sendSettlers(int city, ivec2 to, int size, u32 cause, int race = -1);
    void pioneers();
    void evacuate(int b, f32 harm);
    int reviveNation(int city, int fallen, int lead, u32 cause);
    // 自然 (beasts.cpp, env.cpp)
    void updateAnimals();
    bool stepAnimal(int i);
    void animalThink(int i);
    void animalMonth(int i);
    bool hostile(const Animal& a, int nation) const;
    bool beastCan(const Animal& a, const BeastDef& d, vec2 q) const;
    bool beastPower(const Animal& a, int k) const {
        if (!(a.flags & PF_GIFT)) return false;
        const Gift* g = gift(a.uid);
        return g && (g->powers >> k & 1);
    }
    bool beastStatus(const Animal& a, int s) const {
        if (!(a.flags & PF_GIFT)) return false;
        const Gift* g = gift(a.uid);
        return g && (g->until[s] < 0 || g->until[s] > month());
    }
    void chaseStart(int i, int tk, int target);
    void chaseStep(int i);
    void strike(int i, vec2 to);
    void fleeFrom(int i, vec2 from);
    void wander(int i, vec2 mid, f32 r);
    void tameThink(int i);
    void monsterThink(int i);
    void bossThink(int i);
    void bossTrick(int i, vec2 to);
    int preyNear(int i, f32 r) const;
    int manNear(const Animal& a, f32 r) const;
    int buildNear(vec2 at, int r, int maxLv) const;
    int cityNear(vec2 at, f32 r) const;
    void scare(int person, int beast);
    void beastShot(const Animal& a, vec2 to, Sk k, f32 dmg, f32 rad);
    void breakTile(int i, int tile);
    void cityHerd(int c);
    void wildMonth();
    void stockWorld();
    void wildGoals();
    void wildCount();
    int wildKind(int tile, Rng& r) const;
    int herdAt(int kind, vec2 at, int n);  // 家畜の世話, 野生の群れの入れかわり
    i32 kindN_[art::BEASTS] = {}, foes_ = 0;
    f32 kindGoal_[art::BEASTS] = {};  // 野生の動物の種類ごとの数と、この世界に合う数。foes_: 人をおそう魔物の数
    void updateHazards();
    void updateFire();
    void updateLand();
    void updateWeather();
    void naturalEvents();
    void updateRemains();
    void takeLapse();
    void bolt(vec2 at, f32 dmg, int nation = -1, bool god = false);
    void giftTick();
    void giftMonth();
    void steerTick();
    void steerEnd();
    void usePower(const Cmd& c);
    void rulePower(const Cmd& c);
    std::vector<int> folkIn(vec2 at, f32 r);
    f32 gspd(const Animal& a) const {
        if (!(a.flags & PF_GIFT)) return 1.f;
        const Gift* g = gift(a.uid);
        return g ? g->spd : 1.f;
    }
    void dropArms(vec2 at, const Gift& g, int city);
    int splitPerson(int i);
    int splitBeast(int i);
    bool warded(vec2 at) const;
    void judge(int i);
    bool throwBomb(u32 uid, vec2 from, vec2 to, int nation);
    bool bombStep(Hazard& h);
    void runFrom(int i, vec2 at);
    void siegeBomb(Army& a);
    void bridgeOver(vec2 at, f32 r, vec2 to, bool god);
    void swapLand(vec2 a, vec2 b, f32 r);
    int booms_ = 0;  // booms_: この tick に起きた爆弾の数
    bool hazardStep(Hazard& h);
    void disaster();
    void monstersCome();
    void bossCome();
    void digMonth();
    void lavaStep();
    void seasonIce();
    f32 burnable(int tile) const;
    std::vector<int> buildsIn(vec2 at, f32 r) const;
};

struct VehDef {
    f32 speed, atk, armor, range, breakB;
};  // 歩きの何倍, 攻撃の倍率, 守り, 届く距離, 建物をこわす力
const VehDef& vehDef(int v);
art::Held weaponLook(int kind);
f32 weaponReach(int kind);
Sk weaponShot(int kind);  // 武器の種類 0..12 の絵, 届く距離, 飛ぶ物
u32 nationColor(int k);
constexpr bool nearDoor(vec2 p, vec2 d) { return (p.x - d.x) * (p.x - d.x) + (p.y - d.y) * (p.y - d.y) < 2.2f; }

// 亡くなった理由
enum Cause : u8 {
    CA_OLD,
    CA_SICK,
    CA_HUNGER,
    CA_WAR,
    CA_BEAST,
    CA_FIRE,
    CA_FALL,
    CA_WATER,
    CA_COLD,
    CA_GOD,
    CA_BLAST,
    CA_CRIME,
    CA_POISON,
    CA_VANISH,
    CA_CHILD,
    CA_OTHER,
    CAUSES
};
extern const char* const CAUSE_NAME[CAUSES];

}  // namespace gb::sim
