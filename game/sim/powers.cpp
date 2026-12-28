// 神の力: 一覧の表と、大地・自然・命・恵み・災い・国・世界の本体
#include "game/sim/powers.h"

namespace gb::sim {
using art::Beast;
using art::Ground;
using art::Prop;
using art::Race;
using art::Tree;

const char* const TAB_NAME[(int)Tab::COUNT] = {"大地", "自然", "人々", "動物", "魔物", "恵み", "災い", "爆弾", "国", "世界"};
const char* const TREE_NAME[art::TREES] = {
    "ナラ",
    "マツ",
    "シラカバ",
    "ヤシ",
    "アカシア",
    "密林の大木",
    "ヤナギ",
    "サクラ",
    "カエデ",
    "枯れ木",
    "雪のマツ",
    "サボテン",
    "大きのこ",
    "水晶の木",
    "お菓子の木",
    "火の木",
    "蝕みの木",
    "竹",
    "歯車の木",
    "星の木",
    "巨木",
    "バオバブ",
    "マングローブの木",
    "イチョウ",
    "イトスギ",
    "フジ",
    "リンゴの木",
    "竜血樹",
};

namespace {
struct Named {
    Prop p;
    const char* name;
    const char* note;
    bool one;
};  // one: 1 回に 1 つだけ置く
const Named PLANTS[] = {
    {Prop::BerryBushRipe, "実のなる茂み", "摘むと食べ物になる", false},
    {Prop::Bush, "茂み", "小さな生き物がかくれる", false},
    {Prop::ThornBush, "いばら", "かたいとげのある茂み", false},
    {Prop::FlowerRed, "赤い花", "", false},
    {Prop::FlowerYellow, "黄色い花", "", false},
    {Prop::FlowerBlue, "青い花", "", false},
    {Prop::FlowerWhite, "白い花", "", false},
    {Prop::FlowerPurple, "紫の花", "", false},
    {Prop::Tulip, "チューリップ", "", false},
    {Prop::Sunflower, "ヒマワリ", "", false},
    {Prop::RoseBush, "バラの茂み", "", false},
    {Prop::GrassTuft, "草むら", "草食の動物が食べる", false},
    {Prop::TallGrass, "背の高い草", "", false},
    {Prop::Fern, "シダ", "", false},
    {Prop::Reed, "アシ", "水辺の草", false},
    {Prop::LilyPad, "スイレン", "水の上に浮かぶ", false},
    {Prop::Clover, "クローバー", "", false},
    {Prop::Aloe, "アロエ", "", false},
    {Prop::PitcherPlant, "うつぼかずら", "虫を待つ草", false},
    {Prop::GlowPlant, "光る草", "夜にほのかに光る", false},
    {Prop::MushroomSmall, "きのこ", "", false},
    {Prop::MushroomCluster, "きのこの群れ", "", false},
    {Prop::Boulder0, "大きな岩", "", true},
    {Prop::MossRock, "苔むした岩", "", true},
    {Prop::SandRock, "砂岩", "", true},
    {Prop::RockArch, "岩のアーチ", "風がけずった門", true},
    {Prop::BasaltColumns, "柱の岩", "六角の柱がならぶ", true},
    {Prop::SnowRock, "雪の岩", "", true},
    {Prop::IceRock, "氷の岩", "", true},
    {Prop::Stalagmite, "石筍", "", true},
    {Prop::Log, "倒れた木", "", true},
    {Prop::CrystalShard, "水晶", "", true},
    {Prop::Obsidian, "黒曜石", "", true},
    {Prop::Coral0, "サンゴ", "海の中に育つ", false},
    {Prop::Coral1, "枝サンゴ", "", false},
    {Prop::Coral2, "丸いサンゴ", "", false},
    {Prop::Kelp, "海藻の森", "", false},
    {Prop::SeaRock, "海の岩", "", true},
    {Prop::Geyser, "間欠泉", "ときどき湯をふき上げる", true},
    {Prop::HotSpring, "温泉", "", true},
    {Prop::Nest, "鳥の巣", "", true},
    {Prop::Hive, "ハチの巣", "", true},
    {Prop::TermiteMound, "アリの塔", "", true},
    {Prop::Volcano, "小さな火山", "", true},
    {Prop::CandyRock, "お菓子の岩", "", true},
    {Prop::EmberVent, "火の吹き出し口", "", true},
    {Prop::BlightPod, "蝕みのさや", "", true},
};
const char* const ORE_NAME[8] = {"石の鉱脈", "銅の鉱脈", "鉄の鉱脈", "石炭の鉱脈", "金の鉱脈", "宝石の鉱脈", "ミスリルの鉱脈", "ウランの鉱脈"};
struct Woe {
    Hz k;
    const char *name, *icon, *note;
    Use use;
    f32 r, lo, hi, life, p;
    i8 faith;
    f32 weight;
};  // faith: 信仰の系統
const Woe WOES[] = {
    {Hz::Tornado, "竜巻", "wind", "ふらふらと進み、物も家も巻き上げる", Use::Tap, 3, 1.5f, 6, 520, 1.f, 3, 1.f},
    {Hz::Quake, "地震", "quake", "建物がゆれてこわれ、地面が波うつ", Use::Tap, 13, 6, 26, 90, .95f, 1, 1.6f},
    {Hz::Storm, "あらし", "storm", "雷と風がしばらく続く", Use::Tap, 13, 6, 26, 520, .8f, 3, 1.f},
    {Hz::Tsunami, "高波", "tsunami", "海から波の壁が進み、低い土地をさらう", Use::Tap, 12, 6, 24, 440, 1.f, 2, 1.6f},
    {Hz::Volcano, "噴火", "heat", "地面がもり上がり、火山になる", Use::Tap, 16, 10, 26, 380, 1.f, 1, 2.2f},
    {Hz::Locust, "イナゴの群れ", "hunger", "畑から畑へ飛びうつる", Use::Tap, 6, 3, 12, 700, 1.f, 1, 1.f},
    {Hz::Snow, "大雪", "snow", "家のない人にはつらい寒さ", Use::Tap, 24, 10, 40, 600, 1.f, 2, .8f},
    {Hz::Acid, "酸の雨", "acid", "草木が枯れ、建物が少しずついたむ", Use::Tap, 9, 4, 20, 400, .4f, 4, 1.f},
    {Hz::Ash, "灰の雲", "ashcloud", "灰がつもり、しばらく草が育たない", Use::Tap, 24, 10, 40, 500, .5f, 1, .8f},
    {Hz::Portal, "魔物の門", "portal_in", "しばらくの間、魔物が出てくる", Use::Tap, 2, 0, 0, 1500, 1.f, 4, 1.6f},
    {Hz::Virus, "はやり病", "virus", "近くの人から人へうつる。医療の進んだ街には広がりにくい", Use::Tap, 6, 3, 14, 300, 1.f, 4, 1.2f},
    {Hz::Laser, "光の柱", "laser", "指を動かした所を焼く", Use::Brush, 2.2f, 1, 5, 24, 1.f, 0, .3f},
    {Hz::BlackHole, "黒い穴", "blackhole", "何もかも吸いこむ", Use::Tap, 7, 3, 12, 300, 1.f, 4, 2.2f},
};
const char* const SHAPE_NAME[7][3] = {{"深い海", "terrain_deep", "船と魚の世界"}, {"浅い海", "terrain_shallow", "歩いて渡れる"},
    {"砂浜", "terrain_sand", "海ぎわの低い土地"}, {"平地", "terrain_soil", "街をつくりやすい"}, {"丘", "terrain_hill", "見晴らしのよい高台"},
    {"山", "terrain_mountain", "歩いてはこえられない"}, {"高い峰", "terrain_peak", "雪をかぶる高さ"}};
bool rubble(u16 o) { return isProp(o) && propOf(o) >= Prop::Rubble0 && propOf(o) <= Prop::RubbleBig; }
bool inSea(Prop p) { return (p >= Prop::Coral0 && p <= Prop::SeaRock) || p == Prop::LilyPad; }
vec2 mid(const City& c) { return {(f32)c.cx + .5f, (f32)c.cy + .5f}; }
}  // namespace

const std::vector<PowerDef>& powers() {
    static const std::vector<PowerDef> T = [] {
        std::vector<PowerDef> v;
        auto add = [&](int kind, int arg, const std::string& name, const std::string& icon, const std::string& note, Tab tab, Use use = Use::Tap,
                       f32 r = 0, f32 lo = 0, f32 hi = 0, Opt opt = Opt::None,
                       const std::string& badge = "") { v.push_back({(u8)kind, arg, name, icon, note, tab, use, r, lo, hi, opt, badge}); };
        const Use B = Use::Brush, P = Use::Tap;
        const Opt K = Opt::Strength;
        // ---- 大地
        add(GP_RAISE, 0, "大地を上げる", "terrain_up", "なぞると土地がもり上がる。家は土地ごと持ち上がる", Tab::Land, B, 4, 1, 24, K);
        add(GP_LOWER, 0, "大地を下げる", "terrain_down", "海より低くなると水が入る", Tab::Land, B, 4, 1, 24, K);
        add(GP_LEVEL, 0, "ならす", "terrain_level", "でこぼこをなだらかにする", Tab::Land, B, 5, 1, 24, K);
        for (int k = 0; k < 7; k++) add(GP_SHAPE, k, SHAPE_NAME[k][0], SHAPE_NAME[k][1], SHAPE_NAME[k][2], Tab::Land, B, 4, 1, 30);
        add(GP_ICE, 0, "こおらせる", "terrain_ice", "水は氷になり、陸は雪原になる。春には氷がとける", Tab::Land, B, 4, 1, 24);
        add(GP_LAVA, 0, "溶岩", "terrain_lava", "低い方へ流れ、冷えると岩になる", Tab::Land, B, 1, 1, 12);
        add(GP_ROAD, 0, "道と橋", "road", "陸には道、水の上には橋ができる", Tab::Land, B, 1, .5f, 4);
        add(GP_ERASE, 0, "けしごむ", "eraser", "木や草、道や畑を消す", Tab::Land, B, 3, .5f, 24);
        add(GP_SPONGE, 0, "スポンジ", "sponge", "火、焼けあと、氷、溶岩、がれきをふき取る", Tab::Land, B, 4, 1, 24);
        add(GP_CHOP, 0, "木を切る", "chop", "木だけを取りのぞく", Tab::Land, B, 3, .5f, 24);
        add(GP_RAZE, 0, "建物をこわす", "demolish", "中の人は先に外へ出る", Tab::Land, B, 1, .5f, 16);
        for (int k = 0; k < (int)Biome::COUNT; k++) {
            const BiomeDef& d = biomeDef((Biome)k);
            add(GP_BIOME, k, d.name, k ? std::string("biome_") + d.key : "terrain_soil", d.note, Tab::Land, B, 5, 1, 30);
        }
        // ---- 自然
        add(GP_SEED, 0, "種まき", "seed", "その土地に合う草木が芽を出す", Tab::Nature, B, 5, 1, 30);
        add(GP_FERTILE, 0, "肥やし", "fertile", "草木と作物がぐんと育つ", Tab::Nature, B, 5, 1, 30);
        for (int k = 0; k < art::TREES; k++) add(GP_TREE, k, TREE_NAME[k], "tree_" + std::to_string(k), "", Tab::Nature, B, 2, .5f, 24);
        for (const Named& q : PLANTS)
            add(GP_PLANT, (int)q.p, q.name, "prop_" + std::to_string((int)q.p), q.note, Tab::Nature, B, q.one ? .5f : 2.f, .5f, q.one ? 6.f : 20.f);
        for (int k = 0; k < 8; k++)
            add(GP_ORE, k, ORE_NAME[k], "prop_" + std::to_string((int)Prop::OreStone + k), "街の人が掘りに来る", Tab::Nature, B, 1, .5f, 8);
        // ---- 命
        for (int k = 0; k < RACE_N; k++)
            add(GP_PEOPLE, k, raceDef(k).name, "race_" + std::to_string(k), "近くの街に加わる。街がなければ、新しい村を開く", Tab::Folk, P, 0, 0, 0,
                Opt::Count);
        for (int k = 0; k < RACE_N; k++)
            add(GP_VILLAGE, k, std::string(raceDef(k).name) + "の村", "found", "家と畑のそろった村を、選んだ文明レベルで置く", Tab::Folk, P, 0, 0, 0,
                Opt::Level, "race_" + std::to_string(k));
        for (int k = 0; k < art::BEASTS; k++) {
            const BeastDef& d = beastDef(k);
            add(GP_BEAST, k, d.name, d.icon, d.note, d.flags & BF_MONSTER ? Tab::Monster : Tab::Beast, P, 0, 0, 0,
                d.flags & BF_BOSS ? Opt::None : Opt::Count);
        }
        // ---- 恵み
        add(GP_HEAL, 0, "いやしの光", "heal", "けがと病が治っていく", Tab::Bless, P, 9, 3, 24);
        add(GP_RAIN, 0, "恵みの雨", "rain", "火を消し、草木の芽を出させる", Tab::Bless, P, 20, 6, 40);
        add(GP_HARVEST, 0, "豊作", "food", "畑が一度に実り、倉に食べ物が入る", Tab::Bless, P, 14, 5, 40);
        add(GP_GOLD, 0, "金の雨", "goldrain", "人々と街に、お金がふる", Tab::Bless, P, 9, 3, 24);
        add(GP_CALM, 0, "災いをしずめる", "shield", "竜巻や地震、火事などを消す", Tab::Bless, P, 18, 5, 50);
        add(GP_RAINBOW, 0, "虹", "rainbow", "見た人の気持ちが明るくなる", Tab::Bless, P, 24, 8, 50);
        add(GP_WISDOM, 0, "知恵の光", "wisdom", "その国の研究が大きく進む", Tab::Bless, P, 9, 3, 24);
        add(GP_PEACE, 0, "心をしずめる", "peace", "けんかと戦いが止まり、街の人の心が落ちつく", Tab::Bless, P, 14, 5, 40);
        add(GP_LOVE, 0, "縁むすび", "love", "近くの独り身どうしが結ばれる", Tab::Bless, P, 14, 5, 30);
        add(GP_CHILD, 0, "子宝", "fertility", "夫婦のもとに、子どもが生まれる", Tab::Bless, P, 14, 5, 30);
        add(GP_YOUTH, 0, "若返り", "youth", "大人が 10 才ずつ若くなる", Tab::Bless, P, 7, 2, 20);
        add(GP_WARD, 0, "守りの結界", "barrier", "5 年の間、魔物と災いをよせつけない", Tab::Bless, P, 14, 6, 34);
        add(GP_MEND, 0, "直す手", "build_hand", "建物の傷とがれきが消える", Tab::Bless, P, 14, 4, 40);
        add(GP_HASTE, 0, "追い風", "haste", "建てている途中の建物が、いっきに進む", Tab::Bless, P, 14, 4, 40);
        // ---- 災い
        add(GP_BOLT, 0, "雷", "lightning", "ねらった 1 か所に落ちる", Tab::Woe, P);
        add(GP_FIRE, 0, "火をつける", "fire", "燃える物があると広がる", Tab::Woe, B, 1, .5f, 12);
        add(GP_CURSE, 0, "のろい", "curse", "人々の気持ちが沈み、街への忠誠が下がる", Tab::Woe, P, 12, 4, 30);
        for (const Woe& q : WOES) add(GP_WOE, (int)q.k, q.name, q.icon, q.note, Tab::Woe, q.use, q.r, q.lo, q.hi);
        // ---- 爆弾
        for (int k = 1; k <= BOMBS; k++)
            add(GP_BOMB, k, bombDef(k).name, "bomb_" + std::to_string(k), bombDef(k).note, Tab::Bomb, P, bombDef(k).r, 0, 0, Opt::Bomb);
        // ---- 国
        const Use S = Use::Pick;
        add(GP_WAR, 0, "戦争を起こす", "war", "1 つ目の国が、2 つ目の国へ攻めこむ", Tab::Nation, S);
        add(GP_TRUCE, 0, "仲直り", "treaty", "戦いを終わらせ、14 年の約束を結ばせる", Tab::Nation, S);
        add(GP_ALLY, 0, "同盟", "alliance", "2 つの国が助け合う", Tab::Nation, S);
        add(GP_BREAK, 0, "仲を裂く", "anger", "同盟や交易をやめさせる", Tab::Nation, S);
        add(GP_TRADE, 0, "交易を始める", "trade", "2 つの国が品物を行き来させる", Tab::Nation, S);
        add(GP_KNEEL, 0, "従わせる", "flag", "1 つ目の国が、2 つ目の国に従う", Tab::Nation, S);
        add(GP_FREE, 0, "独立", "rebel", "選んだ街が、新しい国になる", Tab::Nation, S);
        add(GP_CEDE, 0, "街をゆずる", "map", "選んだ街を、別の国へわたす", Tab::Nation, S);
        add(GP_CROWN, 0, "王にする", "crown", "選んだ人が、その国を治める", Tab::Nation, S);
        add(GP_HERO, 0, "英雄にする", "trophy", "選んだ人が、語りつがれる英雄になる", Tab::Nation, S);
        add(GP_ORACLE, 0, "国への神託", "idea", "国の方針を夢で伝える。信じるかどうかは、治める人の信仰しだい", Tab::Nation, S);
        // ---- 世界
        add(GP_SEA, 1, "海面を上げる", "sea_up", "世界中の低い土地が沈む", Tab::World, Use::World);
        add(GP_SEA, -1, "海面を下げる", "sea_down", "海の底が陸になる", Tab::World, Use::World);
        add(GP_SKY, 0, "晴れにする", "sun", "3 か月の間、よく晴れる", Tab::World, Use::World);
        add(GP_SKY, 1, "雨にする", "rain", "3 か月の間、雨がふる", Tab::World, Use::World);
        add(GP_SKY, 2, "嵐にする", "storm", "3 か月の間、荒れた空になる", Tab::World, Use::World);
        for (int k = 0; k < (int)Age::COUNT; k++) add(GP_AGE, k, AGE_DEF[k].name, AGE_DEF[k].icon, AGE_DEF[k].note, Tab::World, Use::World);
        return v;
    }();
    return T;
}

// ------------------------------------------------------------ 受けとめと記録
void Sim::witness(vec2 at, f32 r, bool good, int faith, f32 weight, int id, const std::string& name, int big) {
    const int ci = cityNear(at, r + 24);
    if (rule(RU_NOTICE) == 0) {
        if (faith >= 0 && faith < FAITHS) divine[faith] = tmin(60.f, divine[faith] + weight * .3f);
        const int holy = ci >= 0 ? C[(size_t)ci].religion : -1;
        const u8 kind = (u8)(good ? Mem::Miracle : Mem::Wrath);
        nearPeople(at, r + 8, [&](int i) {  // 近くで見た人は、長く覚えている
            Person& p = P[(size_t)i];
            PersonX& x = X[(size_t)i];
            p.faith = (u8)tmin(255, p.faith + (int)(4.f + weight * 6.f));
            for (int k = 0; k < 3; k++)
                if (x.mem[k].kind == kind && month() - x.mem[k].month < 3) return;
            remember(i, good ? Mem::Miracle : Mem::Wrath, (int)((good ? 14.f : -14.f) * (1.f + weight)));
            if (x.religion < 0 && holy >= 0 && rng.chance(.3f)) x.religion = holy;
            if (weight >= 1 && p.adult() && rng.chance(.012f * weight)) addTrait(i, 113);
        });
        if (ci >= 0) {
            City& c = C[(size_t)ci];
            c.seen = month();
            if (good) c.loyalty = tmin(100.f, c.loyalty + weight);
        }
    }
    if (!big || id < 0) return;
    GodMark& g = mark_[id % 160];
    const bool again = month() - g.month < 6 && dist2(g.at, at) < 60 * 60;
    g = {month(), at};
    if (!again) noteW(LK_GOD, big, at, -1, ci, name);  // 同じ力を続けて使っても、書くのは 1 回だけ
}

// ------------------------------------------------------------ 海面
void Sim::setSea(int s) {
    s = clamp(s, SEA0 - 40, SEA0 + 40);
    if (s == w.sea) return;
    const int was = w.sea;
    w.sea = s;
    std::vector<int> gone;
    const size_t n = (size_t)w.w * (size_t)w.h;
    for (size_t k = 0; k < n; k++) {
        const bool a = w.height[k] < was, b = w.height[k] < s;
        if (a == b) continue;
        const bool bridge = w.flags[k] & TF_BRIDGE;
        if (b) {  // 沈んだ
            if (w.occ[k]) {
                if (gone.empty() || gone.back() != (int)w.occ[k] - 1) gone.push_back((int)w.occ[k] - 1);
            }
            w.obj[k] = 0;
            w.fire[k] = 0;
            w.burn[k] = 0;
            w.flags[k] &= (u8) ~(TF_LAVA | TF_ASH | TF_FARM);
            if (!bridge) {
                w.over[k] = 0;
                w.flags[k] &= (u8)~TF_ROAD;
            }
        } else {
            w.obj[k] = 0;
            w.flags[k] &= (u8) ~(TF_ICE | TF_BRIDGE);
        }  // 陸になった
    }
    std::sort(gone.begin(), gone.end());
    gone.erase(std::unique(gone.begin(), gone.end()), gone.end());
    for (int b : gone)
        if (B[(size_t)b].type) {
            evacuate(b, 0);
            removeBuilding(b, false);
        }
    std::fill(w.tdirty.begin(), w.tdirty.end(), (u8)3);
    regDirty = true;
    zoneDirty = true;
}

// ------------------------------------------------------------ 人と動物を置く
vec2 Sim::landSpot(vec2 at, int r) const {  // 近くの、人が立てる所。なければ x が負
    vec2 best{-1, -1};
    f32 bd = 1e9f;
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++) {
            const int x = (int)at.x + i, y = (int)at.y + j;
            if (!w.in(x, y)) continue;
            const int t = w.at(x, y);
            if (!w.land(t) || w.water(t) || w.occ[(size_t)t]) continue;
            const f32 d = (f32)(i * i + j * j);
            if (d < bd) {
                bd = d;
                best = {(f32)x + .5f, (f32)y + .5f};
            }
        }
    return best;
}
bool Sim::roomFor(vec2 at) const {  // 新しい村を開けるか
    if (cityNear(at, 18) >= 0) return false;
    for (int j = -7; j <= 7; j++)
        for (int i = -7; i <= 7; i++) {
            const int x = (int)at.x + i, y = (int)at.y + j;
            if (!w.in(x, y) || w.occ[(size_t)w.at(x, y)]) return false;
        }
    return true;
}
int Sim::dropPeople(int race, vec2 at, int n) {
    race = clamp(race, 0, RACE_N - 1);
    const vec2 q = landSpot(at, 8);
    if (q.x < 0) {
        say("ここには人が立てません");
        return 0;
    }
    n = tmin(n, popCap - pop);
    if (n <= 0) {
        say("人口が上限に届いています");
        return 0;
    }
    int ci = cityAt((int)q.x, (int)q.y);
    if (ci < 0 || !C[(size_t)ci].alive) ci = cityNear(q, 18);
    int fresh = -1;
    if (ci < 0) {  // 近くに街がなければ、自分たちの村を開く
        if (!roomFor(q)) {
            say("村を開く広さがありません");
            return 0;
        }
        fresh = foundNation(race, q, 0, 1);
        if (fresh < 0) {
            say("国の数が上限に届いています");
            return 0;
        }
        ci = N[(size_t)fresh].capital;
        City& c = C[(size_t)ci];
        c.res[R_GRAIN] += (f32)n * 5.f;
        c.res[R_FRUIT] += (f32)n * 2.f;
        c.res[R_WOOD] += 30;
    }
    const RaceDef& rd = raceDef(race);
    int made = 0, one = -1;
    for (int k = 0; k < n; k++) {
        vec2 z = q + vec2{rng.range(-2.5f, 2.5f), rng.range(-2.5f, 2.5f)};
        const int t = w.clampAt((int)z.x, (int)z.y);
        if (!w.land(t) || w.water(t) || w.occ[(size_t)t]) z = q;
        const int i = spawnPerson(z, race, k & 1, (i32)(((f32)rd.adult + 1.f + rng.f() * (f32)rd.adult * .9f) * YM), ci);
        if (i < 0) break;
        made++;
        goOut(i, z);
        Person& p = P[(size_t)i];
        p.act = (u8)Act::Rest;
        p.phase = 1;
        p.timer = (i16)(20 + rng.below(60));
        if (one >= 0 && (k & 1) && rng.chance(.6f)) {
            marry(one, i);
            one = -1;
        } else if (!(k & 1))
            one = i;
    }
    emit(Ev::Magic, q, .5f, 1.2f);
    if (fresh >= 0) {
        census();
        succession(fresh);
        refreshNation(fresh);
    }
    return made;
}
int Sim::dropBeasts(int kind, vec2 at, int n) {
    if (kind < 0 || kind >= art::BEASTS) return 0;
    const BeastDef& d = beastDef(kind);
    int made = 0;
    Animal a;
    a.kind = (u8)kind;
    vec2 q{-1, -1};
    for (int r = 0; r <= 9 && q.x < 0; r++)
        for (int j = -r; j <= r && q.x < 0; j++)
            for (int i = -r; i <= r; i++) {
                if (tmax(std::abs(i), std::abs(j)) != r) continue;
                const vec2 z{std::floor(at.x) + (f32)i + .5f, std::floor(at.y) + (f32)j + .5f};
                if (beastCan(a, d, z)) {
                    q = z;
                    break;
                }
            }
    if (q.x < 0) {
        say(std::string(d.name) + (d.flags & BF_WATER ? "は水の中でしかくらせません" : "はここではくらせません"));
        return 0;
    }
    for (int k = 0; k < n; k++) {
        if (beasts >= beastCap) {
            say("動物の数が上限に届いています");
            break;
        }
        vec2 z = q + (k ? vec2{rng.range(-2.5f, 2.5f), rng.range(-2.5f, 2.5f)} : vec2{});
        if (!beastCan(a, d, z)) z = q;
        if (spawnAnimal(kind, z, d.life >= 255 ? 1.f : 1.f + rng.f() * (f32)d.life * .3f) < 0) break;
        made++;
    }
    if (made) emit(Ev::Magic, q, .5f, d.size);
    return made;
}
std::vector<int> Sim::folkIn(vec2 at, f32 r) {  // 範囲の中にいる人 (外の人と、建物の中の人)
    std::vector<int> v;
    nearPeople(at, r, [&](int i) { v.push_back(i); });
    std::vector<int> bs = buildsIn(at, r);
    std::vector<int> cs;
    for (int b : bs) cs.push_back(B[(size_t)b].city);
    std::sort(cs.begin(), cs.end());
    cs.erase(std::unique(cs.begin(), cs.end()), cs.end());
    for (int c : cs)
        if (c >= 0)
            for (int i : C[(size_t)c].folk)
                if (P[(size_t)i].at >= 0 && std::binary_search(bs.begin(), bs.end(), (int)P[(size_t)i].at)) v.push_back(i);
    return v;
}

