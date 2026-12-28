// 世界のきまりの定義表 (時間・種族・住まい・施設・資源・技術・生き物・時代)
// 特性・くわだて・ルール・道の一覧は assets/data にあり、data.h で読む
#pragma once
#include "game/art/art_ids.h"
#include "game/world/world.h"

namespace gb::sim {
using art::Beast;
using art::Civic;
using art::Hat;
using art::Held;
using art::Outfit;
using art::Race;
using art::Vehicle;
using art::Wonder;

// ---- 時間 ----
constexpr int MONTH = 250;  // 1 か月 (昼夜 1 回)。1 倍で 25 秒
constexpr int YEAR = 3000;  // 1 年。1 倍で 5 分
constexpr int YM = 12;      // 1 年の月数。0..2 春 3..5 夏 6..8 秋 9..11 冬
constexpr int RACE_N = 7;   // 初めから生まれる種族 (オートマは入らない)
constexpr int MAX_LEVEL = 12;
enum class Pace : u8 { Short, Normal, Long };  // 発展の長さ
constexpr f32 PACE_K[3] = {1.f / 3.f, 1.f, 10.f / 3.f};
extern const char* const PACE_NAME[3];

// ---- 住まいの段階 (V2 の 28 + 12-2..12-5) ----
constexpr int STAGES = 32;
struct StageDef {
    u8 lv, step;
    const char* name;
    u8 floors;
    u16 cap;
    u8 months;
};  // months: 新しく建てる月数 (標準)
extern const StageDef STAGE_DEF[STAGES + 1];                                              // 1..32
constexpr int STAGE0[MAX_LEVEL + 2] = {0, 1, 2, 3, 4, 5, 8, 12, 15, 19, 22, 25, 28, 33};  // 各 Lv の最初の段階
constexpr int stepsOf(int lv) { return STAGE0[lv + 1] - STAGE0[lv]; }
constexpr int stageOf(int lv, int step) { return STAGE0[lv] + (step < stepsOf(lv) ? step : stepsOf(lv) - 1); }
std::string stageTag(int stage);           // "5-2" のような書き方
extern const u8 FLOOR_MAX[MAX_LEVEL + 1];  // 建てられる階の上限
extern const u16 HARD[MAX_LEVEL + 1];      // 材料の強さ
constexpr int ERAS = 9;                    // 公共施設の 9 時代
constexpr int eraOf(int stage) {
    return stage <= 2
        ? 0
        : (stage <= 7 ? 1 : (stage <= 9 ? 2 : (stage <= 11 ? 3 : (stage <= 14 ? 4 : (stage <= 18 ? 5 : (stage <= 21 ? 6 : (stage <= 27 ? 7 : 8)))))));
}
constexpr int ERA_LV[ERAS] = {1, 3, 6, 6, 7, 8, 9, 10, 12};  // その時代の材料の強さに使う Lv
constexpr int ERA_FLOORS[ERAS] = {1, 2, 2, 3, 4, 6, 10, 14, 20};
extern const char* const ERA_NAME[ERAS];
constexpr int artTier(int era) { return era <= 0 ? 0 : (era == 1 ? 1 : (era <= 5 ? 2 : 3)); }  // いまある 4 枚の絵のどれを使うか

// ---- 能力値 ----
enum Stat : u8 { S_STR, S_INT, S_CHA, S_DEX, S_VIT, STATS };  // 力・知・魅・敏・体
enum Skill : u8 { K_FARM, K_GATHER, K_MINE, K_BUILD, K_CRAFT, K_TRADE, K_LORE, K_FIGHT, K_FAITH, K_HEAL, K_LEAD, K_SAIL, SKILLS };
enum Axis : u8 { X_AGGR, X_AMBI, X_SOCI, X_CURI, X_LOYA, X_DILI, AXES };  // 攻撃性・野心・社交・好奇心・忠誠・勤勉
extern const char* const STAT_NAME[STATS];
extern const char* const SKILL_NAME[SKILLS];
extern const char* const AXIS_NAME[AXES];

struct RaceDef {
    const char* name;
    const char* note;
    i8 stat[STATS];  // 基準 10 からの差
    i8 axis[AXES];   // 気質の中心
    u8 adult;
    f32 life, fert, speed;          // 大人になる年, 平均の寿命, 子の授かりやすさ, 足の速さ
    u32 biomes;                     // 好むバイオーム (ビット)
    u8 like;                        // 得意な技能
    u8 skin0, skinN, hair0, hairN;  // 共通パレットの範囲
    u32 col;                        // 種族の代表色
};
const RaceDef& raceDef(int r);

// ---- 資源 ----
enum Res : u8 {
    R_GRAIN,
    R_FRUIT,
    R_MEAT,
    R_FISH,
    R_WOOD,
    R_STONE,
    R_COPPER,
    R_IRON,
    R_COAL,
    R_GOLD,
    R_GEM,
    R_MYTHRIL,
    R_URANIUM,
    R_GOODS,
    R_TOOLS,
    R_MEDICINE,
    R_ALE,
    R_PARTS,
    RES
};
constexpr int FOODS = 4;
struct ResDef {
    const char* name;
    const char* icon;
    f32 price;
};
extern const ResDef RES_DEF[RES];

// ---- 職業 ----
enum class Job : u8 {
    None,
    Gatherer,
    Farmer,
    Fisher,
    Hunter,
    Lumber,
    Miner,
    Builder,
    Crafter,
    Smith,
    Merchant,
    Scholar,
    Priest,
    Doctor,
    Artist,
    Clerk,
    Engineer,
    Guard,
    Soldier,
    COUNT
};
constexpr int JOBS = (int)Job::COUNT;
struct JobDef {
    const char* name;
    const char* icon;
    u8 skill, stat;
    Outfit cloth;
    i8 hat;
    Held tool;
};
extern const JobDef JOB_DEF[JOBS];

// ---- 公共施設。0..16 は art::Civic と同じ番号 ----
enum Fac : u8 {
    F_HALL,
    F_STORE,
    F_MARKET,
    F_WORKSHOP,
    F_BARRACKS,
    F_TEMPLE,
    F_SCHOOL,
    F_TAVERN,
    F_CLINIC,
    F_FARM,
    F_MINE,
    F_LUMBER,
    F_DOCK,
    F_TOWER,
    F_POWER,
    F_PARK,
    F_BANK,
    F_STATION,
    F_WATER,
    F_BATTERY,
    F_GAS,
    FACS
};
struct FacDef {
    const char* name[ERAS];
    const char* icon;
    const char* note;
    u8 minStage;
    u16 popPer;
    u8 maxN;   // 使える段階, 何人に 1 軒, 上限
    f32 size;  // 材料の量 (同じ時代の家 1 軒を 1 とする)
    u8 jobs;
    Job job;  // 働き口と職
};
extern const FacDef FAC_DEF[FACS];
extern const char* const LEVEL_NAME[MAX_LEVEL + 1];  // 文明の段階
struct WonderDef {
    const char* name;
    const char* note;
    u8 minLv;
};
extern const WonderDef WONDER_DEF[art::WONDERS];

// ---- たくわえ (施設 1 つの上限。V2 の表) ----
extern const i32 STORE_CAP[MAX_LEVEL + 1], WATER_CAP[MAX_LEVEL + 1], ELEC_CAP[MAX_LEVEL + 1], GAS_CAP[MAX_LEVEL + 1];
extern const u16 STORE_FOLK[MAX_LEVEL + 1];  // 代表的な街の人数
extern const f32 STORE_ROT[MAX_LEVEL + 1];   // 1 か月に傷む割合
extern const f32 RES_SHARE[2][18];           // 置き場の分け方 (Lv5 まで / Lv6 から)
extern const u16 FARM_FEED[STAGES + 1];      // 農場 1 軒が養う人数

// ---- 技術 (12 段階 x 5) ----
enum Fx : u8 {
    FX_FARM,
    FX_WOOD,
    FX_MINE,
    FX_CRAFT,
    FX_TRADE,
    FX_LORE,
    FX_BUILD,
    FX_HEALTH,
    FX_ATK,
    FX_DEF,
    FX_SPEED,
    FX_SAIL,
    FX_FAITH,
    FX_JOY,
    FX_FISH,
    FXS
};
extern const char* const FX_NAME[FXS];
struct TechDef {
    const char* name;
    const char* note;
    u8 era;
    Fx fx;
    f32 val;
    bool key;
};
constexpr int TECHS = 60;
extern const TechDef TECH_DEF[TECHS];

// ---- 統治 ----
enum class Gov : u8 { Tribe, Monarchy, Empire, Republic, Theocracy, Merchant, Council, Technocracy, COUNT };
struct GovDef {
    const char* name;
    const char* suffix;
    const char* ruler;
    const char* note;
    f32 tax, army, lore, joy, trade;
};
extern const GovDef GOV_DEF[(int)Gov::COUNT];
enum class Strat : u8 { Fortress, Alliance, Protection, Trade, Science, Welfare, Expand, Conquest, Hegemony, Mission, Revanche, Neutral, COUNT };
struct StratDef {
    const char* name;
    const char* icon;
    const char* note;
    f32 army, econ, lore, faith, expand;
};
extern const StratDef STRAT_DEF[(int)Strat::COUNT];
constexpr int STRATS = (int)Strat::COUNT;
enum class Rank : u8 { CityState, Small, Middle, Great, Hegemon };
extern const char* const RANK_NAME[5];

// ---- 生き物 ----
enum BeastFlag : u16 {
    BF_HERB = 1,
    BF_CARN = 2,
    BF_WATER = 4,
    BF_AIR = 8,
    BF_HERD = 16,
    BF_MONSTER = 32,
    BF_BOSS = 64,
    BF_UNDEAD = 128,
    BF_LIVESTOCK = 256,
    BF_AMPHI = 512,
    BF_SHOOT = 1024,
    BF_GENTLE = 2048
};
struct BeastDef {
    const char* name;
    const char* icon;
    u16 flags;
    u16 hp;
    u8 dmg;
    f32 speed, size;
    u8 meat;
    u8 life;
    f32 breed;
    u32 biomes;
    const char* note;
};
const BeastDef& beastDef(int b);

// ---- 武具 ----
enum Slot : u8 { E_WEAPON, E_BODY, E_HEAD, E_CHARM, SLOTS };
struct Item {
    u8 kind = 0, mat = 0, qual = 0, mod = 0;
    bool has() const { return mat != 0; }
};  // mat 0 = なし
constexpr int WEAPONS = 13;  // 0 こん棒 1 槍 2 斧 3 剣 4 弓 5 大剣 6 戦鎚 7 長銃 8 小銃 9 光線銃 10 光刃 11 杖 12 大鎌
std::string itemName(int slot, const Item& it);
f32 itemPower(int slot, const Item& it);
extern const char* const MAT_NAME[13];

// ---- 世界の時代 ----
enum class Age : u8 { Sun, Bounty, Rain, Heat, Dusk, Ice, Eclipse, Stars, Storm, Calm, COUNT };
struct AgeDef {
    const char* name;
    const char* note;
    const char* icon;
    f32 temp, farm, birth, joy, lore, aggr, rain;
    u32 tint;
    f32 tintK;
};
constexpr int AGES = (int)Age::COUNT;
extern const AgeDef AGE_DEF[AGES];

// ---- 名づけ ----
std::string personName(int race, int sex, u32 seed);
std::string familyName(int race, u32 seed);
std::string cityName(int race, u32 seed);
std::string nationBase(int race, u32 seed);
std::string cultureName(int race, u32 seed);
std::string religionName(u32 seed, int nature);  // nature: 神の行いの受け止め (0 慈愛 1 畏怖 2 自然 3 理 4 戦)
std::string epithet(u32 seed, int kind);         // kind: 0 戦 1 賢 2 善 3 富 4 悪
extern const u32 PALETTE[256];                   // 染め色の共通パレット

}  // namespace gb::sim
