#include "game/app/host.h"

#include <ctime>
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "engine/core/bytes.h"
#include "game/art/avg_colors.h"
#include "game/sim/powers.h"
#include "game/view/chunks.h"

namespace gb::app {
using namespace sim;
namespace {
i32 threadId() { return (i32)syscall(SYS_gettid); }
i64 wall() { return (i64)std::time(nullptr); }
constexpr u32 OPS = 0x4f584247;  // "GBXO"
void putCmd(ByteWriter& o, const Cmd& c) {
    ByteWriter b;
    b.pod(c.tick);
    b.pod(c.op);
    b.pod(c.a);
    b.pod(c.b);
    b.pod(c.c);
    b.pod(c.x);
    b.pod(c.y);
    b.pod(c.r);
    b.pod(c.x2);
    b.pod(c.y2);
    b.str(c.s);
    o.pod(OPS);
    o.pod((u32)b.buf.size());
    o.raw(b.buf.data(), b.buf.size());
}
std::vector<Cmd> getCmds(const std::vector<u8>& f) {  // 途中で切れていたら、そこまで
    std::vector<Cmd> v;
    ByteReader r(f);
    while (r.left() >= 8) {
        if (r.pod<u32>() != OPS) break;
        const u32 n = r.pod<u32>();
        if (n > r.left()) break;
        ByteReader b(r.p, n);
        r.p += n;
        Cmd c;
        b.pod(c.tick);
        b.pod(c.op);
        b.pod(c.a);
        b.pod(c.b);
        b.pod(c.c);
        b.pod(c.x);
        b.pod(c.y);
        b.pod(c.r);
        b.pod(c.x2);
        b.pod(c.y2);
        c.s = b.str();
        if (!b.ok) break;
        v.push_back(std::move(c));
    }
    return v;
}
}  // namespace

void Host::start(const std::string& dir, int workers) {
    dir_ = dir;
    workers_ = workers;
    quit_ = false;
    i64 old = INT64_MAX;
    for (int i = 1; i <= AUTOS; i++) {
        SaveInfo s;
        const bool ok = readInfo(slotPath(dir, SK_AUTO, i), s);
        const i64 t = ok ? s.when : -1;
        if (t < old) {
            old = t;
            autoAt_ = i;
        }
    }  // 一番古い物から上書きする
    wr_ = std::thread([this] { writer(); });
    th_ = std::thread([this] { run(); });
}
void Host::stop() {
    if (!th_.joinable()) return;
    {
        std::lock_guard l(m_);
        quit_ = true;
    }
    cv_.notify_all();
    th_.join();
    { std::lock_guard l(m_); }
    wcv_.notify_all();
    wr_.join();
}
void Host::push(const Cmd& c) {
    {
        std::lock_guard l(m_);
        in_.cmds.push_back(c);
    }
    cv_.notify_all();
}
void Host::look(view::ViewReq q) {
    {
        std::lock_guard l(m_);
        in_.view = std::move(q);
        in_.viewNew = true;
    }
}  // 起こさない。次の回か、次の一休みで見る
void Host::speed(int s) {
    speed_ = clamp(s, 0, 5);
    cv_.notify_all();
}
void Host::page(const ui::PageReq& q) {
    {
        std::lock_guard l(m_);
        in_.page = q;
        in_.pageNew = true;
    }
    cv_.notify_all();
}
void Host::make(const NewWorld& n) {
    {
        std::lock_guard l(m_);
        Job j;
        j.k = Job::Make;
        j.n = n;
        in_.jobs.push_back(j);
        out_.st.phase = Phase::Making;
        out_.st.progress = 0;
        out_.st.note = "準備中";
    }
    cv_.notify_all();
}
void Host::load(const std::string& path) {
    {
        std::lock_guard l(m_);
        Job j;
        j.k = Job::Load;
        j.path = path;
        in_.jobs.push_back(j);
        out_.st.phase = Phase::Making;
        out_.st.progress = 0;
        out_.st.note = "読みこみ中";
    }
    cv_.notify_all();
}
void Host::close() {
    {
        std::lock_guard l(m_);
        Job j;
        j.k = Job::Close;
        in_.jobs.push_back(j);
    }
    cv_.notify_all();
}
void Host::save(SlotKind k, int slot, bool quiet) {
    {
        std::lock_guard l(m_);
        Job j;
        j.k = Job::Save;
        j.sk = k;
        j.slot = slot;
        j.quiet = quiet;
        in_.jobs.push_back(j);
    }
    cv_.notify_all();
}
void Host::away(bool on, int sp) {
    awaySpeed_ = clamp(sp, 0, 5);
    away_ = on;
    beat_ = true;
    cv_.notify_all();
}
void Host::resend() {
    {
        std::lock_guard l(m_);
        in_.again = true;
    }
    cv_.notify_all();
}
void Host::owe(i64 t) {
    debt_ = tmax<i64>(0, t);
    if (t <= 0) rush_ = false;
    cv_.notify_all();
}
void Host::film() {
    {
        std::lock_guard l(m_);
        in_.film = true;
    }
    cv_.notify_all();
}
void Host::take(Out& o) {
    std::lock_guard l(m_);
    o.snaps.swap(out_.snaps);
    out_.snaps.clear();
    o.fresh.swap(out_.fresh);
    out_.fresh.clear();
    if (out_.doc) o.doc = std::move(out_.doc);
    out_.doc = nullptr;
    if (out_.film) o.film = std::move(out_.film);
    out_.film = nullptr;
    for (auto& n : out_.notices) o.notices.push_back(std::move(n));
    out_.notices.clear();
    out_.st.saving = writing_ || !writes_.empty();
    out_.st.debt = debt_;
    o.st = out_.st;
}
Status Host::status() {
    std::lock_guard l(m_);
    out_.st.debt = debt_;
    return out_.st;
}
std::string Host::lines() {
    std::lock_guard l(m_);
    return lines_;
}
void Host::tell(Notice::K k, const std::string& s) {
    std::lock_guard l(m_);
    if (out_.notices.size() < 24) {
        Notice n;
        n.kind = k;
        n.text = s;
        out_.notices.push_back(std::move(n));
    }
}
bool Host::flushSaves(f64 sec) {
    const f64 end = nowSec() + sec;
    while (nowSec() < end) {
        {
            std::lock_guard l(m_);
            if (in_.jobs.empty() && writes_.empty() && !writing_) return true;
        }
        usleep(4000);
    }
    return false;
}

// ------------------------------------------------------------ 前の続き
Host::Session Host::session() const {
    Session s;
    std::vector<u8> f;
    if (!readFile(dir_ + "/session.bin", f)) return s;
    ByteReader r(f);
    if (r.pod<u32>() != OPS) return s;
    s.base = r.str();
    s.name = r.str();
    r.pod(s.tick);
    r.pod(s.when);
    r.pod(s.speed);
    s.outside = r.pod<u8>() != 0;
    SaveInfo i;
    s.ok = r.ok && !s.base.empty() && readInfo(s.base, i);
    return s;
}
void Host::resume(const Session& s, i64 owe) {
    {
        std::lock_guard l(m_);
        Job j;
        j.k = Job::Load;
        j.path = s.base;
        j.upto = s.tick;
        j.owe = owe;
        in_.jobs.push_back(j);
        out_.st.phase = Phase::Making;
        out_.st.progress = 0;
        out_.st.note = "続きを開いています";
    }
    cv_.notify_all();
}
std::vector<Cmd> Host::readOps(const std::string& path) {
    std::vector<u8> f;
    readFile(path, f);
    return getCmds(f);
}
void Host::forget() {
    ::unlink((dir_ + "/session.bin").c_str());
    ::unlink((dir_ + "/ops.bin").c_str());
}

// ------------------------------------------------------------ 地図の絵
void Host::picture(const World& w, int n, std::vector<u32>& o) {
    o.assign((size_t)(n * n), 0xff000000u);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            const int X = tmin(w.w - 1, (int)(((f32)x + .5f) * (f32)w.w / (f32)n)),
                      Y = tmin(w.h - 1, (int)(((f32)(n - 1 - y) + .5f) * (f32)w.h / (f32)n)), t = w.at(X, Y);
            Color c;
            if (w.water(t)) {
                const f32 d = sat((f32)(w.sea - w.height[(size_t)t]) / 40.f);
                c = mix(Color(0x57b6c8), Color(0x173f78), d);
            } else {
                c = Color(art::AVG_GROUND[(int)w.groundOf(t)]);
                const u16 ob = w.obj[(size_t)t];
                if (isTree(ob)) c = mix(c, Color(art::AVG_TREE[treeType(ob)]), .55f);
                const int hr = w.in(X + 2, Y + 2) ? w.height[(size_t)w.at(X + 2, Y + 2)] : w.height[(size_t)t];
                c = scaleColor(c, clamp(1.f + (f32)(hr - w.height[(size_t)t]) * .02f, .7f, 1.35f));
                if (w.occ[(size_t)t]) c = mix(c, Color(0xf0e2c8), .7f);
            }
            o[(size_t)(y * n + x)] = c.packed() | 0xff000000u;
        }
}
void Host::miniMap(const Sim& s, int n, std::vector<u32>& o) {
    const World& w = s.w;
    picture(w, n, o);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            const int X = tmin(w.w - 1, (int)(((f32)x + .5f) * (f32)w.w / (f32)n)),
                      Y = tmin(w.h - 1, (int)(((f32)(n - 1 - y) + .5f) * (f32)w.h / (f32)n)), na = s.nationAt(X, Y);
            if (na < 0) continue;
            u32& q = o[(size_t)(y * n + x)];
            const Color c =
                mix(Color((int)(q & 255), (int)(q >> 8 & 255), (int)(q >> 16 & 255)), Color(s.N[(size_t)na].col0), w.water(w.at(X, Y)) ? .18f : .34f);
            q = c.packed() | 0xff000000u;
        }
}

