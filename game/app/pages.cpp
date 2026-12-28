// 情報ページ: 相手 1 つのページ (住民・動物・街・国・建物・地面・軍・家系図・神の手・くわだてをすすめる)
#include "game/app/pages.h"

#include <algorithm>

#include "game/app/host.h"

namespace gb::app {
using art::Prop;

// ------------------------------------------------------------ 共通
std::string num(f64 v) {
    const bool neg = v < 0;
    v = std::fabs(v);
    if (v >= 1e8) return fmt("%s%.1f億", neg ? "-" : "", v / 1e8);
    if (v >= 1e6) return fmt("%s%.0f万", neg ? "-" : "", v / 1e4);
    if (v >= 1e5) return fmt("%s%.1f万", neg ? "-" : "", v / 1e4);
    std::string s = fmt("%lld", (long long)(v + .5));
    for (int k = (int)s.size() - 3; k > 0; k -= 3) s.insert((size_t)k, ",");
    return neg ? "-" + s : s;
}
std::string ym(i32 m) { return fmt("%d年 %s", m / YM, (const char*[]){"春", "夏", "秋", "冬"}[(m % YM + YM) % YM / 3]); }
const char* const PLOT_CLASS[10] = {"", "玉座をめぐる計画", "国を動かす計画", "影の計画", "お金と仕事の計画", "知恵と文化の計画", "恵みの儀式",
    "災いの儀式", "呼び出しの儀式", "未来の計画"};
static const char* const TRAIT_ICON[11] = {"star", "heart", "eye", "strength", "sword", "tech", "people", "tree_0", "magic", "trophy", "energy"};
static const char* const SEX[2] = {"女性", "男性"};
static const char* const FAC_ICON[SVCS] = {"civic_7", "civic_5", "civic_8", "civic_6", "civic_2", "civic_13"};
static const char* const SVC_NAME[SVCS] = {"楽しみ", "祈り", "医療", "学び", "買い物", "安全"};
static const char* const GROUND_NAME[] = {"草地", "花の草原", "かわいた草地", "クローバーの野", "花畑", "こけの地面", "森の地面", "松葉の地面",
    "紅葉の地面", "花びらの地面", "サバンナ", "密林の地面", "沼地", "凍土", "砂浜", "白い砂浜", "砂漠", "赤い砂漠", "塩の大地", "土", "ぬかるみ",
    "粘土", "赤土", "じゃり", "小石の原", "雪原", "深い雪", "氷", "氷河", "岩場", "山肌", "山頂", "花こう岩", "玄武岩", "石灰岩", "粘板岩",
    "菌糸の地面", "水晶の大地", "お菓子の大地", "熱い大地", "蝕まれた大地", "灰の大地", "溶岩", "黒曜石", "星の大地", "畑", "水田", "土の道",
    "石だたみ", "舗装された道", "れんがの道", "板の道", "アスファルト", "光る道", "海の底", "サンゴの浅瀬"};
static const char* const PROP_NAME[] = {"木の実の茂み", "実った木の実", "低い茂み", "とげの茂み", "赤い花", "黄色い花", "青い花", "白い花", "紫の花",
    "チューリップ", "ひまわり", "ばらの茂み", "草むら", "背の高い草", "シダ", "アシ", "水に浮かぶ葉", "クローバー", "アロエ", "虫をとる草", "光る草",
    "小さなきのこ", "きのこの群れ", "岩", "大岩", "丸い岩", "こけむした岩", "砂岩", "岩の門", "柱の岩", "雪をかぶった岩", "氷の岩", "石のつらら",
    "骨", "切り株", "倒れた木", "こけむした丸太", "流木", "石の鉱脈", "銅の鉱脈", "鉄の鉱脈", "石炭の鉱脈", "金の鉱脈", "宝石の鉱脈",
    "ミスリルの鉱脈", "ウランの鉱脈", "水晶のかけら", "黒曜石のかたまり", "赤いサンゴ", "枝サンゴ", "丸いサンゴ", "海草", "海の岩", "貝がら",
    "間欠泉", "温泉", "鳥の巣", "ハチの巣", "あり塚", "小さな火山", "ころがり草", "あめの岩", "火の穴", "蝕みのさや", "がれき", "がれき", "がれき",
    "大きながれき", "墓", "たき火", "木箱", "たる", "わらの束", "かかし", "街灯", "街灯", "街灯", "旗", "ベンチ", "井戸", "足場", "大きな足場",
    "石碑", "門", "守り柱", "竜巻", "いん石", "像", "花だん", "噴水", "屋台", "荷車", "道しるべ", "ほこら", "灯ろう", "消火せん", "自動販売機",
    "看板", "信号", "バス停", "光の看板", "売店", "かなとこ", "練習用の人形", "大砲", "テント", "旗ざお", "まき", "洗たく物", "太陽の街灯", "車止め",
    "ごみ箱"};
static_assert(sizeof PROP_NAME / sizeof *PROP_NAME == (size_t)art::PROPS);

ULook sprLook(int spr, int nation) {
    ULook l;
    l.kind = ULook::Spr;
    l.spr = spr;
    l.team = (u16)(nation + 1);
    return l;
}
ULook Mk::man(int i) const {
    const Person& p = s.P[(size_t)i];
    ULook l;
    l.kind = ULook::Man;
    l.child = !p.adult();
    l.race = p.race;
    l.sex = p.sex;
    l.outfit = p.outfit;
    l.hair = p.hair;
    l.beard = p.beard;
    l.hat = p.hat;
    l.held = p.held;
    l.back = p.back;
    l.dye = (u32)p.dye[0] | (u32)p.dye[1] << 8 | (u32)p.dye[2] << 16 | (u32)p.dye[3] << 24;
    l.team = (u16)(p.nation + 1);
    return l;
}
ULook Mk::manOf(const Grave& g) const {  // 亡くなった人は、残っている数字から姿を作る
    ULook l;
    l.kind = ULook::Man;
    l.race = (u8)(g.bits & 7);
    l.sex = (u8)(g.bits >> 3 & 1);
    l.gray = true;
    const RaceDef& d = raceDef(l.race);
    const u32 h = hash32(g.name);
    const int job = g.bits >> 8 & 31;
    l.outfit = (u8)(job && job < JOBS ? JOB_DEF[job].cloth : (l.sex ? art::Outfit::Tunic : art::Outfit::Dress));
    l.hair = (u8)(h % 14);
    l.dye = (u32)(16 + h % 24) | (u32)(20 + (h >> 5) % 24) << 8 | (u32)(d.hair0 + (h >> 10) % tmax<u32>(1, d.hairN)) << 16
        | (u32)(d.skin0 + (h >> 16) % tmax<u32>(1, d.skinN)) << 24;
    return l;
}
ULook Mk::beast(int kind) const {
    ULook l = sprLook(art::sprBeast(clamp(kind, 0, art::BEASTS - 1), 2, 0));
    l.dye = 0x60100000u;
    return l;
}
void Mk::person(int i, const std::string& val, const std::string& sub) {
    const Person& p = s.P[(size_t)i];
    Block& b = add(Bk::Item);
    b.look = man(i);
    b.text = s.nameOf(i);
    b.sub = sub.empty() ? fmt("%d才 ・ ", (int)s.ageY(p)) + s.titleOf(i) : sub;
    b.val = val;
    b.act = toPage(ui::PG_MAN, (i32)p.uid);
}
void Mk::someone(u32 uid, const std::string& role) {
    if (!uid) return;
    if (const int i = s.byUid(uid); i >= 0) {
        person(i, role);
        return;
    }
    const Grave* g = s.log.grave(uid);
    if (!g) return;
    Block& b = add(Bk::Item);
    b.look = manOf(*g);
    b.text = personName(g->bits & 7, g->bits >> 3 & 1, g->name);
    b.sub = fmt("%d〜%d年 ・ %d才で旅立った", g->born / YM, (g->born + g->life) / YM, g->life / YM);
    b.val = role;
    b.act = toPage(ui::PG_MAN, (i32)uid);
}
Block& Mk::city(int ci, const std::string& val) {
    const City& c = s.C[(size_t)ci];
    Block& b = add(Bk::Item);
    b.look = sprLook(art::sprCivic(c.race, art::Civic::Hall, artTier(eraOf(stageOf(c.level, c.step)))), c.nation);
    b.text = c.name;
    b.sub = fmt("%s ・ Lv%s ・ ", SIZE_NAME[clamp(c.size, 0, 5)], stageTag(stageOf(c.level, c.step)).c_str())
        + (c.nation >= 0 ? s.N[(size_t)c.nation].name : "独立の街");
    b.val = val.empty() ? num(c.pop) + "人" : val;
    b.act = toPage(ui::PG_CITY, ci, (i32)c.uid);
    return b;
}
Block& Mk::nation(int ni, const std::string& val, const std::string& sub) {
    const Nation& n = s.N[(size_t)ni];
    Block& b = add(Bk::Item);
    b.icon = flagOf(n);
    b.col = n.col0;
    b.text = n.name;
    b.sub = sub.empty() ? fmt("%s ・ %s ・ Lv%s", s.rankText(n).c_str(), GOV_DEF[(int)n.gov].name, stageTag(stageOf(n.level, n.step)).c_str()) : sub;
    b.val = val.empty() ? num(n.pop) + "人" : val;
    b.act = toPage(ui::PG_NATION, ni, (i32)n.uid);
    return b;
}
UAct Mk::linkOf(i32 k) const {
    if (k <= 0 || k >= (i32)s.log.names.size()) return {};
    const NameRec& r = s.log.names[(size_t)k];
    if (r.kind == Nk::Nation) {
        const int n = nationByUid(r.uid);
        if (n >= 0) return toPage(ui::PG_NATION, n, (i32)r.uid);
    }
    if (r.kind == Nk::City) {
        const int c = cityByUid(r.uid);
        if (c >= 0) return toPage(ui::PG_CITY, c, (i32)r.uid);
    }
    if (r.kind == Nk::Person && r.uid) return toPage(ui::PG_MAN, (i32)r.uid);
    return {};
}
void Mk::event(const LogRec& r, bool year) {
    static const u32 COL[6] = {0, C_DIM, C_INFO, C_GOOD, C_WARN, C_GOLD};
    Block& b = add(Bk::Item);
    b.icon = LK_ICON[r.kind < LKS ? r.kind : 0];
    b.text = s.log.text(r);
    b.sub = year ? ym(r.month) : "";
    b.col = COL[clamp<int>(r.big, 1, 5)];
    b.act = toPage(ui::PG_EVENT, (i32)r.id);
}
void Mk::events(const std::function<bool(const LogRec&)>& f, int max, const char* empty) {
    int n = 0;
    for (size_t k = s.log.rec.size(); k-- > 0 && n < max;)
        if (f(s.log.rec[k])) {
            event(s.log.rec[k]);
            n++;
        }
    if (!n) text(empty, true);
}

// ------------------------------------------------------------ 住民
static void deadMan(Mk& m, u32 uid) {
    Sim& s = m.s;
    const Grave* g = s.log.grave(uid);
    if (!g) {
        m.gone("この人の記録は残っていません");
        return;
    }
    const int race = g->bits & 7, sex = g->bits >> 3 & 1, cause = g->bits >> 4 & 15, job = g->bits >> 8 & 31;
    Block& h = m.add(Bk::Head);
    h.look = m.manOf(*g);
    h.text = personName(race, sex, g->name) + "・" + familyName(race, g->fam);
    h.sub = fmt("%s ・ %s ・ %d年〜%d年", raceDef(race).name, SEX[sex], g->born / YM, (g->born + g->life) / YM);
    h.chips.push_back(Mk::chip("star", "空へ旅立った", C_DIM));
    m.d.title = personName(race, sex, g->name);
    m.row("clock", "生きた長さ", fmt("%d 年", g->life / YM));
    m.row("book", "旅立ちの理由", CAUSE_NAME[tmin<int>(cause, CAUSES - 1)]);
    if (job && job < JOBS) m.row(JOB_DEF[job].icon, "仕事", JOB_DEF[job].name);
    {
        Block& b = m.add(Bk::Buttons);
        b.chips.push_back(Mk::chip("family", "家系図", 0, toPage(ui::PG_FAMILY, (i32)uid)));
    }
    m.title("family", "家族");
    m.someone(g->spouse, "伴侶");
    m.someone(g->father, "父");
    m.someone(g->mother, "母");
    int k = 0;
    for (size_t i = 0; i < s.P.size() && k < 12; i++)
        if (s.P[i].alive() && (s.X[i].father == uid || s.X[i].mother == uid)) {
            m.person((int)i, "子");
            k++;
        }
    for (const Grave* c : s.log.childrenOf(uid))
        if (k++ < 16) m.someone(c->uid, "子");
    const i32 nm = s.log.find(Nk::Person, uid);
    m.title("book", "歴史に残ったこと");
    if (nm)
        m.events([&](const LogRec& r) { return r.pa == nm || r.pb == nm; }, 12, "大きな記録はありません");
    else
        m.text("静かに暮らし、静かに旅立った。", true);
}
void pageMan(Mk& m) {
    Sim& s = m.s;
    const u32 uid = (u32)m.d.req.a;
    const int i = s.byUid(uid);
    if (i < 0) {
        deadMan(m, uid);
        return;
    }
    const Person& p = s.P[(size_t)i];
    const PersonX& x = s.X[(size_t)i];
    const City* c = p.city >= 0 ? &s.C[(size_t)p.city] : nullptr;
    const Nation* n = p.nation >= 0 ? &s.N[(size_t)p.nation] : nullptr;
    const Gift* g = s.gift(uid);
    m.d.title = s.nameOf(i);
    m.d.col = n ? n->col0 : raceDef(p.race).col;
    m.d.hasAt = true;
    m.d.at = p.pos;
    m.d.uid = uid;
    Block& h = m.add(Bk::Head);
    h.look = m.man(i);
    h.text = s.fullName(i);
    h.sub = fmt("%s ・ %s ・ %d才 ・ ", raceDef(p.race).name, SEX[p.sex & 1], (int)s.ageY(p)) + s.titleOf(i);
    if (p.flags & PF_FAV) h.chips.push_back(Mk::chip("star", "お気に入り", C_GOLD));
    if (p.flags & PF_SICK) h.chips.push_back(Mk::chip("virus", "病気", C_BAD));
    if (p.hunger >= 3) h.chips.push_back(Mk::chip("hunger", "空腹", C_WARN));
    if (p.flags & PF_GIFT) h.chips.push_back(Mk::chip("magic", "神の力", C_VIO));
    if (x.plot >= 0 && x.plot < (i32)s.plots.size() && s.plots[(size_t)x.plot].alive)
        h.chips.push_back(Mk::chip("idea", "くわだて中", C_WARN, toPage(ui::PG_PLOT, (i32)s.plots[(size_t)x.plot].uid)));
    if (x.renown >= 100) h.chips.push_back(Mk::chip("trophy", "名高い", C_GOLD));
    {
        Block& q = m.add(Bk::Quote);
        q.text = s.thought(i);
        q.sub = "今の考え";
    }
    {
        Block& b = m.add(Bk::Buttons);
        b.chips.push_back(Mk::chip("eye", "追いかける", 0, toFollow(uid, false)));
        b.chips.push_back(Mk::chip("star", p.flags & PF_FAV ? "お気に入り中" : "お気に入り", 0, toCmd(OP_FAV, (i32)uid, 0), p.flags & PF_FAV));
        b.chips.push_back(Mk::chip("bless", "神の手", 0, toPage(ui::PG_GIFT, (i32)uid, 0)));
        UAct st;
        st.go = Go::Steer;
        st.a = (i32)uid;
        b.chips.push_back(Mk::chip("possess", "乗り移る", 0, st));
        b.chips.push_back(Mk::chip("family", "家系図", 0, toPage(ui::PG_FAMILY, (i32)uid)));
        b.chips.push_back(Mk::chip("idea", "ひらめき", 0, toPage(ui::PG_IDEA, (i32)uid)));
        b.chips.push_back(Mk::chip("pencil", "名前", 0, toName(0, (i32)uid, s.nameOf(i))));
    }
    m.tabs({"ようす", "人がら", "家族", "思い出", "持ち物"});
    const int tab = m.d.req.tab;
    if (tab == 0) {
        m.bar("heart", "体力", fmt("%d / %d", p.hp, p.hpMax), (f32)p.hp / (f32)tmax<int>(1, p.hpMax), grade((f32)p.hp / (f32)tmax<int>(1, p.hpMax)));
        const f32 full = 1.f - tmin(1.f, (f32)p.hunger / 12.f);
        m.bar("food", "おなか", p.hunger < 3 ? "満腹" : (p.hunger < 6 ? "すいてきた" : "とても空腹"), full, grade(full));
        m.bar("smile", "気分", p.mood > 180 ? "とても良い" : (p.mood > 120 ? "良い" : (p.mood > 70 ? "ふつう" : "沈んでいる")), (f32)p.mood / 255.f,
            grade((f32)p.mood / 255.f));
        m.bar("people_all", "人づきあい", "", (f32)p.social / 255.f, C_PINK);
        m.bar("music", "楽しみ", "", (f32)p.fun / 255.f, C_INFO);
        m.bar("faith", "信仰心", "", (f32)p.faith / 255.f, C_VIO);
        m.title("eye", "していること");
        m.row("clock", "いま", p.inside() ? (p.at == p.work && p.job ? "仕事場にいる" : "建物の中にいる") : ACT_NAME[tmin<int>(p.act, ACTS - 1)]);
        if (x.optS[0]) {
            m.text("頭の中の候補と、その気持ちの強さ", true);
            for (int k = 0; k < WHYS; k++)
                if (x.optS[k])
                    m.bar("", ACT_NAME[tmin<int>(x.opt[k], ACTS - 1)], "", (f32)x.optS[k] / (f32)tmax<int>(1, x.optS[0]), k ? C_DIM : C_GOLD);
        }
        m.title("found", "暮らし");
        if (c)
            m.row("house_4", "街", c->name, toPage(ui::PG_CITY, p.city, (i32)c->uid));
        else
            m.row("house_4", "街", "どこにも住んでいない");
        if (n) m.row(flagOf(*n), "国", n->name, toPage(ui::PG_NATION, p.nation, (i32)n->uid), n->col0);
        if (p.home >= 0)
            m.row("house_3", "家", s.buildingName(s.B[(size_t)p.home]), toPage(ui::PG_HOUSE, p.home, (i32)s.B[(size_t)p.home].uid));
        else
            m.row("house_3", "家", "ない");
        if (p.work >= 0)
            m.row(JOB_DEF[p.job].icon, "仕事場", s.buildingName(s.B[(size_t)p.work]), toPage(ui::PG_HOUSE, p.work, (i32)s.B[(size_t)p.work].uid));
        m.row("coin", "お金", num(x.money));
        if (x.culture >= 0) m.row("culture", "文化", s.cultures[(size_t)x.culture].name, toPage(ui::PG_CULTS));
        m.row("faith", "信仰", x.religion >= 0 ? s.religions[(size_t)x.religion].name : "まだない", x.religion >= 0 ? toPage(ui::PG_FAITHS) : UAct{});
        if (x.renown || x.kills) {
            m.row("trophy", "名声", num(x.renown));
            if (x.kills) m.row("sword", "倒した相手", num(x.kills));
        }
        m.row("clock", "寿命の見こみ", s.rule(RU_AGING, p.nation, p.race) == 2 ? "老いない" : fmt("%d 才くらい", (int)s.lifespan(i)));
    } else if (tab == 1) {
        m.title("star", "特性");
        int k = 0;
        for (u8 t : x.tr)
            if (t) {
                const TraitDef& d = trait(t);
                m.item(TRAIT_ICON[d.cls % 11], d.name, d.note, TRAIT_CLASS[d.cls]);
                k++;
            }
        if (g)
            for (u8 t : g->traits) {
                const TraitDef& d = trait(t);
                m.item("magic", d.name, d.note, "神の贈り物", {}, -1, C_VIO);
                k++;
            }
        if (!k) m.text("まだ目立った特性はない", true);
        m.title("heart", "気質");
        static const char* const LO[AXES] = {"おだやか", "のんびり", "ひとり好き", "用心深い", "気まま", "ゆったり"};
        static const char* const HI[AXES] = {"荒々しい", "野心家", "人好き", "知りたがり", "忠実", "働き者"};
        for (int a = 0; a < AXES; a++) {
            const int v = s.axisOf(i, a);
            m.bar("", AXIS_NAME[a], v > 25 ? HI[a] : (v < -25 ? LO[a] : "ふつう"), ((f32)v + 100.f) / 200.f, C_INFO);
        }
        m.title("strength", "素質");
        static const char* const FULL[STATS] = {"力", "知恵", "魅力", "器用さ", "体の強さ"};
        for (int a = 0; a < STATS; a++)
            m.bar("", FULL[a], num(x.stat[a]), (f32)x.stat[a] / 26.f, x.stat[a] >= 14 ? C_GOOD : (x.stat[a] >= 9 ? C_INFO : C_WARN));
        m.title("tech", "技能");
        std::vector<int> o;
        for (int a = 0; a < SKILLS; a++) o.push_back(a);
        std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return x.skill[a] > x.skill[b]; });
        for (int a : o)
            m.bar("", SKILL_NAME[a], x.skill[a] >= 90 ? "名匠" : (x.skill[a] >= 60 ? "達人" : (x.skill[a] >= 30 ? "一人前" : "見習い")),
                (f32)x.skill[a] / 100.f, x.skill[a] >= 60 ? C_GOLD : C_INFO);
    } else if (tab == 2) {
        m.title("love", "家族");
        m.someone(x.spouse, "伴侶");
        m.someone(x.father, "父");
        m.someone(x.mother, "母");
        int k = 0;
        for (size_t q = 0; q < s.P.size() && k < 16; q++)
            if (s.P[q].alive() && (s.X[q].father == uid || s.X[q].mother == uid)) {
                m.person((int)q, "子");
                k++;
            }
        for (const Grave* q : s.log.childrenOf(uid))
            if (k++ < 20) m.someone(q->uid, "子");
        k = 0;
        for (size_t q = 0; q < s.P.size() && k < 10; q++)
            if (s.P[q].alive() && (int)q != i && ((x.father && s.X[q].father == x.father) || (x.mother && s.X[q].mother == x.mother))) {
                m.person((int)q, "きょうだい");
                k++;
            }
        if (x.buddy || x.foe) {
            m.title("people", "人づきあい");
            m.someone(x.buddy, "親友");
            m.someone(x.foe, "許せない人");
        }
        {
            Block& b = m.add(Bk::Buttons);
            b.chips.push_back(Mk::chip("family", "家系図を開く", 0, toPage(ui::PG_FAMILY, (i32)uid)));
        }
    } else if (tab == 3) {
        std::vector<int> o;
        for (int k = 0; k < MEMS; k++)
            if (x.mem[k].kind) o.push_back(k);
        std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return x.mem[a].month > x.mem[b].month; });
        if (o.empty()) m.text("まだ、心に残る出来事はない", true);
        for (int k : o) {
            const MemItem& q = x.mem[k];
            m.item(q.emo > 20 ? "heart" : (q.emo < -20 ? "sleep" : "book"), s.memText(i, k),
                fmt("%s ・ %d才のとき", ym(q.month).c_str(), tmax(0, (q.month - p.born) / YM)), "", {}, -1,
                q.emo > 20 ? C_PINK : (q.emo < -20 ? C_INFO : C_DIM));
        }
        if (const i32 nm = s.log.find(Nk::Person, uid)) {
            m.title("book", "歴史に残ったこと");
            m.events([&](const LogRec& r) { return r.pa == nm || r.pb == nm; }, 12, "大きな記録はまだない");
        }
    } else {
        static const char* const SI[SLOTS] = {"sword", "shield", "crown", "gem"};
        static const char* const SN[SLOTS] = {"武器", "よろい", "頭", "お守り"};
        for (int k = 0; k < SLOTS; k++)
            m.item(SI[k], x.gear[k].has() ? itemName(k, x.gear[k]) : "なし", SN[k], x.gear[k].has() ? fmt("%.0f", itemPower(k, x.gear[k])) : "");
        if (p.carry) m.row(RES_DEF[p.carry - 1].icon, "運んでいる物", RES_DEF[p.carry - 1].name);
        m.row("sword", "攻撃の力", fmt("%.0f", s.attackOf(i)));
        m.row("shield", "守り", fmt("%.0f", s.armorOf(i)));
        if (g) {
            m.title("magic", "神から授かった物");
            for (const Item& q : g->arms) m.item("sword", itemName(E_WEAPON, q), "神の手の武器", fmt("%.0f", itemPower(E_WEAPON, q)), {}, -1, C_VIO);
            for (int k = 0; k < CREATURE_POWERS; k++)
                if (g->powers >> k & 1) m.item(CREATURE_POWER[k].icon, CREATURE_POWER[k].name, CREATURE_POWER[k].note, "", {}, -1, C_VIO);
            if (g->bombs) m.item(fmt("bomb_%d", g->bomb), bombDef(g->bomb).name, "投げて使う", fmt("× %d", g->bombs), {}, -1, C_VIO);
        }
        {
            Block& b = m.add(Bk::Buttons);
            b.chips.push_back(Mk::chip("bless", "神の手をひらく", 0, toPage(ui::PG_GIFT, (i32)uid, 0)));
        }
    }
}

