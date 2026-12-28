// 小さな部品の試験。絵も画面も使わず、数秒で終わる。
//   gbox_unit [名前の一部]      GBOX_DATA=assets/data の場所  GBOX_ASSETS=アイコンの束の場所 (なければ、その試験だけとばす)
// 終わりの番号 0 = 全部よし
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include <unistd.h>

#include "engine/audio/mixer.h"
#include "engine/core/bytes.h"
#include "engine/core/jobs.h"
#include "game/app/config.h"
#include "game/app/save.h"
#include "game/sim/data.h"
#include "game/sim/defs.h"
#include "game/sim/log.h"
#include "game/sim/powers.h"

using namespace gb;
using namespace gb::sim;

namespace {

int bad = 0, seen = 0;
const char* now = "";
void fail(const std::string& what) {
    bad++;
    if (bad <= 40) std::printf("  × %s: %s\n", now, what.c_str());
}
#define OK(cond, ...) \
    do { \
        seen++; \
        if (!(cond)) fail(fmt(__VA_ARGS__)); \
    } while (0)

std::string dirOf(const char* var, const char* other) {
    const char* d = std::getenv(var);
    return d ? d : other;
}
std::vector<u8> slurp(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    const std::string t = s.str();
    return {t.begin(), t.end()};
}

bool utf8(const std::string& s) {
    for (size_t i = 0; i < s.size();) {
        const u8 c = (u8)s[i];
        const int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (!n || i + (size_t)n > s.size()) return false;
        for (int k = 1; k < n; k++)
            if (((u8)s[i + (size_t)k] >> 6) != 2) return false;
        i += (size_t)n;
    }
    return true;
}

// ---- 表: 数がそろっていて、名前が重ならず、番号が範囲の中か
void data() {
    std::set<std::string> name;
    auto fresh = [&](const std::string& s, const char* what, int i) {
        OK(!s.empty() && utf8(s), "%s %d の名前が空か、こわれています", what, i);
        OK(name.insert(std::string(what) + s).second, "%s %d「%s」と同じ名前があります", what, i, s.c_str());
    };
    for (int i = 1; i <= TRAITS; i++) {
        const auto& t = trait(i);
        fresh(t.name, "特性", i);
        OK(t.cls >= 1 && t.cls <= TRAIT_CLASSES, "特性 %d の分類 %d", i, t.cls);
        for (int o : t.opp) OK(o >= 1 && o <= TRAITS && o != i, "特性 %d の反対 %d", i, o);
        for (auto& f : t.fx) OK(f.first < MODS, "特性 %d の効果 %d", i, f.first);
    }
    for (int i = 1; i <= PLOTS; i++) {
        const auto& t = plotDef(i);
        fresh(t.name, "くわだて", i);
        OK(t.lo >= 1 && t.lo <= t.hi && t.months > 0, "くわだて %d の人数か期間", i);
    }
    for (int i = 1; i < RULES; i++) {
        const auto& t = ruleDef(i);
        fresh(t.name, "ルール", i);
        OK(t.opt.size() >= 2 && t.def < t.opt.size(), "ルール %d の選択肢", i);
    }
    for (const auto& p : RULE_PACK)
        for (auto& [r, v] : p.set) OK(r >= 1 && r < RULES && v < ruleDef(r).opt.size(), "ルールのセット「%s」の %d", p.name, r);
    for (int i = 1; i <= ROADS; i++) fresh(roadDef(i).name, "道", i);
    for (int i = 1; i <= WAYS; i++) {
        const auto& w = wayDef(i);
        fresh(w.name, "枝", i);
        OK(w.road >= 1 && w.road <= ROADS && !w.pre.empty() && !w.post.empty(), "枝 %d の中身", i);
    }
    for (int i = 0; i < TECHS; i++) fresh(TECH_DEF[i].name, "技術", i);
    for (int w = 1; w <= WAYS; w++) {
        std::set<std::string> u;
        for (u32 t = 0; t < 60; t++) {
            const std::string s = tierName(w, 77, t);
            OK(!s.empty() && utf8(s), "枝 %d の段 %u の名前", w, t);
            u.insert(s);
        }
        OK(u.size() >= 30, "枝 %d の発明の名前が、60 段のうち %zu 種しかありません", w, u.size());
    }
}

// ---- 力と記録に使うアイコンが、束の中に本当にあるか
void icons() {
    const auto d = slurp(dirOf("GBOX_ASSETS", "build/assets/raw") + "/icons.gbi");
    if (d.empty()) {
        std::printf("  – icons: アイコンの束がないので、とばします\n");
        return;
    }
    ByteReader r(d);
    OK(r.pod<u32>() == 0x49584247u, "束の印が違います");
    const u32 n = r.pod<u32>();
    for (int i = 0; i < 6; i++) r.pod<u32>();
    std::set<std::string> have;
    for (u32 i = 0; i < n && r.ok; i++) have.insert(r.str());
    OK(r.ok && have.size() == n, "名前が %zu 個 (見出しは %u 個)", have.size(), n);
    auto need = [&](const std::string& s, const std::string& who) {
        if (s.empty() || s.starts_with("s:") || s.starts_with("f:")) return;
        OK(have.count(s), "%s のアイコン「%s」がありません", who.c_str(), s.c_str());
    };
    std::set<std::string> name;
    std::set<std::pair<int, int>> same;
    for (const auto& p : powers()) {
        need(p.icon, "力「" + p.name + "」");
        need(p.badge, "力「" + p.name + "」の印");
        OK(!p.name.empty() && utf8(p.name) && utf8(p.note), "力の名前");
        OK(name.insert(p.name).second, "力「%s」が 2 つあります", p.name.c_str());
        OK(same.insert({p.kind, p.arg}).second, "力「%s」と、同じ中身の力があります (種類 %d・中身 %d)", p.name.c_str(), p.kind, p.arg);
        OK(p.hi <= 0 || (p.lo <= p.r && p.r <= p.hi), "力「%s」の範囲 %g..%g..%g", p.name.c_str(), (f64)p.lo, (f64)p.r, (f64)p.hi);
    }
    for (int i = 0; i < LKS; i++)
        if (LK_ICON[i]) need(LK_ICON[i], fmt("記録 %d", i));
    for (int i = 0; i < FACS; i++) need(FAC_DEF[i].icon, FAC_DEF[i].name[0]);
    for (int i = 0; i < JOBS; i++) need(JOB_DEF[i].icon, JOB_DEF[i].name);
    for (int i = 0; i < STRATS; i++) need(STRAT_DEF[i].icon, STRAT_DEF[i].name);
    for (int i = 0; i < AGES; i++) need(AGE_DEF[i].icon, AGE_DEF[i].name);
    for (const auto& s : CREATURE_POWER) need(s.icon, s.name);
    for (const auto& s : STATUS_DEF) need(s.icon, s.name);
}

// ---- 書いて読む
void bytes() {
    ByteWriter w;
    w.pod((u32)7);
    w.str("あいう");
    w.vec(std::vector<u16>{1, 2, 3});
    w.str("");
    w.pod(2.5f);
    ByteReader r(w.buf);
    std::vector<u16> v;
    OK(r.pod<u32>() == 7 && r.str() == "あいう", "順に読めません");
    r.vec(v);
    OK(v.size() == 3 && v[2] == 3 && r.str().empty() && r.pod<f32>() == 2.5f && r.ok && !r.left(), "最後まで読めません");
    for (size_t n = 0; n < w.buf.size(); n++) {
        ByteReader q(w.buf.data(), n);
        q.pod<u32>();
        q.str();
        q.vec(v);
        q.str();
        q.pod<f32>();
        OK(!q.ok, "%zu バイトで切れているのに、気づきません", n);
    }
    ByteWriter h;
    h.pod(~0ull);
    ByteReader q(h.buf);
    std::vector<u64> big;
    q.vec(big);
    OK(!q.ok && big.empty(), "うその大きさで、メモリを取りました");
}
void zip() {
    Rng r(5);
    for (size_t n : {0u, 1u, 100u, 70000u, 900000u})
        for (int kind = 0; kind < 3; kind++) {
            std::vector<u8> a(n), b;
            for (size_t i = 0; i < n; i++) a[i] = kind == 0 ? 0 : kind == 1 ? (u8)r.next() : (u8)(i / 97);
            const auto z = zpack(a.data(), n);
            OK(zunpack(z.data(), z.size(), b) && a == b, "%zu バイト (種類 %d) が元に戻りません", n, kind);
        }
    std::vector<u8> a(5000), b;
    for (auto& x : a) x = (u8)r.below(9);
    const auto z = zpack(a.data(), a.size());
    for (size_t n = 0; n < z.size(); n += 3) OK(!zunpack(z.data(), n, b), "%zu バイトで切れているのに、読めました", n);
    for (int k = 0; k < 400; k++) {
        auto q = z;
        q[r.below((u32)q.size())] ^= (u8)(1 + r.below(255));
        (void)(zunpack(q.data(), q.size(), b) && b == a);
        seen++;
    }  // 落ちなければよい
    auto q = z;
    const u64 lie = 1ull << 31;
    std::memcpy(q.data(), &lie, 8);
    OK(!zunpack(q.data(), q.size(), b) && b.size() < 1u << 28, "うその大きさ (2 GB) を信じました");
}

// ---- 同じ種から同じ数。ここが変わると、前に作った世界の種が、別の世界になる
void rng() {
    Rng a(1), b(1), c(2);
    u64 h = 0;
    bool same = true, other = false;
    for (int i = 0; i < 1000; i++) {
        const auto x = a.next();
        same &= x == b.next();
        other |= x != c.next();
        h = (h ^ (u64)x) * 0x100000001b3ull;
    }
    OK(same && other, "同じ種で、違う数が出ます");
    int n[6]{};
    for (int i = 0; i < 60000; i++) {
        const f32 f = a.f();
        OK(f >= 0 && f < 1, "0〜1 の外: %g", (f64)f);
        const int k = a.irange(0, 5);
        if (k < 0 || k > 5) {
            fail(fmt("0〜5 の外: %d", k));
            break;
        }
        n[k]++;
    }
    for (int k : n) OK(k > 9500 && k < 10500, "かたよっています: %d / 10000", k);
    OK(h == 0xe28e2d6f4423278dull, "数の並びが変わりました: %016llx", (unsigned long long)h);
}
void jobs() {
    for (int workers : {0, 1, 3, 6}) {
        JobSystem js(workers, "unit");
        for (int n : {0, 1, 7, 1000, 40000}) {
            std::vector<std::atomic<int>> hit((size_t)n);
            std::atomic<bool> lane{true};
            js.parallelFor(n, 13, [&](int b, int e, int l) {
                if (l < 0 || l > workers) lane = false;
                for (int i = b; i < e; i++) hit[(size_t)i]++;
            });
            bool once = true;
            for (auto& h : hit) once &= h == 1;
            OK(once && lane, "%d 本・%d 個で、とばしたか重なりました", workers, n);
        }
    }
}

// ---- セーブのファイル: こわれていたら、必ず気づく
void save() {
    namespace fs = std::filesystem;
    const fs::path d = fs::temp_directory_path() / fmt("gbox-unit-%d", (int)::getpid());
    fs::create_directories(d);
    Rng r(9);
    app::SaveInfo s, t;
    s.path = (d / "a.gbs").string();
    s.name = "試しの世界";
    s.big = "大きな国";
    s.slot = 3;
    s.tick = 123456;
    s.pop = 777;
    s.level = 9;
    s.size = 256;
    s.thumb.assign(app::THUMB * app::THUMB, 0xff336699);
    std::vector<u8> raw(200000), out;
    for (auto& x : raw) x = (u8)r.below(20);
    std::string err;
    OK(app::writeSave(s, raw, err), "書けません: %s", err.c_str());
    OK(app::readInfo(s.path, t) && t.name == s.name && t.tick == s.tick && t.thumb == s.thumb, "見出しが読めません");
    OK(app::readSave(s.path, t, out, err) && out == raw, "中身が読めません: %s", err.c_str());
    const auto good = slurp(s.path);
    int missed = 0;
    for (int k = 0; k < 600; k++) {
        auto b = good;
        const size_t at = r.below((u32)(k % 3 ? b.size() : 4000));
        if (k % 5 == 4)
            b.resize(at);
        else
            b[at] ^= (u8)(1 << r.below(8));
        app::writeFile(s.path, b.data(), b.size());
        app::readInfo(s.path, t);
        if (app::readSave(s.path, t, out, err) && (out != raw || t.name != s.name || t.tick != s.tick)) missed++;
        seen++;
    }
    OK(!missed, "600 回こわして、%d 回気づきませんでした", missed);
    fs::remove_all(d);
}

// ---- 設定のファイル: 書いた物がそのまま戻る。力は並び順ではなく中身で覚える。めちゃくちゃなファイルでも落ちない
void config() {
    const std::string f = (std::filesystem::temp_directory_path() / fmt("gbox-unit-%d.cfg", (int)::getpid())).string();
    app::Config a, b;
    const int n = (int)powers().size();
    a.favPow = {0, 5, n - 1, 17};
    a.lastPow = {n / 2};
    a.master = .25f;
    a.gfx.quality = 2;
    a.favGift = {1ll << 40, 7};
    a.away = !a.away;
    OK(a.save(f), "書けません");
    b.load(f);
    OK(b.favPow == a.favPow && b.lastPow == a.lastPow && b.favGift == a.favGift && b.master == a.master && b.gfx.quality == 2 && b.away == a.away,
        "書いた物と違います");
    auto t = slurp(f);
    Rng r(4);
    for (int k = 0; k < 300; k++) {
        auto q = t;
        for (int i = 0; i < 6; i++) q[r.below((u32)q.size())] = (u8)r.next();
        app::writeFile(f, q.data(), q.size());
        app::Config c;
        c.load(f);
        OK(c.master >= 0 && c.master <= 1 && c.gfx.quality >= 0 && c.gfx.quality <= 2 && c.speed >= 1 && c.speed <= 5,
            "こわれた設定が、そのまま通りました");
        for (int i : c.favPow) OK(i >= 0 && i < n, "ない力 %d", i);
    }
    std::filesystem::remove(f);
}

// ---- 音: どんなに重ねても、数がこわれず、割れない
void mixer() {
    using namespace audio;
    auto m = std::make_unique<Mixer>();
    Rng r(3);
    std::vector<f32> o((size_t)BLOCK * 2 * 40);
    f32 top = 0;
    bool fine = true;
    for (int k = 0; k < 120; k++) {
        for (int i = 0; i < 12; i++) {
            Play p{};
            p.at = m->clock() + r.below(4000);
            p.note = true;
            p.what = (int)r.below(20);
            p.pitch = hz(r.range(20, 110));
            p.gain = r.f();
            p.pan = r.range(-1, 1);
            p.len = r.range(.02f, 2);
            p.bus = i & 1 ? Bus::Music : Bus::Sfx;
            m->play(p);
        }
        m->render(o.data(), (int)o.size() / 2);
        for (f32 v : o) {
            fine &= std::isfinite(v);
            top = tmax(top, std::abs(v));
        }
    }
    OK(fine, "数がこわれました");
    OK(top <= 1.f, "割れました: %.2f", (f64)top);
    OK(top > .02f, "音が出ていません: %.4f", (f64)top);
}

}  // namespace

int main(int argc, char** argv) {
    const std::string dir = dirOf("GBOX_DATA", "assets/data"), want = argc > 1 ? argv[1] : "";
    if (!loadData([&](const char* n) {
            const auto d = slurp(dir + "/" + n);
            return std::string(d.begin(), d.end());
        })) {
        std::printf("× データの表を読めません: %s\n", dir.c_str());
        return 1;
    }
    constexpr struct {
        const char* name;
        void (*fn)();
    } ALL[] = {{"data", data}, {"icons", icons}, {"bytes", bytes}, {"zip", zip}, {"rng", rng}, {"jobs", jobs}, {"save", save}, {"config", config},
        {"mixer", mixer}};
    for (auto& c : ALL)
        if (want.empty() || std::string(c.name).find(want) != std::string::npos) {
            now = c.name;
            const int b = bad, s = seen;
            const f64 t = nowSec();
            c.fn();
            std::printf("%s %-6s %6d か所  %.2f 秒\n", bad == b ? "○" : "×", c.name, seen - s, nowSec() - t);
        }
    std::printf(bad ? "おかしな所 %d\n" : "全部よし\n", bad);
    return bad ? 1 : 0;
}