// ------------------------------------------------------------ 計算の流れ
void Host::run() {
    pthread_setname_np(pthread_self(), "gbox-sim");
    js_ = std::make_unique<JobSystem>(workers_, "gbox-job");
    {
        std::lock_guard l(m_);
        tids_.push_back(threadId());
        for (int t : js_->tids()) tids_.push_back((i32)t);
    }
    f64 next = nowSec(), docAt = 0, lag = .002, gap = .1;
    bool dirty = true;
    i64 rate0 = 0;
    f64 rateAt = nowSec();
    f32 worst = 0, mean = 0;
    f64 alive = bootSec();  // 眠っていた時間も数える時計
    for (;;) {
        In in;
        bool full = false;
        {
            std::unique_lock l(m_);
            const int sp = away_ ? awaySpeed_.load() : speed_.load();
            const bool run = have_ && (sp > 0 || (debt_ > 0 && away_));
            const f64 now = nowSec();
            const bool rest = have_ && !away_ && !feed_.allSent() && out_.fresh.size() <= 40,
                       hurry = rush_ && debt_ > 0 && run;  // rest: まだ渡していない地面がある / hurry: 休まず追いつく
            const f64 until = rest || hurry ? now : (run ? next : now + (have_ && !away_ ? .05 : .5));
            if (!quit_ && in_.cmds.empty() && in_.jobs.empty() && !in_.pageNew && !in_.film && !in_.again && !beat_ && until > now)
                cv_.wait_for(l, std::chrono::duration<f64>(until - now));
            if (quit_) break;
            std::swap(in, in_);
            full = out_.fresh.size() > 40 || out_.snaps.size() > 12;  // 画面の側が受けとっていないときは、作りためない
        }
        for (const Job& j : in.jobs) {
            doJob(j);
            dirty = true;
            next = rateAt = nowSec();
            alive = bootSec();
            rate0 = sim_ ? sim_->tick : 0;
            lag = .002;
            docAt = 0;
        }
        if (in.viewNew) view_ = std::move(in.view);
        if (in.pageNew) {
            page_ = in.page;
            docAt = 0;
        }
        if (!have_) continue;
        Sim& s = *sim_;
        if (in.film) roll();
        if (in.again) {
            feed_.attach(&s);
            dirty = true;
        }
        const bool out = away_;
        const int sp0 = out ? awaySpeed_.load() : speed_.load(), sp = debt_ > 0 && sp0 > 0 ? 5 : sp0;
        {
            const f64 b = bootSec();
            if (out && sp0 > 0 && b - alive > 5) debt_ = tmin<i64>(debt_ + (i64)((b - alive) * 10 * sp0), 24ll * 3600 * 10 * sp0);
            alive = b;
        }  // 画面の外で、スマホがアプリごと眠っていた分は、後で追いつく
        for (const Cmd& c : in.cmds) s.push(c);
        if (!in.cmds.empty()) {
            if (sp == 0) {
                s.flush();
                dirty = true;
            }
        }
        const f64 now = nowSec();
        bool stepped = false;
        f64 due = now, dt = .1;
        if (rush_ && debt_ > 0 && sp > 0) {  // 休まず一気に進める。絵は 1 秒に 20 枚ほどにする
            const f64 end = now + .045;
            do {
                s.step();
                debt_--;
                s.fx.clear();
                s.tell.clear();
            } while (debt_ > 0 && nowSec() < end);
            stepped = true;
            dt = .05;
            due = nowSec();
            next = nowSec() + .1;
            if (debt_ <= 0) rush_ = false;
        } else if (sp > 0 && now >= next - .0004) {
            dt = .1 / sp / clamp((f64)heat_.load(), .1, 1.);
            s.step();
            stepped = true;
            if (debt_ > 0) debt_--;
            const f64 t1 = nowSec(), took = t1 - now;
            mean += ((f32)(took * 1000) - mean) * .05f;
            worst = tmax(worst * .995f, (f32)(took * 1000));
            gap += (tmax(dt, took * 1.05) - gap) * .15;
            lag = tmax(lag * .985, tmin(.12, t1 - next + .001));
            due = next + lag;
            next += dt;
            if (next < t1 - dt) next = t1;  // 間に合わないときは、追いかけない
        }
        if (!demo_ && !s.done.empty() && s.done.size() != wrote_) journal();
        if (stepped || dirty) {
            news();
            if (out) {
                s.fx.clear();
                s.tell.clear();
            } else if (!full || dirty) {
                auto o = std::make_shared<view::Snap>();
                feed_.snap(view_, *o);
                o->due = due;
                o->dt = (f32)(stepped ? tmax(dt, gap) : .1);
                o->speed = tmax(1, sp);
                o->moving = sp > 0;
                std::lock_guard l(m_);
                out_.snaps.push_back(std::move(o));
            }
            dirty = false;
        }
        if (!out && !full) {
            view::Fresh f;
            feed_.fresh(view_, f, feed_.allSent() ? 24 : 96, 16);
            if (!f.tiles.empty() || !f.statics.empty() || f.owner) {
                std::lock_guard l(m_);
                out_.fresh.push_back(std::move(f));
            }
        }
        const f64 t = nowSec();
        if (!out && page_.kind && t >= docAt) {
            auto d = std::make_shared<ui::Doc>(makeDoc(s, page_));
            docAt = nowSec() + tmax(.12, (nowSec() - t) * 8);
            std::lock_guard l(m_);
            out_.doc = std::move(d);
        }  // 重いページほど、作り直す間をあける
        if (t - rateAt >= 1) {
            std::lock_guard l(m_);
            out_.st.rate = (f32)((f64)(s.tick - rate0) / (t - rateAt));
            out_.st.tickMs = mean;
            out_.st.tickMax = worst;
            out_.st.undo = (int)s.undo.size();
            rate0 = s.tick;
            rateAt = t;
            lines_ = fmt("%lld年 %s ・ 人口 %d人%s%s", (long long)s.year(), (const char*[]){"春", "夏", "秋", "冬"}[s.moy() / 3], s.pop,
                lastNews_.empty() ? "" : " ・ ", lastNews_.c_str());
        }
        if (demo_) continue;
        if (sp > 0) played += stepped ? dt : 0;
        if (sp > 0 && t - lastAuto_ > autoSec) {
            Job j;
            j.k = Job::Save;
            j.sk = SK_AUTO;
            j.slot = autoAt_;
            j.quiet = true;
            if (saveNow(j)) autoAt_ = autoAt_ % AUTOS + 1;
            lastAuto_ = nowSec();
            next = tmax(next, nowSec() - .1);
        }
        if (beat_.exchange(false) || t - lastBeat_ > 5) {
            lastBeat_ = t;
            Write q;
            q.quiet = true;
            ByteWriter b;
            b.pod(s.tick);
            b.pod(wall());
            b.pod((i32)sp0);
            b.pod((u8)out);
            q.ops = std::move(b.buf);
            std::lock_guard l(m_);
            if (writes_.size() < 6) {
                writes_.push_back(std::move(q));
                wcv_.notify_all();
            }
        }
    }
    sim_.reset();
    js_.reset();
}