// ------------------------------------------------------------ 家系図: 祖父母・親・本人と伴侶とおもなきょうだい・子・孫
void pageFamily(Mk& m) {
    Sim& s = m.s;
    const u32 me = (u32)m.d.req.a;
    struct Kin {
        u32 uid = 0, fa = 0, mo = 0, sp = 0;
        bool live = false;
        int i = -1;
        const Grave* g = nullptr;
    };
    auto kin = [&](u32 uid) {
        Kin k;
        if (!uid) return k;
        k.uid = uid;
        k.i = s.byUid(uid);
        if (k.i >= 0) {
            const PersonX& x = s.X[(size_t)k.i];
            k.fa = x.father;
            k.mo = x.mother;
            k.sp = x.spouse;
            k.live = true;
        } else if ((k.g = s.log.grave(uid))) {
            k.fa = k.g->father;
            k.mo = k.g->mother;
            k.sp = k.g->spouse;
        } else
            k.uid = 0;
        return k;
    };
    std::unordered_map<u32, std::vector<u32>> kids;
    for (size_t q = 0; q < s.P.size(); q++)
        if (s.P[q].alive()) {
            const PersonX& x = s.X[q];
            if (x.father) kids[x.father].push_back(s.P[q].uid);
            if (x.mother && x.mother != x.father) kids[x.mother].push_back(s.P[q].uid);
        }
    auto kidsOf = [&](u32 uid) {
        std::vector<u32> v;
        if (auto it = kids.find(uid); it != kids.end()) v = it->second;
        for (const Grave* g : s.log.childrenOf(uid)) v.push_back(g->uid);
        return v;
    };
    const Kin K = kin(me);
    if (!K.uid) {
        m.gone("この人の記録は残っていません");
        return;
    }
    Block t;
    t.k = Bk::Tree;
    auto put = [&](u32 uid, f32 x, f32 y, const char* role) {
        const Kin k = kin(uid);
        if (!k.uid) return -1;
        ui::Node n;
        n.x = x;
        n.y = y;
        if (k.live) {
            n.look = m.man(k.i);
            n.name = s.nameOf(k.i);
            n.sub = fmt("%s%d才", role, (int)s.ageY(s.P[(size_t)k.i]));
        } else {
            n.look = m.manOf(*k.g);
            n.name = personName(k.g->bits & 7, k.g->bits >> 3 & 1, k.g->name);
            n.sub = fmt("%s%d年まで", role, (k.g->born + k.g->life) / YM);
        }
        n.me = uid == me;
        n.act = uid == me ? toPage(ui::PG_MAN, (i32)uid) : toPage(ui::PG_FAMILY, (i32)uid);
        t.nodes.push_back(n);
        return (int)t.nodes.size() - 1;
    };
    // 本人の並び: 兄弟姉妹 (左) → 本人 → 伴侶 (右)
    std::vector<u32> sib;
    for (u32 par : {K.fa, K.mo})
        if (par)
            for (u32 q : kidsOf(par))
                if (q != me && std::find(sib.begin(), sib.end(), q) == sib.end()) sib.push_back(q);
    if (sib.size() > 8) sib.resize(8);
    std::vector<u32> ch = kidsOf(me);
    if (K.sp)
        for (u32 q : kidsOf(K.sp))
            if (std::find(ch.begin(), ch.end(), q) == ch.end()) ch.push_back(q);
    if (ch.size() > 14) ch.resize(14);
    const int iMe = put(me, 0, 0, ""), iSp = put(K.sp, 1.1f, 0, "伴侶 ");
    if (iSp >= 0) t.nodes[(size_t)iMe].mate = iSp;
    const Kin F = kin(K.fa), M = kin(K.mo);
    const f32 px = -.5f * (f32)(sib.empty() ? 0 : 1);
    const int iF = put(F.uid, px - .85f, -1, "父 "), iM = put(M.uid, px + .85f, -1, "母 ");
    if (iF >= 0 && iM >= 0) t.nodes[(size_t)iF].mate = iM;
    t.nodes[(size_t)iMe].up = iF;
    t.nodes[(size_t)iMe].up2 = iM;
    int k = 0;
    for (u32 q : sib) {
        const int j = put(q, -1.15f - (f32)k++ * 1.05f, 0, "きょうだい ");
        if (j >= 0) {
            t.nodes[(size_t)j].up = iF;
            t.nodes[(size_t)j].up2 = iM;
        }
    }
    auto grand = [&](const Kin& q, int child, f32 cx) {
        if (child < 0) return;
        const int a = put(q.fa, cx - .55f, -2, "祖父 "), b = put(q.mo, cx + .55f, -2, "祖母 ");
        if (a >= 0 && b >= 0) t.nodes[(size_t)a].mate = b;
        t.nodes[(size_t)child].up = a;
        t.nodes[(size_t)child].up2 = b;
    };
    grand(F, iF, px - 1.15f);
    grand(M, iM, px + 1.15f);
    std::vector<std::pair<int, std::vector<u32>>> gen;
    f32 wsum = 0;
    std::vector<f32> w;
    for (u32 q : ch) {
        auto g = kidsOf(q);
        if (g.size() > 5) g.resize(5);
        w.push_back(tmax(1.05f, (f32)g.size() * 1.02f));
        wsum += w.back();
        gen.push_back({0, std::move(g)});
    }
    f32 at = .55f * (iSp >= 0 ? 1.f : 0.f) - wsum * .5f;
    for (size_t q = 0; q < ch.size(); q++) {
        const f32 cx = at + w[q] * .5f;
        at += w[q];
        const int j = put(ch[q], cx, 1, "子 ");
        if (j < 0) continue;
        t.nodes[(size_t)j].up = iMe;
        t.nodes[(size_t)j].up2 = iSp;
        f32 gx = cx - ((f32)gen[q].second.size() - 1) * .51f;
        for (u32 r : gen[q].second) {
            const int e = put(r, gx, 2, "孫 ");
            gx += 1.02f;
            if (e >= 0) t.nodes[(size_t)e].up = j;
        }
    }
    const int race = K.live ? s.P[(size_t)K.i].race : K.g->bits & 7;
    const u32 fam = K.live ? s.X[(size_t)K.i].fam : K.g->fam;
    int alive = 0, gone = 0, fame = 0;
    for (size_t q = 0; q < s.P.size(); q++)
        if (s.P[q].alive() && s.X[q].fam == fam && s.P[q].race == race) {
            alive++;
            fame += s.X[q].renown;
        }
    for (const Grave& g : s.log.graves)
        if (g.fam == fam && (g.bits & 7) == race) gone++;
    m.d.title = familyName(race, fam) + "家の系図";
    m.d.blocks.push_back(std::move(t));
    m.text("顔を押すと、その人を中心にした系図へ移ります。真ん中の人を押すと、くわしいページが開きます。", true);
    m.title("family", familyName(race, fam) + "家");
    m.row("people", "いま生きている人", num(alive) + "人");
    m.row("star", "旅立った人", num(gone) + "人");
    m.row("trophy", "家の名声", num(fame));
    {
        Block& b = m.add(Bk::Buttons);
        b.chips.push_back(Mk::chip("people", "この人のページ", 0, toPage(ui::PG_MAN, (i32)me)));
    }
}

