// 情報ページ: 世界と一覧 (世界・国・街・人・年表・統計・くわだて・戦争・文化・信仰・遺跡・星の街・新聞・ルール・道・文明レベル・生き物・世界遺産)
#include <algorithm>

#include "game/app/host.h"
#include "game/app/pages.h"

namespace gb::app {
using ui::Line;

// ------------------------------------------------------------ 世界: ほかのページへの入口
void pageWorld(Mk& m) {
    Sim& s = m.s;
    const AgeDef& ad = AGE_DEF[(int)s.age];
    m.d.title = s.worldName;
    Block& h = m.add(Bk::Head);
    h.icon = "world";
    h.text = s.worldName;
    h.sub = fmt("%s ・ %d × %d ・ 種 %llu", ym(s.month()).c_str(), s.w.w, s.w.h, (unsigned long long)s.gen.seed);
    h.chips.push_back(Mk::chip(ad.icon, ad.name, C_GOLD));
    h.chips.push_back(Mk::chip("levelup", fmt("いちばん進んだ文明 Lv%d", s.topLevel), C_INFO, toPage(ui::PG_LEVELS)));
    int na = 0, ci = 0, wr = 0, pl = 0;
    for (const Nation& n : s.N) na += n.alive;
    for (const City& c : s.C) ci += c.alive;
    for (const War& w : s.wars) wr += w.alive;
    for (const Plot& q : s.plots) pl += q.alive;
    Block& g = m.add(Bk::Grid);
    auto go = [&](const char* icon, const char* name, int page, const std::string& sub = "", i32 a = 0) {
        Chip c = Mk::chip(icon, name, 0, toPage(page, a));
        c.sub = sub;
        g.chips.push_back(std::move(c));
    };
    go("flag", "国", ui::PG_NATIONS, num(na));
    go("house_4", "街", ui::PG_CITIES, num(ci));
    go("people_all", "人びと", ui::PG_PEOPLE, num(s.pop));
    go("news", "新聞", ui::PG_NEWS, "", (i32)tmax<i64>(0, s.year() - 1));
    go("book", "年表", ui::PG_LOG);
    go("stats", "グラフ", ui::PG_STATS);
    go("war", "戦争", ui::PG_WARS, wr ? num(wr) : "");
    go("idea", "くわだて", ui::PG_PLOTS, pl ? num(pl) : "");
    go("culture", "文化", ui::PG_CULTS);
    go("faith", "信仰", ui::PG_FAITHS);
    go("levelup", "文明の段階", ui::PG_LEVELS);
    go("road", "終わらない道", ui::PG_ROADS);
    go("wonder_0", "世界遺産", ui::PG_WONDERS);
    go("stone", "遺跡", ui::PG_RUINS);
    go("aliens", "星の街", ui::PG_COLONIES);
    go("beast_1", "生き物", ui::PG_WILD, num(s.beasts));
    go("laws", "ルール", ui::PG_RULES);
    {
        Chip c = Mk::chip("film", "地図の早送り");
        c.act.go = Go::Lapse;
        g.chips.push_back(std::move(c));
    }
    m.title("world", "世界のようす");
    m.bar("people", "人口", fmt("%s / %s人", num(s.pop).c_str(), num(s.popCap).c_str()), (f32)s.pop / (f32)tmax(1, s.popCap), C_INFO);
    m.bar(
        "beast_1", "動物と魔物", fmt("%s / %s体", num(s.beasts).c_str(), num(s.beastCap).c_str()), (f32)s.beasts / (f32)tmax(1, s.beastCap), C_GOOD);
    if (s.automaN) m.row("race_7", "オートマ", num(s.automaN) + "体");
    m.row("house_3", "家と建物", num(s.houses));
    if (s.hist.size() > 1) {
        const Stat1& q = s.hist.back();
        m.row("fertility", "去年生まれた人", num(q.births) + "人");
        m.row("star", "去年旅立った人", num(q.deaths) + "人");
    }
    m.row(ad.icon, ad.name, ad.note);
    m.row("clock", "発展の長さ", PACE_NAME[(int)s.pace]);
    m.row("rain", "空", s.stormK > .3f ? "嵐" : (s.rainK > .3f ? "雨や雪" : "晴れ"));
    {
        Block& b = m.add(Bk::Buttons);
        b.chips.push_back(Mk::chip("pencil", "世界の名前を変える", 0, toName(4, 0, s.worldName)));
    }
    m.title("news", "このごろの大きな出来事");
    m.events([](const LogRec& r) { return r.big >= 3; }, 8, "まだ、大きな出来事はありません");
}

// ------------------------------------------------------------ 一覧
void pageNations(Mk& m) {
    Sim& s = m.s;
    m.d.title = "国";
    m.tabs({"力", "人口", "兵士", "文明", "お金"});
    const int t = m.d.req.tab;
    std::vector<int> o;
    for (int k = 0; k < (int)s.N.size(); k++)
        if (s.N[(size_t)k].alive) o.push_back(k);
    auto w = [&](int k) {
        const Nation& n = s.N[(size_t)k];
        return t == 0 ? (f64)n.power
                      : (t == 1 ? n.pop : (t == 2 ? n.soldiers : (t == 3 ? n.level * 1e6 + n.step * 1e5 + n.tier * 10 + n.study : n.gold)));
    };
    std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return w(a) > w(b); });
    if (o.empty()) {
        m.text("この世界には、まだ国がありません。「命」の力で住民を降ろすと、最初の村ができます。");
        return;
    }
    const f64 top = tmax(1e-6, w(o[0]));
    for (size_t i = 0; i < o.size(); i++) {
        const Nation& n = s.N[(size_t)o[i]];
        std::string v = t == 0
            ? pct(n.share)
            : (t == 1 ? num(n.pop) + "人"
                      : (t == 2 ? num(n.soldiers) + "人"
                                : (t == 3 ? "Lv" + stageTag(stageOf(n.level, n.step)) + (n.tier ? fmt(" ・ %u段", n.tier) : "") : num(n.gold))));
        Block& b = m.nation(o[i], v, fmt("%zu位 ・ ", i + 1) + s.rankText(n) + " ・ " + STRAT_DEF[(int)n.strat].name);
        b.v = (f32)(w(o[i]) / top);
    }
}
void pageCities(Mk& m) {
    Sim& s = m.s;
    m.d.title = "街";
    m.tabs({"人口", "文明", "幸福", "お金"});
    const int t = m.d.req.tab;
    {
        Block& q = m.add(Bk::Search);
        q.text = m.d.req.q;
        q.sub = "街の名前でさがす";
    }
    std::vector<int> o;
    for (int k = 0; k < (int)s.C.size(); k++)
        if (s.C[(size_t)k].alive && (m.d.req.q.empty() || s.C[(size_t)k].name.find(m.d.req.q) != std::string::npos)) o.push_back(k);
    auto w = [&](int k) {
        const City& c = s.C[(size_t)k];
        return t == 0 ? (f64)c.pop : (t == 1 ? c.level * 1e5 + c.step * 1e4 + c.pop * .1 : (t == 2 ? c.joy : c.gold));
    };
    std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return w(a) > w(b); });
    if (o.empty()) m.text("見つかりませんでした", true);
    const f64 top = o.empty() ? 1 : tmax(1e-6, w(o[0]));
    int n = 0;
    for (int k : o) {
        if (n++ >= 120) {
            m.text(fmt("ほかに %d の街があります", (int)o.size() - 120), true);
            break;
        }
        const City& c = s.C[(size_t)k];
        Block& b = m.city(k, t == 1 ? "Lv" + stageTag(stageOf(c.level, c.step)) : (t == 2 ? pct(c.joy / 100) : (t == 3 ? num(c.gold) : "")));
        b.v = (f32)(w(k) / top);
    }
}
void pagePeople(Mk& m) {
    Sim& s = m.s;
    m.d.title = "人びと";
    m.tabs({"名高い", "治める人", "お気に入り", "長生き", "強い", "お金持ち"});
    const int t = m.d.req.tab;
    {
        Block& q = m.add(Bk::Search);
        q.text = m.d.req.q;
        q.sub = "名前でさがす";
    }
    const std::string& find = m.d.req.q;
    std::vector<int> o;
    for (int i = 0; i < (int)s.P.size(); i++) {
        const Person& p = s.P[(size_t)i];
        if (!p.alive()) continue;
        const PersonX& x = s.X[(size_t)i];
        if (!find.empty()) {
            if (o.size() < 60 && s.nameOf(i).find(find) != std::string::npos) o.push_back(i);
            continue;
        }
        if (t == 0 ? x.renown > 0
                   : (t == 1 ? x.title == (u8)Title::Ruler || x.title == (u8)Title::Mayor || x.title == (u8)Title::Heir
                             : (t == 2 ? (p.flags & PF_FAV) != 0 : p.adult())))
            o.push_back(i);
    }
    auto w = [&](int i) {
        const PersonX& x = s.X[(size_t)i];
        const Person& p = s.P[(size_t)i];
        switch (t) {
            case 1:
                return (f64)(x.title == (u8)Title::Ruler ? 1e6 : (x.title == (u8)Title::Heir ? 5e5 : 0))
                    + (p.city >= 0 ? s.C[(size_t)p.city].pop : 0);
            case 3: return (f64)s.ageM(p);
            case 4: return (f64)s.attackOf(i) + s.armorOf(i) + p.hpMax * .2;
            case 5: return (f64)x.money;
            default: return (f64)x.renown;
        }
    };
    std::vector<std::pair<f64, int>> v;
    v.reserve(o.size());
    for (int i : o) v.push_back({w(i), i});
    const size_t k = tmin<size_t>(60, v.size());
    std::partial_sort(
        v.begin(), v.begin() + (long)k, v.end(), [](auto& a, auto& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
    if (v.empty())
        m.text(
            t == 2 && find.empty() ? "お気に入りの人は、まだいません。住民を押して「お気に入り」を選ぶと、ここに並びます。" : "見つかりませんでした",
            true);
    for (size_t q = 0; q < k; q++) {
        const int i = v[q].second;
        const PersonX& x = s.X[(size_t)i];
        m.person(i,
            t == 3 ? fmt("%d才", (int)s.ageY(s.P[(size_t)i]))
                   : (t == 4 ? fmt("%.0f", v[q].first) : (t == 5 ? num(x.money) : (x.renown ? "名声 " + num(x.renown) : ""))));
    }
}

// ------------------------------------------------------------ 歴史
void pageLog(Mk& m) {
    Sim& s = m.s;
    m.d.title = "年表";
    m.tabs({"大きな出来事", "国と街", "戦争", "外交", "人", "建物", "災い", "物語", "暮らし"});
    const int t = m.d.req.tab, skip = tmax(0, m.d.req.a);
    int n = 0, year = -1;
    bool more = false;
    for (size_t k = s.log.rec.size(); k-- > 0;) {
        const LogRec& r = s.log.rec[k];
        if (t == 0 ? r.big < 3 : logClass(r.kind) != t - 1) continue;
        if (n++ < skip) continue;
        if (n > skip + 80) {
            more = true;
            break;
        }
        if (r.month / YM != year) {
            year = r.month / YM;
            m.title("calendar", fmt("%d年", year));
        }
        m.event(r, false);
    }
    if (!n) m.text("まだ、書かれたことはありません", true);
    if (skip || more) {
        Block& b = m.add(Bk::Buttons);
        if (skip) {
            UAct a = toPage(ui::PG_LOG, tmax(0, skip - 80));
            a.x = (f32)t;
            b.chips.push_back(Mk::chip("", "新しい方へ", 0, a));
        }
        if (more) {
            UAct a = toPage(ui::PG_LOG, skip + 80);
            a.x = (f32)t;
            b.chips.push_back(Mk::chip("", "もっと昔へ", 0, a));
        }
    }
}
void pageEvent(Mk& m) {
    Sim& s = m.s;
    const LogRec* r = s.log.get((u32)m.d.req.a);
    if (!r) {
        m.gone("この記録は、長い時の中でまとめられました");
        return;
    }
    m.d.title = fmt("%d年の出来事", r->month / YM);
    Block& h = m.add(Bk::Head);
    h.icon = LK_ICON[r->kind < LKS ? r->kind : 0];
    h.text = s.log.text(*r);
    h.sub = ym(r->month);
    static const char* const BIG[6] = {"", "小さな出来事", "街の話題", "国の大事", "世界の大事", "時代が変わる"};
    h.chips.push_back(Mk::chip("star", BIG[clamp<int>(r->big, 1, 5)], C_GOLD));
    if (r->x >= 0) {
        m.d.hasAt = true;
        m.d.at = {(f32)r->x + .5f, (f32)r->y + .5f};
        Block& b = m.add(Bk::Buttons);
        b.chips.push_back(Mk::chip("eye", "その場所を見る", 0, toLook(m.d.at)));
    }
    bool any = false;
    for (i32 k : {r->na, r->nb, r->city, r->pa, r->pb})
        if (k > 0 && k < (i32)s.log.names.size()) {
            const NameRec& q = s.log.names[(size_t)k];
            if (q.kind == Nk::Other || q.s.empty()) continue;
            if (!any) m.title("people", "関わった相手");
            any = true;
            const UAct a = m.linkOf(k);
            const int live = q.kind == Nk::Nation ? m.nationByUid(q.uid) : -1;
            m.row(q.kind == Nk::Nation ? (live >= 0 ? flagOf(s.N[(size_t)live]) : std::string("flag"))
                                       : std::string(q.kind == Nk::City ? "house_4" : "people"),
                q.s, a.go == Go::None ? (q.kind == Nk::Person ? "" : "今はもうない") : "", a, q.kind == Nk::Nation ? q.col : 0);
        }
    const LogRec* c = r->cause ? s.log.get(r->cause) : nullptr;
    if (c) {
        m.title("undo", "きっかけになった出来事");
        for (int k = 0; k < 8 && c; k++) {
            m.event(*c);
            c = c->cause && c->cause < c->id ? s.log.get(c->cause) : nullptr;
        }
    }
    int n = 0;
    for (const LogRec& q : s.log.rec)
        if (q.cause == r->id) {
            if (!n++) m.title("clock", "ここから始まったこと");
            if (n > 12) break;
            m.event(q);
        }
}
void pageNews(Mk& m) {  // 年 1 回の新聞。時代で名前が変わる
    Sim& s = m.s;
    const int y = clamp(m.d.req.a, 0, (int)s.year()), lv = s.topLevel;
    const char* const nm = lv <= 4 ? "語り部の巻物" : (lv == 5 ? "かわら版" : (lv <= 7 ? "世界新聞" : (lv <= 10 ? "世界ニュース" : "空の映像")));
    m.d.title = nm;
    Block& h = m.add(Bk::Head);
    h.icon = lv >= 8 ? "film" : "news";
    h.text = fmt("%s  %d年の号", nm, y);
    const Stat1* a = nullptr;
    const Stat1* b = nullptr;
    for (const Stat1& q : s.hist) {
        if (q.year == y) a = &q;
        if (q.year == y - 1) b = &q;
    }
    h.sub = a ? fmt("人口 %s人%s ・ %d の国 ・ %d の街", num(a->pop).c_str(),
                    b ? fmt(" (%s%s)", a->pop >= b->pop ? "+" : "", num(a->pop - b->pop).c_str()).c_str() : "", a->nations, a->cities)
              : "まだ年の途中です";
    const auto v = s.log.news(y, 8);
    if (v.empty()) m.text("おだやかな 1 年でした。大きな出来事はありません。");
    bool first = true;
    for (const LogRec* r : v) {
        if (first) {
            Block& q = m.add(Bk::Quote);
            q.text = s.log.text(*r);
            q.sub = "今年いちばんの出来事";
            q.icon = LK_ICON[r->kind < LKS ? r->kind : 0];
            q.act = toPage(ui::PG_EVENT, (i32)r->id);
            first = false;
        } else
            m.event(*r);
        if (const LogRec* c = r->cause ? s.log.get(r->cause) : nullptr) m.text("きっかけ: " + s.log.text(*c), true);
    }
    {
        Block& q = m.add(Bk::Buttons);
        if (y > 0) q.chips.push_back(Mk::chip("", fmt("%d年へ", y - 1), 0, toPage(ui::PG_NEWS, y - 1)));
        if (y < (int)s.year()) q.chips.push_back(Mk::chip("", fmt("%d年へ", y + 1), 0, toPage(ui::PG_NEWS, y + 1)));
        q.chips.push_back(Mk::chip("book", "年表", 0, toPage(ui::PG_LOG)));
    }
}
void pageStats(Mk& m) {
    Sim& s = m.s;
    m.d.title = "グラフ";
    m.tabs({"人口", "国くらべ", "いのち", "年れい", "暮らし"});
    const int t = m.d.req.tab;
    if (s.hist.size() < 2 && t < 3) {
        m.text("1 年たつと、最初のグラフができます。", true);
        return;
    }
    auto graph = [&](const char* icon, const char* title) -> Block& {
        Block& b = m.add(Bk::Graph);
        b.icon = icon;
        b.text = title;
        b.v = (f32)s.hist.front().year;
        b.w = (f32)s.hist.back().year;
        return b;
    };
    auto line = [&](Block& b, const char* n, u32 c, auto f) {
        Line l;
        l.name = n;
        l.col = c;
        l.v.reserve(s.hist.size());
        for (const Stat1& q : s.hist) l.v.push_back((f32)f(q));
        b.lines.push_back(std::move(l));
    };
    if (t == 0) {
        {
            Block& b = graph("people", "世界の人口");
            line(b, "人口", S_BLUE, [](const Stat1& q) { return q.pop; });
        }
        {
            Block& b = graph("house_4", "街と国の数");
            line(b, "街", S_AMBER, [](const Stat1& q) { return q.cities; });
            line(b, "国", S_LILAC, [](const Stat1& q) { return q.nations; });
        }
        {
            Block& b = graph("levelup", "いちばん進んだ文明");
            line(b, "Lv", S_LILAC, [](const Stat1& q) { return q.level; });
        }
        {
            Block& b = graph("house_6", "家と建物");
            line(b, "建物", S_LEAF, [](const Stat1& q) { return q.houses; });
        }
    } else if (t == 1) {
        std::vector<int> o;
        for (int k = 0; k < (int)s.N.size(); k++)
            if (s.N[(size_t)k].alive) o.push_back(k);
        std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return s.N[(size_t)a].pop > s.N[(size_t)b].pop; });
        if (o.size() > 8) o.resize(8);
        size_t len = 0;
        for (int k : o) len = tmax(len, s.N[(size_t)k].hist.size());
        Block& b = m.add(Bk::Graph);
        b.icon = "flag";
        b.text = "大きな国の人口";
        b.v = (f32)(s.year() - (i64)len + 1);
        b.w = (f32)s.year();
        for (int k : o) {
            const Nation& n = s.N[(size_t)k];
            Line l;
            l.name = n.name;
            l.col = n.col0;
            l.v.assign(len - n.hist.size(), 0);
            l.v.insert(l.v.end(), n.hist.begin(), n.hist.end());
            b.lines.push_back(std::move(l));
        }
        f64 sum = 0;
        for (const Nation& n : s.N)
            if (n.alive) sum += n.pop;
        m.title("trophy", "世界の人口に占める割合");
        for (int k : o) {
            const Nation& n = s.N[(size_t)k];
            Block& q = m.nation(k, pct((f32)(n.pop / tmax(1., sum))));
            q.v = (f32)(n.pop / tmax(1., sum));
        }
    } else if (t == 2) {
        {
            Block& b = graph("fertility", "生まれた人と旅立った人");
            line(b, "生まれた", S_LEAF, [](const Stat1& q) { return q.births; });
            line(b, "旅立った", S_LILAC, [](const Stat1& q) { return q.deaths; });
        }
        {
            Block& b = graph("war", "続いている戦争");
            line(b, "戦争", S_ROSE, [](const Stat1& q) { return q.wars; });
        }
        {
            Block& b = graph("beast_1", "動物と魔物");
            line(b, "数", S_AMBER, [](const Stat1& q) { return q.beasts; });
        }
        int ca[CAUSES] = {}, all = 0;
        const i32 from = s.month() - YM * 10;
        for (const Grave& g : s.log.graves)
            if (g.born + g.life >= from) {
                ca[g.bits >> 4 & 15]++;
                all++;
            }
        if (all) {
            m.title("star", "この 10 年の、旅立ちの理由");
            std::vector<int> o;
            for (int k = 0; k < CAUSES; k++)
                if (ca[k]) o.push_back(k);
            std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return ca[a] > ca[b]; });
            for (int k : o) m.bar("", CAUSE_NAME[k], num(ca[k]) + "人", (f32)ca[k] / (f32)ca[o[0]], C_DIM);
        }
    } else if (t == 3) {
        int n[2][12] = {}, top = 1;
        f64 sum = 0;
        int cnt = 0;
        for (const Person& p : s.P)
            if (p.alive()) {
                const int a = clamp((int)s.ageY(p) / 10, 0, 11);
                top = tmax(top, ++n[p.sex & 1][a]);
                sum += s.ageY(p);
                cnt++;
            }
        m.row("clock", "平均の年れい", cnt ? fmt("%.1f才", sum / cnt) : "-");
        m.text("左が女性、右が男性です。", true);
        Block& b = m.add(Bk::Graph);
        b.icon = "people";
        b.text = "年れいと人数";
        b.sub = "pyramid";
        b.v = 0;
        b.w = (f32)top;
        Line f, g;
        f.name = "女性";
        f.col = S_ROSE;
        g.name = "男性";
        g.col = S_BLUE;
        for (int a = 0; a < 12; a++) {
            f.v.push_back((f32)n[0][a]);
            g.v.push_back((f32)n[1][a]);
        }
        b.lines = {f, g};
        int rc[art::RACES] = {};
        for (const Person& p : s.P)
            if (p.alive()) rc[p.race]++;
        m.title("people_all", "種族");
        for (int r = 0; r < RACE_N; r++)
            if (rc[r]) m.bar(fmt("race_%d", r), raceDef(r).name, fmt("%s人", num(rc[r]).c_str()), (f32)rc[r] / (f32)tmax(1, cnt), raceDef(r).col);
    } else {
        int jb[JOBS] = {};
        f64 joy = 0, gold = 0, pop = 0;
        for (const City& c : s.C)
            if (c.alive) {
                for (int j = 1; j < JOBS; j++) jb[j] += c.jobs[j];
                joy += c.joy * c.pop;
                pop += c.pop;
            }
        for (size_t i = 0; i < s.P.size(); i++)
            if (s.P[i].alive()) gold += s.X[i].money;
        m.bar("smile", "幸福", pct((f32)(joy / tmax(1., pop) / 100)), (f32)(joy / tmax(1., pop) / 100), C_GOOD);
        m.row("coin", "1 人あたりのお金", num(gold / tmax(1., pop)));
        m.title("people", "仕事");
        std::vector<int> o;
        for (int j = 1; j < JOBS; j++)
            if (jb[j]) o.push_back(j);
        std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return jb[a] > jb[b]; });
        for (int j : o) m.bar(JOB_DEF[j].icon, JOB_DEF[j].name, num(jb[j]) + "人", (f32)jb[j] / (f32)jb[o[0]], C_INFO);
        std::map<std::pair<int, u32>, int> fam;
        for (size_t i = 0; i < s.P.size(); i++)
            if (s.P[i].alive()) fam[{s.P[i].race, s.X[i].fam}]++;
        std::vector<std::pair<int, std::pair<int, u32>>> f;
        for (auto& [k, v] : fam) f.push_back({v, k});
        std::stable_sort(f.begin(), f.end(), [](auto& a, auto& b) { return a.first > b.first; });
        m.title("family", "大きな家");
        for (size_t k = 0; k < tmin<size_t>(8, f.size()); k++)
            m.row(fmt("race_%d", f[k].second.first), familyName(f[k].second.first, f[k].second.second) + "家", num(f[k].first) + "人");
    }
}