void Host::news() {  // 大きな事件を、画面の知らせと通知の 1 行にする
    History& g = sim_->log;
    if (g.rec.empty() || g.next == seen_) return;
    std::vector<Notice> v;
    for (size_t i = g.rec.size(); i-- > 0;) {
        const LogRec& r = g.rec[i];
        if (r.id < seen_) break;
        if (r.big >= 4 || (r.big == 3 && (r.kind == LK_GOD || r.kind == LK_WAR || r.kind == LK_BOSS))) {
            Notice n;
            n.kind = Notice::Big;
            n.text = g.text(r);
            n.icon = LK_ICON[r.kind];
            n.at = {(f32)r.x, (f32)r.y};
            n.id = r.id;
            v.push_back(std::move(n));
            if (v.size() >= 4) break;
        }
    }
    seen_ = g.next;
    if (v.empty()) return;
    std::lock_guard l(m_);
    lastNews_ = v.front().text;
    if (!away_)
        for (size_t i = v.size(); i-- > 0;)
            if (out_.notices.size() < 24) out_.notices.push_back(v[i]);
}

void Host::roll() {  // タイムラプスの写し
    const Sim& s = *sim_;
    auto f = std::make_shared<Film>();
    f->world = worldNo_;
    f->w = s.w.w;
    f->h = s.w.h;
    f->name = s.worldName;
    f->frames = s.log.lapse;
    for (const LogRec& r : s.log.rec)
        if (r.big >= 4) f->caps.push_back({r.month / YM, s.log.text(r), LK_ICON[r.kind]});
    std::lock_guard l(m_);
    out_.film = std::move(f);
}
void Host::ready(bool fresh) {
    Sim& s = *sim_;
    feed_.attach(&s);
    have_ = true;
    worldNo_++;
    seen_ = s.log.next;
    wrote_ = s.done.size();
    lastAuto_ = lastBeat_ = nowSec();
    view_ = {};
    lastNews_.clear();
    logf("世界を用意しました: %dx%d・%lld 年・%d 人%s", s.w.w, s.w.h, (long long)(s.tick / YEAR), s.pop, fresh ? "・新しい世界" : "");
    std::lock_guard l(m_);
    out_.snaps.clear();
    out_.fresh.clear();
    out_.doc = nullptr;
    Status& t = out_.st;
    t.phase = Phase::Ready;
    t.progress = 1;
    t.note.clear();
    t.name = s.worldName;
    t.w = s.w.w;
    t.h = s.w.h;
    t.world = worldNo_;
    t.debt = 0;
}