// ------------------------------------------------------------ 動物と魔物
void pageBeast(Mk& m) {
    Sim& s = m.s;
    const u32 uid = (u32)m.d.req.a;
    const int i = s.beastByUid(uid);
    if (i < 0) {
        m.gone("この生き物は、もういません");
        return;
    }
    const Animal& a = s.A[(size_t)i];
    const BeastDef& d = beastDef(a.kind);
    const Gift* g = s.gift(uid);
    m.d.title = s.beastName(i);
    m.d.hasAt = true;
    m.d.at = a.pos;
    m.d.uid = uid;
    m.d.beast = true;
    Block& h = m.add(Bk::Head);
    h.look = m.beast(a.kind);
    h.text = s.beastName(i);
    h.sub = fmt("%s ・ %d才", d.name, tmax(0, (s.month() - a.born) / YM));
    if (d.flags & BF_BOSS)
        h.chips.push_back(Mk::chip("skull", "巨大ボス", C_BAD));
    else if (d.flags & BF_MONSTER)
        h.chips.push_back(Mk::chip("skull", "魔物", C_WARN));
    if (d.flags & BF_CARN) h.chips.push_back(Mk::chip("meat", "肉食", C_WARN));
    if (d.flags & BF_HERB) h.chips.push_back(Mk::chip("seed", "草食", C_GOOD));
    if (d.flags & BF_HERD) h.chips.push_back(Mk::chip("people", "群れ", C_INFO));
    if (d.flags & BF_LIVESTOCK) h.chips.push_back(Mk::chip("house_2", "家畜になる", C_INFO));
    if (a.flags & PF_FAV) h.chips.push_back(Mk::chip("star", "お気に入り", C_GOLD));
    {
        Block& q = m.add(Bk::Quote);
        q.text = s.beastText(i);
        q.sub = "今のようす";
    }
    {
        Block& b = m.add(Bk::Buttons);
        b.chips.push_back(Mk::chip("eye", "追いかける", 0, toFollow(uid, true)));
        b.chips.push_back(Mk::chip("star", "お気に入り", 0, toCmd(OP_FAV, (i32)uid, 1), a.flags & PF_FAV));
        b.chips.push_back(Mk::chip("bless", "神の手", 0, toPage(ui::PG_GIFT, (i32)uid, 1)));
        UAct st;
        st.go = Go::Steer;
        st.a = (i32)uid;
        st.b = 1;
        b.chips.push_back(Mk::chip("possess", "乗り移る", 0, st));
        b.chips.push_back(Mk::chip("pencil", "名前", 0, toName(3, (i32)uid, s.beastName(i))));
    }
    m.bar("heart", "体力", fmt("%d / %d", a.hp, a.hpMax), (f32)a.hp / (f32)tmax<int>(1, a.hpMax), grade((f32)a.hp / (f32)tmax<int>(1, a.hpMax)));
    if (!(d.flags & (BF_MONSTER | BF_UNDEAD))) {
        const f32 f = 1.f - tmin(1.f, (f32)a.hunger / 12.f);
        m.bar("food", "おなか", f > .7f ? "満腹" : "すいている", f, grade(f));
    }
    m.row("sword", "攻撃の力", num(d.dmg));
    m.row("speed", "足の速さ", fmt("%.1f", d.speed));
    if (a.owner >= 0 && a.owner < (i32)s.N.size() && s.N[(size_t)a.owner].alive)
        m.row(flagOf(s.N[(size_t)a.owner]), "仲間の国", s.N[(size_t)a.owner].name, toPage(ui::PG_NATION, a.owner, (i32)s.N[(size_t)a.owner].uid),
            s.N[(size_t)a.owner].col0);
    int cnt = 0;
    for (const Animal& q : s.A) cnt += q.alive() && q.kind == a.kind;
    m.row("people", "世界にいる仲間", num(cnt), toPage(ui::PG_WILD));
    m.title("book", "この生き物について");
    m.text(d.note);
    if (g) {
        m.title("magic", "神から授かった物");
        for (int k = 0; k < CREATURE_POWERS; k++)
            if (g->powers >> k & 1) m.item(CREATURE_POWER[k].icon, CREATURE_POWER[k].name, CREATURE_POWER[k].note, "", {}, -1, C_VIO);
        for (u8 t : g->traits) m.item("star", trait(t).name, trait(t).note, "", {}, -1, C_VIO);
        for (const Item& q : g->arms) m.item("sword", itemName(E_WEAPON, q), "", "", {}, -1, C_VIO);
        if (g->view) m.row(g->view == 1 ? "faith" : "skull", "村の受けとめ", g->view == 1 ? "守り神" : "怪物");
    }
}

