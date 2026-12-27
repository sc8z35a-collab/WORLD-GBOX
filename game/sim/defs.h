// 世界のきまりの定義表 (種族・特性・職業・資源・技術・生き物・法則・時代)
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

constexpr int YEAR = 240;          // 1 年の tick 数 (等速で 24 秒)
constexpr int DAY = 2400;          // 昼夜ひとめぐりの tick 数
constexpr int MAX_LEVEL = art::HOUSE_LEVELS;

// ---- 能力値 ----
enum Stat : u8 { S_STR, S_INT, S_CHA, S_DEX, S_VIT, STATS };                 // 力・知・魅・敏・体
enum Skill : u8 { K_FARM, K_GATHER, K_MINE, K_BUILD, K_CRAFT, K_TRADE, K_LORE, K_FIGHT, K_FAITH, K_HEAL, K_LEAD, K_SAIL, SKILLS };
enum Axis : u8 { X_AGGR, X_AMBI, X_SOCI, X_CURI, X_LOYA, X_DILI, AXES };     // 攻撃性・野心・社交・好奇心・忠誠・勤勉
extern const char* const STAT_NAME[STATS];
extern const char* const SKILL_NAME[SKILLS];
extern const char* const AXIS_NAME[AXES];

struct RaceDef {
    const char* name; const char* note;
    i8 stat[STATS];        // 基準 10 からの差
    i8 axis[AXES];         // 気質の中心
    f32 life, fert, speed; // 寿命, 出生率, 足の速さ
    u32 biomes;            // 好むバイオーム (ビット)
    u8 like;               // 得意な技能
    u8 skin0, skinN, hair0, hairN;  // 共通パレットの範囲
    u32 col;               // 種族の代表色
};
const RaceDef& raceDef(int r);

// ---- 特性 (64 種) ----
enum class Tr : u8 {
    Strong, Swift, Giant, Tiny, Tough, Frail, Keen, Beauty, Fertile, Barren, Regen, Ageless,
    Genius, Bright, Dull, Diligent, Lazy, Curious, Ambitious, Gentle, Hothead, Calm, Brave, Coward, Greedy, Generous, Honest, Cunning,
    Social, Loner, Devout, Skeptic, Optimist, Gloomy, Envious, Charisma, Tactician, Pacifist, Warlike, Glutton, Adventurer, Inventor,
    Trader, Artisan, GreenThumb, BeastFriend, Healer, Lucky, Unlucky,
    Blessed, Cursed, Undying, Plague, Rotting, Mad, Chosen, Hero, Seer, Mage, FireProof, FrostProof, Cyborg, Scarred, Royal,
    COUNT
};
constexpr int TRAITS = (int)Tr::COUNT;
static_assert(TRAITS <= 64);
struct TraitDef { const char* name; const char* note; i8 good; f32 spawn, inherit; i8 stat[STATS]; i8 axis[AXES]; f32 life; };
const TraitDef& traitDef(int t);
constexpr u64 trb(Tr t) { return 1ull << (int)t; }

// ---- 資源 ----
enum Res : u8 { R_GRAIN, R_FRUIT, R_MEAT, R_FISH, R_WOOD, R_STONE, R_COPPER, R_IRON, R_COAL, R_GOLD, R_GEM, R_MYTHRIL, R_URANIUM, R_GOODS, R_TOOLS, R_MEDICINE, R_ALE, R_PARTS, RES };
constexpr int FOODS = 4;
struct ResDef { const char* name; const char* icon; f32 price; };
extern const ResDef RES_DEF[RES];

// ---- 職業 ----
enum class Job : u8 { None, Gatherer, Farmer, Fisher, Hunter, Lumber, Miner, Builder, Crafter, Smith, Merchant, Scholar, Priest, Doctor, Artist, Clerk, Engineer, Guard, Soldier, COUNT };
constexpr int JOBS = (int)Job::COUNT;
struct JobDef { const char* name; const char* icon; u8 skill, stat; Outfit cloth; i8 hat; Held tool; };
extern const JobDef JOB_DEF[JOBS];

// ---- 建物 ----
struct CivicDef { const char* names[4]; const char* icon; u8 minLv; u16 popPer; u8 maxN; f32 wood, stone, metal, goods; u8 jobs; Job job; const char* note; };
extern const CivicDef CIVIC_DEF[art::CIVICS];
extern const char* const HOUSE_NAME[MAX_LEVEL + 1];
extern const u8 HOUSE_CAP[MAX_LEVEL + 1];
extern const char* const LEVEL_NAME[MAX_LEVEL + 1];   // 文明の段階
struct WonderDef { const char* name; const char* note; u8 minLv; };
extern const WonderDef WONDER_DEF[art::WONDERS];