void Host::doJob(const Job& j) {
    auto prog = [this](f32 p, const char* s) {
        std::lock_guard l(m_);
        out_.st.progress = p;
        out_.st.note = s;
    };
    if (j.k == Job::Save) {
        if (!have_ || demo_) return;
        Job q = j;
        if (q.sk == SK_AUTO && q.slot <= 0) {
            q.slot = autoAt_;
            autoAt_ = autoAt_ % AUTOS + 1;
        }
        saveNow(q);
        return;
    }  // 番号のない自動セーブは、順番に使う
    have_ = false;
    debt_ = 0;
    rush_ = false;
    page_ = {};
    demo_ = j.k == Job::Make && j.n.demo;
    if (j.k == Job::Close) {
        sim_.reset();
        forget();
        std::lock_guard l(m_);
        out_.st.phase = Phase::Empty;
        out_.snaps.clear();
        out_.fresh.clear();
        out_.doc = nullptr;
        return;
    }
    {
        std::lock_guard l(m_);
        out_.st.phase = Phase::Making;
        out_.snaps.clear();
        out_.fresh.clear();
        out_.doc = nullptr;
    }
    sim_ = std::make_unique<Sim>();
    Sim& s = *sim_;
    if (j.k == Job::Make) {
        s.create(j.n.gen, *js_, prog, j.n.pace, j.n.startLv, j.n.people);
        if (!j.n.name.empty()) s.worldName = j.n.name;
        if (j.n.pack > 0) {
            Cmd c;
            c.op = OP_PACK;
            c.a = j.n.pack;
            s.push(c);
            s.flush();
        }
        played = 0;
        ready(true);
        if (demo_) return;
        Job a;
        a.k = Job::Save;
        a.sk = SK_AUTO;
        a.slot = autoAt_;
        a.quiet = true;
        if (saveNow(a)) autoAt_ = autoAt_ % AUTOS + 1;
        return;  // 作った直後の姿も残す
    }
    SaveInfo i;
    std::vector<u8> raw;
    std::string err;
    prog(.1f, "読みこみ中");
    bool ok = readSave(j.path, i, raw, err);
    if (ok) {
        prog(.5f, "世界を組み立てています");
        ByteReader r(raw);
        ok = s.load(r, *js_);
        if (!ok) err = "このセーブは読めません";
    }
    if (!ok) {
        sim_.reset();
        std::lock_guard l(m_);
        out_.st.phase = Phase::Failed;
        out_.st.note = err;
        Notice n;
        n.kind = Notice::Error;
        n.text = err;
        out_.notices.push_back(n);
        return;
    }
    if (j.upto > s.tick) {  // 急に終わったときの続き。最後のセーブから、神の操作の記録どおりに計算し直す
        const auto ops = readOps(dir_ + "/ops.bin");
        size_t k = 0;
        const i64 from = s.tick, to = tmin(j.upto, from + 40000);
        while (k < ops.size() && ops[k].tick < from) k++;
        while (s.tick < to || k < ops.size()) {
            bool any = false;
            while (k < ops.size() && ops[k].tick <= s.tick) {
                s.push(ops[k++]);
                any = true;
            }
            if (any) s.flush();
            if (s.tick >= to) {
                if (k >= ops.size() || ops[k].tick > to + 40000) break;
            }
            s.step();
            s.fx.clear();
            s.tell.clear();
            if (s.tick % 64 == 0) prog(.6f + .4f * (f32)(s.tick - from) / (f32)tmax<i64>(1, to - from), "最後の所まで計算し直しています");
        }
    }
    played = i.played;
    ready(false);
    debt_ = j.owe;
    {
        std::lock_guard l(m_);
        Notice n;
        n.kind = Notice::Loaded;
        n.text = fmt("「%s」を開きました", s.worldName.c_str());
        out_.notices.push_back(n);
    }
    Write q;
    q.main = true;
    q.quiet = true;
    q.s.path = j.path;
    q.s.name = s.worldName;
    q.s.tick = i.tick;
    {
        ByteWriter b;
        for (const Cmd& c : s.done)
            if (c.tick >= i.tick) putCmd(b, c);
        q.ops = std::move(b.buf);
    }
    std::lock_guard l(m_);
    writes_.push_back(std::move(q));
    wcv_.notify_all();  // このセーブを、続きの元にする
}