// ------------------------------------------------------------ 街
void pageCity(Mk& m) {
    Sim& s = m.s;
    const int ci = m.d.req.a;
    if (ci < 0 || ci >= (int)s.C.size() || !s.C[(size_t)ci].alive || (m.d.req.b && s.C[(size_t)ci].uid != (u32)m.d.req.b)) {
        m.gone("この街は、もうありません");
        return;
    }
    const City& c = s.C[(size_t)ci];
    const Nation* n = c.nation >= 0 ? &s.N[(size_t)c.nation] : nullptr;
    const int stage = stageOf(c.level, c.step), next = stage < STAGES ? stage + 1 : 0;
    m.d.title = c.name;
    m.d.col = n ? n->col0 : 0;
    m.d.hasAt = true;
    m.d.at = {(f32)c.cx + .5f, (f32)c.cy + .5f};
    Block& h = m.add(Bk::Head);
    h.look = sprLook(art::sprCivic(c.race, art::Civic::Hall, artTier(eraOf(stage))), c.nation);
    h.text = c.name;
    h.sub = fmt("%s ・ %s ・ %d年に始まる", SIZE_NAME[clamp(c.size, 0, 5)], raceDef(c.race).name, c.founded / YM);
    h.chips.push_back(Mk::chip("levelup", "Lv" + stageTag(stage) + " " + LEVEL_NAME[c.level], C_GOLD, toPage(ui::PG_LEVELS)));
    if (n) h.chips.push_back(Mk::chip(flagOf(*n), n->name, n->col0, toPage(ui::PG_NATION, c.nation, (i32)n->uid)));
    if (n && n->capital == ci) h.chips.push_back(Mk::chip("crown", "都", C_GOLD));
    if (c.siegeBy >= 0) h.chips.push_back(Mk::chip("war", "包囲されている", C_BAD));
    if (c.plague > 0) h.chips.push_back(Mk::chip("plague", "疫病", C_BAD));
    if (c.famine > 0) h.chips.push_back(Mk::chip("hunger", "食料不足", C_WARN));
    {
        Block& q = m.add(Bk::Quote);
        q.text = s.planText(c);
        q.sub = "街の今の方針";
    }
    {
        Block& b = m.add(Bk::Buttons);
        b.chips.push_back(Mk::chip("eye", "見に行く", 0, toLook(m.d.at)));
        b.chips.push_back(Mk::chip("pencil", "名前", 0, toName(1, ci, c.name)));
        if (s.valid(c.mayor)) b.chips.push_back(Mk::chip("crown", "長に会う", 0, toPage(ui::PG_MAN, (i32)c.mayor.uid)));
    }
    m.tabs({"ようす", "たくわえ", "人びと", "建物", "歴史"});
    const int tab = m.d.req.tab;
    if (tab == 0) {
        m.row("people", "人口", fmt("%s人 (子ども %s人)", num(c.pop).c_str(), num(c.kids).c_str()));
        m.row("house_4", "住める人数", num(c.beds) + "人", {}, c.beds < c.pop ? C_WARN : 0);
        if (c.homeless) m.row("house_1", "家のない人", num(c.homeless) + "人", {}, C_WARN);
        if (c.soldiers) m.row("army", "兵士", num(c.soldiers) + "人");
        m.title("smile", "人びとの心");
        m.bar("smile", "幸福", pct(c.joy / 100), c.joy / 100, grade(c.joy / 100));
        m.bar("heart", "忠誠", pct(c.loyalty / 100), c.loyalty / 100, grade(c.loyalty / 100));
        m.bar("food", "食べ物", fmt("%.1f か月分", c.foodMonths), tmin(1.f, c.foodMonths / 12.f),
            c.foodMonths > 3 ? C_GOOD : (c.foodMonths > 1 ? C_WARN : C_BAD));
        static const char* const FN[FLOWS] = {"水", "電気", "ガス"};
        static const char* const FI[FLOWS] = {"drop", "energy", "fire"};
        for (int k = 0; k < FLOWS; k++)
            if (c.flowOut[k] > .5f)
                m.bar(FI[k], FN[k], fmt("%s ・ %.1f か月分", pct(c.flowOk[k]).c_str(), c.flow[k] / tmax(1.f, c.flowOut[k])), c.flowOk[k],
                    grade(c.flowOk[k]));
        if (c.dark > s.month()) m.text("電気が止まっている。人々は明かりのない夜を過ごしている。", false, "emp", C_WARN);
        m.title("found", "行き届き具合");
        for (int k = 0; k < SVCS; k++) m.bar(FAC_ICON[k], SVC_NAME[k], "", c.svc[k], grade(c.svc[k]));
        m.title("levelup", "文明");
        if (c.level < MAX_LEVEL && c.learn && c.know < 255)
            m.bar("idea", fmt("Lv%d の知恵", tmin<int>(c.learn, MAX_LEVEL)), fmt("%d割の人が覚えた", c.know * 10 / 255), (f32)c.know / 255.f, C_INFO);
        else if (c.hear)
            m.bar("idea", "新しい知恵の便り", "", (f32)c.hear / 255.f, C_INFO);
        if (next) {
            const f32 need = s.cityNeed(next);
            const int nl = STAGE_DEF[next].lv;
            if (nl >= 8 && (f32)c.pop < need)
                m.row("people", fmt("Lv%s の建物まで", stageTag(next).c_str()), fmt("あと %s人", num(need - (f32)c.pop).c_str()));
            else
                m.row("levelup", "次の段階", fmt("Lv%s %s", stageTag(next).c_str(), STAGE_DEF[next].name));
        } else
            m.row("star", "段階", "天空のさらに先へ、国とともに歩んでいる");
        if (c.level < MAX_LEVEL && s.cityNeed(28) > (f32)c.pop)
            m.row("vehicle_24", "天空都市核 (Lv12) まで", fmt("あと %s人", num(s.cityNeed(28) - (f32)c.pop).c_str()));
        m.title("culture", "心のより所");
        if (c.culture >= 0) m.row("culture", "文化", s.cultures[(size_t)c.culture].name, toPage(ui::PG_CULTS));
        m.row("faith", "信仰", c.religion >= 0 ? s.religions[(size_t)c.religion].name : "まだない");
    } else if (tab == 1) {
        m.row("coin", "街のお金", num(c.gold));
        m.title("civic_1", "倉庫の中身");
        for (int r = 0; r < RES; r++)
            if (c.res[r] >= .5f || c.made[r] > .5f) {
                const f32 dv = c.made[r] - c.used[r];
                m.item(RES_DEF[r].icon, RES_DEF[r].name, fmt("先月  作った %s ・ 使った %s", num(c.made[r]).c_str(), num(c.used[r]).c_str()),
                    num(c.res[r]), {}, -1, dv < -1 ? C_WARN : 0);
            }
        int k = 0;
        for (int b : c.bld) {
            const Building& q = s.B[(size_t)b];
            if (q.store < 0) continue;
            if (!k++) m.title("civic_1", "ためる場所");
            if (k > 24) break;
            const Store& st = s.S[(size_t)q.store];
            f64 sum = 0;
            for (u32 v : st.amt) sum += v;
            m.item(FAC_DEF[q.kind].icon, s.buildingName(q), fmt("耐久度 %s", pct((f32)q.hp / (f32)tmax<int>(1, q.hpMax)).c_str()), num(sum),
                toPage(ui::PG_HOUSE, b, (i32)q.uid), st.cap ? sat((f32)(sum / st.cap)) : 0.f, C_INFO);
        }
    } else if (tab == 2) {
        std::vector<int> o;
        for (int j = 1; j < JOBS; j++)
            if (c.jobs[j]) o.push_back(j);
        std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return c.jobs[a] > c.jobs[b]; });
        m.title("people", "仕事");
        for (int j : o) m.bar(JOB_DEF[j].icon, JOB_DEF[j].name, fmt("%d人", c.jobs[j]), (f32)c.jobs[j] / (f32)tmax(1, c.jobs[o[0]]), C_INFO);
        if (c.jobless) m.row("sleep", "仕事を探している人", num(c.jobless) + "人");
        int am = 0;
        for (u16 q : c.automa) am += q;
        if (am) {
            static const char* const AN[8] = {"耕し型", "組み立て型", "建て型", "運び型", "手当て型", "考え型", "見張り型", "巨兵型"};
            m.title("race_7", "オートマ");
            for (int k = 0; k < 8; k++)
                if (c.automa[k]) m.row("race_7", AN[k], num(c.automa[k]) + "体");
        }
        m.title("trophy", "名のある人");
        std::vector<int> f = c.folk;
        const size_t k = tmin<size_t>(20, f.size());
        auto w = [&](int i) {
            return (int)s.X[(size_t)i].renown + (s.X[(size_t)i].title ? 100000 : 0) + (s.P[(size_t)i].flags & PF_FAV ? 50000 : 0);
        };
        std::partial_sort(f.begin(), f.begin() + (long)k, f.end(), [&](int a, int b) {
            const int x = w(a), y = w(b);
            return x != y ? x > y : a < b;
        });
        for (size_t q = 0; q < k; q++) m.person(f[q], s.X[(size_t)f[q]].renown ? "名声 " + num(s.X[(size_t)f[q]].renown) : "");
    } else if (tab == 3) {
        int st[STAGES + 1] = {}, live[STAGES + 1] = {};
        for (int b : c.bld) {
            const Building& q = s.B[(size_t)b];
            if (q.type == BT_HOUSE) {
                st[q.stage]++;
                live[q.stage] += q.folk;
            }
        }
        m.title("house_4", "家");
        for (int k = STAGES; k > 0; k--)
            if (st[k])
                m.item(fmt("house_%d", STAGE_DEF[k].lv), STAGE_DEF[k].name, fmt("Lv%s ・ 住民 %s人", stageTag(k).c_str(), num(live[k]).c_str()),
                    fmt("%d 棟", st[k]));
        m.title("civic_0", "公共の建物");
        for (int b : c.bld) {
            const Building& q = s.B[(size_t)b];
            if (q.type != BT_WONDER) continue;
            m.item(fmt("wonder_%d", q.kind), WONDER_DEF[q.kind].name, q.done ? "世界遺産" : fmt("建設中 %d%%", q.prog * 100 / tmax<int>(1, q.need)),
                "", toPage(ui::PG_HOUSE, b, (i32)q.uid), -1, C_GOLD);
        }
        for (int k = 0; k < FACS; k++) {
            int cnt = 0, first = -1, work = 0;
            for (int b : c.bld) {
                const Building& q = s.B[(size_t)b];
                if (q.type == BT_FAC && q.kind == k) {
                    cnt++;
                    if (first < 0) first = b;
                    work += q.work != 0;
                }
            }
            if (cnt)
                m.item(FAC_DEF[k].icon, s.buildingName(s.B[(size_t)first]), std::string(FAC_DEF[k].note) + (work ? " (工事中)" : ""), fmt("%d", cnt),
                    toPage(ui::PG_HOUSE, first, (i32)s.B[(size_t)first].uid));
        }
    } else {
        const i32 nm = s.log.find(Nk::City, c.uid);
        m.events([&](const LogRec& r) { return nm && r.city == nm; }, 60, "この街の記録は、まだありません");
    }
}