// ------------------------------------------------------------ 力を使う
void Sim::usePower(const Cmd& c) {
    const vec2 at{clamp(c.x, 0.f, (f32)w.w - .01f), clamp(c.y, 0.f, (f32)w.h - .01f)};
    const f32 r = clamp(c.r, .5f, 60.f);
    const int near = cityNear(at, r + 20);
    const GodPower kind = (GodPower)c.a;
    auto open = [&](int t) {
        const size_t k = (size_t)t;
        return !w.occ[k] && !w.obj[k] && !(w.flags[k] & (TF_ROAD | TF_FARM | TF_LAVA | TF_BRIDGE));
    };
    auto grow = [&](int t, u16 o, u8 what = 2) {
        w.obj[(size_t)t] = o;
        w.markI(t, what);
    };
    switch (kind) {
        // ======== 大地
        case GP_RAISE:
        case GP_LOWER:
        case GP_LEVEL: {
            const int k = clamp(c.c, 1, 5);
            i64 sum = 0;
            int n = 0;
            if (kind == GP_LEVEL) {
                disc(w, at, r, [&](int t, int, int, f32) {
                    sum += w.height[(size_t)t];
                    n++;
                });
            }
            const int avg = n ? (int)(sum / n) : 0;
            std::map<int, ivec2> lift;  // 建物の下は、敷地ごと同じだけ動かす
            std::vector<std::pair<int, int>> todo;
            disc(w, at, r, [&](int t, int, int, f32 d) {
                const int h = w.height[(size_t)t];
                int dh = kind == GP_LEVEL ? (int)std::lround((f32)(avg - h) * (.10f + .10f * (f32)k))
                                          : (int)std::lround((1.f + (f32)k * 2.2f) * (1.f - d * d * .85f)) * (kind == GP_RAISE ? 1 : -1);
                if (kind == GP_LEVEL && !dh && h != avg) dh = avg > h ? 1 : -1;
                if (const u32 o = w.occ[(size_t)t]) {
                    ivec2& z = lift[(int)o - 1];
                    z.x += dh;
                    z.y++;
                } else if (dh)
                    todo.push_back({t, h + dh});
            });
            for (auto [t, h] : todo) setLand(t, clamp(h, 6, 252));
            for (auto& [b, z] : lift) {
                const Building q = B[(size_t)b];
                const int step = (int)std::lround((f32)z.x / (f32)(q.size * q.size));
                if (!q.type || !step) continue;
                const int h = (int)w.height[(size_t)w.at(q.x, q.y)] + step;
                if (h < w.sea || h >= H_MOUNT) {
                    evacuate(b, 0);
                    removeBuilding(b, true);
                    if (h < w.sea)
                        for (int j = 0; j < q.size; j++)
                            for (int i = 0; i < q.size; i++) setLand(w.clampAt(q.x + i, q.y + j), h);
                    continue;
                }
                for (int j = 0; j < q.size; j++)
                    for (int i = 0; i < q.size; i++) {
                        const int t = w.clampAt(q.x + i, q.y + j);
                        w.height[(size_t)t] = (u8)h;
                        w.markI(t);
                    }
            }
            if (rng.chance(.2f)) emit(Ev::Dust, at, .2f, r * .3f);
            if (r >= 6) witness(at, r, true, 1, .1f, -1, "");
            break;
        }
        case GP_SHAPE: {
            const int base[7] = {w.sea - 30, w.sea - 4, w.sea + 2, w.sea + 14, H_HILL + 8, H_MOUNT + 8, H_PEAK + 8},
                      wave[7] = {6, 1, 1, 6, 10, 12, 12}, s = clamp(c.b, 0, 6);
            disc(w, at, r, [&](int t, int x, int y, f32) {
                if (w.occ[(size_t)t] && s >= 2 && s <= 4) return;
                const int h = base[s] + (int)((vnoise((f32)x * .17f, (f32)y * .17f, (u32)seed + 91) - .5f) * 2.f * (f32)wave[s]);
                if (s == 1)
                    setLand(t, clamp(h, w.sea - 6, w.sea - 1));
                else
                    setLand(t, clamp(h, 6, 252));
            });
            break;
        }
        case GP_ICE:
            disc(w, at, r, [&](int t, int, int, f32) {
                const size_t k = (size_t)t;
                if (w.water(t)) {
                    if (!(w.flags[k] & TF_ICE)) {
                        w.flags[k] |= TF_ICE;
                        w.markI(t, 1);
                        regDirty = true;
                    }
                } else {
                    extinguish(t);
                    if (w.flags[k] & TF_LAVA) {
                        w.flags[k] &= (u8)~TF_LAVA;
                        w.burn[k] = 0;
                        regDirty = true;
                        w.markI(t);
                    }
                    if (!w.occ[k]) setBiome(t, Biome::Tundra);
                }
            });
            emit(Ev::Snow, at, 1, 1);
            break;
        case GP_LAVA:
            disc(w, at, r, [&](int t, int, int, f32) {
                if (w.flags[(size_t)t] & TF_LAVA)
                    w.burn[(size_t)t] = 255;
                else
                    addLava(t, 255);
            });
            emit(Ev::Smoke, at, .5f, 1);
            witness(at, r, false, 1, .3f, GP_LAVA, "溶岩", 2);
            break;
        case GP_ROAD: {
            const u8 road = near >= 0 ? roadKind(C[(size_t)near]) : (u8)((int)Ground::Dirt + 1);
            const int lv = near >= 0 ? C[(size_t)near].level : 1;
            disc(w, at, r, [&](int t, int, int, f32) {
                const size_t k = (size_t)t;
                if (w.occ[k] || w.mountain(t) || (w.flags[k] & TF_LAVA)) return;
                if (w.height[k] < w.sea) {
                    if (!(w.flags[k] & TF_BRIDGE)) {
                        w.flags[k] = (u8)((w.flags[k] | TF_BRIDGE | TF_ROAD) & ~TF_ICE);
                        w.over[k] = (u8)((int)(lv >= 7 ? Ground::Paved : Ground::Boardwalk) + 1);
                        w.obj[k] = 0;
                        regDirty = true;
                        w.markI(t);
                    }
                } else {
                    w.flags[k] = (u8)((w.flags[k] | TF_ROAD) & ~TF_FARM);
                    w.over[k] = road;
                    w.obj[k] = 0;
                    w.fire[k] = 0;
                    w.markI(t);
                }
            });
            break;
        }
        case GP_BIOME: {
            const Biome b = (Biome)clamp(c.b, 0, (int)Biome::COUNT - 1);
            disc(w, at, r, [&](int t, int, int, f32 d) {
                if (!w.water(t) && (d < .8f || rng.chance(.6f))) setBiome(t, b);
            });
            break;
        }  // ふちは少しまだらに
        case GP_ERASE:
            disc(w, at, r, [&](int t, int, int, f32) {
                const size_t k = (size_t)t;
                if (w.occ[k] || (!w.obj[k] && !w.over[k] && !(w.flags[k] & (TF_ROAD | TF_FARM | TF_BRIDGE)))) return;
                if (w.flags[k] & TF_BRIDGE) regDirty = true;
                w.obj[k] = 0;
                w.over[k] = 0;
                w.flags[k] &= (u8) ~(TF_ROAD | TF_FARM | TF_BRIDGE);
                w.markI(t);
            });
            break;
        case GP_SPONGE:
            disc(w, at, r, [&](int t, int, int, f32) {
                const size_t k = (size_t)t;
                extinguish(t);
                if (w.flags[k] & (TF_LAVA | TF_ICE)) regDirty = true;
                if (w.burn[k] || (w.flags[k] & (TF_LAVA | TF_ICE | TF_ASH)) || rubble(w.obj[k])) {
                    w.burn[k] = 0;
                    w.flags[k] &= (u8) ~(TF_LAVA | TF_ICE | TF_ASH);
                    if (rubble(w.obj[k])) w.obj[k] = 0;
                    w.markI(t);
                }
            });
            std::erase_if(remains,
                [&](const Remain& q) { return dist2({(f32)q.x + (f32)q.size * .5f, (f32)q.y + (f32)q.size * .5f}, at) <= (r + 1) * (r + 1); });
            break;
        case GP_CHOP:
            disc(w, at, r, [&](int t, int, int, f32) {
                if (isTree(w.obj[(size_t)t])) grow(t, 0);
            });
            emit(Ev::Chop, at, .5f, 1);
            break;
        case GP_RAZE:
            for (int b : buildsIn(at, r))
                if (B[(size_t)b].type) {
                    const vec2 m = B[(size_t)b].mid();
                    evacuate(b, 0);
                    removeBuilding(b, true);
                    emit(Ev::Crumble, m, .6f, 1.4f);
                    witness(m, 4, false, -1, .3f, GP_RAZE, "建物をこわす手", 2);
                }
            break;
        // ======== 自然
        case GP_SEED:
            disc(w, at, r, [&](int t, int, int, f32) {
                if (w.water(t) || !open(t) || !rng.chance(.22f)) return;
                w.burn[(size_t)t] = 0;
                if (const u16 o = w.randomPlant(t, rng)) grow(t, isTree(o) ? (u16)(o - treeGrow(o) + 1) : o, 3);
            });
            emit(Ev::Harvest, at, .3f, 1);
            break;
        case GP_TREE: {
            const int k = clamp(c.b, 0, art::TREES - 1);
            disc(w, at, r, [&](int t, int, int, f32) {
                if ((w.water(t) && !(k == (int)Tree::Mangrove && !w.deep(t))) || w.mountain(t) || !open(t) || !rng.chance(r < 1 ? 1.f : .30f)) return;
                grow(t, objTree(k, (int)rng.below(4), rng.irange(1, 3)));
            });
            break;
        }
        case GP_PLANT: {
            const Prop p = (Prop)clamp(c.b, 0, (int)Prop::NATURE_END - 1);
            if (p >= Prop::OreStone && p <= Prop::OreUranium) break;
            const bool sea = inSea(p);
            bool one = false;
            for (const Named& q : PLANTS)
                if (q.p == p) one = q.one;
            disc(w, at, r, [&](int t, int, int, f32) {
                if ((p != Prop::Reed && w.water(t) != sea) || w.deep(t) != (sea && w.deep(t)) || !open(t)
                    || !rng.chance(r < 1 ? 1.f : (one ? .06f : .35f)))
                    return;
                grow(t, objProp(p));
            });
            break;
        }
        case GP_ORE: {
            const int k = clamp(c.b, 0, 7);
            disc(w, at, r, [&](int t, int, int, f32) {
                const size_t q = (size_t)t;
                if (w.water(t) || w.occ[q] || (w.flags[q] & (TF_ROAD | TF_FARM | TF_LAVA)) || !rng.chance(r < 1 ? 1.f : .35f)) return;
                grow(t, objProp((Prop)((int)Prop::OreStone + k)));
            });
            emit(Ev::Spark, at, .4f, 1);
            break;
        }
        case GP_FERTILE:
            disc(w, at, r, [&](int t, int x, int y, f32) {
                const size_t k = (size_t)t;
                if (w.water(t) || w.occ[k]) return;
                const u16 o = w.obj[k];
                if (w.burn[k] && !(w.flags[k] & TF_LAVA)) {
                    w.burn[k] = 0;
                    w.flags[k] &= (u8)~TF_ASH;
                    w.markI(t, 1);
                }
                if (isTree(o) && treeGrow(o) < 3)
                    grow(t, (u16)(o + 1));
                else if (isCrop(o) && ((o - 1024) & 3) < 3)
                    grow(t, (u16)(o + 1));
                else if (o == objProp(Prop::BerryBush))
                    grow(t, objProp(Prop::BerryBushRipe));
                if (w.biome[k] == (u8)Biome::Barren && w.tempAt(x, y) > .2f) setBiome(t, Biome::Plain);
            });
            emit(Ev::Harvest, at, .3f, 1);
            witness(at, r, true, 1, .15f, -1, "");
            break;
        // ======== 命
        case GP_PEOPLE: dropPeople(c.b, at, clamp(c.c, 1, 40)); break;
        case GP_VILLAGE: {
            const int race = clamp(c.b, 0, RACE_N - 1), lv = clamp(c.c, 1, MAX_LEVEL);
            const vec2 q = landSpot(at, 8);
            if (q.x < 0) {
                say("ここには人が立てません");
                break;
            }
            if (!roomFor(q)) {
                say("近くに街があります。もう少し離して置いてください");
                break;
            }
            static const int FOLK[MAX_LEVEL + 1] = {0, 40, 55, 75, 100, 130, 165, 200, 240, 280, 330, 380, 440};
            const int n = tmin(FOLK[lv], popCap - pop);
            if (n < 12) {
                say("人口が上限に届いています");
                break;
            }
            if (foundNation(race, q, n, lv) < 0) {
                say("国の数が上限に届いています");
                break;
            }
            emit(Ev::Level, q, .5f, 2.f, 0xffe9a0);
            break;
        }
        case GP_BEAST:
            dropBeasts(c.b, at, clamp(c.c, 1, 20));
            if (c.b >= 0 && c.b < art::BEASTS && (beastDef(c.b).flags & BF_BOSS)) witness(at, 20, false, 4, 1.6f, -1, "");
            break;
        // ======== 恵み
        case GP_HEAL:
            hazard(Hz::Heal, at, 260, r);
            emit(Ev::Heal, at, .5f, 2);
            witness(at, r, true, 0, .8f, kind, "いやしの光", 2);
            break;
        case GP_RAIN:
            hazard(Hz::Rain, at, 700, r);
            disc(w, at, r, [&](int t, int, int, f32) {
                if (w.fire[(size_t)t] || w.occ[(size_t)t]) extinguish(t);
            });
            witness(at, r, true, 2, .5f, kind, "恵みの雨", 2);
            break;
        case GP_HARVEST: {
            int n = 0;
            disc(w, at, r, [&](int t, int, int, f32) {
                const u16 o = w.obj[(size_t)t];
                if (isCrop(o)) {
                    n++;
                    if (((o - 1024) & 3) < 3) grow(t, (u16)(o | 3));
                } else if (o == objProp(Prop::BerryBush))
                    grow(t, objProp(Prop::BerryBushRipe));
            });
            if (near >= 0) {
                City& q = C[(size_t)near];
                q.res[R_GRAIN] += tmin((f32)q.pop * 2.f, 20.f + (f32)n * .6f);
                q.famine = 0;
            }
            emit(Ev::Harvest, at, .4f, 2);
            witness(at, r, true, 1, 1.f, kind, "豊作", 2);
            break;
        }
        case GP_GOLD:
            for (int i : folkIn(at, r))
                X[(size_t)i].money = tmin(2000000, X[(size_t)i].money + 60 + 20 * (P[(size_t)i].city >= 0 ? C[(size_t)P[(size_t)i].city].level : 1));
            if (near >= 0) C[(size_t)near].gold += 60 + (f32)C[(size_t)near].pop * 1.5f;
            for (int k = 0; k < 24; k++) emit(Ev::Coin, at + vec2{rng.range(-r, r), rng.range(-r, r)} * .7f, 2.f + rng.f() * 3.f, 1);
            witness(at, r, true, 0, .7f, kind, "金の雨", 2);
            break;
        case GP_CALM:
            hazard(Hz::Quell, at, 40, r);
            disc(w, at, r, [&](int t, int, int, f32) {
                if (w.fire[(size_t)t] || w.occ[(size_t)t]) extinguish(t);
            });
            emit(Ev::Ring, at, 1, r * .4f, 0xa8e0ff);
            witness(at, r, true, 0, .8f, kind, "災いをしずめる手", 2);
            break;
        case GP_RAINBOW:
            for (int i : folkIn(at, r)) remember(i, Mem::Miracle, 26);
            if (near >= 0) {
                City& q = C[(size_t)near];
                q.loyalty = tmin(100.f, q.loyalty + 8);
                q.joy = tmin(100.f, q.joy + 8);
            }
            emit(Ev::Magic, at, 6, r * .3f, 0xffc8f0);
            emit(Ev::Cheer, at, 1, 2);
            witness(at, r, true, 0, 1.f, kind, "虹", 2);
            break;
        case GP_WISDOM:
            if (near >= 0 && C[(size_t)near].nation >= 0) {
                Nation& n = N[(size_t)C[(size_t)near].nation];
                n.study = tmin(.98f, n.study + .45f);
                City& q = C[(size_t)near];
                q.lore += 10;
            }
            for (int i : folkIn(at, r))
                for (int k = 0; k < 3; k++) growSkill(i, (int)rng.below(SKILLS), 6);
            emit(Ev::Level, at, 1, 2, 0x9fd8ff);
            witness(at, r, true, 0, 1.f, kind, "知恵の光", 2);
            break;
        case GP_PEACE:
            nearPeople(at, r, [&](int i) {
                Person& p = P[(size_t)i];
                if (p.act == (u8)Act::Fight || p.act == (u8)Act::Protest || p.act == (u8)Act::Flee) {
                    p.target = -1;
                    if (p.army >= 0)
                        p.act = (u8)Act::March;
                    else
                        goHome(i);
                }
                if (X[(size_t)i].foe) X[(size_t)i].foe = 0;
                p.mood = (u8)tmin(255, p.mood + 30);
            });
            nearAnimals(at, r, [&](int i) {
                Animal& a = A[(size_t)i];
                if (a.state == BS_CHASE || a.state == BS_STRIKE || a.state == BS_RAID) {
                    a.state = BS_IDLE;
                    a.target = -1;
                    a.timer = 200;
                }
            });
            if (near >= 0) {
                City& q = C[(size_t)near];
                q.loyalty = tmin(100.f, q.loyalty + 16);
                if (q.nation >= 0 && q.siegeBy >= 0) N[(size_t)q.nation].tired = tmin(100.f, N[(size_t)q.nation].tired + 12);
            }
            emit(Ev::Ring, at, 1, r * .4f, 0xc8f0d8);
            witness(at, r, true, 0, .8f, kind, "心をしずめる手", 2);
            break;
        case GP_LOVE: {
            std::vector<int> all = folkIn(at, r), a, b;
            for (int i : all) {
                const Person& p = P[(size_t)i];
                if (!p.adult() || p.city < 0 || p.race == (u8)Race::Automa || byUid(X[(size_t)i].spouse) >= 0 || ageY(p) > raceDef(p.race).life * .7f)
                    continue;
                (p.sex ? b : a).push_back(i);
            }
            int n = 0;
            for (int i : a) {
                if (n >= 8) break;
                int best = -1;
                f32 bd = 1e9f;
                for (int j : b) {
                    if (byUid(X[(size_t)j].spouse) >= 0 || P[(size_t)j].city != P[(size_t)i].city || related(i, j)) continue;
                    const f32 d = std::fabs(ageY(P[(size_t)i]) - ageY(P[(size_t)j])) + (P[(size_t)i].race != P[(size_t)j].race ? 6.f : 0.f);
                    if (d < bd && d < 24) {
                        bd = d;
                        best = j;
                    }
                }
                if (best >= 0) {
                    marry(i, best);
                    n++;
                }
            }
            if (!n)
                say("結ばれる人が近くにいません");
            else {
                emit(Ev::Heart, at, 1, 2);
                witness(at, r, true, 0, .6f, kind, "縁むすび", 2);
            }
            break;
        }
        case GP_CHILD: {
            int n = 0;
            for (int i : folkIn(at, r)) {
                if (n >= 8 || pop >= popCap) break;
                const Person& p = P[(size_t)i];
                const PersonX& x = X[(size_t)i];
                if (!p.alive() || p.sex != 1 || !p.adult() || p.city < 0 || p.race == (u8)Race::Automa || month() - x.lastKid < 10) continue;
                const f32 ad = adultAge(p), end = ad + (raceDef(p.race).life - ad) * .5f;
                const int s = byUid(x.spouse);
                if (s < 0 || ageY(p) > end) continue;
                birth(i, s);
                n++;
            }
            if (!n)
                say(pop >= popCap ? "人口が上限に届いています" : "子どもを迎えられる夫婦が、近くにいません");
            else {
                emit(Ev::Birth, at, 1, 2);
                witness(at, r, true, 0, .8f, kind, "子宝", 2);
            }
            break;
        }
        case GP_YOUTH: {
            int n = 0;
            for (int i : folkIn(at, r)) {
                Person& p = P[(size_t)i];
                if (!p.adult() || p.race == (u8)Race::Automa) continue;
                const i32 least = month() - (i32)((adultAge(p) + 1.f) * YM), to = tmin(least, p.born + 10 * YM);
                if (to <= p.born) continue;
                p.born = to;
                if (ageY(p) < lifespan(i) * .8f) p.flags &= (u16)~PF_OLD;
                n++;
            }
            if (n) {
                emit(Ev::Heal, at, 1, 2);
                witness(at, r, true, 4, .9f, kind, "若返りの光", 2);
            }
            break;
        }
        case GP_WARD:
            hazard(Hz::Ward, at, 5 * YEAR, r);
            emit(Ev::Ring, at, 1, r * .4f, 0xbfe0ff);
            witness(at, r, true, 0, 1.2f, kind, "守りの結界", 2);
            break;
        case GP_MEND: {
            for (int b : buildsIn(at, r)) {
                Building& q = B[(size_t)b];
                if (!q.type) continue;
                if (q.burning) q.burning = 0;
                q.hp = q.hpMax;
                q.fixed = month();
                w.mark(q.x + 1, q.y + 1, 2);
            }
            std::erase_if(remains, [&](const Remain& q) {
                if (dist2({(f32)q.x + (f32)q.size * .5f, (f32)q.y + (f32)q.size * .5f}, at) > r * r) return false;
                for (int j = 0; j < q.size; j++)
                    for (int i = 0; i < q.size; i++)
                        if (w.in(q.x + i, q.y + j)) {
                            const int t = w.at(q.x + i, q.y + j);
                            if (rubble(w.obj[(size_t)t])) grow(t, 0);
                        }
                if (near >= 0) {
                    City& k = C[(size_t)near];
                    k.res[R_WOOD] += (f32)q.left[0];
                    k.res[R_STONE] += (f32)q.left[1];
                    k.res[R_IRON] += (f32)q.left[2];
                }
                return true;
            });
            emit(Ev::Build, at, 1, 2);
            witness(at, r, true, 5, .8f, kind, "直す手", 2);
            break;
        }
        case GP_HASTE: {
            int n = 0;
            for (int b : buildsIn(at, r)) {
                Building& q = B[(size_t)b];
                if (!q.type || !q.work) continue;
                q.prog = (u16)tmin<int>(q.need, q.prog + tmax(1, q.need / 2));
                n++;
                emit(Ev::Build, q.mid(), 1, 1.4f);
            }
            if (!n)
                say("建てている途中の建物が、近くにありません");
            else
                witness(at, r, true, 5, .4f, kind, "追い風", 2);
            break;
        }
        // ======== 災い
        case GP_WOE:
            for (const Woe& q : WOES)
                if ((int)q.k == c.b) {
                    vec2 vel{}, from = at;
                    if (q.k == Hz::Tsunami) {
                        if (!w.water(w.at((int)at.x, (int)at.y))) {
                            const ivec2 s = shoreNear(at, 70, false);
                            if (s.x < 0) {
                                say("近くに海がありません");
                                return;
                            }
                            from = {(f32)s.x, (f32)s.y};
                            vel = normalize(at - from) * .32f;
                        } else {
                            const ivec2 l = shoreNear(at, 70, true);
                            if (l.x < 0) {
                                say("近くに陸がありません");
                                return;
                            }
                            vel = normalize(vec2{(f32)l.x, (f32)l.y} - at) * .32f;
                        }
                    }
                    hazard(q.k, from, q.life, q.lo > 0 ? clamp(r, q.lo, q.hi) : q.r, q.p, vel);
                    if (warded(at)) say("守りの結界が、災いを弱めています");
                    witness(at, r, false, q.faith, q.weight, 140 + (int)(&q - WOES), q.name, q.weight >= 1.5f ? 3 : 2);
                    break;
                }
            break;
        case GP_BOLT:
            bolt(at, 90, -1, true);
            witness(at, 4, false, 3, .8f, kind, "雷", 2);
            break;
        case GP_FIRE:
            disc(w, at, r, [&](int t, int, int, f32) { ignite(t, 60); });
            emit(Ev::Fire, at, .3f, 1);
            witness(at, r, false, 0, .4f, kind, "火", 2);
            break;
        case GP_CURSE:
            for (int i : folkIn(at, r)) {
                remember(i, Mem::Wrath, -40);
                P[(size_t)i].fun = (u8)(P[(size_t)i].fun / 2);
            }
            if (near >= 0) C[(size_t)near].loyalty = tmax(0.f, C[(size_t)near].loyalty - 22.f);
            emit(Ev::Curse, at, 1, 2.5f);
            witness(at, r, false, 4, 1.f, kind, "のろい", 2);
            break;
        // ======== 世界
        case GP_SEA:
            setSea(w.sea + clamp(c.b, -1, 1));
            witness({(f32)w.w * .5f, (f32)w.h * .5f}, 8, false, 2, .4f, kind, c.b > 0 ? "海をみちさせる力" : "海をひかせる力", 3);
            break;
        case GP_SKY:
            skyEnd = tick + 3 * MONTH;
            rainTo = c.b == 0 ? 0.f : (c.b == 1 ? .75f : 1.f);
            if (c.b == 0) stormK = 0;
            if (c.b == 2) stormK = 1;
            if (rule(RU_NOTICE) == 0) divine[c.b == 0 ? 0 : (c.b == 1 ? 2 : 3)] += .3f;
            break;
        case GP_AGE: changeAge((Age)clamp(c.b, 0, (int)Age::COUNT - 1)); break;
        // ======== 国
        case GP_BOMB: dropBomb(c.b, at, clamp(c.c & 15, 1, 5), c.c >> 4 & 3, (f32)(c.c >> 8) * 10.f, -1, {c.x2, c.y2}); break;
        default: rulePower(c); break;
    }
}

