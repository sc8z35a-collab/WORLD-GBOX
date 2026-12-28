#include "game/sim/log.h"

#include "engine/core/bytes.h"
#include "game/sim/sim.h"

namespace gb::sim {

const char* const SIZE_NAME[6] = {"集落", "村", "町", "都市", "大都市", "巨大都市"};
const char* const WAR_CAUSE[9] = {"国境の争い", "領土を広げるため", "食べ物を得るため", "失った街を取りもどすため", "同盟国を守るため",
    "信仰のちがい", "積もった恨み", "神の導き", "後ろの敵をたたくため"};

const char* const LK_ICON[LKS] = {
    "book",
    "flag",
    "skull",
    "found",
    "death",
    "levelup",
    "levelup",
    "tech",
    "idea",
    "people",
    "war",
    "peace",
    "sword",
    "army",
    "rebel",
    "anger",
    "alliance",
    "treaty",
    "crown",
    "flag",
    "crown",
    "skull",
    "crown",
    "love",
    "heart",
    "star",
    "skull",
    "statue",
    "trophy",
    "demolish",
    "found",
    "trophy",
    "house_4",
    "demolish",
    "eye",
    "laws",
    "meteor",
    "plague",
    "heal",
    "food",
    "energy",
    "fire",
    "demolish",
    "idea",
    "curse",
    "eye",
    "found",
    "skull",
    "stone",
    "army",
    "beast_40",
    "trophy",
    "sun",
    "culture",
    "faith",
    "faith",
    "tech",
    "book",
    "trade",
    "road",
    "gem",
    "star",
    "idea",
    "levelup",
    "vehicle_24",
    "star",
    "clock",
    "portal_in",
    "magic",
    "aliens",
    "flag",
    "people",
    "book",
};
int logClass(u8 k) {
    if (k <= LK_GROW) return 0;
    if (k <= LK_PROTEST) return 1;
    if (k <= LK_FREE) return 2;
    if (k <= LK_HERO_DEAD) return 3;
    if (k <= LK_BIGLOST) return 4;
    if (k <= LK_STORELOST) return 5;
    if (k <= LK_AGE) return 6;
    return 7;
}

i32 History::name(Nk k, u32 uid, const std::string& s, u32 col) {
    auto [it, fresh] = idx_.try_emplace(key(k, uid, s), (i32)names.size());
    if (fresh)
        names.push_back({s, k, uid, col});
    else {
        NameRec& r = names[(size_t)it->second];
        if (r.s != s) r.s = s;
        if (col) r.col = col;
    }  // 改名は台帳にも移す
    return it->second;
}
i32 History::find(Nk k, u32 uid) const {
    auto it = idx_.find(key(k, uid, ""));
    return it == idx_.end() ? 0 : it->second;
}
void History::rebuildIndex() {
    idx_.clear();
    for (size_t i = 1; i < names.size(); i++) idx_[key(names[i].kind, names[i].uid, names[i].s)] = (i32)i;
    gn_ = ~0ull;
    last_.clear();
    if (!lapse.empty()) lapseAt((int)lapse.size() - 1, last_);
}

void History::sweepNames(const std::vector<i32*>& extra) {
    std::vector<i32> to(names.size(), 0);
    auto use = [&](i32 k) {
        if (k > 0 && k < (i32)to.size()) to[(size_t)k] = 1;
    };
    for (auto& r : rec)
        for (i32 k : {r.na, r.nb, r.city, r.pa, r.pb}) use(k);
    for (i32* p : extra) use(*p);
    std::vector<NameRec> keep(1);
    for (size_t i = 1; i < names.size(); i++)
        if (to[i]) {
            to[i] = (i32)keep.size();
            keep.push_back(std::move(names[i]));
        }
    auto fix = [&](i32& k) {
        if (k > 0 && k < (i32)to.size()) k = to[(size_t)k];
    };
    for (auto& r : rec) {
        fix(r.na);
        fix(r.nb);
        fix(r.city);
        fix(r.pa);
        fix(r.pb);
    }
    for (i32* p : extra) fix(*p);
    names = std::move(keep);
    idx_.clear();
    for (size_t i = 1; i < names.size(); i++) idx_[key(names[i].kind, names[i].uid, names[i].s)] = (i32)i;
}

const LogRec* History::get(u32 id) const {
    auto it = std::lower_bound(rec.begin(), rec.end(), id, [](const LogRec& r, u32 v) { return r.id < v; });
    return it != rec.end() && it->id == id ? &*it : nullptr;
}

void History::tidy(i32 month) {
    const i32 old = month - 1200;
    size_t w = 0;
    for (size_t i = 0; i < rec.size(); i++) {
        LogRec& r = rec[i];
        if (r.big <= 2 && r.month < old) {  // 100 年たった小さな出来事は、その年の件数だけにする
            i32 y = r.month >= 0 ? r.month / 12 : 0;
            YearSum* s = nullptr;
            for (size_t k = sums.size(); k-- > 0 && sums[k].year >= y;)
                if (sums[k].year == y) s = &sums[k];
            if (!s) {
                sums.push_back({});
                s = &sums.back();
                s->year = y;
                std::sort(sums.begin(), sums.end(), [](auto& a, auto& b) { return a.year < b.year; });
                for (auto& q : sums)
                    if (q.year == y) s = &q;
            }
            u16& n = s->n[logClass(r.kind)];
            if (n < 65535) n++;
            continue;
        }
        if (w != i) rec[w] = r;
        w++;
    }
    rec.resize(w);
    constexpr size_t MAXR = 100000;  // 大事件は 10 万件まで。こえたら小さい物・古い物から外す
    for (u8 b = 3; rec.size() > MAXR && b <= 5; b++) {
        size_t over = rec.size() - MAXR * 9 / 10;
        std::erase_if(rec, [&](const LogRec& r) {
            if (over && r.big <= b && r.month < old) {
                over--;
                return true;
            }
            return false;
        });
    }
}

std::vector<const LogRec*> History::news(i32 year, int n) const {
    std::vector<const LogRec*> v;
    auto lo = std::lower_bound(rec.begin(), rec.end(), year * 12, [](const LogRec& r, i32 m) { return r.month < m; });
    for (auto it = lo; it != rec.end() && it->month < (year + 1) * 12; ++it) v.push_back(&*it);
    std::stable_sort(v.begin(), v.end(), [](auto* a, auto* b) { return a->big > b->big; });
    if ((int)v.size() > n) v.resize((size_t)n);
    return v;
}

void History::bury(const Grave& g) {
    dead++;
    graves.push_back(g);
    constexpr size_t MAXG = 1000000;
    if (graves.size() > MAXG) {
        size_t drop = MAXG / 10, k = 0;
        std::erase_if(graves, [&](const Grave& q) { return k++ < drop * 2 && !(q.bits >> 13); });
    }  // 古くて無名の記録から外す
}
const Grave* History::grave(u32 uid) const {
    if (gn_ != dead) {
        gidx_.resize(graves.size());
        for (size_t i = 0; i < graves.size(); i++) gidx_[i] = {graves[i].uid, (u32)i};
        std::sort(gidx_.begin(), gidx_.end());
        gn_ = dead;
    }
    auto it = std::lower_bound(gidx_.begin(), gidx_.end(), std::pair<u32, u32>{uid, 0});
    return it != gidx_.end() && it->first == uid ? &graves[it->second] : nullptr;
}
std::vector<const Grave*> History::childrenOf(u32 uid) const {
    std::vector<const Grave*> v;
    if (uid)
        for (auto& g : graves)
            if (g.father == uid || g.mother == uid) v.push_back(&g);
    return v;
}

// ---- タイムラプス: 前の枚との差を圧縮する ----
void History::addLapse(i32 year, const std::vector<u16>& cells, std::vector<u32> cols) {
    std::vector<u16> d(cells);
    if (last_.size() == cells.size())
        for (size_t i = 0; i < d.size(); i++) d[i] ^= last_[i];
    lapse.push_back({year, std::move(cols), zpack(d.data(), d.size() * 2, 1)});
    last_ = cells;
    if ((int)lapse.size() <= LAPSE_MAX) return;
    std::vector<LapseFrame> keep;
    std::vector<u16> cur, prev;  // いっぱいになったら 1 つおきに残し、間を 2 倍にする
    for (size_t i = 0; i < lapse.size(); i++) {
        std::vector<u8> raw;
        if (!zunpack(lapse[i].z.data(), lapse[i].z.size(), raw)) continue;
        const u16* r = (const u16*)raw.data();
        size_t n = raw.size() / 2;
        if (cur.size() != n)
            cur.assign(r, r + n);
        else
            for (size_t k = 0; k < n; k++) cur[k] ^= r[k];
        if (i & 1) continue;
        std::vector<u16> e(cur);
        if (prev.size() == n)
            for (size_t k = 0; k < n; k++) e[k] ^= prev[k];
        keep.push_back({lapse[i].year, lapse[i].cols, zpack(e.data(), n * 2, 1)});
        prev = cur;
    }
    lapse = std::move(keep);
    last_ = prev;
    lapseEvery *= 2;
}
bool History::lapseAt(int at, std::vector<u16>& out) const {
    if (at < 0 || at >= (int)lapse.size()) return false;
    out.clear();
    for (int i = 0; i <= at; i++) {
        std::vector<u8> raw;
        if (!zunpack(lapse[(size_t)i].z.data(), lapse[(size_t)i].z.size(), raw)) return false;
        const u16* r = (const u16*)raw.data();
        size_t n = raw.size() / 2;
        if (out.size() != n)
            out.assign(r, r + n);
        else
            for (size_t k = 0; k < n; k++) out[k] ^= r[k];
    }
    return !out.empty();
}

// ---- 出来事の文 ----
std::string History::text(const LogRec& r) const {
    auto pick = [&](const char* a, const char* b, const char* c) {
        u32 h = hash32(r.id) % 3;
        return std::string(h == 0 ? a : (h == 1 ? b : c));
    };  // 同じ文の繰り返しを減らす
    const std::string na = r.na ? nameOf(r.na) : "ある国", nb = r.nb ? nameOf(r.nb) : "", c = r.city ? nameOf(r.city) : "ある街",
                      a = r.pa ? nameOf(r.pa) : "ある人", b = r.pb ? nameOf(r.pb) : "";
    const int v = r.v;
    const std::string beast = v >= 0 && v < art::BEASTS ? beastDef(v).name : "魔物";
    static const char* const TOWN[] = {"星の街", "地底の街", "海の街", "空の街"};
    auto lv = [&](int l) { return fmt("Lv%d", l) + "「" + LEVEL_NAME[clamp(l, 1, MAX_LEVEL)] + "」"; };
    switch (r.kind) {
        case LK_NATION:
            return (r.pa ? a + "のひきいる人々が旅立ち、" + c + "に" + na + "を開いた" : na + "が" + (r.city ? c + "に" : "") + "国を開いた");
        case LK_NATION_END: return nb.empty() ? na + "は歴史から姿を消した" : na + "は" + nb + "に敗れ、滅んだ";
        case LK_CITY: return (r.na ? na + "の人々が" : "") + c + pick("を開いた", "に家を建て、暮らしはじめた", "という集落を作った");
        case LK_CITY_END: return c + "から人がいなくなり、廃村になった";
        case LK_LEVEL: return c + "が" + lv(v) + "になった";
        case LK_NLEVEL: return na + "の" + c + "で" + lv(v) + "の技術が見つかった";
        case LK_STEP: return na + "で「" + STAGE_DEF[clamp(v, 1, STAGES)].name + "」が建てられるようになった";
        case LK_TECH: return na + "が「" + TECH_DEF[clamp(v, 0, TECHS - 1)].name + "」を生み出した";
        case LK_GROW: return c + "が" + SIZE_NAME[clamp(v, 0, 5)] + "になった";
        case LK_WAR: return na + "が" + nb + "に戦いを挑んだ (" + WAR_CAUSE[clamp(v, 0, 8)] + ")";
        case LK_PEACE:
            return v == 1 ? na + "が" + nb + "との戦いに勝った" : (v == 2 ? nb + "が" + na + "との戦いに勝った" : na + "と" + nb + "が仲直りした");
        case LK_CAPTURE: return na + "が" + (nb.empty() ? "" : nb + "の") + c + "を手に入れた";
        case LK_BATTLE: return c + "で" + na + "と" + nb + "がぶつかった";
        case LK_INDEP:
            return v == 1 ? c + "の人々が" + nb + "から立ち上がり、滅んだ" + na + "をよみがえらせた"
                          : c + "が" + nb + "から独立し、" + na + "になった";
        case LK_PROTEST: return na + "の" + c + "で、暮らしへの不満を訴える人が集まった";
        case LK_ALLY: return na + "と" + nb + "が手を結んだ";
        case LK_ALLY_END: return na + "と" + nb + "の同盟が終わった";
        case LK_VASSAL: return na + "が" + nb + "に従うことになった";
        case LK_FREE: return na + "が" + nb + "のもとを離れた";
        case LK_CROWN: return a + "が" + na + "を治めることになった" + (v == 1 ? " (選挙)" : (v == 2 ? " (力による交代)" : ""));
        case LK_RULER_DEAD: return na + "を治めた" + a + "が世を去った (" + CAUSE_NAME[clamp(v, 0, CAUSES - 1)] + ")";
        case LK_RETIRE: return na + "を長く治めた" + a + "が、次の人に席を譲った";
        case LK_ROYAL_WED: return na + "の" + a + "と" + b + "が結ばれた";
        case LK_ROYAL_BIRTH: return na + "の" + a + "に子どもが生まれた";
        case LK_HERO: return "英雄 " + a + " が現れた";
        case LK_HERO_DEAD: return "英雄 " + a + " が世を去った (" + CAUSE_NAME[clamp(v, 0, CAUSES - 1)] + ")";
        case LK_WONDER_START: return na + "の" + c + "で「" + WONDER_DEF[clamp(v, 0, art::WONDERS - 1)].name + "」の工事が始まった";
        case LK_WONDER: return na + "の" + c + "に「" + WONDER_DEF[clamp(v, 0, art::WONDERS - 1)].name + "」が完成した";
        case LK_WONDER_LOST: return c + "の「" + WONDER_DEF[clamp(v, 0, art::WONDERS - 1)].name + "」が失われた";
        case LK_CORE_START: return c + "で「" + STAGE_DEF[clamp(v, 1, STAGES)].name + "」の工事が始まった";
        case LK_CORE: return c + "に「" + STAGE_DEF[clamp(v, 1, STAGES)].name + "」が完成した";
        case LK_HALL: return c + "に" + FAC_DEF[F_HALL].name[clamp(v, 0, ERAS - 1)] + "が建った";
        case LK_BIGLOST: return c + "の「" + STAGE_DEF[clamp(v, 1, STAGES)].name + "」がこわれた";
        case LK_GOD: return (r.city ? c + "の近くに" : "世界に") + "神の力「" + a + "」が現れた";
        case LK_RULE: {
            const RuleDef& d = ruleDef(v >> 8);
            size_t o = (size_t)(v & 255);
            return (r.na ? na + "の" : (r.pa ? a + "の" : std::string("世界の"))) + "ルール「" + d.name + "」が「"
                + (o < d.opt.size() ? d.opt[o] : "") + "」になった";
        }
        case LK_DISASTER: {
            static const char* const D[] = {"竜巻", "隕石", "大地震", "暗い渦", "あらし", "落雷の雨", "光の柱", "高波", "火山の噴火", "ふしぎな門",
                "いやしの光", "病の霧", "イナゴの群れ", "大雪", "酸の雨", "長雨", "灰の雨"};
            return (r.city ? c + "を" : "世界を") + D[clamp(v, 0, 16)] + "がおそった";
        }
        case LK_PLAGUE: return c + "で病がはやりはじめた";
        case LK_PLAGUE_END: return c + "の病がおさまった";
        case LK_FAMINE: return c + "で食べ物が足りなくなった";
        case LK_SHORT: return c + "で" + (v == 0 ? "水" : (v == 1 ? "電気" : "ガス")) + "が足りなくなった";
        case LK_FIRE: return c + "で火事が広がった";
        case LK_STORELOST: return c + "の倉庫がこわれ、中の食べ物と資源が失われた";
        case LK_PLOT: return na + (r.pa ? "の" + a + "たちの" : "の") + "くわだて「" + plotDef(v).name + "」が実を結んだ";
        case LK_PLOT_FAIL: return na + "のくわだて「" + plotDef(v).name + "」は実を結ばなかった";
        case LK_PLOT_FOUND: return na + "で「" + plotDef(v).name + "」が見つかり、止められた";
        case LK_SETTLE: return na + "の" + c + "から、新しい土地をめざす人々が旅立った";
        case LK_RUIN: return c + "のあとが遺跡になった";
        case LK_DIG:
            return na + "の人々が" + c + "の遺跡から" + (v == 0 ? "昔の宝" : (v == 1 ? "古い武器" : (v == 2 ? "昔の技術の書" : "歴史の記録")))
                + "を見つけた";
        case LK_RAID: return beast + "の群れが" + c + "をおそった";
        case LK_BOSS: return "巨大な" + beast + "が現れた";
        case LK_BOSS_DEAD: return (r.pa ? a + "たちが" : "") + "巨大な" + beast + "をしずめた";
        case LK_AGE: return std::string("世界に「") + AGE_DEF[clamp(v, 0, AGES - 1)].name + "」がおとずれた";
        case LK_CULTURE: return na + "に「" + a + "」が生まれた";
        case LK_FAITH: return c + "で「" + a + "」の信仰が始まった";
        case LK_SECT: return c + "で「" + b + "」から「" + a + "」が分かれた";
        case LK_LEARN: {
            static const char* const H[] = {"と出会い", "との交易から", "へ学びに行き", "の技をひそかに写し", "の街をおさめ", "の遺跡から"};
            if (v / 100 == 6) return na + "の" + c + "が、神の授けた武器を調べて" + lv(v % 100) + "を学びはじめた";
            return na + "の" + c + "が" + (nb.empty() ? "昔の人々" : nb) + H[clamp(v / 100, 0, 5)] + lv(v % 100) + "を学びはじめた";
        }
        case LK_LOST: return c + "で" + lv(v) + "の技術を知る人がいなくなった";
        case LK_TRADE: return na + "と" + nb + "の間で交易が始まった";
        case LK_STATION: return c + "に" + FAC_DEF[F_STATION].name[clamp(v, 0, ERAS - 1)] + "ができた";
        case LK_AUTOMA: return na + "で最初のオートマが目を覚ました";
        case LK_ROAD: return na + "が「" + roadDef(v).name + "」を歩みはじめた";
        case LK_WAY: return na + "が「" + wayDef(v).name + "」の枝へ進んだ";
        case LK_TIER: return na + fmt("が第%d段「", v) + a + "」にたどり着いた";
        case LK_ROCKET:
            return na + "の" + c + "から" + (v == 0 ? "ロケットが飛び立った" : (v == 1 ? "人工の星が打ち上げられた" : "星をめざす船が飛び立った"));
        case LK_COLONY: return na + "が" + TOWN[clamp(v, 0, 3)] + "「" + a + "」を開いた";
        case LK_WARP: return c + fmt("の%d人が、時の門を通って未来へ旅立った", tmax(1, v));
        case LK_SLIP:
            return v == 0
                ? "昔の英雄 " + a + " が時をこえて現れた"
                : (v == 1 ? "時のゆらぎで、昔の村が" + (r.city ? c + "として" : std::string()) + "現れた" : c + "に、時をこえた人々が帰ってきた");
        case LK_REVIVE: return na + "が失われた種「" + beast + "」をよみがえらせた";
        case LK_VISIT: return na + "に星の来訪者がおとずれた";
        case LK_BRANCH: return na + "は" + (nb.empty() ? "" : nb + "と別れ、") + "ちがう枝を選んだ";
        case LK_RETURN: return std::string(TOWN[clamp(v, 0, 3)]) + "「" + a + "」の人々が、ふるさとの大地へ帰ってきた";
        case LK_CUSTOM: return a;
        default: return "";
    }
}

}  // namespace gb::sim