// ------------------------------------------------------------ 国
void pageNation(Mk& m) {
    Sim& s = m.s;
    const int ni = m.d.req.a;
    if (ni < 0 || ni >= (int)s.N.size() || !s.N[(size_t)ni].alive || (m.d.req.b && s.N[(size_t)ni].uid != (u32)m.d.req.b)) {
        m.gone("この国は、もうありません");
        return;
    }
    const Nation& n = s.N[(size_t)ni];
    const GovDef& gd = GOV_DEF[(int)n.gov];
    const StratDef& sd = STRAT_DEF[(int)n.strat];
    m.d.title = n.name;
    m.d.col = n.col0;
    if (n.capital >= 0) {
        m.d.hasAt = true;
        m.d.at = {(f32)s.C[(size_t)n.capital].cx + .5f, (f32)s.C[(size_t)n.capital].cy + .5f};
    }
    Block& h = m.add(Bk::Head);
    h.icon = flagOf(n);
    h.col = n.col0;
    h.text = n.name;
    h.sub = fmt("%s ・ %s ・ %d年に始まる", raceDef(n.race).name, gd.name, n.founded / YM);
    h.chips.push_back(Mk::chip("trophy", s.rankText(n), C_GOLD));
    h.chips.push_back(Mk::chip("levelup", "Lv" + stageTag(stageOf(n.level, n.step)), C_INFO, toPage(ui::PG_LEVELS)));
    if (n.road) h.chips.push_back(Mk::chip("road", fmt("%s ・ %u段", roadDef(n.road).name.c_str(), n.tier), C_VIO, toPage(ui::PG_ROADS)));
    if (n.lord >= 0) h.chips.push_back(Mk::chip("treaty", s.N[(size_t)n.lord].name + "に従う", C_WARN, toPage(ui::PG_NATION, n.lord)));
    {
        Block& q = m.add(Bk::Quote);
        q.text = s.goalText(n);
        q.sub = std::string("国の方針: ") + sd.name;
    }
    if (!n.why.empty()) {
        Block& b = m.add(Bk::Chips);
        for (const Why& w : n.why) b.chips.push_back(Mk::chip("", s.whyText(w), w.v >= 0 ? C_INFO : C_DIM));
    }
    {
        Block& b = m.add(Bk::Buttons);
        if (m.d.hasAt) b.chips.push_back(Mk::chip("eye", "都を見る", 0, toLook(m.d.at)));
        if (s.valid(n.ruler)) b.chips.push_back(Mk::chip("crown", std::string(gd.ruler) + "に会う", 0, toPage(ui::PG_MAN, (i32)n.ruler.uid)));
        b.chips.push_back(Mk::chip("laws", "国のルール", 0, toPage(ui::PG_RULES, 0, 2, ni)));
        b.chips.push_back(Mk::chip("pencil", "名前", 0, toName(2, ni, n.name)));
    }
    m.tabs({"ようす", "外交", "街", "技術", "歴史"});
    const int tab = m.d.req.tab;
    if (tab == 0) {
        m.row("people", "人口", num(n.pop) + "人");
        m.row("house_4", "街の数", num((f64)n.cities.size()));
        m.row("army", "兵士", num(n.soldiers) + "人");
        m.row("coin", "国のお金", num(n.gold));
        m.bar("trophy", "世界での力", pct(n.share), n.share, C_GOLD);
        m.bar("smile", "幸福", pct(n.joy / 100), n.joy / 100, grade(n.joy / 100));
        m.bar("war", "戦の疲れ", pct((n.tired * .01f)), (n.tired * .01f), (n.tired * .01f) > .5f ? C_BAD : C_INFO);
        m.bar("shield", "おびやかされている度合い", n.threatBy >= 0 ? s.N[(size_t)n.threatBy].name : "", n.threat, n.threat > .6f ? C_BAD : C_INFO);
        if (n.hist.size() > 1) {
            Block& g = m.add(Bk::Graph);
            g.icon = "people";
            g.text = "人口のうつり変わり";
            g.v = (f32)(s.year() - (i64)n.hist.size() + 1);
            g.w = (f32)s.year();
            ui::Line l;
            l.name = "人口";
            l.col = n.col0;
            l.v = n.hist;
            g.lines.push_back(std::move(l));
        }
        m.title("crown", "治める人");
        if (s.valid(n.ruler)) m.person(n.ruler.i, fmt("%d年目", (s.month() - n.rulerSince) / YM + 1));
        if (s.valid(n.heir)) m.person(n.heir.i, "跡つぎ");
        m.text(gd.note, true);
        m.title("eye", "ほかに考えた方針");
        m.bar(sd.icon, sd.name, "いまの方針", 1, C_GOLD);
        for (int k = 1; k < 3; k++)
            if (n.altS[k]) m.bar(STRAT_DEF[n.alt[k]].icon, STRAT_DEF[n.alt[k]].name, "", (f32)n.altS[k] / (f32)tmax<int>(1, n.altS[0]), C_DIM);
        m.text(sd.note, true);
        m.title("culture", "心のより所");
        if (n.culture >= 0) m.row("culture", "文化", s.cultures[(size_t)n.culture].name, toPage(ui::PG_CULTS));
        m.row("faith", "信仰", n.religion >= 0 ? s.religions[(size_t)n.religion].name : "まだない", n.religion >= 0 ? toPage(ui::PG_FAITHS) : UAct{});
    } else if (tab == 1) {
        for (size_t k = 0; k < s.wars.size(); k++) {
            const War& w = s.wars[k];
            if (!w.alive) continue;
            const bool a = std::find(w.a.begin(), w.a.end(), ni) != w.a.end(), b = std::find(w.b.begin(), w.b.end(), ni) != w.b.end();
            if (a || b)
                m.item("war", w.name.empty() ? "戦争" : w.name, fmt("%d年から ・ %s", w.start / YM, WAR_CAUSE[clamp(w.cause, 0, 8)]),
                    (a ? w.score : -w.score) > 5 ? "優勢" : ((a ? w.score : -w.score) < -5 ? "劣勢" : "互角"), toPage(ui::PG_WARS), -1, C_BAD);
        }
        std::vector<int> o;
        for (int k = 0; k < (int)s.N.size(); k++)
            if (k != ni && s.N[(size_t)k].alive && (s.R(ni, k).pact || s.R(k, ni).pact)) o.push_back(k);
        std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return s.R(ni, a).op > s.R(ni, b).op; });
        if (o.empty()) m.text("まだ、よその国と出会っていない", true);
        for (int k : o) {
            const Rel& r = s.R(ni, k);
            const u8 p = r.pact;
            std::string t = p & PA_WAR
                ? "戦争中"
                : (p & PA_VASSAL ? "従っている"
                                 : (s.R(k, ni).pact & PA_VASSAL
                                           ? "従えている"
                                           : (p & PA_ALLY ? "同盟" : (p & PA_PEACE ? "不可侵" : (p & PA_TRADE ? "交易" : "顔見知り")))));
            if ((p & PA_TRADE) && (p & (PA_ALLY | PA_VASSAL | PA_PEACE))) t += "・交易";
            Block& b =
                m.nation(k, r.op > 40 ? "とても良い" : (r.op > 10 ? "良い" : (r.op > -10 ? "ふつう" : (r.op > -40 ? "悪い" : "とても悪い"))), t);
            b.v = (r.op + 100.f) / 200.f;
            b.w = r.op > 10 ? 1.f : (r.op > -10 ? 2.f : 3.f);
        }
    } else if (tab == 2) {
        std::vector<i32> o = n.cities;
        std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return s.C[(size_t)a].pop > s.C[(size_t)b].pop; });
        for (int c : o) m.city(c);
    } else if (tab == 3) {
        m.bar("tech",
            n.level == MAX_LEVEL && n.road ? "次の段の研究"
                                           : (n.curTech < TECHS ? std::string("研究: ") + TECH_DEF[n.curTech].name : "次の段階の研究"),
            fmt("%d%% ・ 速さ %.1f 倍", s.techProgress(ni), n.pace), n.study, C_INFO);
        if (n.curTech < TECHS && n.level < MAX_LEVEL) m.text(TECH_DEF[n.curTech].note, true);
        bool any = false;
        for (int f = 0; f < FXS; f++)
            if (n.fx[f] > .001f) {
                if (!any) m.title("levelup", "技術と文化の力");
                any = true;
                m.bar("", FX_NAME[f], fmt("+%d%%", (int)(n.fx[f] * 100 + .5f)), n.fx[f] / 4.f, C_GOOD);
            }
        if (n.road) {
            m.title("road", roadDef(n.road).name);
            m.text(roadDef(n.road).note, true);
            for (u8 w : n.ways) m.item("idea", wayDef(w).name, wayDef(w).note, "", {}, -1, C_VIO);
            for (int f = 0; f < WXS; f++)
                if (n.wfx[f] > .01f) m.bar("", WAYFX_NAME[f], fmt("%.1f", n.wfx[f]), n.wfx[f] / 20.f, C_VIO);
        }
        m.title("tech", "手に入れた技術");
        for (int e = MAX_LEVEL; e > 0; e--)
            for (int t = 0; t < TECHS; t++)
                if (TECH_DEF[t].era == e && (n.techs >> t & 1))
                    m.item(
                        TECH_DEF[t].key ? "star" : "tech", TECH_DEF[t].name, TECH_DEF[t].note, fmt("Lv%d", e), {}, -1, TECH_DEF[t].key ? C_GOLD : 0);
    } else {
        const i32 nm = s.log.find(Nk::Nation, n.uid);
        m.events([&](const LogRec& r) { return nm && (r.na == nm || r.nb == nm); }, 60, "この国の記録は、まだありません");
    }
}

