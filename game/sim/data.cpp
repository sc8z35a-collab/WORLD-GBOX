#include "game/sim/data.h"

#include <numeric>

namespace gb::sim {

const char* const MOD_NAME[MODS] = {
    "移動",
    "攻撃",
    "守り",
    "体力",
    "射撃",
    "覚え",
    "研究",
    "仕事",
    "食事",
    "寿命",
    "丈夫",
    "回復",
    "荷物",
    "運",
    "信仰",
    "畑",
    "漁",
    "家畜",
    "採掘",
    "工芸",
    "建築",
    "商売",
    "医術",
    "騎乗",
    "城くずし",
    "防衛",
    "獣狩り",
    "気分",
    "社交",
    "攻撃性",
    "野心",
    "好奇心",
    "忠誠",
    "勤勉",
    "上限",
    "視界",
    "寒さ",
    "暑さ",
    "水",
    "森",
    "山",
    "沼",
    "炎",
};
const char* const TRAIT_CLASS[TRAIT_CLASSES + 1] = {
    "", "心の向き", "頭と感覚", "体つき", "戦い方", "仕事の腕", "人づきあい", "土地と自然", "運命と神秘", "経験のしるし", "時代と未来"};
const char* const RULE_CLASS[RULE_CLASSES + 1] = {"", "命と成長", "街と暮らし", "忠誠と政治", "戦争と軍隊", "外交とお金", "信仰と知恵", "自然",
    "魔物と神", "神の手と生き物", "暮らしの土台", "物をこわす"};
const RulePack RULE_PACK[8] = {
    {"ふつう", "国の歴史を見守る", {}},
    {"おだやかな箱庭", "街づくりを眺める", {{RU_WAR, 2}, {RU_REBEL, 2}, {RU_DISASTER, 2}, {RU_MONSTER, 2}}},
    {"戦乱の世", "最後に残る国を見届ける", {{RU_FIGHTER, 2}, {RU_PEACE, 1}, {RU_RACE, 2}}},
    {"老いない国", "同じ住民を何百年も追う", {{RU_AGING, 2}, {RU_HOMEBIRTH, 1}}},
    {"最後の世代", "残された人々の物語を見る", {{RU_BIRTH, 1}, {RU_AGING, 0}}},
    {"きびしい自然", "生き残りを応援する", {{RU_DISASTER, 0}, {RU_HEAL, 1}, {RU_SEASON, 4}}},
    {"神話の時代", "神と英雄の物語を楽しむ", {{RU_LVMAX, 4}, {RU_HERO, 1}}},
    {"未来へ急ぐ", "限界突破とその代償を見る", {{RU_TECH, 0}, {RU_SOUL, 1}}},
};
const char* const WAYFX_NAME[WXS] = {"交易", "人口", "信仰", "医術", "守り", "寿命", "幸福", "建設", "忠誠", "攻撃", "文化", "生態", "生産", "研究",
    "資源", "速さ", "運", "電気", "食料"};
static const char* const ROADEV_NAME[(int)RoadEv::COUNT] = {"ロケット", "衛星", "星の街", "彗星", "跳躍", "昔の英雄", "昔の村", "予告", "復活",
    "巨木", "祭り", "夢", "自動工場", "巨兵", "地底の街", "海の街", "空の街", "門", "来訪者"};

namespace {
std::vector<TraitDef> gT(TRAITS + 1);
std::vector<PlotDef> gP(PLOTS + 1);
std::vector<RuleDef> gR(RULES);
std::vector<RoadDef> gRoad(ROADS + 1);
std::vector<WayDef> gWay(WAYS + 1);

std::vector<std::string> split(const std::string& s, char c) {
    std::vector<std::string> o;
    size_t a = 0;
    for (;;) {
        size_t b = s.find(c, a);
        o.push_back(s.substr(a, b == std::string::npos ? b : b - a));
        if (b == std::string::npos) return o;
        a = b + 1;
    }
}
int num(const std::string& s) { return std::atoi(s.c_str()); }
template<class F> bool lines(const std::string& t, F f) {  // 空行と # の行を飛ばす
    if (t.empty()) return false;
    for (std::string l : split(t, '\n')) {
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (l.empty() || l[0] == '#') continue;
        if (!f(split(l, '|'))) {
            logf("データの行が読めない: %s", l.c_str());
            return false;
        }
    }
    return true;
}
template<size_t N> int find(const char* const (&t)[N], const std::string& k) {
    for (size_t i = 0; i < N; i++)
        if (k == t[i]) return (int)i;
    return -1;
}

bool effect(const std::string& e, std::pair<u8, i16>& out) {  // 「移動×1.3」「気分+6」
    size_t p = e.find("×"), n = 2;
    bool mul = p != std::string::npos;
    if (!mul) {
        p = e.find_first_of("+-");
        n = 0;
    }
    if (p == std::string::npos) return false;
    int k = find(MOD_NAME, e.substr(0, p));
    if (k < 0 || mul != (k < MULS)) return false;
    f64 v = std::atof(e.c_str() + p + n);
    out = {(u8)k, (i16)std::lround(mul ? v * 256 : v)};
    return true;
}
}  // namespace

const TraitDef& trait(int i) { return gT[(size_t)(i > 0 && i <= TRAITS ? i : 0)]; }
const PlotDef& plotDef(int i) { return gP[(size_t)(i > 0 && i <= PLOTS ? i : 0)]; }
const RuleDef& ruleDef(int i) { return gR[(size_t)(i > 0 && i < RULES ? i : 0)]; }
const RoadDef& roadDef(int i) { return gRoad[(size_t)(i > 0 && i <= ROADS ? i : 0)]; }
const WayDef& wayDef(int i) { return gWay[(size_t)(i > 0 && i <= WAYS ? i : 0)]; }

std::string tierName(int way, u32 seed, u32 tier) {
    const WayDef& w = wayDef(way);
    if (w.pre.empty() || w.post.empty()) return "名のない発明";
    // 100 通りを種ごとに違う順番で使い切り、くり返しは「二の巻」のように番号を付ける
    u32 n = (u32)(w.pre.size() * w.post.size()), lap = tier / n, step = 1 + hash2((i32)seed, way, 3) % (n - 1);
    while (std::gcd(step, n) != 1) step++;
    u32 k = (u32)(((u64)tier % n * step + hash2((i32)seed, way) % n) % n);
    std::string s = w.pre[k % w.pre.size()] + w.post[k / w.pre.size()];
    static const char* const D[10] = {"", "二", "三", "四", "五", "六", "七", "八", "九", "十"};
    if (lap) s += lap < 10 ? std::string("・") + D[lap] + "の巻" : fmt("・%uの巻", lap + 1);
    return s;
}

bool loadData(const std::function<std::string(const char*)>& read) {
    int nt = 0, np = 0, nr = 0, nw = 0, nd = 0;
    bool ok = lines(read("traits.txt"), [&](const std::vector<std::string>& c) {
        if (c.size() < 8) return false;
        int i = num(c[0]);
        if (i < 1 || i > TRAITS) return false;
        TraitDef d;
        d.cls = (u8)num(c[1]);
        d.name = c[2];
        d.rare = (u8)num(c[3]);
        d.on = num(c[4]) != 0;
        d.note = c[7];
        if (!c[5].empty())
            for (auto& o : split(c[5], ',')) d.opp.push_back((u8)num(o));
        if (!c[6].empty())
            for (auto& e : split(c[6], ' ')) {
                std::pair<u8, i16> f;
                if (!effect(e, f)) return false;
                d.fx.push_back(f);
            }
        gT[(size_t)i] = std::move(d);
        nt++;
        return true;
    });
    ok = lines(read("plots.txt"), [&](const std::vector<std::string>& c) {
        if (c.size() < 9) return false;
        int i = num(c[0]);
        if (i < 1 || i > PLOTS) return false;
        gP[(size_t)i] = {c[2], c[8], (u8)num(c[1]), (u8)num(c[3]), (u8)num(c[4]), (u8)num(c[5]), (u8)num(c[6]), num(c[7]) != 0};
        np++;
        return true;
    }) && ok;
    ok = lines(read("rules.txt"), [&](const std::vector<std::string>& c) {
        if (c.size() < 8) return false;
        int i = num(c[0]);
        if (i < 1 || i >= RULES) return false;
        RuleDef d;
        d.cls = (u8)num(c[1]);
        d.name = c[2];
        d.opt = split(c[3], ';');
        d.def = (u8)num(c[4]);
        d.star = num(c[5]) != 0;
        d.on = num(c[6]) != 0;
        d.note = c[7];
        if (d.def >= d.opt.size()) return false;
        gR[(size_t)i] = std::move(d);
        nr++;
        return true;
    }) && ok;
    ok = lines(read("roads.txt"), [&](const std::vector<std::string>& c) {
        int i = c.size() > 1 ? num(c[1]) : 0;
        if (c[0] == "道" && c.size() >= 5 && i >= 1 && i <= ROADS) {
            gRoad[(size_t)i] = {c[2], c[3], c[4]};
            nd++;
            return true;
        }
        if (c[0] != "枝" || c.size() < 9 || i < 1 || i > WAYS) return false;
        WayDef d;
        d.road = (u8)num(c[2]);
        d.name = c[3];
        d.pre = split(c[6], ';');
        d.post = split(c[7], ';');
        d.note = c[8];
        for (auto& e : split(c[4], ' ')) {
            int k = find(WAYFX_NAME, e);
            if (k < 0) return false;
            d.fx.push_back((u8)k);
        }
        for (auto& e : split(c[5], ' ')) {
            int k = find(ROADEV_NAME, e);
            if (k < 0) return false;
            d.ev.push_back((RoadEv)k);
        }
        gWay[(size_t)i] = std::move(d);
        nw++;
        return true;
    }) && ok;
    if (nt != TRAITS || np != PLOTS || nr != RULES - 1 || nd != ROADS || nw != WAYS) {
        logf("データの数が合わない: 特性 %d くわだて %d ルール %d 道 %d 枝 %d", nt, np, nr, nd, nw);
        return false;
    }
    return ok;
}

}  // namespace gb::sim