// ------------------------------------------------------------ くわだて・戦争・文化・信仰
void pagePlots(Mk& m) {
    Sim& s = m.s;
    m.d.title = "くわだて";
    int n = 0;
    for (const Plot& q : s.plots)
        if (q.alive) {
            const PlotDef& d = plotDef(q.kind);
            Block& b = m.item(d.secret ? "eye" : "idea", d.name, (q.nation >= 0 ? s.N[(size_t)q.nation].name + " ・ " : "") + s.plotText(q),
                fmt("%d%%", (int)q.prog), toPage(ui::PG_PLOT, (i32)q.uid), q.prog / 100.f, d.secret ? C_VIO : C_GOLD);
            (void)b;
            n++;
        }
    if (!n) m.text("いまは、だれも大きなくわだてをしていません。住民のページの「ひらめき」から、始めるきっかけを送れます。", true);
    m.title("book", "これまでの結果");
    m.events(
        [](const LogRec& r) { return r.kind == LK_PLOT || r.kind == LK_PLOT_FAIL || r.kind == LK_PLOT_FOUND; }, 40, "まだ、決着したものはありません");
}
void pagePlot(Mk& m) {
    Sim& s = m.s;
    const Plot* q = nullptr;
    for (const Plot& k : s.plots)
        if (k.alive && k.uid == (u32)m.d.req.a) q = &k;
    if (!q) {
        m.gone("このくわだては、もう決着しました");
        return;
    }
    const PlotDef& d = plotDef(q->kind);
    m.d.title = d.name;
    Block& h = m.add(Bk::Head);
    h.icon = d.secret ? "eye" : "idea";
    h.col = q->nation >= 0 ? s.N[(size_t)q->nation].col0 : 0;
    h.text = d.name;
    h.sub = fmt("%s ・ %d年から", PLOT_CLASS[clamp<int>(d.cls, 0, 9)], q->start / YM);
    if (d.secret) h.chips.push_back(Mk::chip("eye", "ひみつ", C_VIO));
    if (q->god) h.chips.push_back(Mk::chip("magic", "神のひらめき", C_GOLD));
    {
        Block& b = m.add(Bk::Quote);
        b.text = s.plotText(*q);
        b.sub = std::string("理由: ") + PLOT_WHY[tmin<int>(q->why, PWS - 1)];
    }
    m.bar("idea", "準備", fmt("%d%%", (int)q->prog), q->prog / 100, C_GOLD);
    if (d.secret) m.bar("eye", "気づかれそうな度合い", fmt("%d%%", (int)q->leak), q->leak / 100, q->leak > 50 ? C_BAD : C_WARN);
    m.row("star", "うまくいくと", d.win);
    if (q->nation >= 0) m.nation(q->nation, "", "この国で");
    {
        Block& b = m.add(Bk::Buttons);
        b.chips.push_back(Mk::chip("bless", "後押しする", 0, toCmd(OP_PLOT, (i32)q->uid, 1)));
        b.chips.push_back(Mk::chip("news", "うわさを流す", 0, toCmd(OP_PLOT, (i32)q->uid, 2)));
        b.chips.push_back(Mk::chip("stop", "やめさせる", C_BAD, toCmd(OP_PLOT, (i32)q->uid, 3)));
    }
    m.text("何もしなければ、そっと見守ります。", true);
    m.title("people", fmt("仲間 %d人", (int)q->who.size()));
    int k = 0;
    for (u32 u : q->who)
        if (const int i = s.byUid(u); i >= 0 && k++ < 40) m.person(i, u == q->lead.uid ? "まとめ役" : "");
}
void pageWars(Mk& m) {
    Sim& s = m.s;
    m.d.title = "戦争";
    int n = 0;
    for (const War& w : s.wars) {
        if (!w.alive) continue;
        n++;
        m.title("war", w.name.empty() ? "戦争" : w.name, fmt("%d年目", (s.month() - w.start) / YM + 1));
        m.text(std::string("始まりの理由: ") + WAR_CAUSE[clamp(w.cause, 0, 8)], true);
        const f32 k = clamp(.5f + w.score / 200.f, .04f, .96f);
        m.bar("sword", "攻めた側の勢い", k > .58f ? "優勢" : (k < .42f ? "劣勢" : "互角"), k, C_BAD);
        for (i32 a : w.a)
            if (s.N[(size_t)a].alive) m.nation(a, fmt("失った兵 %d", w.deadA), "攻めた側");
        for (i32 a : w.b)
            if (s.N[(size_t)a].alive) m.nation(a, fmt("失った兵 %d", w.deadB), "守る側");
        if (w.goal >= 0 && w.goal < (i32)s.C.size() && s.C[(size_t)w.goal].alive)
            m.row("flag", "ねらっている街", s.C[(size_t)w.goal].name, toPage(ui::PG_CITY, w.goal, (i32)s.C[(size_t)w.goal].uid));
    }
    if (!n) m.text("いま、世界に戦争はありません。", false, "peace", C_GOOD);
    m.title("book", "過去の戦争");
    m.events([](const LogRec& r) { return r.kind == LK_WAR || r.kind == LK_PEACE || r.kind == LK_CAPTURE; }, 40, "まだ、戦争はありません");
}
static const char* const CULT_ICON[CULTS] = {"food", "vehicle_1", "beast_6", "sword", "build_hand", "book", "music", "trade"};
static const char* const FAITH_ICON[FAITHS] = {"sun", "terrain_hill", "flood", "lightning", "family", "tech"};
void pageCults(Mk& m) {
    Sim& s = m.s;
    m.d.title = "文化";
    std::vector<int> o;
    for (int k = 0; k < (int)s.cultures.size(); k++)
        if (s.cultures[(size_t)k].alive) o.push_back(k);
    std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return s.cultures[(size_t)a].count > s.cultures[(size_t)b].count; });
    if (o.empty()) m.text("まだ、文化は育っていません", true);
    for (int k : o) {
        const Culture& c = s.cultures[(size_t)k];
        const CultDef& d = CULT_DEF[c.kind % CULTS];
        Block& b = m.item(CULT_ICON[c.kind % CULTS], c.name, std::string(d.name) + "の文化 ・ " + d.note, num(c.count) + "人", {},
            (f32)c.count / (f32)tmax(1, s.pop), c.col);
        b.w = 9;
    }
    m.title("culture", "8 つの文化");
    for (int k = 0; k < CULTS; k++)
        m.item(CULT_ICON[k], CULT_DEF[k].name, CULT_DEF[k].note, fmt("%s +%d%%", FX_NAME[CULT_DEF[k].fx], (int)(CULT_DEF[k].v * 100 + .5f)));
}
void pageFaiths(Mk& m) {
    Sim& s = m.s;
    m.d.title = "信仰";
    std::vector<int> o;
    for (int k = 0; k < (int)s.religions.size(); k++)
        if (s.religions[(size_t)k].alive) o.push_back(k);
    std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return s.religions[(size_t)a].count > s.religions[(size_t)b].count; });
    if (o.empty()) m.text("まだ、信仰は生まれていません。神の力を見た人びとの間から、いつか教えが生まれます。", true);
    for (int k : o) {
        const Religion& c = s.religions[(size_t)k];
        const CultDef& d = FAITH_DEF[c.kind % FAITHS];
        const bool holy = c.holy >= 0 && c.holy < (i32)s.C.size() && s.C[(size_t)c.holy].alive;
        m.item(FAITH_ICON[c.kind % FAITHS], c.name,
            std::string(d.name) + "の教え ・ " + d.note + (holy ? " ・ 聖地 " + s.C[(size_t)c.holy].name : ""), num(c.count) + "人",
            holy ? toPage(ui::PG_CITY, c.holy, (i32)s.C[(size_t)c.holy].uid) : UAct{}, (f32)c.count / (f32)tmax(1, s.pop), c.col);
    }
    m.title("magic", "神の行いは、こう受けとめられている");
    f32 top = .01f;
    for (f32 v : s.divine) top = tmax(top, v);
    for (int k = 0; k < FAITHS; k++) m.bar(FAITH_ICON[k], FAITH_DEF[k].name, "", s.divine[k] / top, C_VIO);
    m.text("これから生まれる信仰は、神がしてきたことで変わります。", true);
}

