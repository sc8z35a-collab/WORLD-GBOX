#include "game/world/world.h"

namespace gb {
using art::Ground;
using art::Prop;
using art::Tree;

const SizeDef SIZES[] = {
    {"ちいさな箱庭", 192}, {"小", 256}, {"標準", 384}, {"大", 512}, {"特大", 576}, {"巨大", 800}, {"超巨大", 1152}, {"果てしない大地", 1632}};
const int SIZE_COUNT = 8;

const TemplateDef TEMPLATES[] = {
    {"大陸", "ひとつの大きな大陸と島々", .46f},
    {"群島", "大小の島が散らばる海の世界", .68f},
    {"双子大陸", "海をはさんで向かい合う二つの大陸", .52f},
    {"超大陸", "ほぼ陸続きの広大な世界", .28f},
    {"内海", "中央の海を陸が囲む", .42f},
    {"環状列島", "輪のように連なる島", .60f},
    {"大河の国", "川が何本も流れる平野", .30f},
    {"千の湖", "湖だらけの湿った土地", .38f},
    {"大山脈", "山なみが世界を分ける", .32f},
    {"砂の惑星", "乾ききった大地とオアシス", .24f},
    {"氷の世界", "雪と氷に閉ざされた北の大地", .45f},
    {"箱庭平原", "起伏の少ない広い平原", .16f},
    {"海峡の迷路", "入り組んだ細い海", .48f},
    {"カルデラ", "外輪山に囲まれた盆地", .40f},
    {"三日月", "三日月形の大陸と湾", .55f},
    {"幻想世界", "ふしぎな土地がまだらに広がる", .42f},
    {"何もない海", "海だけの世界。大地は自分で描く", 1.f},
    {"まっさらな大地", "一面の平らな陸地", 0.f},
};
const int TEMPLATE_COUNT = 18;

const BiomeDef& biomeDef(Biome b) {
    using G = Ground;
    using T = Tree;
    using P = Prop;
    static const BiomeDef D[BIOMES] = {
        {"barren", "荒れ地", "草も生えない土", G::Soil, G::Gravel, .5f, .1f, .25f, .002f, .02f, {{T::Dead, 1}},
            {{P::Boulder0, 2}, {P::Boulder1, 2}, {P::Bones, .5f}, {P::Tumbleweed, 1}}},
        {"grass", "草原", "暮らしやすい緑の平野", G::Grass, G::Pebble, .52f, .45f, 1.f, .045f, .10f, {{T::Oak, 4}, {T::Apple, 1}, {T::Birch, .6f}},
            {{P::GrassTuft, 5}, {P::Bush, 2}, {P::BerryBushRipe, 2}, {P::FlowerYellow, 1.5f}, {P::FlowerWhite, 1.5f}, {P::Boulder0, .5f}}},
        {"forest", "森林", "木と獣の多い深い森", G::Forest, G::Moss, .42f, .62f, .85f, .20f, .10f, {{T::Oak, 3}, {T::Pine, 3}, {T::Cypress, .6f}},
            {{P::Fern, 4}, {P::MushroomSmall, 1.5f}, {P::BerryBushRipe, 1.5f}, {P::Log, .6f}, {P::MossLog, .6f}, {P::MossRock, 1}, {P::Stump, .4f}}},
        {"birch", "白樺の丘", "明るい白樺の林", G::Clover, G::Pebble, .36f, .48f, .9f, .12f, .09f, {{T::Birch, 5}, {T::Pine, .7f}},
            {{P::FlowerBlue, 2}, {P::Clover, 2}, {P::GrassTuft, 3}, {P::BerryBush, 1}, {P::Boulder1, .5f}}},
        {"savanna", "サバンナ", "背の高い草と点々とした木", G::Savanna, G::Terracotta, .76f, .36f, .6f, .030f, .11f,
            {{T::Acacia, 4}, {T::Baobab, .7f}}, {{P::TallGrass, 6}, {P::TermiteMound, .5f}, {P::ThornBush, 1.2f}, {P::SandRock, .5f}}},
        {"jungle", "密林", "雨の多い、うっそうとした森", G::Jungle, G::Moss, .84f, .80f, .75f, .25f, .14f, {{T::Jungle, 5}, {T::Palm, 1.2f}},
            {{P::Fern, 5}, {P::PitcherPlant, 1}, {P::FlowerRed, 1.5f}, {P::MossRock, 1}, {P::TallGrass, 2}}},
        {"desert", "砂漠", "照りつける砂の海", G::Desert, G::Limestone, .92f, .08f, .15f, .010f, .03f, {{T::Cactus, 4}, {T::Palm, .3f}},
            {{P::SandRock, 2}, {P::Bones, .8f}, {P::Tumbleweed, 1}, {P::Aloe, 1.2f}, {P::RockArch, .06f}}},
        {"reddesert", "赤い荒野", "赤土と岩山の乾いた大地", G::RedDesert, G::Terracotta, .88f, .18f, .2f, .012f, .05f, {{T::Cactus, 3}, {T::Dead, 1}},
            {{P::SandRock, 3}, {P::RockArch, .16f}, {P::ThornBush, 1.2f}, {P::Aloe, 1}, {P::TermiteMound, .4f}}},
        {"swamp", "沼地", "ぬかるみと柳の湿地", G::Swamp, G::Mud, .56f, .86f, .5f, .11f, .13f, {{T::Willow, 4}, {T::Mangrove, .8f}, {T::Dead, .5f}},
            {{P::Reed, 5}, {P::MushroomCluster, 1.5f}, {P::Fern, 2}, {P::MossLog, 1}, {P::GlowPlant, .2f}}},
        {"tundra", "雪原", "長い冬に閉ざされた北の地", G::Snow, G::SnowDrift, .06f, .42f, .25f, .065f, .05f, {{T::SnowPine, 5}, {T::Dead, .4f}},
            {{P::SnowRock, 3}, {P::IceRock, 1.5f}, {P::BerryBush, .4f}}},
        {"meadow", "花畑", "一面に花が咲く豊かな土地", G::Meadow, G::Clover, .50f, .56f, 1.2f, .03f, .24f,
            {{T::Apple, 3}, {T::Oak, 1}, {T::Cherry, .4f}},
            {{P::FlowerRed, 2}, {P::FlowerYellow, 2}, {P::FlowerBlue, 2}, {P::Tulip, 2}, {P::Sunflower, 1.4f}, {P::GrassTuft, 2}}},
        {"autumn", "紅葉の里", "いつも秋の色をした林", G::Autumn, G::Pebble, .40f, .55f, .9f, .15f, .08f, {{T::Maple, 5}, {T::Ginkgo, 2.4f}},
            {{P::MushroomSmall, 2}, {P::Log, .7f}, {P::BerryBushRipe, 1.6f}, {P::Stump, .5f}, {P::GrassTuft, 1.5f}}},
        {"blossom", "桜の園", "花びらの舞う穏やかな丘", G::Blossom, G::Meadow, .48f, .60f, 1.05f, .13f, .11f, {{T::Cherry, 5}, {T::Birch, .5f}},
            {{P::FlowerPurple, 2}, {P::Tulip, 1.5f}, {P::FlowerWhite, 2}, {P::GrassTuft, 2}, {P::Clover, 1}}},
        {"shroom", "大きのこの森", "人より大きなきのこが生える", G::Mycelium, G::Mycelium, .46f, .74f, .7f, .13f, .16f, {{T::Shroom, 5}},
            {{P::MushroomSmall, 4}, {P::MushroomCluster, 4}, {P::GlowPlant, 1.2f}}, true},
        {"crystal", "水晶の原", "地面から結晶が伸びる", G::Crystal, G::Crystal, .30f, .30f, .3f, .085f, .08f, {{T::Crystal, 5}},
            {{P::CrystalShard, 5}, {P::IceRock, .6f}}, true},
        {"candy", "お菓子の国", "甘い香りのする大地", G::Candy, G::Candy, .55f, .50f, 1.1f, .10f, .08f, {{T::Candy, 5}}, {{P::CandyRock, 5}}, true},
        {"ember", "焦熱の地", "地の底の火がにじむ土地", G::Ember, G::Basalt, 1.f, .02f, .05f, .05f, .07f, {{T::Ember, 4}, {T::Dead, 1}},
            {{P::EmberVent, 1.4f}, {P::Obsidian, 2}, {P::BasaltColumns, 1}}, true},
        {"blight", "蝕まれた地", "生き物をむしばむ紫の菌", G::Blight, G::Blight, .5f, .5f, .02f, .09f, .10f, {{T::Blight, 5}},
            {{P::BlightPod, 4}, {P::Bones, 1}, {P::MushroomCluster, .6f}}, true},
        {"star", "星降りの野", "夜空が染み込んだ土地", G::Star, G::Star, .35f, .40f, .6f, .10f, .07f, {{T::Star, 5}},
            {{P::CrystalShard, 2}, {P::GlowPlant, 2}}, true},
        {"bamboo", "竹林", "風に鳴る竹の林", G::Moss, G::Pebble, .60f, .68f, .8f, .24f, .06f, {{T::Bamboo, 6}},
            {{P::Fern, 2}, {P::MossRock, 1.5f}, {P::Lantern, .05f}}},
        {"gear", "歯車の野", "古い機械が眠る金属の地", G::Slate, G::Granite, .5f, .2f, .2f, .06f, .05f, {{T::Gear, 5}},
            {{P::Obsidian, .6f}, {P::Boulder2, 1.5f}, {P::OreIron, .4f}}, true},
        {"redwood", "巨木の森", "空を覆うほど高い木々", G::PineFloor, G::Moss, .34f, .72f, .8f, .13f, .12f, {{T::Redwood, 5}, {T::Pine, .8f}},
            {{P::Fern, 5}, {P::MossLog, 1}, {P::MushroomSmall, 1.4f}, {P::MossRock, 1}}},
        {"mangrove", "マングローブ", "潮の満ち引きで沈む森", G::Mud, G::Swamp, .82f, .90f, .45f, .18f, .08f, {{T::Mangrove, 5}, {T::Palm, .6f}},
            {{P::Reed, 3}, {P::Driftwood, 1}, {P::Shell, .8f}}},
        {"wisteria", "藤の谷", "紫の花房が垂れる谷", G::Meadow, G::Moss, .54f, .66f, 1.f, .13f, .12f, {{T::Wisteria, 5}, {T::Cypress, .4f}},
            {{P::FlowerPurple, 4}, {P::FlowerBlue, 1.5f}, {P::GrassTuft, 2}}},
        {"salt", "塩の平原", "鏡のような白い大地", G::Salt, G::Limestone, .80f, .02f, .03f, .001f, .012f, {{T::Dead, 1}},
            {{P::Bones, 1}, {P::Boulder1, 1}, {P::IceRock, .3f}}},
        {"clover", "幸運の丘", "四つ葉と竜血樹の生える聖域", G::Clover, G::Moss, .56f, .55f, 1.4f, .055f, .20f, {{T::Dragon, 4}, {T::Apple, 1}},
            {{P::Clover, 6}, {P::FlowerWhite, 1}, {P::Sunflower, .6f}, {P::BerryBushRipe, 1.5f}}, true},
    };
    return D[(int)b];
}

}  // namespace gb