// 国と人を選んで使う力。b, c に国・街・住民の番号が入る
void Sim::rulePower(const Cmd& c) {
    auto nat = [&](int n) { return n >= 0 && n < (int)N.size() && N[(size_t)n].alive; };
    auto city = [&](int k) { return k >= 0 && k < (int)C.size() && C[(size_t)k].alive; };
    auto seat = [&](int n) {
        const int k = N[(size_t)n].capital;
        return k >= 0 ? mid(C[(size_t)k]) : vec2{(f32)w.w * .5f, (f32)w.h * .5f};
    };
    const int a = c.b, b = c.c;
    const bool two = c.a == GP_WAR || c.a == GP_TRUCE || c.a == GP_ALLY || c.a == GP_BREAK || c.a == GP_KNEEL || c.a == GP_TRADE;
    if (two && (!nat(a) || !nat(b) || a == b)) return;
    switch (c.a) {
        case GP_WAR: {
            if (atWar(a, b)) {
                say("もう戦っています");
                break;
            }
            if (rule(RU_WAR) == 2) {
                say("ルール「戦争」が「なし」になっています");
                break;
            }
            ally2(a, b, false);
            if (N[(size_t)a].lord == b) vassal(a, b, false);
            if (N[(size_t)b].lord == a) vassal(b, a, false);
            for (int g = 0; g < 2; g++) {
                Rel& q = g ? R(a, b) : R(b, a);
                q.truce = 0;
                q.pact &= (u8) ~(PA_PEACE | PA_TRADE);
            }
            int goal = -1;
            f32 bd = 1e18f;
            const vec2 me = seat(a);
            for (int k : N[(size_t)b].cities) {
                const f32 d = dist2(mid(C[(size_t)k]), me);
                if (d < bd) {
                    bd = d;
                    goal = k;
                }
            }
            opinion(a, b, -50);
            opinion(b, a, -60);
            if (!declareWar(a, b, goal, 7)) say("今は戦争を起こせません");
            break;
        }
        case GP_TRUCE:
            if (!atWar(a, b)) {
                say("この 2 つの国は戦っていません");
                break;
            }
            makePeace(a, b);
            opinion(a, b, 20);
            opinion(b, a, 20);
            emit(Ev::Ring, seat(a), 1, 2, 0xc8f0d8);
            break;
        case GP_ALLY:
            if (atWar(a, b)) {
                say("先に仲直りが必要です");
                break;
            }
            if (R(a, b).pact & PA_ALLY) {
                say("もう同盟を結んでいます");
                break;
            }
            if (rule(RU_ALLY) != 0) {
                say("ルール「同盟」が「なし」になっています");
                break;
            }
            ally2(a, b, true);
            opinion(a, b, 60);
            opinion(b, a, 60);
            note(LK_ALLY, 3, seat(a), a, b);
            break;
        case GP_BREAK: {
            const bool was = R(a, b).pact & PA_ALLY;
            ally2(a, b, false);
            for (int g = 0; g < 2; g++) {
                Rel& q = g ? R(a, b) : R(b, a);
                q.pact &= (u8) ~(PA_PEACE | PA_TRADE);
            }
            opinion(a, b, -45);
            opinion(b, a, -45);
            if (was) note(LK_ALLY_END, 3, seat(a), a, b);
            break;
        }
        case GP_TRADE:
            if (atWar(a, b)) {
                say("先に仲直りが必要です");
                break;
            }
            if (rule(RU_TRADE) == 2) {
                say("ルール「貿易」が「なし」になっています");
                break;
            }
            for (int g = 0; g < 2; g++) {
                Rel& q = g ? R(a, b) : R(b, a);
                q.pact |= PA_MET | PA_TRADE;
            }
            opinion(a, b, 25);
            opinion(b, a, 25);
            note(LK_TRADE, 2, seat(a), a, b);
            break;
        case GP_KNEEL:
            if (rule(RU_VASSAL) != 0) {
                say("ルール「属国」が「なし」になっています");
                break;
            }
            if (N[(size_t)a].lord == b) {
                say("もう従っています");
                break;
            }
            if (atWar(a, b)) makePeace(a, b);
            if (N[(size_t)b].lord == a) vassal(b, a, false);
            vassal(a, b, true);
            note(LK_VASSAL, 3, seat(a), a, b);
            break;
        case GP_FREE: {
            if (!city(a)) break;
            const int n = C[(size_t)a].nation;
            if (n < 0) break;
            if (N[(size_t)n].capital == a) {
                if (N[(size_t)n].lord < 0) {
                    say("首都は独立できません。ほかの街を選んでください");
                    break;
                }
                const int l = N[(size_t)n].lord;
                vassal(n, l, false);
                note(LK_FREE, 3, seat(n), n, l);
                break;
            }
            if (secede(a, 0) < 0) say("国の数が上限に届いています");
            break;
        }
        case GP_CEDE:
            if (!city(a) || !nat(b) || C[(size_t)a].nation == b) break;
            {
                const int old = C[(size_t)a].nation;
                setCityNation(a, b);
                C[(size_t)a].loyalty = 60;
                refreshNation(b);
                if (old >= 0 && N[(size_t)old].alive) refreshNation(old);
                noteW(LK_CUSTOM, 3, mid(C[(size_t)a]), b, a, C[(size_t)a].name + "は、神の導きで" + N[(size_t)b].name + "の街になった");
            }
            break;
        case GP_CROWN: {
            const int i = byUid((u32)a);
            if (i < 0 || P[(size_t)i].nation < 0 || P[(size_t)i].city < 0) {
                say("国に住んでいる人を選んでください");
                break;
            }
            const int n = P[(size_t)i].nation;
            if (valid(N[(size_t)n].ruler) && N[(size_t)n].ruler.i == i) {
                say("もう国を治めています");
                break;
            }
            crown(n, i, 0);
            emit(Ev::Level, P[(size_t)i].inside() ? B[(size_t)P[(size_t)i].at].door() : P[(size_t)i].pos, .5f, 1.6f, 0xffd860);
            break;
        }
        case GP_HERO: {
            const int i = byUid((u32)a);
            if (i < 0) break;
            if (!P[(size_t)i].adult()) {
                say("子どもは、まだ英雄になれません");
                break;
            }
            if (X[(size_t)i].title == (u8)Title::Hero) {
                say("もう英雄です");
                break;
            }
            if (X[(size_t)i].title == (u8)Title::Ruler) {
                say("治める人は、英雄にはなれません");
                break;
            }
            crownHero(i);
            break;
        }
        case GP_ORACLE: {
            if (!nat(a)) break;
            Nation& n = N[(size_t)a];
            if (b < 0) {
                n.order = -1;
                n.nextThink = month();
                break;
            }
            if (rule(RU_ORACLE) == 2) {
                say("ルール「神託」が「届かない」になっています");
                break;
            }
            n.order = (i8)clamp(b, 0, STRATS - 1);
            n.orderEnd = month() + 25 * YM;
            n.nextThink = month() + 1;
            const int i = valid(n.ruler) ? n.ruler.i : -1;
            const bool doubt = rule(RU_ORACLE) == 0 && i >= 0 && mul(i, M_FAITH) < .95f;
            if (i >= 0) remember(i, Mem::Miracle, 20);
            say(n.name + "の" + (i >= 0 ? nameOf(i) : std::string("人々")) + (doubt ? "は、神託を半分うたがっている" : "は、神託を信じた"));
            emit(Ev::Magic, seat(a), 2, 2, 0xd8c8ff);
            noteW(LK_CUSTOM, 3, seat(a), a, n.capital, n.name + "に神託「" + STRAT_DEF[b].name + "」が届いた");
            break;
        }
        default: break;
    }
}