// ---- 技術 (12 段階 x 5) ----
enum Fx : u8 { FX_FARM, FX_WOOD, FX_MINE, FX_CRAFT, FX_TRADE, FX_LORE, FX_BUILD, FX_HEALTH, FX_ATK, FX_DEF, FX_SPEED, FX_SAIL, FX_FAITH, FX_JOY, FX_FISH, FXS };
extern const char* const FX_NAME[FXS];
struct TechDef { const char* name; const char* note; u8 era; Fx fx; f32 val; bool key; };
constexpr int TECHS = 60;
extern const TechDef TECH_DEF[TECHS];

// ---- 統治 ----
enum class Gov : u8 { Tribe, Monarchy, Empire, Republic, Theocracy, Merchant, Council, Technocracy, COUNT };
struct GovDef { const char* name; const char* suffix; const char* ruler; const char* note; f32 tax, army, lore, joy, trade; };
extern const GovDef GOV_DEF[(int)Gov::COUNT];
enum class Strat : u8 { Fortress, Alliance, Protection, Trade, Science, Welfare, Expand, Conquest, Hegemony, Mission, Revanche, Neutral, COUNT };
struct StratDef { const char* name; const char* icon; const char* note; f32 army, econ, lore, faith, expand; };
extern const StratDef STRAT_DEF[(int)Strat::COUNT];
constexpr int STRATS = (int)Strat::COUNT;
enum class Rank : u8 { CityState, Small, Middle, Great, Hegemon };
extern const char* const RANK_NAME[5];

// ---- 生き物 ----
enum BeastFlag : u16 { BF_HERB = 1, BF_CARN = 2, BF_WATER = 4, BF_AIR = 8, BF_HERD = 16, BF_MONSTER = 32, BF_BOSS = 64, BF_UNDEAD = 128, BF_LIVESTOCK = 256, BF_AMPHI = 512, BF_SHOOT = 1024, BF_GENTLE = 2048 };
struct BeastDef { const char* name; const char* icon; u16 flags; u16 hp; u8 dmg; f32 speed, size; u8 meat; u8 life; f32 breed; u32 biomes; const char* note; };
const BeastDef& beastDef(int b);

// ---- 武具 ----
enum Slot : u8 { E_WEAPON, E_BODY, E_HEAD, E_CHARM, SLOTS };
struct Item { u8 kind = 0, mat = 0, qual = 0, mod = 0; bool has() const { return mat != 0; } };   // mat 0 = なし
std::string itemName(int slot, const Item& it);
f32 itemPower(int slot, const Item& it);
extern const char* const MAT_NAME[13];

// ---- 世界の法則 ----
enum class Law : u8 {
    Hunger, Aging, Births, Expansion, War, Rebellion, Diplomacy, Alliance, Vassal, Trade, Migration, Tech, LimitBreak, Culture, Religion, Heroes,
    Plague, Animals, Hunting, Monsters, Boss, Growth, Spread, BiomeSpread, BlightSpread, Seasons, DayNight, Weather, Ages, Disaster, Quake, Meteor, Tornado, Volcano, Fire, LavaFlow, Decay, Nukes,
    COUNT
};
constexpr int LAWS = (int)Law::COUNT;
struct LawDef { const char* name; const char* note; const char* icon; bool on; };
extern const LawDef LAW_DEF[LAWS];

// ---- 世界の時代 ----
enum class Age : u8 { Sun, Bounty, Rain, Heat, Dusk, Ice, Eclipse, Stars, Storm, Calm, COUNT };
struct AgeDef { const char* name; const char* note; const char* icon; f32 temp, farm, birth, joy, lore, aggr, rain; u32 tint; f32 tintK; };
constexpr int AGES = (int)Age::COUNT;
extern const AgeDef AGE_DEF[AGES];

// ---- 名づけ ----
std::string personName(int race, int sex, u32 seed);
std::string familyName(int race, u32 seed);
std::string cityName(int race, u32 seed);
std::string nationBase(int race, u32 seed);
std::string cultureName(int race, u32 seed);
std::string religionName(u32 seed, int nature);   // nature: 神の行いの受け止め (0 慈愛 1 畏怖 2 自然 3 理 4 戦)
std::string epithet(u32 seed, int kind);          // kind: 0 戦 1 賢 2 善 3 富 4 悪
extern const u32 PALETTE[256];                    // 染め色の共通パレット

}  // namespace gb::sim