// ------------------------------------------------------------ 建物
void pageHouse(Mk& m) {
    Sim& s = m.s;
    const int bi = m.d.req.a;
    if (bi < 0 || bi >= (int)s.B.size() || !s.B[(size_t)bi].type || (m.d.req.b && s.B[(size_t)bi].uid != (u32)m.d.req.b)) {
        m.gone("この建物は、もうありません");
        return;
    }
    const Building& b = s.B[(size_t)bi];
    const int na = b.city >= 0 ? s.C[(size_t)b.city].nation : -1;
    m.d.title = s.buildingName(b);
    m.d.hasAt = true;
    m.d.at = b.mid();
    const int spr = b.type == BT_HOUSE
        ? art::sprHouse(b.race, b.lv(), b.var)
        : (b.type == BT_WONDER ? art::sprWonder((art::Wonder)b.kind)
                               : (b.kind < art::CIVICS ? art::sprCivic(b.race, (art::Civic)b.kind, artTier(eraOf(b.stage))) : -1));
    Block& h = m.add(Bk::Head);
    if (spr >= 0) {
        h.look = sprLook(spr, na);
        h.look.dye = (u32)b.dye1 | (u32)b.dye2 << 8;
    } else
        h.icon = FAC_DEF[b.kind].icon;
    h.text = s.buildingName(b);
    h.sub = b.type == BT_WONDER ? "世界遺産" : fmt("Lv%s ・ %s", stageTag(b.stage).c_str(), b.type == BT_HOUSE ? "住まい" : FAC_DEF[b.kind].note);
    if (b.burning) h.chips.push_back(Mk::chip("fire", "燃えている", C_BAD));
    if (b.work) {
        static const char* const WN[5] = {"", "建設中", "手入れ中", "階を増やし中", "建て替え中"};
        h.chips.push_back(Mk::chip("build_hand", WN[tmin<int>(b.work, 4)], C_WARN));
    }
    const int dl = s.damageLevel(b);
    if (dl && b.done) h.chips.push_back(Mk::chip("demolish", dl == 1 ? "傷んでいる" : "ひどく傷んでいる", dl == 1 ? C_WARN : C_BAD));
    m.bar("shield", "耐久度", fmt("%s / %s", num(b.hp).c_str(), num(b.hpMax).c_str()), (f32)b.hp / (f32)tmax<int>(1, b.hpMax),
        grade((f32)b.hp / (f32)tmax<int>(1, b.hpMax)));
    if (b.work) m.bar("build_hand", "工事の進み", fmt("%d%%", b.prog * 100 / tmax<int>(1, b.need)), (f32)b.prog / (f32)tmax<int>(1, b.need), C_GOLD);
    m.row("house_9", "階の数", fmt("%d 階", b.floors));
    if (b.cap)
        m.bar("people", b.type == BT_HOUSE ? "住民" : "働く人", fmt("%d / %d人", b.type == BT_HOUSE ? b.folk : b.staff, b.cap),
            (f32)(b.type == BT_HOUSE ? b.folk : b.staff) / (f32)b.cap, C_INFO);
    m.row("clock", "建てられた年", fmt("%d年 (%d年前)", b.born / YM, (s.month() - b.born) / YM));
    if (b.city >= 0) m.row("house_4", "街", s.C[(size_t)b.city].name, toPage(ui::PG_CITY, b.city, (i32)s.C[(size_t)b.city].uid));
    m.row("stone", "使われている材料", fmt("木 %d ・ 石 %d ・ 金属 %d", b.left[0], b.left[1], b.left[2]));
    if (b.type == BT_WONDER) m.text(WONDER_DEF[b.kind].note);
    if (b.store >= 0) {
        const Store& st = s.S[(size_t)b.store];
        m.title("civic_1", "中にある物");
        if (b.type == BT_FAC && (b.kind == F_WATER || b.kind == F_BATTERY || b.kind == F_GAS)) {
            static const char* const FN[3] = {"水", "電気", "ガス"};
            m.bar(FAC_DEF[b.kind].icon, FN[b.kind - F_WATER], fmt("%s / %s", num(st.amt[0]).c_str(), num(st.cap).c_str()),
                st.cap ? (f32)st.amt[0] / (f32)st.cap : 0, C_INFO);
        } else {
            f64 sum = 0;
            for (u32 v : st.amt) sum += v;
            m.bar("civic_1", "たくわえ", fmt("%s / %s", num(sum).c_str(), num(st.cap).c_str()), st.cap ? (f32)(sum / st.cap) : 0, C_INFO);
            for (int r = 0; r < RES; r++)
                if (st.amt[r]) m.row(RES_DEF[r].icon, RES_DEF[r].name, num(st.amt[r]));
        }
    }
    if (b.city >= 0) {
        int k = 0;
        const City& c = s.C[(size_t)b.city];
        for (int i : c.folk) {
            const Person& p = s.P[(size_t)i];
            if (b.type == BT_HOUSE ? p.home != bi : p.work != bi) continue;
            if (!k++) m.title("people", b.type == BT_HOUSE ? "住んでいる人" : "働いている人");
            if (k > 40) break;
            m.person(i, p.at == bi ? "中にいる" : "外にいる");
        }
    }
    bool f = false;
    for (u32 q : b.fam)
        if (q) {
            if (!f) m.title("family", "住んできた家");
            f = true;
            m.text(familyName(b.race, q) + "家", true);
        }
}