// ------------------------------------------------------------ 遺跡・星の街・世界遺産・生き物
void pageRuins(Mk& m) {
    Sim& s = m.s;
    m.d.title = "遺跡";
    int n = 0;
    for (size_t k = s.ruins.size(); k-- > 0;) {
        const Ruin& r = s.ruins[k];
        if (!r.alive) continue;
        n++;
        m.item("stone", s.log.nameOf(r.city) + "の遺跡", fmt("%s ・ Lv%d ・ %s", s.log.nameOf(r.nation).c_str(), r.level, ym(r.born).c_str()),
            r.dug ? "調べ終わった" : (r.prog ? fmt("発掘 %d%%", r.prog) : "眠っている"), toLook({(f32)r.x + .5f, (f32)r.y + .5f}),
            r.dug ? 1.f : (f32)r.prog / 100.f, C_GOLD);
        if (n >= 100) break;
    }
    if (!n) m.text("まだ、遺跡はありません。滅んだ街は、5 年たつと遺跡になります。", true);
    m.title("book", "発掘の記録");
    m.events([](const LogRec& r) { return r.kind == LK_DIG || r.kind == LK_RUIN; }, 20, "まだ、だれも掘っていません");
}
void pageColonies(Mk& m) {
    Sim& s = m.s;
    m.d.title = "星の街";
    static const char* const KIND[6] = {"月の街", "小惑星の街", "赤い星の街", "氷の星の街", "浮かぶ宇宙の街", "遠い星の街"};
    int n = 0;
    for (const Colony& c : s.colonies)
        if (c.alive) {
            n++;
            Block& b = m.item("aliens", c.name,
                fmt("%s ・ Lv%d ・ %d年に始まる ・ ", KIND[c.kind % 6], c.level, c.born / YM)
                    + (c.nation >= 0 && s.N[(size_t)c.nation].alive ? s.N[(size_t)c.nation].name : "独立した街"),
                num(c.pop) + "人",
                c.nation >= 0 && s.N[(size_t)c.nation].alive ? toPage(ui::PG_NATION, c.nation, (i32)s.N[(size_t)c.nation].uid) : UAct{}, c.tie,
                C_INFO);
            (void)b;
        }
    if (!n) m.text("まだ、星の街はありません。天空の時代 (Lv12) をこえた国が、宇宙への道を選ぶと生まれます。", true);
    m.title("vehicle_24", "宇宙の記録");
    m.events(
        [](const LogRec& r) {
            return r.kind == LK_ROCKET || r.kind == LK_COLONY || r.kind == LK_VISIT || r.kind == LK_WARP || r.kind == LK_SLIP || r.kind == LK_RETURN;
        },
        30, "まだ、だれも空のかなたへは行っていません");
}
void pageWonders(Mk& m) {
    Sim& s = m.s;
    m.d.title = "世界遺産";
    for (int k = 0; k < art::WONDERS; k++) {
        int at = -1;
        for (size_t b = 0; b < s.B.size() && at < 0; b++)
            if (s.B[b].type == BT_WONDER && s.B[b].kind == k) at = (int)b;
        const WonderDef& d = WONDER_DEF[k];
        Block& b = m.add(Bk::Item);
        b.look = sprLook(art::sprWonder((art::Wonder)k));
        b.look.gray = at < 0;
        b.text = d.name;
        b.sub = d.note;
        if (at >= 0) {
            const Building& q = s.B[(size_t)at];
            b.val = q.city >= 0 ? s.C[(size_t)q.city].name : "";
            b.act = toPage(ui::PG_HOUSE, at, (i32)q.uid);
            if (!q.done) b.v = (f32)q.prog / (f32)tmax<int>(1, q.need);
            b.col = C_GOLD;
        } else
            b.val = fmt("Lv%d から", d.minLv);
    }
    m.title("book", "記録");
    m.events(
        [](const LogRec& r) {
            return r.kind == LK_WONDER || r.kind == LK_WONDER_START || r.kind == LK_WONDER_LOST || r.kind == LK_CORE || r.kind == LK_CORE_START;
        },
        30, "まだ、建てられていません");
}
void pageWild(Mk& m) {
    Sim& s = m.s;
    m.d.title = "生き物";
    m.tabs({"動物", "魔物", "巨大ボス"});
    const int t = m.d.req.tab;
    int n[art::BEASTS] = {};
    u32 near[art::BEASTS] = {};
    for (const Animal& a : s.A)
        if (a.alive()) {
            n[a.kind]++;
            near[a.kind] = a.uid;
        }
    std::vector<int> o;
    for (int k = 0; k < art::BEASTS; k++) {
        const int g = beastDef(k).flags & BF_BOSS ? 2 : (beastDef(k).flags & BF_MONSTER ? 1 : 0);
        if (g == t) o.push_back(k);
    }
    std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return n[a] > n[b]; });
    for (int k : o) {
        const BeastDef& d = beastDef(k);
        Block& b = m.add(Bk::Item);
        b.icon = fmt("beast_%d", k);
        b.look.gray = !n[k];
        b.text = d.name;
        b.sub = d.note;
        b.val = n[k] ? num(n[k]) + "体" : "いない";
        if (n[k]) b.act = toPage(ui::PG_BEAST, (i32)near[k]);
    }
}