bool Host::saveNow(const Job& j) {
    Sim& s = *sim_;
    for (int k = 0; k < 64 && !s.safePoint(); k++) s.step();
    if (!s.safePoint()) return false;  // 保存できる区切りまで、少しだけ進める
    Write q;
    q.quiet = j.quiet;
    SaveInfo& i = q.s;
    i.path = slotPath(dir_, j.sk, j.slot);
    i.kind = j.sk;
    i.slot = j.slot;
    i.name = s.worldName;
    i.tick = s.tick;
    i.when = wall();
    i.pop = s.pop;
    i.level = s.topLevel;
    i.size = s.w.w;
    i.played = played;
    int best = -1;
    for (const City& c : s.C) i.cities += c.alive;
    for (size_t n = 0; n < s.N.size(); n++)
        if (s.N[n].alive) {
            i.nations++;
            if (best < 0 || s.N[n].pop > s.N[(size_t)best].pop) best = (int)n;
        }
    if (best >= 0) {
        i.big = s.N[(size_t)best].name;
        i.col = s.N[(size_t)best].col0;
    }
    miniMap(s, THUMB, i.thumb);
    ByteWriter o;
    o.buf.reserve(48u << 20);
    s.save(o);
    q.raw = std::move(o.buf);
    q.main = true;
    {
        ByteWriter b;
        for (const Cmd& c : s.done)
            if (c.tick >= s.tick) putCmd(b, c);
        q.ops = std::move(b.buf);
    }
    std::lock_guard l(m_);
    if (writes_.size() > 4) return false;
    writes_.push_back(std::move(q));
    wcv_.notify_all();
    return true;
}

