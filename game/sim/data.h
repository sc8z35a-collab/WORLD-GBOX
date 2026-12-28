// assets/data の一覧 (特性・くわだて・ルール・道) を読む。プログラムを直さずに中身を足せる
#pragma once
#include "engine/core/base.h"

namespace gb::sim {

// ---- 効果の種類。前半はかけ算 (256 = 1 倍)、後半は足し算 ----
enum Mod : u8 {
    M_SPEED,
    M_ATK,
    M_DEF,
    M_HP,
    M_SHOOT,
    M_LEARN,
    M_LORE,
    M_WORK,
    M_FOOD,
    M_LIFE,
    M_TOUGH,
    M_HEALR,
    M_CARRY,
    M_LUCK,
    M_FAITH,
    M_FARM,
    M_FISH,
    M_HERD,
    M_MINE,
    M_CRAFT,
    M_BUILD,
    M_TRADE,
    M_MEDIC,
    M_RIDE,
    M_SIEGE,
    M_GUARD,
    M_HUNT,
    MULS,
    M_MOOD = MULS,
    M_SOCI,
    M_AGGR,
    M_AMBI,
    M_CURI,
    M_LOYA,
    M_DILI,
    M_CAP,
    M_SIGHT,
    M_COLD,
    M_HOT,
    M_WET,
    M_WOODS,
    M_HILLS,
    M_SWAMP,
    M_FLAME,
    MODS
};
extern const char* const MOD_NAME[MODS];

// ---- 個体の特性 160 種 ----
constexpr int TRAITS = 160, TRAIT_CLASSES = 10, TRAIT_SLOTS = 8;
struct TraitDef {
    std::string name, note;
    u8 cls = 0, rare = 1;
    bool on = false;
    std::vector<u8> opp;
    std::vector<std::pair<u8, i16>> fx;  // 効果の種類と量
};
extern const char* const TRAIT_CLASS[TRAIT_CLASSES + 1];
const TraitDef& trait(int id);  // 1..160

// ---- 住民のくわだて 72 種 ----
constexpr int PLOTS = 72;
struct PlotDef {
    std::string name, win;
    u8 cls = 0, secret = 0, lo = 2, hi = 8, months = 12;
    bool on = false;
};
const PlotDef& plotDef(int id);  // 1..72

// ---- 世界のルール 87 種 ----
enum Rule : u8 {
    RU_NONE,
    RU_BIRTH,
    RU_HOMEBIRTH,
    RU_AGING,
    RU_HUNGER,
    RU_GROW,
    RU_SICK,
    RU_HEAL,
    RU_HERIT,
    RU_NEWCITY,
    RU_BUILD,
    RU_LVMAX,
    RU_MOVE,
    RU_JOB,
    RU_WEALTH,
    RU_CRIME,
    RU_GHOST,
    RU_REBEL,
    RU_LOYAL,
    RU_INDEP,
    RU_SUCC,
    RU_PLOT,
    RU_FACTION,
    RU_FOUND,
    RU_REVIVE,
    RU_WAR,
    RU_INVADE,
    RU_KINGGO,
    RU_FIGHTER,
    RU_ARMY,
    RU_LOSTCITY,
    RU_PEACE,
    RU_CIVIL,
    RU_ALLY,
    RU_VASSAL,
    RU_TRADE,
    RU_COIN,
    RU_LOOT,
    RU_RACE,
    RU_LANG,
    RU_AUTOMA,
    RU_FAITH,
    RU_MISSION,
    RU_MYTH,
    RU_RITE,
    RU_CULT,
    RU_TECH,
    RU_FORGET,
    RU_HERO,
    RU_SEASON,
    RU_AGE,
    RU_WEATHER,
    RU_DISASTER,
    RU_PLANT,
    RU_FIRE,
    RU_BREED,
    RU_LAND,
    RU_MONSTER,
    RU_RAID,
    RU_BOSS,
    RU_NOTICE,
    RU_CHOSEN,
    RU_CRISIS,
    RU_SOUL,
    RU_FREE,
    RU_CRATER,
    RU_BOMB,
    RU_CHAIN,
    RU_GIFTHEIR,
    RU_PICK,
    RU_PREY,
    RU_TAME,
    RU_FEAR,
    RU_SHORT,
    RU_ENV,
    RU_RES,
    RU_UN,
    RU_RUIN,
    RU_CATCH,
    RU_RAIL,
    RU_ORACLE,
    RU_BREAK,
    RU_BEASTBREAK,
    RU_DEBRIS,
    RU_RELIC,
    RU_MAGICLAND,
    RU_BLIGHT,
    RU_LAVA,
    RULES
};
constexpr int RULE_LOCAL = 32;  // 1..32 は国と種族ごとにも変えられる
constexpr u8 RULE_UNSET = 255;
struct RuleDef {
    std::string name, note;
    std::vector<std::string> opt;
    u8 cls = 0, def = 0;
    bool star = false, on = false;
};
constexpr int RULE_CLASSES = 11;
extern const char* const RULE_CLASS[RULE_CLASSES + 1];
const RuleDef& ruleDef(int id);  // 1..87
// ひとまとめの設定。書いていないルールは最初の設定のまま
struct RulePack {
    const char* name;
    const char* note;
    std::vector<std::pair<u8, u8>> set;
};
extern const RulePack RULE_PACK[8];

// ---- 終わらない文明の道と枝 ----
constexpr int ROADS = 6, WAYS = 36, WAY_EVERY = 5;  // 5 段ごとに枝を選ぶ
enum class RoadEv : u8 {
    Rocket,
    Satellite,
    Colony,
    Comet,
    Warp,
    OldHero,
    OldTown,
    Omen,
    Revive,
    BigTree,
    Feast,
    Dream,
    Factory,
    Giant,
    Under,
    Sea,
    Sky,
    Gate,
    Visitor,
    COUNT
};
enum WayFx : u8 {
    WX_TRADE,
    WX_FOLK,
    WX_FAITH,
    WX_MEDIC,
    WX_GUARD,
    WX_LIFE,
    WX_JOY,
    WX_BUILD,
    WX_LOYAL,
    WX_ATK,
    WX_CULT,
    WX_ECO,
    WX_MAKE,
    WX_LORE,
    WX_RES,
    WX_SPEED,
    WX_LUCK,
    WX_ELEC,
    WX_FOOD,
    WXS
};
extern const char* const WAYFX_NAME[WXS];
struct RoadDef {
    std::string name, like, note;
};
struct WayDef {
    std::string name, note;
    u8 road = 1;
    std::vector<u8> fx;
    std::vector<RoadEv> ev;
    std::vector<std::string> pre, post;
};
const RoadDef& roadDef(int id);                     // 1..6
const WayDef& wayDef(int id);                       // 1..36
std::string tierName(int way, u32 seed, u32 tier);  // 段ごとの発明の名前

// read("traits.txt") のように中身を返す関数を渡す。1 つでも読めなければ false
bool loadData(const std::function<std::string(const char*)>& read);

}  // namespace gb::sim