// ------------------------------------------------------------ 文明の段階と、終わらない道
void pageLevels(Mk& m) {
    Sim& s = m.s;
    m.d.title = "文明の段階";
    m.text(
        "文明レベルは街ごとに持ち、街の中と国の中で少しずつ広まります。Lv8 で高層マンションが並び、Lv9 で限界突破します。Lv12 の先は「終わらない道」へ続きます。",
        true);
    int n[STAGES + 1] = {};
    for (const City& c : s.C)
        if (c.alive) n[stageOf(c.level, c.step)]++;
    for (int lv = 1; lv <= MAX_LEVEL; lv++) {
        int c = 0;
        for (int k = 0; k < stepsOf(lv); k++) c += n[STAGE0[lv] + k];
        m.title(fmt("house_%d", lv), fmt("Lv%d  %s", lv, LEVEL_NAME[lv]), c ? fmt("%d の街", c) : "");
        m.text(fmt("%d 階まで建てられる ・ 材料の強さ %d", FLOOR_MAX[lv], HARD[lv]), true);
        for (int k = 0; k < stepsOf(lv); k++) {
            const int st = STAGE0[lv] + k;
            const StageDef& d = STAGE_DEF[st];
            m.row("", fmt("%s  %s", stageTag(st).c_str(), d.name),
                fmt("%d階 ・ %s人%s", d.floors, num(d.cap).c_str(), n[st] ? fmt(" ・ いま %d の街", n[st]).c_str() : ""), {}, n[st] ? C_GOLD : 0);
        }
    }
    m.title("road", "Lv12 の先", "", toPage(ui::PG_ROADS));
    m.text(
        "考える都市核・星へ届く都市核・時をこえる都市核・枝わかれの都市核は、オートマと人工の知恵が開発を進めます。その後は 6 つの道に分かれ、5 段ごとに枝が増えていきます。終わりはありません。");
}
void pageRoads(Mk& m) {
    Sim& s = m.s;
    m.d.title = "終わらない道";
    std::vector<int> o;
    for (int k = 0; k < (int)s.N.size(); k++)
        if (s.N[(size_t)k].alive && s.N[(size_t)k].road) o.push_back(k);
    std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return s.N[(size_t)a].tier > s.N[(size_t)b].tier; });
    m.text("天空の時代をこえた国は、6 つの道から 1 つを選び、段を上がり続けます。5 段ごとに枝が分かれ、国ごとにちがう未来になります。", true);
    if (o.empty()) m.text("まだ、この道に入った国はありません。", true, "road");
    for (int k : o) {
        const Nation& n = s.N[(size_t)k];
        std::string w;
        for (size_t q = n.ways.size() > 3 ? n.ways.size() - 3 : 0; q < n.ways.size(); q++) w += (w.empty() ? "" : " → ") + wayDef(n.ways[q]).name;
        Block& b = m.nation(k, fmt("%u 段", n.tier), roadDef(n.road).name + (w.empty() ? "" : " ・ " + w));
        b.v = n.study;
    }
    for (int r = 1; r <= ROADS; r++) {
        const RoadDef& d = roadDef(r);
        m.title("road", d.name);
        m.text(d.note, true);
        Block& b = m.add(Bk::Chips);
        for (int w = 1; w <= WAYS; w++)
            if (wayDef(w).road == r) {
                bool on = false;
                for (int k : o)
                    for (u8 q : s.N[(size_t)k].ways) on |= q == w;
                Chip c = Mk::chip("", wayDef(w).name, 0, {}, on);
                c.sub = wayDef(w).note;
                b.chips.push_back(std::move(c));
            }
    }
    m.title("book", "道の記録");
    m.events([](const LogRec& r) { return r.kind >= LK_ROAD && r.kind <= LK_RETURN; }, 40, "まだ、記録はありません");
}

