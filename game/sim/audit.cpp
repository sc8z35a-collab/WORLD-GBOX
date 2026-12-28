// つじつまの検査: 人・建物・街・国・倉庫・授け物が、たがいに正しくつながっているかを確かめる。試験で使う (遊んでいる間は呼ばない)
#include "game/sim/sim.h"

namespace gb::sim {

std::string Sim::audit() const {
    std::string out;
    int bad = 0;
    auto err = [&](const std::string& s) {
        if (++bad <= 14) out += "  - " + s + "\n";
    };
    auto num = [](auto v) { return std::to_string(v); };
    auto real = [](f32 v) { return std::isfinite(v); };
    auto okB = [&](int b) { return b >= 0 && b < (int)B.size() && B[(size_t)b].type; };
    auto okC = [&](int c) { return c >= 0 && c < (int)C.size() && C[(size_t)c].alive; };
    auto okN = [&](int n) { return n >= 0 && n < (int)N.size() && N[(size_t)n].alive; };
    if (P.size() != X.size()) err("P と X の数がちがう");
    if (P.size() > P.capacity() - 8 || A.size() > A.capacity() - 8 || B.size() > 30000 || S.size() > 12000 || C.size() > 4096
        || N.size() > (size_t)MAXN)
        err("予約した数をこえた: 人" + num(P.size()) + " 動物" + num(A.size()) + " 建物" + num(B.size()) + " 倉庫" + num(S.size()));

    // ---- 住民
    std::vector<int> folkOf(C.size(), 0), homeOf(B.size(), 0);
    std::map<u32, int> uids;
    int alive = 0;
    for (size_t i = 0; i < P.size(); i++) {
        const Person& p = P[i];
        if (!p.alive()) continue;
        alive++;
        const std::string me = "人" + num(i) + ": ";
        uids[p.uid]++;
        if (!real(p.pos.x) || !real(p.pos.y) || p.pos.x < -1 || p.pos.y < -1 || p.pos.x > (f32)w.w + 1 || p.pos.y > (f32)w.h + 1)
            err(me + "場所がおかしい " + num(p.pos.x) + "," + num(p.pos.y));
        if (p.hp <= 0 || p.hpMax <= 0) err(me + "体力が 0 なのに生きている " + num(p.hp) + "/" + num(p.hpMax));
        if (p.race >= art::RACES) err(me + "種族の番号 " + num(p.race));
        if (p.city != -1) {
            if (!okC(p.city))
                err(me + "ない街に住んでいる " + num(p.city));
            else {
                folkOf[(size_t)p.city]++;
                if (p.nation != C[(size_t)p.city].nation) err(me + "国が街とちがう " + num(p.nation) + "/" + num(C[(size_t)p.city].nation));
            }
        }
        if (p.nation != -1 && !okN(p.nation)) err(me + "ない国の人 " + num(p.nation));
        if (p.goal != -1 && (p.goal < 0 || p.goal >= (int)C.size())) err(me + "行き先の街 " + num(p.goal));
        if (p.home != -1) {
            if (!okB(p.home))
                err(me + "ない家 " + num(p.home));
            else {
                const Building& b = B[(size_t)p.home];
                homeOf[(size_t)p.home]++;
                if (b.type != BT_HOUSE) err(me + "家ではない建物に住んでいる");
                if (b.city != p.city) err(me + "よその街の家に住んでいる");
            }
        }
        if (p.work != -1) {
            if (!okB(p.work))
                err(me + "ない仕事場 " + num(p.work));
            else if (B[(size_t)p.work].city != p.city)
                err(me + "よその街の仕事場");
        }
        if (p.at >= 0) {
            if (!okB(p.at))
                err(me + "ない建物の中にいる " + num(p.at) + " (街" + num(p.city) + " 家" + num(p.home) + " 仕事場" + num(p.work) + " 行動"
                    + num(p.act) + " 印" + num(p.flags) + " 軍" + num(p.army) + " 行き先" + num(p.goal) + ")");
        } else if (p.at == -1 && !(p.flags & PF_OUT))
            err(me + "外にいるのに、外の一覧にいない");
        else if (p.at < -2)
            err(me + "いる所の番号 " + num(p.at));
        if (p.army != -1) {
            if (p.army < 0 || p.army >= (int)armies.size() || !armies[(size_t)p.army].alive)
                err(me + "ない軍にいる " + num(p.army));
            else if (std::find(armies[(size_t)p.army].men.begin(), armies[(size_t)p.army].men.end(), (i32)i) == armies[(size_t)p.army].men.end())
                err(me + "軍の名簿にいない");
        }
        if (((p.flags & PF_GIFT) != 0) != (gifts.count(p.uid) != 0))
            err(me + "授け物の印と中身が合わない (印 " + num((p.flags & PF_GIFT) != 0) + ")");
        if (p.job >= JOBS || (p.act >= (u8)Act::COUNT)) err(me + "仕事か行動の番号");
        const PersonX& x = X[i];
        if (x.culture >= (int)cultures.size() || x.religion >= (int)religions.size()) err(me + "文化か信仰の番号");
        if (x.plot != -1 && (x.plot < 0 || x.plot >= (int)plots.size())) err(me + "くわだての番号 " + num(x.plot));
    }
    if (alive != pop) err("人口の数 " + num(pop) + " が、生きている人 " + num(alive) + " とちがう");
    for (auto [u, n] : uids)
        if (n > 1) err("同じ番号の人が " + num(n) + " 人いる " + num(u));
    {
        std::vector<u8> seen(P.size(), 0);
        for (i32 i : out_) {
            if (i < 0 || i >= (int)P.size()) {
                err("外の一覧に、おかしな番号 " + num(i));
                continue;
            }
            if (seen[(size_t)i]++) err("外の一覧に 2 回いる 人" + num(i));
        }
        for (size_t i = 0; i < P.size(); i++)
            if (P[i].alive() && (P[i].flags & PF_OUT) && !seen[i]) err("人" + num(i) + ": 外の印があるのに、一覧にいない");
    }

    {
        std::vector<u8> seen(P.size(), 0);
        for (auto& e : evac_)
            for (i32 i : e.who)
                if (i >= 0 && i < (int)P.size()) seen[(size_t)i] = 1;
        for (size_t i = 0; i < P.size(); i++)
            if (P[i].alive() && P[i].at == -2 && !seen[i]) err("人" + num(i) + ": がれきの中のまま、出てくる順番に入っていない");
    }

    // ---- 空き番号: 2 回入っていないか、使っている物が入っていないか
    auto freeCheck = [&](const std::vector<i32>& f, size_t n, const char* name, auto used) {
        std::vector<u8> seen(n, 0);
        for (i32 k : f) {
            if (k < 0 || k >= (int)n) {
                err(std::string(name) + "の空き番号がおかしい " + num(k));
                continue;
            }
            if (seen[(size_t)k]++) err(std::string(name) + "の空き番号が 2 回ある " + num(k));
            if (used((size_t)k)) err(std::string(name) + "の空き番号を、まだ使っている " + num(k));
        }
    };
    std::vector<i32> gone(freeP.begin(), freeP.end());
    gone.insert(gone.end(), dead_.begin(), dead_.end());
    freeCheck(gone, P.size(), "人", [&](size_t k) { return P[k].alive(); });
    freeCheck({freeA.begin(), freeA.end()}, A.size(), "動物", [&](size_t k) { return A[k].alive(); });
    freeCheck({freeB.begin(), freeB.end()}, B.size(), "建物", [&](size_t k) { return B[k].type != 0; });
    freeCheck({freeS.begin(), freeS.end()}, S.size(), "倉庫", [&](size_t k) { return S[k].b >= 0; });

    // ---- 動物
    int ani = 0;
    for (size_t i = 0; i < A.size(); i++) {
        const Animal& a = A[i];
        if (!a.alive()) continue;
        ani++;
        const std::string me = "動物" + num(i) + ": ";
        if (!real(a.pos.x) || !real(a.pos.y) || a.pos.x < -3 || a.pos.y < -3 || a.pos.x > (f32)w.w + 3 || a.pos.y > (f32)w.h + 3)
            err(me + "場所がおかしい " + num(a.pos.x) + "," + num(a.pos.y));
        if (a.kind >= art::BEASTS || a.hp <= 0 || a.hpMax <= 0) err(me + "種類か体力 " + num(a.kind) + " " + num(a.hp) + "/" + num(a.hpMax));
        if (a.owner >= (int)N.size()) err(me + "持ち主 " + num(a.owner));
        if (((a.flags & PF_GIFT) != 0) != (gifts.count(a.uid) != 0)) err(me + "授け物の印と中身が合わない");
    }
    if (ani != beasts) err("動物の数 " + num(beasts) + " が、生きている数 " + num(ani) + " とちがう");

    // ---- 建物と土地
    std::vector<int> bldOf(C.size(), 0);
    std::vector<i32> tiles(B.size(), 0);
    for (size_t t = 0; t < w.occ.size(); t++)
        if (const u32 o = w.occ[t]) {
            if (o > B.size() || !B[(size_t)o - 1].type) {
                err("タイル" + num(t) + ": ない建物の番号 " + num(o - 1));
                continue;
            }
            const Building& b = B[(size_t)o - 1];
            const int x = (int)t % w.w, y = (int)t / w.w;
            tiles[(size_t)o - 1]++;
            if (x < b.x || y < b.y || x >= b.x + b.size || y >= b.y + b.size) err("タイル" + num(t) + ": 建物の外なのに番号がある");
        }
    std::vector<int> stOf(S.size(), -1);
    for (size_t k = 0; k < B.size(); k++) {
        const Building& b = B[k];
        if (!b.type) continue;
        const std::string me = "建物" + num(k) + " (" + num(b.type) + "/" + num(b.kind) + "/" + num(b.stage) + "): ";
        if (!okC(b.city)) {
            err(me + "ない街の建物 " + num(b.city));
            continue;
        }
        bldOf[(size_t)b.city]++;
        if (std::find(C[(size_t)b.city].bld.begin(), C[(size_t)b.city].bld.end(), (i32)k) == C[(size_t)b.city].bld.end()) err(me + "街の一覧にない");
        if (tiles[k] != b.size * b.size) err(me + "占めるマスの数 " + num(tiles[k]));
        if (b.stage < 1 || b.stage > STAGES || b.hp == 0 || b.hp > b.hpMax) err(me + "段階か耐久度 " + num(b.hp) + "/" + num(b.hpMax));
        if (b.type == BT_HOUSE && (int)b.folk != homeOf[k]) err(me + "住む人の数 " + num(b.folk) + "/" + num(homeOf[k]));
        if (b.store != -1) {
            if (b.store < 0 || b.store >= (int)S.size())
                err(me + "倉庫の番号 " + num(b.store));
            else {
                if (S[(size_t)b.store].b != (i32)k) err(me + "倉庫の持ち主がちがう " + num(S[(size_t)b.store].b));
                if (stOf[(size_t)b.store] >= 0) err(me + "同じ倉庫を 2 つの建物が使っている");
                stOf[(size_t)b.store] = (int)k;
            }
        }
    }
    for (size_t k = 0; k < S.size(); k++)
        if (S[k].b >= 0 && stOf[k] < 0) err("倉庫" + num(k) + ": 建物がない " + num(S[k].b));

    // ---- 街と国
    for (size_t k = 0; k < C.size(); k++) {
        const City& c = C[k];
        if (!c.alive) continue;
        const std::string me = "街" + num(k) + " " + c.name + ": ";
        if (!okN(c.nation)) {
            err(me + "ない国 " + num(c.nation));
            continue;
        }
        const Nation& n = N[(size_t)c.nation];
        if (std::count(n.cities.begin(), n.cities.end(), (i32)k) != 1) err(me + "国の一覧にない");
        if ((int)c.folk.size() != folkOf[k]) err(me + "名簿の人数 " + num(c.folk.size()) + "/" + num(folkOf[k]));
        for (i32 i : c.folk)
            if (i < 0 || i >= (int)P.size() || !P[(size_t)i].alive() || P[(size_t)i].city != (i32)k) {
                err(me + "名簿に、いない人 " + num(i));
                break;
            }
        if ((int)c.bld.size() != bldOf[k]) err(me + "建物の数 " + num(c.bld.size()) + "/" + num(bldOf[k]));
        if (c.hall != -1 && (!okB(c.hall) || B[(size_t)c.hall].city != (i32)k)) err(me + "役場 " + num(c.hall));
        if (c.level < 1 || c.level > MAX_LEVEL) err(me + "Lv " + num(c.level));
        for (int r = 0; r < RES; r++)
            if (!real(c.res[r]) || c.res[r] < -.01f || c.res[r] > 1e9f) {
                err(me + "たくわえ " + num(r) + " = " + num(c.res[r]));
                break;
            }
        for (int f = 0; f < FLOWS; f++)
            if (!real(c.flow[f]) || c.flow[f] < 0 || !real(c.flowOk[f])) {
                err(me + "水電気ガス " + num(f) + " = " + num(c.flow[f]));
                break;
            }
        if (!real(c.gold) || !real(c.joy) || !real(c.loyalty) || !real(c.siege)) err(me + "お金か気持ち");
        for (i32 z : c.land)
            if (z < 0 || z >= (int)zone.size() || zone[(size_t)z] != (u16)(k + 1)) {
                err(me + "領土の番号 " + num(z));
                break;
            }
        int fac[FACS] = {};
        for (i32 b : c.bld)
            if (okB(b) && B[(size_t)b].type == BT_FAC && B[(size_t)b].done) fac[B[(size_t)b].kind]++;
        for (int f = 0; f < FACS; f++)
            if (fac[f] != c.fac[f]) {
                err(me + "施設の数 " + num(f) + ": " + num(c.fac[f]) + "/" + num(fac[f]));
                break;
            }
    }
    for (size_t z = 0; z < zone.size(); z++)
        if (zone[z] && !okC((int)zone[z] - 1)) {
            err("領土" + num(z) + ": ない街 " + num(zone[z] - 1));
            break;
        }
    for (size_t k = 0; k < N.size(); k++) {
        const Nation& n = N[k];
        if (!n.alive) continue;
        const std::string me = "国" + num(k) + " " + n.name + ": ";
        if (n.cities.empty()) err(me + "街がない");
        for (i32 c : n.cities)
            if (!okC(c) || C[(size_t)c].nation != (i32)k) {
                err(me + "街の一覧 " + num(c));
                break;
            }
        if (n.capital != -1 && (!okC(n.capital) || C[(size_t)n.capital].nation != (i32)k)) err(me + "都 " + num(n.capital));
        if (!real(n.gold) || !real(n.study) || !real(n.power)) err(me + "お金か研究の数");
    }
    for (size_t k = 0; k < armies.size(); k++) {
        const Army& a = armies[k];
        if (!a.alive) continue;
        for (i32 i : a.men)
            if (i < 0 || i >= (int)P.size() || !P[(size_t)i].alive() || P[(size_t)i].army != (i32)k) {
                err("軍" + num(k) + ": 名簿に、いない人 " + num(i));
                break;
            }
        if (!okN(a.nation)) err("軍" + num(k) + ": ない国 " + num(a.nation));
        if (!real(a.pos.x) || !real(a.pos.y)) err("軍" + num(k) + ": 場所");
    }

    // ---- 神の手・災い・飛び道具
    {
        std::map<u32, bool> live;
        for (auto& p : P)
            if (p.alive()) live[p.uid] = false;
        for (auto& a : A)
            if (a.alive()) live[a.uid] = true;
        for (auto& j : jumps)
            for (auto& p : j.p) live[p.uid] = false;
        for (auto& [u, g] : gifts) {
            auto it = live.find(u);
            if (it == live.end())
                err("授け物の持ち主がいない " + num(u));
            else if (it->second != g.beast)
                err("授け物の相手の種類がちがう " + num(u));
            if (g.empty()) err("空の授け物が残っている " + num(u));
            if (!real(g.spd) || !real(g.atk) || !real(g.def) || !real(g.vit) || !real(g.sum)) err("授け物の数 " + num(u));
        }
    }
    if (hazards.size() > 256 || shots.size() > 3000) err("災いか飛び道具が多すぎる " + num(hazards.size()) + "/" + num(shots.size()));
    for (auto& h : hazards)
        if (!real(h.pos.x) || !real(h.pos.y) || !real(h.r) || !real(h.p) || !real(h.life)) {
            err("災い " + num((int)h.kind) + " の数");
            break;
        }
    for (auto& s : shots)
        if (!real(s.pos.x) || !real(s.pos.y) || !real(s.vel.z) || !real(s.dmg)) {
            err("飛び道具の数");
            break;
        }
    if (bad > 14) out += "  ほか " + num(bad - 14) + " 件\n";
    return out;
}

}  // namespace gb::sim
