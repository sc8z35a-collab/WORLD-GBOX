// 情報ページを作る道具。pages.cpp = 相手 1 つのページ、pages_world.cpp = 世界と一覧のページ
#pragma once
#include "game/sim/powers.h"
#include "game/ui/doc.h"

namespace gb::app {
using namespace sim;
using ui::Bk;
using ui::Block;
using ui::Chip;
using ui::Doc;
using ui::Go;
using ui::PageReq;
using UAct = ui::Act;
using ULook = ui::Look;

constexpr u32 C_GOOD = 0x6fd39a, C_WARN = 0xf2c14e, C_BAD = 0xf07a6a, C_INFO = 0x79c9f2, C_GOLD = 0xf6cf6a, C_DIM = 0x9fb0c8, C_PINK = 0xf39ac0,
              C_VIO = 0xb79af5;
constexpr u32 S_BLUE = 0x2f9fd0, S_AMBER = 0xc58a12, S_LILAC = 0x8a7fd0, S_LEAF = 0x3fae66,
              S_ROSE = 0xd95f9c;  // グラフの線の色。濃紺の板の上で、色の見え方がちがう人にも見分けられることを計算で確かめた 5 色

inline UAct toPage(int kind, i32 a = 0, i32 b = 0, i32 c = 0) {
    UAct q;
    q.go = Go::Page;
    q.op = (u16)kind;
    q.a = a;
    q.b = b;
    q.c = c;
    return q;
}
inline UAct toLook(vec2 p) {
    UAct q;
    q.go = Go::Look;
    q.x = p.x;
    q.y = p.y;
    return q;
}
inline UAct toFollow(u32 uid, bool beast) {
    UAct q;
    q.go = Go::Follow;
    q.a = (i32)uid;
    q.b = beast;
    return q;
}
inline UAct toName(int kind, i32 id, const std::string& now) {
    UAct q;
    q.go = Go::Name;
    q.op = (u16)kind;
    q.a = id;
    q.s = now;
    return q;
}
inline UAct toCmd(int op, i32 a = 0, i32 b = 0, i32 c = 0, f32 x = 0, f32 r = 0) {
    UAct q;
    q.go = Go::Cmd;
    q.op = (u16)op;
    q.a = a;
    q.b = b;
    q.c = c;
    q.x = x;
    q.r = r;
    return q;
}
inline UAct toTab(int i) {
    UAct q;
    q.go = Go::Tab;
    q.a = i;
    return q;
}

std::string num(f64 v);     // 1,234 / 12.3万
std::string ym(i32 month);  // 123年 春
inline std::string pct(f32 v) { return fmt("%d%%", (int)(v * 100.f + .5f)); }
inline u32 grade(f32 v) { return v >= .6f ? C_GOOD : (v >= .3f ? C_WARN : C_BAD); }  // 多いほど良い物の色

struct Mk {  // ページを上から順に積む
    Sim& s;
    Doc& d;
    Block& add(Bk k) {
        d.blocks.emplace_back();
        d.blocks.back().k = k;
        return d.blocks.back();
    }
    void title(const std::string& icon, const std::string& text, const std::string& val = "", const UAct& act = {}) {
        Block& b = add(Bk::Title);
        b.icon = icon;
        b.text = text;
        b.val = val;
        b.act = act;
    }
    void text(const std::string& t, bool weak = false, const std::string& icon = "", u32 col = 0) {
        Block& b = add(Bk::Text);
        b.text = t;
        b.v = weak ? 1.f : 0.f;
        b.icon = icon;
        b.col = col;
    }
    Block& row(const std::string& icon, const std::string& text, const std::string& val, const UAct& act = {}, u32 col = 0) {
        Block& b = add(Bk::Row);
        b.icon = icon;
        b.text = text;
        b.val = val;
        b.act = act;
        b.col = col;
        return b;
    }
    Block& bar(const std::string& icon, const std::string& text, const std::string& val, f32 v, u32 col) {
        Block& b = add(Bk::Bar);
        b.icon = icon;
        b.text = text;
        b.val = val;
        b.v = sat(v);
        b.col = col;
        return b;
    }
    Block& item(const std::string& icon, const std::string& text, const std::string& sub, const std::string& val = "", const UAct& act = {},
        f32 v = -1, u32 col = 0) {
        Block& b = add(Bk::Item);
        b.icon = icon;
        b.text = text;
        b.sub = sub;
        b.val = val;
        b.act = act;
        b.v = v;
        b.col = col;
        return b;
    }
    Block& tabs(std::initializer_list<const char*> names) {
        Block& b = add(Bk::Tabs);
        int i = 0;
        for (const char* n : names) {
            Chip c;
            c.text = n;
            c.on = d.req.tab == i;
            c.act = toTab(i++);
            b.chips.push_back(std::move(c));
        }
        return b;
    }
    static Chip chip(const std::string& icon, const std::string& text, u32 col = 0, const UAct& act = {}, bool on = false) {
        Chip c;
        c.icon = icon;
        c.text = text;
        c.col = col;
        c.act = act;
        c.on = on;
        return c;
    }
    // 相手へのリンク
    ULook man(int i) const;
    ULook manOf(const Grave& g) const;
    ULook beast(int kind) const;
    void person(int i, const std::string& val = "", const std::string& sub = "");
    void someone(u32 uid, const std::string& role);  // someone: 生きていても、亡くなっていても出せる
    Block& city(int ci, const std::string& val = "");
    Block& nation(int ni, const std::string& val = "", const std::string& sub = "");
    void event(const LogRec& r, bool year = true);
    void events(const std::function<bool(const LogRec&)>& f, int max, const char* empty);  // 新しい順
    int nationByUid(u32 uid) const {
        for (size_t k = 0; k < s.N.size(); k++)
            if (s.N[k].alive && s.N[k].uid == uid) return (int)k;
        return -1;
    }
    int cityByUid(u32 uid) const {
        for (size_t k = 0; k < s.C.size(); k++)
            if (s.C[k].alive && s.C[k].uid == uid) return (int)k;
        return -1;
    }
    UAct linkOf(i32 name) const;  // 台帳の番号から、その相手のページへ
    void gone(const std::string& what) {
        d.ok = false;
        d.title = what;
        text(what, true);
    }
};
ULook sprLook(int spr, int nation = -1);
inline std::string flagOf(const Nation& n) { return ui::flagIcon(n.col0, n.col1, n.banner); }
ui::Chip giftChip(int cls, int id);  // 神の手の中身の名前と絵 (世界に触れない)
extern const char* const PLOT_CLASS[10];

void pageMan(Mk& m);
void pageBeast(Mk& m);
void pageCity(Mk& m);
void pageNation(Mk& m);
void pageHouse(Mk& m);
void pageTile(Mk& m);
void pageArmy(Mk& m);
void pageFamily(Mk& m);
void pageGift(Mk& m);
void pageIdea(Mk& m);
void pageWorld(Mk& m);
void pageNations(Mk& m);
void pageCities(Mk& m);
void pagePeople(Mk& m);
void pageLog(Mk& m);
void pageEvent(Mk& m);
void pageStats(Mk& m);
void pagePlots(Mk& m);
void pagePlot(Mk& m);
void pageWars(Mk& m);
void pageCults(Mk& m);
void pageFaiths(Mk& m);
void pageRuins(Mk& m);
void pageColonies(Mk& m);
void pageNews(Mk& m);
void pageRules(Mk& m);
void pageRoads(Mk& m);
void pageLevels(Mk& m);
void pageWild(Mk& m);
void pageWonders(Mk& m);
}  // namespace gb::app