// ------------------------------------------------------------ ルール。b: 0 世界 1 種族 2 国, c: 種族か国の番号
void pageRules(Mk& m) {
    Sim& s = m.s;
    int sc = clamp(m.d.req.b, 0, 2), id = m.d.req.c;
    if (sc == 1 && (id < 0 || id >= RACE_N)) id = 0;
    if (sc == 2 && (id < 0 || id >= (int)s.N.size() || !s.N[(size_t)id].alive)) {
        sc = 0;
        id = 0;
    }
    m.d.title = sc == 0 ? "世界のルール" : (sc == 1 ? std::string(raceDef(id).name) + "のルール" : s.N[(size_t)id].name + "のルール");
    auto scope = [&](int k, int i) {
        UAct a = toPage(ui::PG_RULES, 0, k, i);
        a.x = (f32)m.d.req.tab;
        return a;
    };
    {
        Block& b = m.add(Bk::Choice);
        b.text = "かける範囲";
        b.sub = "国、種族、世界の順に、せまい範囲を優先します";
        b.chips.push_back(Mk::chip("world", "世界", 0, scope(0, 0), sc == 0));
        b.chips.push_back(Mk::chip("people_all", "種族ごと", 0, scope(1, 0), sc == 1));
        int first = -1;
        for (int k = 0; k < (int)s.N.size() && first < 0; k++)
            if (s.N[(size_t)k].alive) first = k;
        if (first >= 0) b.chips.push_back(Mk::chip("flag", "国ごと", 0, scope(2, sc == 2 ? id : first), sc == 2));
    }
    if (sc == 1) {
        Block& b = m.add(Bk::Chips);
        for (int r = 0; r < RACE_N; r++) b.chips.push_back(Mk::chip(fmt("race_%d", r), raceDef(r).name, 0, scope(1, r), r == id));
    }
    if (sc == 2) {
        Block& b = m.add(Bk::Chips);
        for (int k = 0; k < (int)s.N.size(); k++)
            if (s.N[(size_t)k].alive) b.chips.push_back(Mk::chip("flag", s.N[(size_t)k].name, s.N[(size_t)k].col0, scope(2, k), k == id));
    }
    if (sc == 0)
        m.tabs({"セット", "命と成長", "街と暮らし", "忠誠と政治", "戦争と軍隊", "外交とお金", "信仰と知恵", "自然", "魔物と神", "神の手",
            "暮らしの土台", "物をこわす"});
    else
        m.tabs({"命と成長", "街と暮らし", "忠誠と政治", "戦争と軍隊"});
    const int cls = sc == 0 ? m.d.req.tab : tmin(m.d.req.tab, 3) + 1;
    if (cls == 0) {
        m.text("選ぶと、全部のルールをまとめて変えます。後から 1 つずつ直せます。", true);
        for (int k = 0; k < 8; k++) {
            bool on = true;
            for (int r = 1; r < RULES; r++) {
                int v = ruleDef(r).def;
                for (auto& [a, b] : RULE_PACK[k].set)
                    if (a == r) v = b;
                on &= !ruleDef(r).on || s.ruleW[r] == v;
            }
            m.item(on ? "star" : "laws", RULE_PACK[k].name, RULE_PACK[k].note, on ? "いまの設定" : "", toCmd(OP_PACK, k), -1, on ? C_GOLD : 0);
        }
        return;
    }
    // 組み合わせると起きること
    auto rv = [&](int r) { return sc == 0 ? s.rule(r) : (sc == 1 ? s.rule(r, -1, id) : s.rule(r, id)); };
    auto warn = [&](const char* t) { m.text(t, false, "eye", C_WARN); };
    if (cls == 1 && rv(RU_BIRTH) == 1 && rv(RU_AGING) != 2)
        warn("子どもが生まれず寿命はあるので、人は減り続け、最後はだれもいなくなります。世界は続きます。");
    if (cls == 1 && rv(RU_BIRTH) != 1 && rv(RU_AGING) == 2 && rv(RU_HUNGER) == 2)
        warn("人が増え続けます。街は家の定員、世界は人口の上限で、生まれる数を止めます。");
    if (cls == 4 && rv(RU_ARMY) == 2 && rv(RU_FIGHTER) == 0) warn("兵士がいないので、新しい戦争は始まりません。");
    if ((cls == 3 || cls == 4) && rv(RU_WAR) == 2 && rv(RU_REBEL) != 2) warn("国どうしは戦いませんが、国の中の反乱は起きます。");
    if (cls == 7 && s.rule(RU_SEASON) == 4 && s.rule(RU_HUNGER) != 2) warn("ずっと冬なので作物が育ちません。漁と狩り、たくわえで生きのびます。");
    for (int r = 1; r < RULES; r++) {
        const RuleDef& d = ruleDef(r);
        if (d.cls != cls || !d.on || (sc && r > RULE_LOCAL)) continue;
        const int raw = sc == 0 ? s.ruleW[r] : (sc == 1 ? s.ruleR[id][r] : s.N[(size_t)id].rule[r]);
        Block& b = m.add(Bk::Choice);
        b.text = d.name;
        b.sub = d.note;
        b.icon = d.star ? "star" : "";
        if (sc)
            b.chips.push_back(
                Mk::chip("", "世界と同じ", 0, toCmd(OP_RULE, r, RULE_UNSET, sc == 2 ? id : -1, sc == 1 ? (f32)id : -1.f), raw == RULE_UNSET));
        for (int k = 0; k < (int)d.opt.size(); k++)
            b.chips.push_back(
                Mk::chip("", d.opt[(size_t)k], k == d.def ? C_GOLD : 0, toCmd(OP_RULE, r, k, sc == 2 ? id : -1, sc == 1 ? (f32)id : -1.f), raw == k));
    }
    m.text("金色のふちは、最初の設定です。変えた年は歴史に残ります。", true);
}