void Host::journal() {  // 神の操作を、起きた回と一緒にすぐ残す
    Sim& s = *sim_;
    if (s.done.size() < wrote_) wrote_ = wrote_ >= 4000 ? wrote_ - 4000 : 0;
    ByteWriter b;
    for (size_t k = wrote_; k < s.done.size(); k++) putCmd(b, s.done[k]);
    wrote_ = s.done.size();
    if (b.buf.empty()) return;
    std::lock_guard l(m_);
    if (!writes_.empty() && writes_.back().s.slot < 0) {
        auto& v = writes_.back().ops;
        v.insert(v.end(), b.buf.begin(), b.buf.end());
        return;
    }  // まだ書いていない分があれば、まとめる
    Write q;
    q.quiet = true;
    q.s.slot = -1;
    q.ops = std::move(b.buf);
    writes_.push_back(std::move(q));
    wcv_.notify_all();
}

// ------------------------------------------------------------ 書きこみの流れ: セーブ、操作の記録、「まだ動いている」印
void Host::writer() {
    pthread_setname_np(pthread_self(), "gbox-save");
    std::string base, name;
    i64 tick = 0, when = 0;
    i32 sp = 1;
    u8 out = 0;
    auto mark = [&] {
        if (base.empty()) return;
        ByteWriter b;
        b.pod(OPS);
        b.str(base);
        b.str(name);
        b.pod(tick);
        b.pod(when);
        b.pod(sp);
        b.pod(out);
        writeFile(dir_ + "/session.bin", b.buf.data(), b.buf.size());
    };
    for (;;) {
        Write q;
        {
            std::unique_lock l(m_);
            writing_ = false;
            wcv_.wait(l, [&] { return !writes_.empty() || (quit_ && !th_.joinable()) || quit_; });
            if (writes_.empty()) return;
            q = std::move(writes_.front());
            writes_.pop_front();
            writing_ = true;
        }
        if (q.main) {
            if (!q.raw.empty()) {
                std::string err;
                if (!writeSave(q.s, q.raw, err)) {
                    logf("セーブできません: %s", err.c_str());
                    tell(Notice::Error, err);
                    continue;
                }
                logf("セーブしました: %s・%.1f MB", q.s.path.substr(q.s.path.find_last_of('/') + 1).c_str(), (f64)q.raw.size() / 1e6);
                if (!q.quiet) tell(Notice::Saved, "保存しました");
            }
            base = q.s.path;
            name = q.s.name;
            tick = tmax(tick, q.s.tick);
            if (!q.raw.empty()) tick = q.s.tick;
            when = wall();
            mark();
            writeFile(dir_ + "/ops.bin", q.ops.data(), q.ops.size());  // 新しいセーブより前の操作は、もういらない
        } else if (q.s.slot < 0) {
            const int fd = ::open((dir_ + "/ops.bin").c_str(), O_WRONLY | O_CREAT | O_APPEND, 0600);
            if (fd >= 0) {
                if (::write(fd, q.ops.data(), q.ops.size()) != (ssize_t)q.ops.size()) logf("操作の記録を書けませんでした");
                ::fdatasync(fd);
                ::close(fd);
            }
        } else {
            ByteReader r(q.ops);
            r.pod(tick);
            r.pod(when);
            r.pod(sp);
            r.pod(out);
            mark();
        }
    }
}
}  // namespace gb::app