// ------------------------------------------------------------ 命令の入り口
void Sim::apply(const Cmd& c) {
    switch ((Op)c.op) {
        case OP_POWER:
            rebuildGrid();
            usePower(c);
            break;
        case OP_RULE: setRule(c.a, c.b, c.c < (int)N.size() ? c.c : -1, c.c >= 0 || c.x < 0 || c.x >= art::RACES ? -1 : (int)c.x); break;
        case OP_PACK:
            if (c.a >= 0 && c.a < 8) {
                for (int r = 1; r < RULES; r++) {
                    int v = ruleDef(r).def;
                    for (auto [k, q] : RULE_PACK[c.a].set)
                        if (k == r) v = q;
                    setRule(r, v);
                }
            }
            break;
        case OP_PLOT:
            for (size_t k = 0; k < plots.size(); k++)
                if (plots[k].alive && plots[k].uid == (u32)c.a) {
                    Plot& q = plots[k];
                    const vec2 at = q.city >= 0 ? mid(C[(size_t)q.city]) : vec2{};
                    if (c.b == 1) {
                        q.prog = tmin(100.f, q.prog + 25);
                        emit(Ev::Magic, at, 2, 1.5f, 0xffe0a0);
                    } else if (c.b == 2) {
                        q.leak = tmin(100.f, q.leak + 30);
                        emit(Ev::Magic, at, 2, 1.5f, 0xc0a0ff);
                    } else if (c.b == 3) {
                        emit(Ev::Curse, at, 1, 1);
                        endPlot((int)k, 4);
                    }
                    break;
                }
            break;
        case OP_IDEA: {
            const int i = byUid((u32)c.a);
            if (i < 0) break;
            if (rule(RU_PLOT) != 0) {
                say("ルール「くわだて」が「なし」になっています");
                break;
            }
            if (X[(size_t)i].plot >= 0) {
                say("もう別のくわだてに加わっています");
                break;
            }
            u8 why = PW_GOD;
            int aim = -1, kind = c.b;
            f32 wish = 0;
            if (kind <= 0)
                kind = pickPlot(i, why, aim, -1e9f);
            else if (kind <= PLOTS && plotDef(kind).on)
                aim = plotAim(i, kind, wish, why);
            else
                kind = 0;
            if (!kind || aim < 0) {
                say("今のこの人には、始められるくわだてがありません");
                break;
            }
            if (beginPlot(i, kind, aim, PW_GOD, true)) {
                emit(Ev::Magic, P[(size_t)i].inside() ? B[(size_t)P[(size_t)i].at].door() : P[(size_t)i].pos, 2, 1.5f, 0xffe0a0);
                say(nameOf(i) + "がくわだて「" + plotDef(kind).name + "」を思いついた");
            }
            break;
        }
        case OP_GIFT: give((u32)c.c, c.r > .5f, c.a, c.b, c.x < 0); break;
        case OP_UNDO: undoGift(); break;
        case OP_NAME: {
            std::string s;
            for (char q : c.s)
                if ((u8)q >= 32 && q != 127) s += q;
            if (s.size() > 60) {
                size_t n = 60;
                while (n && ((u8)s[n] & 0xc0) == 0x80) n--;
                s.resize(n);
            }
            if (s.empty()) break;  // 文字の途中では切らない
            if (c.a == 0 || c.a == 3) {
                const u32 id = (u32)c.b;
                const int i = c.a == 0 ? byUid(id) : beastByUid(id);
                if (i < 0) break;
                nick[id] = s;
                if (c.a == 0) nameP(i);
            } else if (c.a == 1 && c.b >= 0 && c.b < (int)C.size() && C[(size_t)c.b].alive) {
                C[(size_t)c.b].name = s;
                nameC(c.b);
            } else if (c.a == 2 && c.b >= 0 && c.b < (int)N.size() && N[(size_t)c.b].alive) {
                N[(size_t)c.b].base = s;
                refreshNation(c.b);
                nameN(c.b);
            } else if (c.a == 4)
                worldName = s;
            break;
        }
        case OP_FAV: {
            const int i = c.b ? beastByUid((u32)c.a) : byUid((u32)c.a);
            if (i < 0) break;
            if (c.b)
                A[(size_t)i].flags ^= PF_FAV;
            else {
                P[(size_t)i].flags ^= PF_FAV;
                nameP(i);
            }
            break;
        }
        case OP_STEER:
            if (c.a == 3) {
                if (steer.uid) {
                    vec2 d{c.x, c.y};
                    const f32 l = length(d);
                    if (l > 1) d = d / l;
                    steer.dir = d;
                    steer.act = (u8)c.c;
                }
                break;
            }
            if (steer.uid) steerEnd();
            if (c.a != 1 && c.a != 2) break;
            if (const int i = c.a == 2 ? beastByUid((u32)c.b) : byUid((u32)c.b); i >= 0) {
                steer = {(u32)c.b, c.a == 2, 0, {}};
                if (c.a == 2) {
                    A[(size_t)i].state = BS_POSSESS;
                    A[(size_t)i].target = -1;
                } else {
                    Person& p = P[(size_t)i];
                    if (p.at >= 0) goOut(i, B[(size_t)p.at].door());
                    if (p.at == -1) {
                        if (p.army >= 0) {
                            std::erase(armies[(size_t)p.army].men, i);
                            p.army = -1;
                            p.flags &= (u16)~PF_ABOARD;
                            p.veh = 0;
                        }
                        stop(p);
                        p.act = (u8)Act::Possessed;
                        p.target = -1;
                        refreshLook(i);
                    } else
                        steer = {};
                }
            }
            break;
        default: break;
    }
}