// ------------------------------------------------------------ 地面
void pageTile(Mk& m) {
    Sim& s = m.s;
    const World& w = s.w;
    const int x = m.d.req.a, y = m.d.req.b;
    if (!w.in(x, y)) {
        m.gone("世界の外です");
        return;
    }
    const int t = w.at(x, y);
    const bool wet = w.water(t);
    const int gr = (int)w.groundOf(t);
    const u16 ob = w.obj[(size_t)t];
    const BiomeDef& bd = biomeDef(w.biome[(size_t)t]);
    const std::string nm =
        wet ? (w.deep(t) ? "深い海" : "浅い水辺") : (gr < (int)(sizeof GROUND_NAME / sizeof *GROUND_NAME) ? GROUND_NAME[gr] : "地面");
    m.d.title = nm;
    m.d.hasAt = true;
    m.d.at = {(f32)x + .5f, (f32)y + .5f};
    Block& h = m.add(Bk::Head);
    h.icon = wet ? "sea_up" : (w.flags[(size_t)t] & TF_LAVA ? "terrain_lava" : std::string("biome_") + bd.key);
    if (!wet && !w.biome[(size_t)t]) h.icon = "terrain_soil";
    h.text = nm;
    h.sub = fmt("%s ・ 東 %d ・ 北 %d", wet ? "海と川" : bd.name, x, y);
    m.row("terrain_hill", "高さ",
        wet ? fmt("海の底 %d", w.sea - w.height[(size_t)t])
            : (w.mountain(t) ? "山" : (w.hill(t) ? "丘" : "平地")) + fmt(" (%d)", w.height[(size_t)t] - w.sea));
    const f32 cold = s.coldNow(x, y);
    m.bar("thermo", "寒さ", cold > .75f ? "こおるよう" : (cold > .5f ? "寒い" : (cold > .25f ? "すごしやすい" : "暑い")), cold, C_INFO);
    if (!wet) m.bar("seed", "土の豊かさ", "", bd.fertility, C_GOOD);
    if (isTree(ob)) {
        static const char* const GN[4] = {"芽が出たばかり", "若木", "育った木", "大木"};
        m.item(fmt("tree_%d", treeType(ob)), TREE_NAME[treeType(ob)], GN[treeGrow(ob)]);
    } else if (isProp(ob)) {
        const int k = (int)propOf(ob);
        m.item(k < art::NATURE_PROPS ? fmt("prop_%d", k) : "stone", PROP_NAME[k], k < art::NATURE_PROPS ? "自然の物" : "人が残した物");
    } else if (isCrop(ob)) {
        static const char* const CN[4] = {"小麦", "米", "とうもろこし", "野菜"};
        const int k = ob - 1024;
        m.item("food", CN[k >> 2 & 3], fmt("育ち具合 %d / 4", (k & 3) + 1));
    }
    if (const u32 oc = w.occ[(size_t)t]; oc) {
        const int b = (int)oc - 1;
        if (b >= 0 && b < (int)s.B.size() && s.B[(size_t)b].type)
            m.item("house_4", s.buildingName(s.B[(size_t)b]), "ここに建っている", "", toPage(ui::PG_HOUSE, b, (i32)s.B[(size_t)b].uid));
    }
    const int ci = s.cityAt(x, y);
    if (ci >= 0) {
        m.title("found", "ここを治める街");
        m.city(ci);
        if (s.C[(size_t)ci].nation >= 0) m.nation(s.C[(size_t)ci].nation);
    } else
        m.text("まだ、だれのものでもない土地", true);
    if (!wet) {
        m.title("book", bd.name);
        m.text(bd.note, true);
    }
    for (const Ruin& r : s.ruins)
        if (r.alive && std::abs(r.x - x) < 9 && std::abs(r.y - y) < 9) {
            m.title("stone", "遺跡");
            m.item("stone", s.log.nameOf(r.city) + "の遺跡", fmt("Lv%d の街だった", r.level), r.dug ? "調べ終わった" : fmt("発掘 %d%%", r.prog),
                toPage(ui::PG_RUINS));
        }
}

// ------------------------------------------------------------ 軍と開拓団
void pageArmy(Mk& m) {
    Sim& s = m.s;
    const u32 uid = (u32)m.d.req.a;
    const Army* a = nullptr;
    for (const Army& q : s.armies)
        if (q.alive && q.uid == uid) a = &q;
    if (!a) {
        m.gone("この一行は、もう解散しました");
        return;
    }
    const bool settle = a->state == AR_SETTLE;
    const std::string nm = (a->nation >= 0 ? s.N[(size_t)a->nation].name : "") + (settle ? "の開拓団" : "の軍");
    static const char* const ST[5] = {"集まっている", "進んでいる", "街を囲んでいる", "帰る途中", "新しい土地へ向かっている"};
    m.d.title = nm;
    m.d.col = a->nation >= 0 ? s.N[(size_t)a->nation].col0 : 0;
    m.d.hasAt = true;
    m.d.at = a->pos;
    Block& h = m.add(Bk::Head);
    h.icon = settle ? "found" : "army";
    h.col = m.d.col;
    h.text = nm;
    h.sub = ST[tmin<int>(a->state, 4)];
    m.row("people", "人数", fmt("%d人 (出発のとき %d人)", (int)a->men.size(), a->size0));
    static const char* const MD[3] = {"歩き", "トラック", "船"};
    m.row("road", "進み方", MD[tmin<int>(a->mode, 2)]);
    if (a->heavy) m.row("vehicle_16", "大砲や戦車", num(a->heavy));
    if (a->target >= 0 && a->target < (i32)s.C.size() && s.C[(size_t)a->target].alive) {
        m.title("eye", "めざす街");
        m.city(a->target);
    }
    if (s.valid(a->general)) {
        m.title("crown", settle ? "まとめ役" : "将軍");
        m.person(a->general.i);
    }
    int k = 0;
    m.title("people", "仲間");
    for (int i : a->men)
        if (k++ < 30 && s.P[(size_t)i].alive()) m.person(i);
}

// ------------------------------------------------------------ 神の手: 力・武器・装備・状態をいくつでも授ける
static const char* const ON[art::OUTFITS] = {"子ども服", "子ども服 2", "毛皮の服", "草の服", "布の服", "ドレス", "貴族の服", "シャツ", "スーツ",
    "コート", "ふだん着", "作業服", "光の衣", "農民の服", "鉱夫の服", "大工の服", "鍛冶の服", "漁師の服", "商人の服", "学者の服", "祈りの衣",
    "医師の白衣", "料理人の服", "衛兵の服", "族長の服", "王の服", "元首の服", "総裁の服", "民兵の服", "弓兵の服", "剣士の服", "騎士の鎧", "銃兵の服",
    "兵士の服", "強化服", "魔法使いの衣", "将軍の服"};
static const char* const HN[art::HATS] = {"麦わら帽子", "ずきん", "帽子", "はち巻き", "羽根かざり", "ターバン", "ベレー帽", "山高帽", "丸い帽子",
    "中折れ帽", "ボンネット", "料理帽", "看護帽", "安全帽", "鉱夫の灯", "漁師帽", "学者帽", "祭司の帽子", "魔法の帽子", "王冠", "ティアラ",
    "骨のかぶと", "額かざり", "革の帽子", "くさりずきん", "騎士のかぶと", "羽根のかぶと", "三角帽", "鉄かぶと", "強化かぶと", "光の面", "光の輪",
    "ヘッドホン", "ニット帽", "めがね", "花の冠"};
