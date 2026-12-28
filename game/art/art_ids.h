// アート ID の定義。tools/artgen と本体で共有する (並び順がそのままスプライト番号になる)
#pragma once
#include "engine/core/base.h"

namespace gb::art {

// ---- 種族 (= 建築様式) ----
enum class Race : u8 {
    Huma,    // ヒューマ: 平原の民。万能で外交上手
    Sylva,   // シルヴァ: 森の長耳。長寿・自然
    Gard,    // ガルド: 山の小柄な鍛冶民
    Orga,    // オルガ: 荒野の巨躯。武勇
    Saura,   // サウラ: 砂と沼の鱗民
    Feria,   // フェリア: 獣耳の交易民
    Nerea,   // ネレア: 海辺の水棲民
    Automa,  // オートマ: 機械生命
    COUNT
};
constexpr int RACES = (int)Race::COUNT;

constexpr int HOUSE_LEVELS = 12;  // 1..8 通常 / 9..12 限界突破
constexpr int HOUSE_VARIANTS = 3;

enum class Civic : u8 {
    Hall,      // 政庁 (9x9)
    Store,     // 倉庫
    Market,    // 市場
    Workshop,  // 工房 → 工場
    Barracks,  // 兵舎 → 基地
    Temple,    // 神殿
    School,    // 学び舎 → 大学 → 研究所
    Tavern,    // 酒場 → 劇場 → 娯楽館
    Clinic,    // 薬師 → 病院
    Farm,      // 農家 → 風車 → 垂直農園
    Mine,      // 鉱山
    Lumber,    // 製材所
    Dock,      // 港
    Tower,     // 見張り塔 → 砲塔
    Power,     // 発電所
    Park,      // 広場・公園
    Bank,      // 両替商 → 銀行 → 取引所
    COUNT
};
constexpr int CIVICS = (int)Civic::COUNT;
constexpr int CIVIC_TIERS = 4;  // 0 原始 1 中世 2 産業・近代 3 未来

enum class Wonder : u8 { GreatLibrary, Observatory, WorldTree, SunColossus, HangingGarden, OrbitalLift, RiftGate, ArkRocket, COUNT };
constexpr int WONDERS = (int)Wonder::COUNT;

// ---- 樹木 28 種 ----
enum class Tree : u8 {
    Oak,
    Pine,
    Birch,
    Palm,
    Acacia,
    Jungle,
    Willow,
    Cherry,
    Maple,
    Dead,
    SnowPine,
    Cactus,
    Shroom,
    Crystal,
    Candy,
    Ember,
    Blight,
    Bamboo,
    Gear,
    Star,
    Redwood,
    Baobab,
    Mangrove,
    Ginkgo,
    Cypress,
    Wisteria,
    Apple,
    Dragon,
    COUNT
};
constexpr int TREES = (int)Tree::COUNT;
constexpr int TREE_VARIANTS = 4;

// ---- 小物 (前半 = 自然物 64 種、後半 = 人工物) ----
enum class Prop : u8 {
    BerryBush,
    BerryBushRipe,
    Bush,
    ThornBush,
    FlowerRed,
    FlowerYellow,
    FlowerBlue,
    FlowerWhite,
    FlowerPurple,
    Tulip,
    Sunflower,
    RoseBush,
    GrassTuft,
    TallGrass,
    Fern,
    Reed,
    LilyPad,
    Clover,
    Aloe,
    PitcherPlant,
    GlowPlant,
    MushroomSmall,
    MushroomCluster,
    Boulder0,
    Boulder1,
    Boulder2,
    MossRock,
    SandRock,
    RockArch,
    BasaltColumns,
    SnowRock,
    IceRock,
    Stalagmite,
    Bones,
    Stump,
    Log,
    MossLog,
    Driftwood,
    OreStone,
    OreCopper,
    OreIron,
    OreCoal,
    OreGold,
    OreGem,
    OreMythril,
    OreUranium,
    CrystalShard,
    Obsidian,
    Coral0,
    Coral1,
    Coral2,
    Kelp,
    SeaRock,
    Shell,
    Geyser,
    HotSpring,
    Nest,
    Hive,
    TermiteMound,
    Volcano,
    Tumbleweed,
    CandyRock,
    EmberVent,
    BlightPod,
    NATURE_END,
    Rubble0 = NATURE_END,
    Rubble1,
    Rubble2,
    RubbleBig,
    Grave,
    Campfire,
    Crate,
    Barrel,
    HayBale,
    Scarecrow,
    Lamp0,
    Lamp1,
    Lamp2,
    Banner,
    Bench,
    Well,
    Scaffold,
    ScaffoldBig,
    Monolith,
    Portal,
    Totem,
    Tornado0,
    Meteor,
    Statue,
    FlowerBed,
    Fountain,
    Stall,
    Cart,
    Signpost,
    Shrine,
    Lantern,
    Hydrant,
    Vending,
    Billboard,
    TrafficLight,
    BusStop,
    HoloSign,
    Kiosk,
    Anvil,
    Dummy,
    Cannon,
    CampTent,
    Flagpole,
    Woodpile,
    Laundry,
    SolarLamp,
    Bollard,
    TrashBin,
    COUNT
};
constexpr int PROPS = (int)Prop::COUNT;
constexpr int NATURE_PROPS = (int)Prop::NATURE_END;

enum class Crop : u8 { Wheat, Rice, Corn, Vegetable, COUNT };
constexpr int CROPS = (int)Crop::COUNT;
constexpr int CROP_STAGES = 4;

// ---- 住民 (体+服 / 髪 / 帽子 / 持ち物 / 背負い物 を重ねて描く) ----
enum class Outfit : u8 {
    ChildA,
    ChildB,  // 子ども (昔 / 近代)
    Hide,
    Grass,  // 原始: 毛皮 / 草の服
    Tunic,
    Dress,
    Noble,  // 中世
    Shirt,
    Suit,
    Coat,  // 近代
    Casual,
    Tech,
    HoloRobe,  // 現代〜未来
    Farmer,
    Miner,
    Builder,
    Smith,
    Fisher,
    Merchant,
    Scholar,
    Priest,
    Doctor,
    Cook,
    Guard,
    Chief,
    King,
    President,
    Overseer,  // 統治者
    Militia,
    Archer,
    Swordsman,
    Knight,
    Musketeer,
    Soldier,
    Exo,
    Mage,
    General,
    COUNT
};
constexpr int OUTFITS = (int)Outfit::COUNT;
constexpr int SEXES = 2;                 // 0 男 1 女
enum class Dir : u8 { S, N, E, COUNT };  // W は E を左右反転
constexpr int DIRS = 3;
constexpr int UNIT_FRAMES = 8;  // 0 立ち, 1..4 歩き, 5..6 作業/攻撃, 7 倒れ
constexpr int HAIRS = 24;       // 種族ごとに 24 種 (後ろ 4 つはひげ)
constexpr int HAIR_BEARD = 20;

enum class Hat : u8 {
    Straw,
    Hood,
    Cap,
    Bandana,
    Feather,
    Turban,
    Beret,
    TopHat,
    Bowler,
    Fedora,
    Bonnet,
    ChefHat,
    NurseCap,
    HardHat,
    MinerLamp,
    FisherHat,
    MortarBoard,
    Mitre,
    WizardHat,
    Crown,
    Tiara,
    SkullHelm,
    Circlet,
    LeatherCap,
    ChainCoif,
    KnightHelm,
    PlumeHelm,
    Tricorn,
    ArmyHelm,
    ExoHelm,
    Visor,
    Halo,
    Headphones,
    Beanie,
    Glasses,
    FlowerCrown,
    COUNT
};
constexpr int HATS = (int)Hat::COUNT;

enum class Held : u8 {
    Club,
    Spear,
    Axe,
    Pickaxe,
    Hoe,
    Hammer,
    FishingRod,
    Basket,
    Torch,
    Staff,
    Sword,
    Shield,
    Bow,
    Halberd,
    Mace,
    Musket,
    Rifle,
    LaserGun,
    Wand,
    Book,
    Mug,
    Pan,
    Syringe,
    Scythe,
    Wrench,
    Briefcase,
    Phone,
    Umbrella,
    Flag,
    Bag,
    Cane,
    Lute,
    EnergyBlade,
    Tablet,
    Bucket,
    Flower,
    COUNT
};
constexpr int HELDS = (int)Held::COUNT;
constexpr int HELD_POSES = 3;  // 0 携行 1 振り上げ 2 振り下ろし/構え

enum class Back : u8 { Cape, Backpack, Quiver, Wings, Jetpack, Bundle, Tail, Shell, COUNT };
constexpr int BACKS = (int)Back::COUNT;

// ---- 動物・魔物 ----
enum class Beast : u8 {
    // 草食・家畜
    Rabbit,
    Deer,
    Boar,
    Sheep,
    Cow,
    Chicken,
    Horse,
    Goat,
    Elephant,
    Capybara,
    Camel,
    Panda,
    Pig,
    Giraffe,
    Zebra,
    Rhino,
    // 肉食
    Wolf,
    Fox,
    Bear,
    Lion,
    Croc,
    Snake,
    Tiger,
    Hyena,
    Cat,
    Dog,
    // 小型・水辺・空
    Frog,
    Turtle,
    Crab,
    Penguin,
    Seal,
    Eagle,
    Crow,
    Butterfly,
    Bee,
    Duck,
    Monkey,
    Owl,
    Parrot,
    // 水中
    Fish,
    Shark,
    Whale,
    Dolphin,
    Jelly,
    Squid,
    // 魔物・精霊
    Slime,
    Skeleton,
    Zombie,
    Ghost,
    Imp,
    Golem,
    IceGolem,
    Spider,
    Worm,
    Treant,
    Wisp,
    Lich,
    Seraph,
    Saucer,
    Alien,
    MechBeast,
    Unicorn,
    Griffin,
    Kirin,
    // 巨大ボス
    Dragon,
    Kraken,
    Phoenix,
    Colossus,
    Hydra,
    COUNT
};
constexpr int BEASTS = (int)Beast::COUNT;
constexpr int BEAST_FRAMES = 6;  // 0..3 移動, 4..5 攻撃

// ---- 乗り物 ----
enum class Vehicle : u8 {
    Raft,
    FishBoat,
    TradeShip,
    WarGalley,
    SteamShip,
    Battleship,
    Carrier,
    HoverShip,
    Submarine,
    Cart,
    Car,
    Truck,
    Bus,
    Tank,
    HoverCar,
    HoverTank,
    Artillery,
    Catapult,
    Mech,
    Airship,
    Fighter,
    Bomber,
    Helicopter,
    Drone,
    Rocket,
    Satellite,
    COUNT
};
constexpr int VEHICLES = (int)Vehicle::COUNT;
constexpr int VEHICLE_DIRS = 5;  // S, SE, E, NE, N (西側は左右反転)

// ---- 連番 ----
constexpr int HOUSE_BASE = 0;
constexpr int HOUSE_COUNT = RACES * HOUSE_LEVELS * HOUSE_VARIANTS;
constexpr int CIVIC_BASE = HOUSE_BASE + HOUSE_COUNT;
constexpr int CIVIC_COUNT = RACES * CIVICS * CIVIC_TIERS;
constexpr int WONDER_BASE = CIVIC_BASE + CIVIC_COUNT;
constexpr int TREE_BASE = WONDER_BASE + WONDERS;
constexpr int TREE_COUNT = TREES * TREE_VARIANTS;
constexpr int PROP_BASE = TREE_BASE + TREE_COUNT;
constexpr int CROP_BASE = PROP_BASE + PROPS;
constexpr int CROP_COUNT = CROPS * CROP_STAGES;
constexpr int VEHICLE_BASE = CROP_BASE + CROP_COUNT;
constexpr int VEHICLE_COUNT = VEHICLES * VEHICLE_DIRS;
constexpr int BEAST_BASE = VEHICLE_BASE + VEHICLE_COUNT;
constexpr int BEAST_COUNT = BEASTS * DIRS * BEAST_FRAMES;
constexpr int BODY_BASE = BEAST_BASE + BEAST_COUNT;
constexpr int BODY_COUNT = RACES * SEXES * OUTFITS * DIRS * UNIT_FRAMES;
constexpr int HAIR_BASE = BODY_BASE + BODY_COUNT;
constexpr int HAIR_COUNT = RACES * HAIRS * DIRS;
constexpr int HAT_BASE = HAIR_BASE + HAIR_COUNT;
constexpr int HAT_COUNT = RACES * HATS * DIRS;
constexpr int HELD_BASE = HAT_BASE + HAT_COUNT;
constexpr int HELD_COUNT = HELDS * DIRS * HELD_POSES;
constexpr int BACK_BASE = HELD_BASE + HELD_COUNT;
constexpr int BACK_COUNT = BACKS * DIRS;
constexpr int SPRITE_COUNT = BACK_BASE + BACK_COUNT;

constexpr int sprHouse(int race, int lv, int var) { return HOUSE_BASE + (race * HOUSE_LEVELS + (lv - 1)) * HOUSE_VARIANTS + var; }
constexpr int sprCivic(int race, Civic c, int tier) { return CIVIC_BASE + (race * CIVICS + (int)c) * CIVIC_TIERS + tier; }
constexpr int sprWonder(Wonder w) { return WONDER_BASE + (int)w; }
constexpr int sprTree(int t, int var) { return TREE_BASE + t * TREE_VARIANTS + var; }
constexpr int sprProp(Prop p) { return PROP_BASE + (int)p; }
constexpr int sprCrop(int c, int stage) { return CROP_BASE + c * CROP_STAGES + stage; }
constexpr int sprVehicle(int v, int dir5) { return VEHICLE_BASE + v * VEHICLE_DIRS + dir5; }
constexpr int sprBeast(int b, int dir, int frame) { return BEAST_BASE + (b * DIRS + dir) * BEAST_FRAMES + frame; }
constexpr int sprBody(int race, int sex, int outfit, int dir, int frame) {
    return BODY_BASE + (((race * SEXES + sex) * OUTFITS + outfit) * DIRS + dir) * UNIT_FRAMES + frame;
}
constexpr int sprHair(int race, int style, int dir) { return HAIR_BASE + (race * HAIRS + style) * DIRS + dir; }
constexpr int sprHat(int race, int hat, int dir) { return HAT_BASE + (race * HATS + hat) * DIRS + dir; }
constexpr int sprHeld(int item, int dir, int pose) { return HELD_BASE + (item * DIRS + dir) * HELD_POSES + pose; }
constexpr int sprBack(int item, int dir) { return BACK_BASE + item * DIRS + dir; }

// ---- 画素の役割コード (テクスチャ C, R8_UINT) ----
constexpr u8 CODE_NONE = 0;
constexpr u8 CODE_DYE1 = 1;    // 1..7     個体ごとの染め色 1 (服・壁)
constexpr u8 CODE_DYE2 = 8;    // 8..15    個体ごとの染め色 2 (差し色・屋根)
constexpr u8 CODE_TEAM0 = 16;  // 16..79   国の主色 (強さ 0..63)
constexpr u8 CODE_TEAM2 = 80;  // 80..95   国の副色
constexpr u8 CODE_HAIR = 96;   // 96..103  髪・毛皮
constexpr u8 CODE_SKIN = 104;  // 104..111 肌
constexpr u8 CODE_LEAF = 112;  // 112..127 季節で変化する葉
constexpr u8 CODE_EMIS = 128;  // 128..255 発光 (窓・ネオン)。下位7bit = 窓ごとの乱数

// ---- 地面素材 56 種 + 崖 8 種 (テクスチャ配列のレイヤー) ----
enum class Ground : u8 {
    Grass,
    Meadow,
    DryGrass,
    Clover,
    FlowerField,
    Moss,
    Forest,
    PineFloor,
    Autumn,
    Blossom,
    Savanna,
    Jungle,
    Swamp,
    Tundra,
    Sand,
    WhiteSand,
    Desert,
    RedDesert,
    Salt,
    Soil,
    Mud,
    Clay,
    Terracotta,
    Gravel,
    Pebble,
    Snow,
    SnowDrift,
    Ice,
    Glacier,
    Rock,
    Mountain,
    Peak,
    Granite,
    Basalt,
    Limestone,
    Slate,
    Mycelium,
    Crystal,
    Candy,
    Ember,
    Blight,
    Ash,
    Lava,
    Obsidian,
    Star,
    Farmland,
    Paddy,
    Dirt,
    Cobble,
    Paved,
    BrickRoad,
    Boardwalk,
    Asphalt,
    Smart,
    Seabed,
    Reef,
    GROUND_END,
    CliffRock = GROUND_END,
    CliffSoil,
    CliffSand,
    CliffClay,
    CliffIce,
    CliffDark,
    CliffCrystal,
    CliffCandy,
    COUNT
};
constexpr int GROUNDS = (int)Ground::COUNT;
constexpr int GROUND_KINDS = (int)Ground::GROUND_END;

// ---- スプライト定義 (パック内のバイナリ形式) ----
struct SpriteDef {
    u16 layer = 0, x = 0, y = 0, w = 0, h = 0;  // アトラス内の画素矩形 (左上原点)
    i16 ox = 0, oy = 0;                         // 原点(0,0,0)から見た矩形の左下 (画素, 上向き正)
    u16 hx = 0, hy = 0, hw = 0, hh = 0;         // 俯瞰高さアトラスの矩形
    i16 hox = 0, hoy = 0;                       // 同、原点から見た左下 (高さ画素)
    u16 ppt = 16;                               // このスプライトの 1 タイルあたり画素数
    f32 maxZ = 1;                               // 高さチャンネル 1.0 が表すタイル数
    f32 depthY = 0;                             // 奥行き判定に使う y (原点からの差)
};
static_assert(sizeof(SpriteDef) == 36);

constexpr int HEIGHT_PPT = 8;  // 俯瞰高さアトラスの 1 タイルあたり画素数

struct AtlasHeader {
    u32 magic = 0x41584247;  // "GBXA"
    u32 version = 2;
    u32 hd = 0;
    u32 size = 2048;  // アトラス 1 枚の辺
    u32 layers = 0;
    u32 mips = 1;
    u32 sprites = 0;
    u32 heightSize = 0;  // 俯瞰高さアトラスの辺 (1 枚)
    u32 format = 0;      // 0 = RGBA8, 1 = ASTC
    u32 blockA = 4, blockB = 4;
    u32 sizeB = 2048;      // 法線アトラスの辺 (A と同じか半分)
    u32 groundSize = 256;  // 地面素材 1 枚の辺
    u32 groundTiles = 16;  // 地面素材 1 枚が覆うタイル数
    u32 groundMips = 1;
    u32 reserved = 0;
};
static_assert(sizeof(AtlasHeader) == 64);

// ---- 住民の骨格 (artgen と本体で同じ式を使い、髪・帽子・持ち物の位置を合わせる) ----
struct BodyShape {
    f32 h, shoulder, hip, limb, head, headZ, bulk;
};  // 身長, 肩幅/2, 腰幅/2, 手足の太さ, 頭の半径, 頭の縦比, 胴の厚み
constexpr BodyShape bodyShape(int race, int sex, bool child) {
    constexpr BodyShape S[RACES] = {
        {1.00f, .165f, .120f, .052f, .162f, .92f, .105f},  // Huma
        {1.08f, .150f, .105f, .045f, .152f, .96f, .092f},  // Sylva
        {.80f, .200f, .160f, .066f, .172f, .90f, .140f},   // Gard
        {1.22f, .240f, .165f, .080f, .172f, .90f, .150f},  // Orga
        {1.04f, .175f, .125f, .056f, .158f, .88f, .110f},  // Saura
        {.96f, .155f, .118f, .050f, .166f, .90f, .100f},   // Feria
        {1.02f, .155f, .112f, .048f, .156f, .95f, .096f},  // Nerea
        {1.02f, .180f, .125f, .058f, .162f, .88f, .115f},  // Automa
    };
    BodyShape b = S[race];
    if (sex == 1) {
        b.h *= .95f;
        b.shoulder *= .86f;
        b.hip *= 1.06f;
        b.limb *= .90f;
        b.bulk *= .90f;
    }
    if (child) {
        b.h *= .66f;
        b.shoulder *= .70f;
        b.hip *= .72f;
        b.limb *= .82f;
        b.head *= .90f;
        b.bulk *= .78f;
    }
    return b;
}
struct Pose {
    vec3 hip, chest, head;  // 中心
    vec3 handL, handR, elbL, elbR, footL, footR, kneeL, kneeR;
    f32 lean = 0;  // 前傾
    bool lying = false;
};
// dir: 0 S(手前向き) 1 N(奥向き) 2 E(右向き)。前方ベクトルに沿って手足を振る
inline Pose poseOf(int race, int sex, bool child, int dir, int frame) {
    BodyShape b = bodyShape(race, sex, child);
    f32 legH = b.h * .34f, torso = b.h * .30f;
    vec3 fw = dir == 0 ? vec3{0, -1, 0} : (dir == 1 ? vec3{0, 1, 0} : vec3{1, 0, 0});
    vec3 rt = dir == 0 ? vec3{-1, 0, 0} : (dir == 1 ? vec3{1, 0, 0} : vec3{0, -1, 0});  // 本人から見た右手側
    Pose p;
    f32 sw = 0, bob = 0;
    if (frame >= 1 && frame <= 4) {
        constexpr f32 S[4] = {1.f, .0f, -1.f, .0f}, B[4] = {-.012f, .022f, -.012f, .022f};
        sw = S[frame - 1];
        bob = B[frame - 1];
    }
    f32 step = b.h * .15f;
    p.lean = frame == 5 ? -.04f : (frame == 6 ? .09f : (frame >= 1 && frame <= 4 ? .025f : 0.f));
    p.hip = vec3{0, 0, legH + bob};
    p.chest = p.hip + vec3{0, 0, torso * .72f} + fw * (p.lean * .6f);
    p.head = p.hip + vec3{0, 0, torso + b.head * b.headZ * .92f} + fw * p.lean;
    f32 lift = frame == 2 || frame == 4 ? b.h * .05f : 0.f;
    p.footL = rt * (-b.hip * .62f) + fw * (step * sw) + vec3{0, 0, frame == 4 ? lift : 0.f};
    p.footR = rt * (b.hip * .62f) + fw * (-step * sw) + vec3{0, 0, frame == 2 ? lift : 0.f};
    p.kneeL = lerp(p.footL, p.hip + rt * (-b.hip * .6f), .5f) + fw * (.03f * b.h);
    p.kneeR = lerp(p.footR, p.hip + rt * (b.hip * .6f), .5f) + fw * (.03f * b.h);
    vec3 shL = p.chest + rt * (-b.shoulder) + vec3{0, 0, torso * .16f}, shR = p.chest + rt * b.shoulder + vec3{0, 0, torso * .16f};
    f32 arm = b.h * .27f;
    p.handL = shL + vec3{0, 0, -arm} + fw * (-step * .8f * sw) + rt * (-.02f);
    p.handR = shR + vec3{0, 0, -arm} + fw * (step * .8f * sw) + rt * .02f;
    if (frame == 5) {
        p.handR = shR + vec3{0, 0, arm * .82f} + fw * (-.02f) + rt * .05f;
        p.handL = shL + fw * (arm * .6f) + vec3{0, 0, -arm * .35f};
    }
    if (frame == 6) {
        p.handR = shR + vec3{0, 0, -arm * .30f} + fw * (arm * .85f);
        p.handL = shL + fw * (arm * .3f) + vec3{0, 0, -arm * .7f};
    }
    p.elbL = lerp(shL, p.handL, .5f) + rt * (-.03f) + fw * -.015f;
    p.elbR = lerp(shR, p.handR, .5f) + rt * .03f + fw * -.015f;
    p.lying = frame == 7;
    return p;
}

}  // namespace gb::art