// ------------------------------------------------------------ 乗り移り: 選んだ住民や動物を、自分で動かす
void Sim::steerEnd() {
    const int i = steer.beast ? beastByUid(steer.uid) : byUid(steer.uid);
    const bool beast = steer.beast;
    steer = {};
    if (i < 0) return;
    if (beast) {
        A[(size_t)i].state = BS_IDLE;
        A[(size_t)i].timer = 20;
    } else if (P[(size_t)i].act == (u8)Act::Possessed) {
        P[(size_t)i].act = (u8)Act::Rest;
        P[(size_t)i].phase = 1;
        P[(size_t)i].timer = 30;
    }
}
void Sim::steerTick() {
    const int i = steer.beast ? beastByUid(steer.uid) : byUid(steer.uid);
    if (i < 0) {
        steer = {};
        return;
    }
    const vec2 d = steer.dir;
    const bool go = dot(d, d) > .01f;
    const u8 face = std::fabs(d.x) > std::fabs(d.y) ? (d.x > 0 ? 2 : 3) : (d.y > 0 ? 1 : 0);
    if (steer.beast) {
        Animal& a = A[(size_t)i];
        const BeastDef& b = beastDef(a.kind);
        a.state = BS_POSSESS;
        if (a.cool) a.cool--;
        if (a.stun) return;
        const f32 s = b.speed * 1.2f * gspd(a);
        if (go) {
            const vec2 x{a.pos.x + d.x * s, a.pos.y}, y{a.pos.x, a.pos.y + d.y * s};
            if (beastCan(a, b, x)) a.pos.x = x.x;
            if (beastCan(a, b, {a.pos.x, y.y})) a.pos.y = y.y;
            a.dir = face;
            a.anim++;
        }
        if (steer.act == 1 && !a.cool) {  // 目の前の相手をおそう
            const f32 reach = b.size * .6f + 1.6f;
            int man = -1, beast = -1;
            f32 bd = reach * reach * 4;
            nearAnimals(a.pos, reach + 2, [&](int j) {
                if (j == i) return;
                const f32 e = dist2(A[(size_t)j].pos, a.pos) - sq(beastDef(A[(size_t)j].kind).size * .5f);
                if (e < bd) {
                    bd = e;
                    beast = j;
                }
            });
            nearPeople(a.pos, reach, [&](int j) {
                const f32 e = dist2(P[(size_t)j].pos, a.pos);
                if (e < bd) {
                    bd = e;
                    man = j;
                    beast = -1;
                }
            });
            a.cool = 16;
            const f32 dm = (f32)b.dmg * (f32)a.scale / 64.f;
            if (beast >= 0) {
                a.anim = 0;
                emit(Ev::Hit, A[(size_t)beast].pos, .6f);
                damageAnimal(beast, dm);
            } else if (man >= 0) {
                emit(Ev::Hit, P[(size_t)man].pos, .6f);
                damage(man, dm, CA_BEAST);
            }
        }
        return;
    }
    Person& p = P[(size_t)i];
    if (p.at != -1) {
        steer = {};
        return;
    }
    p.act = (u8)Act::Possessed;
    if (p.cool) p.cool--;
    p.prev = p.pos;
    if (p.stun) return;
    const f32 s = speedOf(i) * 1.35f;
    const bool fly = power(p, 0), dive = power(p, 1);
    auto can = [&](vec2 q) {
        if (!w.in((int)q.x, (int)q.y)) return false;
        const int t = w.at((int)q.x, (int)q.y);
        return fly || (dive && w.water(t)) || (w.land(t) && !w.occ[(size_t)t])
            || (w.occ[(size_t)t] && w.occ[(size_t)w.clampAt((int)p.pos.x, (int)p.pos.y)]);
    };
    if (go) {
        if (can({p.pos.x + d.x * s, p.pos.y})) p.pos.x += d.x * s;
        if (can({p.pos.x, p.pos.y + d.y * s})) p.pos.y += d.y * s;
        p.dir = face;
        p.anim++;
    }
    if (steer.act == 1 && !p.cool) {  // 敵の兵・魔物・野の獣にだけ当たる
        const f32 reach = rangeOf(i) + 1;
        int man = -1, beast = -1;
        f32 bd = reach * reach;
        nearAnimals(p.pos, reach + 1, [&](int j) {
            if (A[(size_t)j].owner >= 0 && !atWar(A[(size_t)j].owner, p.nation)) return;
            const f32 e = dist2(A[(size_t)j].pos, p.pos);
            if (e < bd) {
                bd = e;
                beast = j;
            }
        });
        nearPeople(p.pos, reach, [&](int j) {
            if (!atWar(P[(size_t)j].nation, p.nation)) return;
            const f32 e = dist2(P[(size_t)j].pos, p.pos);
            if (e < bd) {
                bd = e;
                man = j;
                beast = -1;
            }
        });
        p.cool = 14;
        const f32 dm = attackOf(i);
        if (beast >= 0) {
            if (rangeOf(i) > 3) shoot(i, A[(size_t)beast].pos, .5f, 0);
            emit(Ev::Hit, A[(size_t)beast].pos, .6f);
            damageAnimal(beast, dm, i, p.nation);
        } else if (man >= 0) {
            if (rangeOf(i) > 3) shoot(i, P[(size_t)man].pos, .5f, 0);
            damage(man, dm * 12.f / (12.f + armorOf(man)), CA_WAR, p.nation, i);
        }
    }
}

}  // namespace gb::sim