static const char* const BN[art::BACKS] = {"マント", "かばん", "矢筒", "つばさ", "ジェットパック", "包み", "しっぽ", "こうら"};
ui::Chip giftChip(int cls, int id) {
    Chip c;
    switch (cls) {
        case GC_TRAIT:
            if (id >= 1 && id <= TRAITS) {
                const TraitDef& d = trait(id);
                c.icon = TRAIT_ICON[d.cls];
                c.text = d.name;
                c.sub = d.note;
            }
            break;
        case GC_POWER:
            if (id >= 0 && id < CREATURE_POWERS) {
                c.icon = CREATURE_POWER[id].icon;
                c.text = CREATURE_POWER[id].name;
                c.sub = CREATURE_POWER[id].note;
            }
            break;
        case GC_ARM: {
            Item it;
            it.kind = (u8)(id & 255);
            it.mat = (u8)(id >> 8 & 255);
            it.qual = (u8)(id >> 16 & 255);
            it.mod = (u8)(id >> 24 & 255);
            if (it.kind < WEAPONS && it.mat < 13) {
                c.icon = fmt("s:%d", art::sprHeld((int)weaponLook(it.kind), 2, 0));
                c.text = itemName(E_WEAPON, it);
            }
            break;
        }
        case GC_SHIELD:
            if (id > 0 && id < 13) {
                c.icon = "shield";
                c.text = std::string(MAT_NAME[id]) + "の盾";
            }
            break;
        case GC_WEAR: {
            const int slot = id >> 8 & 255, k = id & 255;
            c.icon = "people";
            if (slot == 0 && k < art::OUTFITS)
                c.text = ON[k];
            else if (slot == 1 && k < art::HATS)
                c.text = HN[k];
            else if (slot == 2 && k < art::BACKS)
                c.text = BN[k];
            break;
        }
        case GC_BOMB:
            if (const int k = id & 255; k >= 1 && k <= BOMBS) {
                c.icon = fmt("bomb_%d", k);
                c.text = bombDef(k).name;
                c.sub = bombDef(k).note;
            }
            break;
        case GC_STATUS:
            if (id >= 0 && id < STATUSES) {
                c.icon = STATUS_DEF[id].icon;
                c.text = STATUS_DEF[id].name;
                c.sub = STATUS_DEF[id].note;
            }
            break;
        case GC_ALL:
            c.icon = "sword";
            c.text = id ? "全部同時に使う" : "1 つずつ使う";
            break;
        default: break;
    }
    return c;
}
void pageGift(Mk& m) {
    Sim& s = m.s;
    const u32 uid = (u32)m.d.req.a;
    const bool beast = m.d.req.b != 0;
    const int i = beast ? s.beastByUid(uid) : s.byUid(uid);
    if (i < 0) {
        m.gone("この相手は、もういません");
        return;
    }
    const Gift* g = s.gift(uid);
    static const Gift NONE;
    if (!g) g = &NONE;
    const std::string nm = beast ? s.beastName(i) : s.nameOf(i);
    m.d.title = "神の手 ・ " + nm;
    m.d.uid = uid;
    m.d.beast = beast;
    m.d.hasAt = true;
    m.d.at = beast ? s.A[(size_t)i].pos : s.P[(size_t)i].pos;
    Block& h = m.add(Bk::Head);
    h.look = beast ? m.beast(s.A[(size_t)i].kind) : m.man(i);
    h.text = nm;
    int cnt = (int)g->traits.size() + (int)g->arms.size() + std::popcount(g->powers) + (g->shield ? 1 : 0) + (g->bombs ? 1 : 0);
    for (int k = 0; k < STATUSES; k++) cnt += s.on(*g, k);
    for (u8 q : g->wear) cnt += q != 255;
    h.sub = cnt ? fmt("授けた物 %d 個。何個でも授けられます", cnt) : "押すとすぐに授かります。もう一度押すと取り上げます";
    h.chips.push_back(Mk::chip("undo", fmt("元に戻す (%d)", (int)s.undo.size()), 0, toCmd(OP_UNDO)));
    if (cnt) h.chips.push_back(Mk::chip("eraser", "全部取り上げる", C_BAD, toCmd(OP_GIFT, GC_CLEAR, 0, (i32)uid, 0, beast)));
    m.tabs({"力", "特性", "武器", "装備", "爆弾", "状態"});
    const int tab = m.d.req.tab;
    auto act = [&](int cls, int id, f32 x = 0) { return toCmd(OP_GIFT, cls, id, (i32)uid, x, beast); };
    {
        Block& q = m.add(Bk::Search);
        q.text = m.d.req.q;
        q.sub = "名前でさがす";
    }
    const std::string& find = m.d.req.q;
    auto hit = [&](const std::string& t) { return find.empty() || t.find(find) != std::string::npos; };
    if (tab == 0) {
        Block& b = m.add(Bk::Grid);
        b.w = 1;
        for (int k = 0; k < CREATURE_POWERS; k++)
            if (hit(CREATURE_POWER[k].name)) {
                Chip c = Mk::chip(CREATURE_POWER[k].icon, CREATURE_POWER[k].name, 0, act(GC_POWER, k), g->powers >> k & 1);
                c.sub = CREATURE_POWER[k].note;
                b.chips.push_back(std::move(c));
            }
    } else if (tab == 1) {
        for (int cl = 1; cl <= TRAIT_CLASSES; cl++) {
            Block b;
            b.k = Bk::Chips;
            for (int t = 1; t <= TRAITS; t++) {
                const TraitDef& d = trait(t);
                if (d.cls != cl || !hit(d.name)) continue;
                const bool on = std::find(g->traits.begin(), g->traits.end(), (u8)t) != g->traits.end(), own = !beast && s.X[(size_t)i].has(t);
                Chip c = Mk::chip("", d.name, own ? C_GOLD : 0, act(GC_TRAIT, t), on);
                c.sub = d.note;
                b.chips.push_back(std::move(c));
            }
            if (!b.chips.empty()) {
                m.title(TRAIT_ICON[cl], TRAIT_CLASS[cl]);
                m.d.blocks.push_back(std::move(b));
            }
        }
        m.text("金色は、もともと持っている特性です。長く押すと説明が出ます。", true);
    } else if (tab == 2) {
        const int mat = clamp(m.d.req.c & 15, 0, 12) ? m.d.req.c & 15 : 5;
        {
            Block& b = m.add(Bk::Choice);
            b.text = "材料";
            b.sub = "強さが変わります";
            for (int k = 1; k < 13; k++) {
                UAct a = toPage(ui::PG_GIFT, m.d.req.a, m.d.req.b, k);
                a.x = 2;
                b.chips.push_back(Mk::chip("", MAT_NAME[k], 0, a, k == mat));
            }
        }
        Block& b = m.add(Bk::Grid);
        for (int k = 0; k < WEAPONS; k++) {
            Item it;
            it.kind = (u8)k;
            it.mat = (u8)mat;
            it.qual = 3;
            const std::string n = itemName(E_WEAPON, it);
            if (!hit(n)) continue;
            bool on = false;
            for (const Item& q : g->arms) on |= q.kind == k && q.mat == mat;
            b.chips.push_back(Mk::chip(fmt("s:%d", art::sprHeld((int)weaponLook(k), 2, 0)), n, 0, act(GC_ARM, armId(k, mat, 3)), on));
        }
        b.chips.push_back(Mk::chip("shield", std::string(MAT_NAME[mat]) + "の盾", 0, act(GC_SHIELD, mat), g->shield == mat));
        {
            Block& q = m.add(Bk::Choice);
            q.text = "全部同時に使う";
            q.sub = "持っている武器がまわりに浮かんで戦います";
            q.chips.push_back(Mk::chip("", "切", 0, g->all ? act(GC_ALL, 0) : UAct{}, !g->all));
            q.chips.push_back(Mk::chip("", "入", 0, g->all ? UAct{} : act(GC_ALL, 1), g->all));
        }
        if (!g->arms.empty()) {
            m.title("sword", fmt("授けた武器 %d 本", (int)g->arms.size()));
            for (const Item& q : g->arms)
                m.item("sword", itemName(E_WEAPON, q), "押すと取り上げます", fmt("%.0f", itemPower(E_WEAPON, q)),
                    act(GC_ARM, armId(q.kind, q.mat, q.qual, q.mod)));
        }
    } else if (tab == 3) {
        auto wear = [&](int slot, const char* tt, const char* const* names, int from, int cnt2) {
            Block b;
            b.k = Bk::Chips;
            for (int k = from; k < cnt2; k++)
                if (hit(names[k])) b.chips.push_back(Mk::chip("", names[k], 0, act(GC_WEAR, wearId(slot, k)), g->wear[slot] == k));
            if (!b.chips.empty()) {
                m.title("people", tt);
                m.d.blocks.push_back(std::move(b));
            }
        };
        if (!beast) wear(0, "服", ON, 2, art::OUTFITS);
        wear(1, "帽子", HN, 0, art::HATS);
        wear(2, "背中", BN, 0, art::BACKS);
    } else if (tab == 4) {
        m.text("持たせると、敵に向かって投げます。1 回押すごとに 5 個ずつ増えます。", true);
        Block& b = m.add(Bk::Grid);
        for (int k = 1; k <= BOMBS; k++)
            if (hit(bombDef(k).name)) {
                Chip c = Mk::chip(fmt("bomb_%d", k), bombDef(k).name, 0, act(GC_BOMB, k | 5 << 8), g->bomb == k && g->bombs);
                c.sub = bombDef(k).note;
                b.chips.push_back(std::move(c));
            }
        if (g->bombs) m.row(fmt("bomb_%d", g->bomb), bombDef(g->bomb).name, fmt("残り %d 個", g->bombs));
    } else {
        for (int k = 0; k < STATUSES; k++)
            if (hit(STATUS_DEF[k].name)) {
                const bool on = s.on(*g, k);
                m.item(STATUS_DEF[k].icon, STATUS_DEF[k].name, STATUS_DEF[k].note,
                    on ? (g->until[k] < 0 ? "ずっと" : fmt("あと %d か月", g->until[k] - s.month())) : "", act(GC_STATUS, k), -1, on ? C_GOOD : 0);
            }
        m.text("下の「ずっと」は、神が取り上げるまで続きます。", true);
        Block& b = m.add(Bk::Chips);
        for (int k = 0; k < STATUSES; k++)
            b.chips.push_back(Mk::chip(STATUS_DEF[k].icon, std::string(STATUS_DEF[k].name) + " ずっと", 0, act(GC_STATUS, k, -1), g->until[k] < 0));
    }
}

// ------------------------------------------------------------ 住民にひらめきを送る (くわだて)
void pageIdea(Mk& m) {
    Sim& s = m.s;
    const u32 uid = (u32)m.d.req.a;
    const int i = s.byUid(uid);
    if (i < 0) {
        m.gone("この人は、もういません");
        return;
    }
    m.d.title = "ひらめきを送る";
    m.person(i);
    m.text("選んだくわだてを、この人が思いつきます。仲間が集まれば準備が始まり、うまくいくかどうかは人びと次第です。");
    m.item("idea", "本人にまかせる", "その人が一番やりたいことを始めます", "", toCmd(OP_IDEA, (i32)uid, 0), -1, C_GOLD);
    int cls = -1;
    for (int k = 1; k <= PLOTS; k++) {
        const PlotDef& d = plotDef(k);
        if (!d.on) continue;
        if (d.cls != cls) {
            cls = d.cls;
            m.title("idea", PLOT_CLASS[clamp(cls, 0, 9)]);
        }
        m.item(d.secret ? "eye" : "idea", d.name, d.win, fmt("%d人〜", d.lo), toCmd(OP_IDEA, (i32)uid, k), -1, d.secret ? C_VIO : 0);
    }
}
}  // namespace gb::app