// ------------------------------------------------------------ 入口
ui::Doc makeDoc(Sim& s, const PageReq& q) {
    Doc d;
    d.req = q;
    d.tick = s.tick;
    Mk m{s, d};
    switch (q.kind) {
        case ui::PG_MAN: pageMan(m); break;
        case ui::PG_BEAST: pageBeast(m); break;
        case ui::PG_CITY: pageCity(m); break;
        case ui::PG_NATION: pageNation(m); break;
        case ui::PG_HOUSE: pageHouse(m); break;
        case ui::PG_TILE:
            if (q.c == 1 && s.w.in(q.a, q.b)) {
                const int b = (int)s.w.occ[(size_t)s.w.at(q.a, q.b)] - 1;
                if (b >= 0 && b < (int)s.B.size() && s.B[(size_t)b].type) {
                    d.req = {ui::PG_HOUSE, b, (i32)s.B[(size_t)b].uid, 0, q.tab, {}};
                    pageHouse(m);
                    d.req = q;
                    break;
                }
            }
            pageTile(m);
            break;
        case ui::PG_ARMY: pageArmy(m); break;
        case ui::PG_WORLD: pageWorld(m); break;
        case ui::PG_NATIONS: pageNations(m); break;
        case ui::PG_CITIES: pageCities(m); break;
        case ui::PG_PEOPLE: pagePeople(m); break;
        case ui::PG_LOG: pageLog(m); break;
        case ui::PG_EVENT: pageEvent(m); break;
        case ui::PG_STATS: pageStats(m); break;
        case ui::PG_PLOTS: pagePlots(m); break;
        case ui::PG_PLOT: pagePlot(m); break;
        case ui::PG_WARS: pageWars(m); break;
        case ui::PG_CULTS: pageCults(m); break;
        case ui::PG_FAITHS: pageFaiths(m); break;
        case ui::PG_RUINS: pageRuins(m); break;
        case ui::PG_COLONIES: pageColonies(m); break;
        case ui::PG_FAMILY: pageFamily(m); break;
        case ui::PG_NEWS: pageNews(m); break;
        case ui::PG_RULES: pageRules(m); break;
        case ui::PG_ROADS: pageRoads(m); break;
        case ui::PG_GIFT: pageGift(m); break;
        case ui::PG_LEVELS: pageLevels(m); break;
        case ui::PG_WILD: pageWild(m); break;
        case ui::PG_WONDERS: pageWonders(m); break;
        case ui::PG_IDEA: pageIdea(m); break;
        default: d.ok = false; break;
    }
    return d;
}
}  // namespace gb::app
