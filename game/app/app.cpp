#include "game/app/app.h"

#include <ctime>

#include "game/app/pages.h"
#include "game/sim/data.h"

namespace gb::app {
using namespace sim;
using render::Rect;
using view::Viewer;
namespace {
constexpr f32 SLOP = 9;  // 指がこれより動いたら、押すのではなくなぞっている (dp)
bool house(u32 spr) {
    static const u32 a = (u32)art::sprHouse(0, 1, 0), b = (u32)art::sprWonder((art::Wonder)(art::WONDERS - 1));
    return (spr & 0xffffu) >= a && (spr & 0xffffu) <= b;
}
}  // namespace

App::~App() {
    if (pre_.joinable()) pre_.join();
    host_.stop();
}

void App::init(Platform p, int workers, bool outside, bool stopped) {
    p_ = std::move(p);
    cfgPath_ = p_.dir + "/config.txt";
    cfg_.load(cfgPath_);
    speed_ = cfg_.speed;
    stopped_ = stopped;
    k_.sprite = [this](int id) -> const art::SpriteDef* { return r_ && r_->ready() ? r_->sprite(id) : nullptr; };
    const auto& L = powers();
    byTab_.resize((size_t)Tab::COUNT);
    for (size_t i = 0; i < L.size(); i++) byTab_[(size_t)L[i].tab].push_back((int)i);
    const u64 t = (u64)std::time(nullptr);
    new_.gen.seed = hash32((u32)t) % 1000000u;
    new_.gen.size = 384;
    new_.gen.civs = 7;
    host_.autoSec = cfg_.autoMin * 60;
    host_.start(p_.dir, workers);
    was_ = host_.session();
    if (was_.ok && outside && was_.outside && cfg_.away) {
        mine_ = away_ = leaving_ = true;
        scr_ = Scr::Play;
        awayYear_ = was_.tick / YEAR;
        host_.speed(0);
        host_.away(true, cfg_.awaySpeed);
        host_.resume(was_, missed());
    }  // 画面なしのまま、止まっていた分も進める
    else if (was_.ok) {
        resuming_ = mine_ = true;
        host_.speed(0);
        host_.resume(was_);
    }  // 題名の後ろに、前の世界の続きを映す
    else if (!outside)
        demo();
}
void App::attach(render::Renderer& r) {
    r_ = &r;
    sound_.init((int)std::thread::hardware_concurrency());
    r.apply(cfg_.gfx);
    r.loadIcons(k_.d);
    u32 pal[256];
    for (int i = 0; i < 256; i++) pal[i] = Color(PALETTE[i]).packed();
    r.setPalette(pal);
    listFresh_ = preShown_ = preAsked_ = false;
    filmAt_ = -1;
    if (!world_) {
        if (!away_ && !was_.ok && st_.phase == Phase::Empty && host_.status().phase == Phase::Empty) demo();
        return;
    }
    r.newMap(st_.w, st_.h);
    tilesGot_ = 0;
    for (auto& b : built_) b.clear();
    if (owner_) r.uploadOwner(*owner_);
    if (const auto s = slow())
        for (const auto& n : s->nations) r.setTeam(n.id + 1, Color(n.c0).packed(), Color(n.c1).packed());
    host_.resend();
}
i64 App::missed() const {
    return was_.outside && was_.when > 0 ? clamp<i64>((i64)std::time(nullptr) - was_.when, 0, 24 * 3600) * 10 * clamp(was_.speed, 1, 5) : 0;
}  // 止まっていた間に進むはずだった回数。最大 24 時間ぶん
void App::demo() {
    NewWorld n;
    n.demo = true;
    n.gen.size = 256;
    n.gen.seed = 48;
    n.gen.civs = 5;
    n.startLv = 7;
    n.people = 1800;
    n.name = "World GBOX";
    mine_ = false;
    host_.speed(1);
    host_.make(n);
}  // 初めてのときは、見本の世界を映す
void App::resize(f32 w, f32 h, f32 dp, Rect safe) {
    const bool first = k_.scr.x <= 0;
    const vec2 c = first ? vec2{} : cam_.pos;
    k_.scr = {w, h};
    k_.safe = safe;
    k_.dp = dp * cfg_.ui;
    sheetPull_ = 0;
    maxPpt_ = dp * 62;
    if (st_.w > 0) minPpt_ = tmin(w / (f32)st_.w, h / (f32)st_.h) * .92f;
    if (!first) {
        cam_.pos = c;
        clampCam();
    }
}
void App::applyConfig(bool save) {
    if (r_) r_->apply(cfg_.gfx);
    host_.autoSec = cfg_.autoMin * 60;
    if (save) {
        dirtyCfg_ = true;
        cfgAt_ = now_;
    }
}
bool App::settled() const { return st_.phase == Phase::Ready && st_.world == world_ && placed_ && tilesGot_ >= st_.w * st_.h / 1024 && !flying_; }
u32 App::firstUid() const {
    const view::Snap* s = view_.now();
    if (!s || s->men.empty()) return 0;
    u32 best = 0;
    f32 bd = 1e9f;
    for (const view::Man& m : s->men) {
        const f32 d = dist2(m.b, cam_.pos);
        if (d < bd) {
            bd = d;
            best = m.uid;
        }
    }
    return best;
}
bool App::pick(const std::string& n) {
    const auto& L = powers();
    for (size_t i = 0; i < L.size(); i++)
        if (L[i].name == n) {
            tab_ = (int)L[i].tab;
            choose((int)i, true);
            return true;
        }
    return false;
}

// ------------------------------------------------------------ 指
void App::down(int id, vec2 p) {
    touched_ = now_;
    if (cine_) {
        cine_ = false;
        fly(cineFrom_, cinePpt_);
        return;
    }
    if (k_.down(id, p)) return;
    if (scr_ != Scr::Play || st_.phase != Phase::Ready || fingers_.size() >= 4) return;
    fingers_.push_back({id, p, p, now_});
    speedOpen_ = false;
}
void App::move(int id, vec2 p) {
    touched_ = now_;
    if (k_.move(id, p)) return;
    for (Finger& f : fingers_)
        if (f.id == id) f.p = p;
}
void App::up(int id, vec2 p) {
    touched_ = now_;
    if (k_.up(id, p)) return;
    for (size_t i = 0; i < fingers_.size(); i++)
        if (fingers_[i].id == id) {
            const Finger f = fingers_[i];
            fingers_.erase(fingers_.begin() + (long)i);
            if (!fingers_.empty()) return;
            const Hand h = hand_;
            hand_ = Hand::None;
            aiming_ = false;
            const vec2 m = p - f.p0;
            const bool still = dot(m, m) < k_.u(SLOP) * k_.u(SLOP);
            if (h == Hand::Pan0 || (h == Hand::None && tool_.i < 0 && still))
                tapWorld(p);
            else if (h == Hand::Dab0)
                dab(p, true);
            else if (h == Hand::Aim || h == Hand::None) {
                if (tool_.i < 0) return;
                const PowerDef& d = powers()[(size_t)tool_.i];
                if (d.use == Use::Pick) {
                    if (still) pickFor(p);
                } else
                    usePower(view_.ground(Viewer::plane(cam_, k_.scr, p)), view_.ground(Viewer::plane(cam_, k_.scr, f.p0)));
            }
            return;
        }
}
void App::cancel() {
    k_.cancel();
    fingers_.clear();
    hand_ = Hand::None;
    aiming_ = false;
}

void App::hands(f32 dt) {
    if (fingers_.empty()) {
        hand_ = Hand::None;
        aiming_ = false;
        return;
    }
    auto pan = [&](vec2 d) {
        cam_.pos.x -= d.x / cam_.ppt;
        cam_.pos.y += d.y / cam_.ppt;
        flying_ = false;
        if (follow_ && !steer_ && dot(d, d) > 4) unfollow();
    };
    if (fingers_.size() >= 2) {  // 2 本: 動かす・広げる・ちぢめる
        const vec2 a = fingers_[0].p, b = fingers_[1].p, m = (a + b) * .5f;
        const f32 s = tmax(length(a - b), k_.u(24));
        aiming_ = false;
        if (hand_ != Hand::Many)
            hand_ = Hand::Many;
        else {
            const vec2 at = Viewer::plane(cam_, k_.scr, mid_);
            cam_.ppt = clamp(cam_.ppt * s / span_, minPpt_, maxPpt_);
            if (!follow_) {
                cam_.pos.x = at.x - (mid_.x - k_.scr.x * .5f) / cam_.ppt;
                cam_.pos.y = at.y + (mid_.y - k_.scr.y * .5f) / cam_.ppt;
            }
            if (!steer_) {
                const vec2 d = m - mid_;
                if (!follow_ || dot(d, d) > k_.u(3) * k_.u(3)) pan(d);
            }
            flying_ = false;
        }
        mid_ = m;
        span_ = s;
        vel_ = {};
        return;
    }
    const Finger& f = fingers_[0];
    const vec2 mv = f.p - f.p0;
    const bool far = dot(mv, mv) > k_.u(SLOP) * k_.u(SLOP);
    switch (hand_) {
        case Hand::None:
            last_ = f.p;
            vel_ = {};
            if (tool_.i < 0)
                hand_ = Hand::Pan0;
            else {
                const Use u = powers()[(size_t)tool_.i].use;
                hand_ = u == Use::Brush ? Hand::Dab0 : Hand::Aim;
            }
            break;
        case Hand::Many:
            hand_ = Hand::Pan;
            last_ = f.p;
            break;  // 1 本離れても、そのまま動かせる
        case Hand::Pan0:
            if (far) {
                hand_ = Hand::Pan;
                last_ = f.p;
            } else if (now_ - f.t0 > .48) {
                longWorld(f.p);
                hand_ = Hand::Done;
            }
            break;
        case Hand::Pan: {
            const vec2 d = f.p - last_;
            last_ = f.p;
            pan(d);
            if (dt > 0) vel_ = lerp(vel_, d / dt, .4f);
            break;
        }
        case Hand::Dab0:
            if (dot(mv, mv) > k_.u(4) * k_.u(4) || now_ - f.t0 > .085) {
                hand_ = Hand::Dab;
                dab(f.p0, true);
            }
            break;  // 2 本目の指が来るかを、少しだけ待つ
        case Hand::Dab: dab(f.p, false); break;
        case Hand::Aim:
            aim_ = f.p;
            aiming_ = true;
            if (powers()[(size_t)tool_.i].use == Use::Pick && far) {
                hand_ = Hand::Pan;
                last_ = f.p;
                aiming_ = false;
            }
            break;  // 相手を選ぶ力では、なぞると地図が動く
        case Hand::Done: break;
    }
}

// ------------------------------------------------------------ カメラ
vec2 App::middle() const {
    const Rect s = k_.safe;
    if (scr_ != Scr::Play) return k_.scr * .5f;
    return k_.tall() ? vec2{k_.scr.x * .5f, tmax(s.y + k_.u(60), (s.y + k_.u(56) + k_.scr.y - sheetH_) * .5f)}
                     : vec2{(k_.scr.x - sheetH_) * .5f, k_.scr.y * .5f};
}  // 板にかくれていない所の真ん中
void App::clampCam() {
    cam_.ppt = clamp(cam_.ppt, minPpt_, maxPpt_);
    const vec2 m = middle(), o{(m.x - k_.scr.x * .5f) / cam_.ppt, -(m.y - k_.scr.y * .5f) / cam_.ppt};
    if (st_.w > 0) {
        cam_.pos.x = clamp(cam_.pos.x + o.x, 0.f, (f32)st_.w) - o.x;
        cam_.pos.y = clamp(cam_.pos.y + o.y, 0.f, (f32)st_.h + 2) - o.y;
    }
}
void App::fly(vec2 g, f32 ppt) {
    to_ = g;
    toPpt_ = ppt > 0 ? clamp(ppt, minPpt_, maxPpt_) : tmax(cam_.ppt, k_.dp * 8);
    flying_ = true;
    vel_ = {};
    if (follow_) unfollow();
}
void App::follow(u32 uid, bool beast) {
    follow_ = uid;
    followBeast_ = beast;
    followAt_ = now_;
    flying_ = false;
    vel_ = {};
    if (cam_.ppt < k_.dp * 9)
        toPpt_ = k_.dp * 13;
    else
        toPpt_ = cam_.ppt;
}
void App::unfollow() {
    if (steer_) {
        Cmd c;
        c.op = OP_STEER;
        c.a = 0;
        host_.push(c);
        steer_ = false;
    }
    follow_ = 0;
}
void App::steer(u32 uid, bool beast) {
    Cmd c;
    c.op = OP_STEER;
    c.a = beast ? 2 : 1;
    c.b = (i32)uid;
    host_.push(c);
    follow(uid, beast);
    steer_ = true;
    stick_ = {};
    tool_ = Tool{};
    tab_ = -1;
    shut();
    if (paused_) setSpeed(speed_);
    toast("左の丸で歩き、右のボタンで戦えます", "possess");
}
void App::camera(f32 dt) {
    if (st_.phase != Phase::Ready || st_.world != world_) return;
    const vec2 m = middle(), o{(m.x - k_.scr.x * .5f) / cam_.ppt, -(m.y - k_.scr.y * .5f) / cam_.ppt};
    if (scr_ == Scr::Title) {
        if (placed_) {
            const f32 t = (f32)std::fmod(now_, 4000.0) * .045f;
            const vec2 g = to_ + vec2{std::sin(t) * 9.f, std::sin(t * .73f) * 6.f};
            const vec2 p = view_.lift(g, view_.height(g));
            cam_.pos = lerp(cam_.pos, p, 1.f - std::exp(-dt * .8f));
            cam_.ppt += (k_.dp * 10.5f - cam_.ppt) * (1.f - std::exp(-dt * .6f));
        }
        return;
    }
    if (follow_) {
        vec2 p;
        if (view_.follow(p)) {
            followAt_ = now_;
            const f32 q = 1.f - std::exp(-dt * 7.f);
            cam_.pos.x += (p.x - o.x - cam_.pos.x) * q;
            cam_.pos.y += (p.y + .4f - o.y - cam_.pos.y) * q;
            if (fingers_.size() < 2 && toPpt_ > 0) {
                cam_.ppt += (toPpt_ - cam_.ppt) * (1.f - std::exp(-dt * 4.f));
                if (std::fabs(cam_.ppt - toPpt_) < .1f) toPpt_ = 0;
            } else
                toPpt_ = 0;
        } else if (now_ - followAt_ > 4) {
            const u32 who = follow_;
            const bool beast = followBeast_;
            unfollow();
            if (!cine_ && !beast) {
                stack_.clear();
                push({Sheet::Page, {ui::PG_MAN, (i32)who, 0, 0, 0, {}}});
                tall_ = false;
                toast("旅立ちました。家族や友人を選ぶと、続けて見守れます", "family", 0, 6);
            } else
                toast("見えなくなりました", "eye");
        }
    } else if (flying_) {
        const vec2 p = view_.lift(to_, view_.height(to_));
        const f32 q = 1.f - std::exp(-dt * (cine_ ? 1.9f : 6.f));
        cam_.ppt *= std::exp(std::log(toPpt_ / cam_.ppt) * q);
        const vec2 g{p.x - o.x, p.y - o.y}, d = g - cam_.pos;
        cam_.pos += d * q;
        if (dot(d, d) * cam_.ppt * cam_.ppt < 1 && std::fabs(toPpt_ / cam_.ppt - 1) < .01f) flying_ = false;
    } else if (hand_ == Hand::None && dot(vel_, vel_) > 1) {
        cam_.pos.x -= vel_.x * dt / cam_.ppt;
        cam_.pos.y += vel_.y * dt / cam_.ppt;
        vel_ *= std::exp(-dt * 4.2f);
        if (length(vel_) < k_.u(5)) vel_ = {};
    }
    clampCam();
}

// ------------------------------------------------------------ 世界を押す
i32 App::nationAt(vec2 g) const {
    if (!owner_ || g.x < 0 || g.y < 0 || g.x >= (f32)st_.w || g.y >= (f32)st_.h) return -1;
    const size_t i = (size_t)((int)g.y / ZONE * (st_.w / ZONE) + (int)g.x / ZONE);
    return i < owner_->size() ? (i32)(*owner_)[i] - 1 : -1;
}
int App::cityNear(vec2 px, f32 r) const {
    const auto s = slow();
    if (!s) return -1;
    int best = -1;
    f32 bd = k_.u(r) * k_.u(r);
    for (const auto& c : s->cities) {
        const f32 d = dist2(Viewer::pixel(cam_, k_.scr, view_.lift(c.pos, c.z)), px);
        if (d < bd) {
            bd = d;
            best = c.id;
        }
    }
    return best;
}
bool App::houseAt(vec2 p, ivec2& tile) const {  // 高い建物は、屋根を押しても足元のタイルが分かるようにする
    if (built_.empty() || !r_ || cam_.ppt < 5) return false;
    f32 best = 1e9f;
    const f32 zs = view_.lift({0, 0}, 1).y;
    for (i32 c : req_.shown)
        for (const render::Inst& q : built_[(size_t)c]) {
            const art::SpriteDef* d = r_->sprite((int)(q.spr & 0xffffu));
            if (!d || !d->w) continue;
            const f32 k = 1.f / (f32)d->ppt, x0 = q.pos.x + (f32)d->ox * k, y0 = q.pos.y + q.z * zs + (f32)d->oy * k * zs;
            if (p.x < x0 || p.x > x0 + (f32)d->w * k || p.y < y0 || p.y > y0 + (f32)d->h * k * zs * .92f || q.pos.y > best) continue;
            best = q.pos.y;
            tile = {(int)std::floor(q.pos.x), (int)std::floor(q.pos.y)};
        }
    return best < 1e8f;
}
void App::tapWorld(vec2 px) {
    const vec2 p = Viewer::plane(cam_, k_.scr, px);
    if (now_ - tapAt_ < .32 && dist2(px, tapP_) < k_.u(28) * k_.u(28)) {  // 2 回続けて押すと、そこへ寄る
        while (stack_.size() > tapDepth_) stack_.pop_back();
        tapAt_ = -9;
        const vec2 g = view_.ground(p);
        fly(g, tmin(maxPpt_ * .7f, cam_.ppt * 2.2f));
        snd(Snd::Tap);
        return;
    }
    tapAt_ = now_;
    tapP_ = px;
    tapDepth_ = stack_.size();
    if (steer_) return;
    auto go = [&](ui::PageReq q) {
        stack_.clear();
        push({Sheet::Page, q});
        snd(Snd::Pick);
    };
    for (auto t = tagHits_.rbegin(); t != tagHits_.rend(); ++t)
        if (t->r.inset(-k_.u(4)).has(px)) {
            go(t->q);
            return;
        }  // 国・街・軍の名札
    if (cam_.ppt >= 4)
        if (const view::Pick k = view_.pick(p, k_.u(9) / cam_.ppt); k.kind) {
            if (cfg_.sameGift && !cfg_.lastGift.empty() && !stack_.empty() && stack_.back().q.kind == ui::PG_GIFT) {
                const i64 g = cfg_.lastGift[0];
                Cmd c;
                c.op = OP_GIFT;
                c.a = (i32)(g >> 32);
                c.b = (i32)(u32)g;
                c.c = (i32)k.uid;
                c.x = -1;
                c.r = k.kind == view::Pick::Beast;
                host_.push(c);
                toast("同じ力を授けました", "bless");
                snd(Snd::Pick);
                return;
            }
            go({(u8)(k.kind == view::Pick::Man ? ui::PG_MAN : ui::PG_BEAST), (i32)k.uid, 0, 0, 0, {}});
            return;
        }
    ivec2 t;
    if (houseAt(p, t)) {
        go({ui::PG_TILE, t.x, t.y, 1, 0, {}});
        return;
    }
    const vec2 g = view_.ground(p);
    if (cam_.ppt < k_.dp * 4) {
        if (const int c = cityNear(px, 22); c >= 0) {
            go({ui::PG_CITY, c, 0, 0, 0, {}});
            return;
        }
        if (const i32 n = nationAt(g); n >= 0) {
            go({ui::PG_NATION, n, 0, 0, 0, {}});
            return;
        }
    }
    if (!stack_.empty()) {
        shut();
        return;
    }
    go({ui::PG_TILE, (int)g.x, (int)g.y, 1, 0, {}});
}
void App::longWorld(vec2 px) {
    const vec2 g = view_.ground(Viewer::plane(cam_, k_.scr, px));
    stack_.clear();
    push({Sheet::Page, {ui::PG_TILE, (int)g.x, (int)g.y, 0, 0, {}}});
    if (p_.buzz) p_.buzz(1);
    snd(Snd::Pick);
}

// ------------------------------------------------------------ 神の力
void App::choose(int i, bool quiet) {
    const auto& L = powers();
    if (i < 0 || i >= (int)L.size()) {
        tool_.i = -1;
        tool_.half = false;
        return;
    }
    const PowerDef& d = L[(size_t)i];
    if (d.use == Use::World) {
        useWorld(i);
        return;
    }
    if (tool_.i == i && !quiet) {
        tool_.i = -1;
        tool_.half = false;
        snd(Snd::Close);
        return;
    }
    tool_.i = i;
    tool_.half = false;
    tool_.a = -1;
    auto it = radius_.find(i);
    tool_.r = it != radius_.end() ? it->second : d.r;
    shut();
    if (steer_) unfollow();
    std::erase(cfg_.lastPow, i);
    cfg_.lastPow.insert(cfg_.lastPow.begin(), i);
    if (cfg_.lastPow.size() > 24) cfg_.lastPow.resize(24);
    dirtyCfg_ = true;
    cfgAt_ = now_;
    if (!quiet) snd(Snd::Pick);
}
void App::useWorld(int i) {
    const PowerDef& d = powers()[(size_t)i];
    Cmd c;
    c.op = OP_POWER;
    c.a = d.kind;
    c.b = d.arg;
    c.x = (f32)st_.w * .5f;
    c.y = (f32)st_.h * .5f;
    host_.push(c);
    toast(d.name, d.icon);
    snd(Snd::Pick);
    if (p_.buzz) p_.buzz(1);
}
void App::usePower(vec2 g, vec2 from) {
    if (tool_.i < 0) return;
    const PowerDef& d = powers()[(size_t)tool_.i];
    if (g.x < 0 || g.y < 0 || g.x >= (f32)st_.w || g.y >= (f32)st_.h) return;
    Cmd c;
    c.op = OP_POWER;
    c.a = d.kind;
    c.b = d.arg;
    c.x = g.x;
    c.y = g.y;
    c.r = tool_.r;
    c.c = d.opt == Opt::Strength
        ? tool_.strength
        : (d.opt == Opt::Count
                  ? tool_.count
                  : (d.opt == Opt::Level ? tool_.level
                                         : (d.opt == Opt::Bomb ? tool_.size | tool_.mode << 4 | (tool_.mode == 1 ? tool_.wait : 0) << 8 : 0)));
    if (d.kind == GP_BOMB) {
        if (d.arg == 27) {
            if (!tool_.half) {
                tool_.half = true;
                tool_.at = g;
                toast("入れかえる場所を、もう 1 つ押してください", d.icon);
                snd(Snd::Tap);
                return;
            }
            c.x = tool_.at.x;
            c.y = tool_.at.y;
            c.x2 = g.x;
            c.y2 = g.y;
            tool_.half = false;
        } else if ((d.arg == 5 || d.arg == 24) && dist2(g, from) > 1) {
            c.x = from.x;
            c.y = from.y;
            c.x2 = g.x;
            c.y2 = g.y;
        }  // 転がる向き・橋をかける先
        if (tool_.size >= 4 || d.arg == 30) {
            static f64 last = -999;
            if (now_ - last > 60) {
                host_.save(SK_CHARM, 1, true);
                last = now_;
            }
        }  // 大きな力の直前の姿を、お守りに残す
    }
    host_.push(c);
    if (d.use != Use::Brush) {
        snd(Snd::Dab);
        if (p_.buzz) p_.buzz(d.tab == Tab::Bomb || d.tab == Tab::Woe ? 2 : 0);
    }
}
void App::dab(vec2 px, bool first) {
    const vec2 g = view_.ground(Viewer::plane(cam_, k_.scr, px));
    aim_ = px;
    aiming_ = true;
    if (first) {
        usePower(g, g);
        dabAt_ = g;
        dabT_ = now_;
        snd(Snd::Dab);
        return;
    }
    const f32 gap = tmax(.5f, tool_.r * .45f);
    const vec2 v = g - dabAt_;
    const f32 L = length(v);
    const int n = tmin(10, (int)(L / gap));
    for (int i = 1; i <= n; i++) usePower(dabAt_ + v * (gap * (f32)i / L), dabAt_);  // 速くなぞっても、とぎれない
    if (n) {
        dabAt_ += v * (gap * (f32)n / L);
        if (now_ - dabT_ > .11) snd(Snd::Dab);
        dabT_ = now_;
    } else if (now_ - dabT_ > .13) {
        usePower(g, g);
        dabT_ = now_;
    }
}
void App::pickFor(vec2 px) {  // 国・街・住民を選んで使う力
    const PowerDef& d = powers()[(size_t)tool_.i];
    const vec2 p = Viewer::plane(cam_, k_.scr, px), g = view_.ground(p);
    Cmd c;
    c.op = OP_POWER;
    c.a = d.kind;
    const auto s = slow();
    auto nation = [&] {
        i32 n = nationAt(g);
        if (n < 0)
            if (const int k = cityNear(px, 26); k >= 0 && s)
                for (const auto& q : s->cities)
                    if (q.id == k) n = q.nation;
        return n;
    };
    auto city = [&]() -> int {
        int k = cityNear(px, 30);
        if (k >= 0 || !s) return k;
        f32 bd = 26 * 26;
        for (const auto& q : s->cities)
            if (const f32 e = dist2(q.pos, g); e < bd) {
                bd = e;
                k = q.id;
            }
        return k;
    };
    auto no = [&](const char* t) {
        toast(t, d.icon, C_WARN);
        snd(Snd::Deny);
    };
    if (d.kind == GP_CROWN || d.kind == GP_HERO) {
        const view::Pick k = view_.pick(p, k_.u(12) / cam_.ppt);
        if (k.kind != view::Pick::Man) {
            no("人を押してください");
            return;
        }
        c.b = (i32)k.uid;
        host_.push(c);
        snd(Snd::Pick);
        return;
    }
    if (d.kind == GP_FREE) {
        const int k = city();
        if (k < 0) {
            no("街を押してください");
            return;
        }
        c.b = k;
        host_.push(c);
        snd(Snd::Pick);
        return;
    }
    if (!tool_.half) {
        const i32 a = d.kind == GP_CEDE ? city() : nation();
        if (a < 0) {
            no(d.kind == GP_CEDE ? "街を押してください" : "国の土地を押してください");
            return;
        }
        tool_.a = a;
        tool_.at = g;
        tool_.half = true;
        snd(Snd::Tap);
        return;
    }
    if (d.kind == GP_ORACLE) {
        const i32 a = nation();
        if (a >= 0) {
            tool_.a = a;
            tool_.at = g;
            snd(Snd::Tap);
        }
        return;
    }  // 方針は、下の札から選ぶ
    const i32 b = nation();
    if (b < 0) {
        no("国の土地を押してください");
        return;
    }
    if (d.kind != GP_CEDE && b == tool_.a) {
        no("別の国を押してください");
        return;
    }
    c.b = tool_.a;
    c.c = b;
    tool_.half = false;
    tool_.a = -1;
    host_.push(c);
    snd(Snd::Pick);
    if (p_.buzz) p_.buzz(1);
}

// ------------------------------------------------------------ 画面の重なり
void App::push(Sheet s) {
    tipPow_ = -1;
    tip_.clear();
    if (stack_.size() > 40) stack_.erase(stack_.begin());
    if (!stack_.empty() && stack_.back() == s) return;
    const bool was = !stack_.empty();
    stack_.push_back(std::move(s));
    const Sheet::K k = stack_.back().k;
    if (!was || k != Sheet::Page) tall_ = k != Sheet::Page || (stack_.back().q.kind >= ui::PG_WORLD && stack_.back().q.kind != ui::PG_GIFT);
    find_.clear();
    if (k == Sheet::Saves) listFresh_ = false;
    if (k == Sheet::Lapse) {
        film_.reset();
        filmAt_ = -1;
        filmPlay_ = true;
        host_.film();
    }
}
void App::pop() {
    if (stack_.empty()) return;
    stack_.pop_back();
    snd(Snd::Close);
}
void App::shut() {
    if (!stack_.empty()) snd(Snd::Close);
    stack_.clear();
}
bool App::back() {
    touched_ = now_;
    if (cine_) {
        cine_ = false;
        fly(cineFrom_, cinePpt_);
        return true;
    }
    if (!conf_.title.empty()) {
        conf_ = {};
        snd(Snd::Close);
        return true;
    }
    if (tipT_ > now_ - 5) {
        tipT_ = -9;
        return true;
    }
    if (!stack_.empty()) {
        pop();
        return true;
    }
    if (scr_ == Scr::Title) return false;
    if (steer_ || follow_) {
        unfollow();
        return true;
    }
    if (speedOpen_) {
        speedOpen_ = false;
        return true;
    }
    if (tool_.i >= 0) {
        choose(-1);
        return true;
    }
    if (tab_ >= 0) {
        tab_ = -1;
        return true;
    }
    push({Sheet::Menu, {}});
    snd(Snd::Open);
    return true;
}
void App::act(const ui::Act& a) {
    using ui::Go;
    snd(Snd::Tap);
    switch (a.go) {
        case Go::None: break;
        case Go::Page: {
            ui::PageReq q;
            q.kind = (u8)a.op;
            q.a = a.a;
            q.b = a.b;
            q.c = a.c;
            q.tab = (int)a.x;
            if (!stack_.empty() && stack_.back().k == Sheet::Page && stack_.back().q.kind == q.kind
                && (q.kind == ui::PG_RULES || q.kind == ui::PG_FAMILY || (q.kind == ui::PG_GIFT && stack_.back().q.a == q.a))) {
                q.q = stack_.back().q.q;
                stack_.back().q = q;
            } else
                push({Sheet::Page, q});
            break;
        }
        case Go::Tab:
            if (!stack_.empty()) {
                stack_.back().q.tab = a.a;
            }
            break;
        case Go::Cmd: {
            Cmd c;
            c.op = a.op;
            c.a = a.a;
            c.b = a.b;
            c.c = a.c;
            c.x = a.x;
            c.r = a.r;
            host_.push(c);
            if (a.op == OP_GIFT && a.a != GC_CLEAR) {
                const i64 g = (i64)a.a << 32 | (u32)a.b;
                std::erase(cfg_.lastGift, g);
                cfg_.lastGift.insert(cfg_.lastGift.begin(), g);
                if (cfg_.lastGift.size() > 20) cfg_.lastGift.resize(20);
                dirtyCfg_ = true;
                cfgAt_ = now_;
                if (p_.buzz) p_.buzz(0);
            }
            break;
        }
        case Go::Look:
            tall_ = false;
            fly({a.x, a.y}, tmax(cam_.ppt, k_.dp * 9));
            break;
        case Go::Follow:
            tall_ = false;
            if (scr_ == Scr::Play) follow((u32)a.a, a.b != 0);
            break;
        case Go::Name: {
            const u16 kind = a.op;
            const i32 id = a.a;
            ask("新しい名前", a.s, 20, [this, kind, id](const std::string& s) {
                Cmd c;
                c.op = OP_NAME;
                c.a = kind;
                c.b = id;
                c.s = s;
                host_.push(c);
            });
            break;
        }
        case Go::Steer: steer((u32)a.a, a.b != 0); break;
        case Go::Scope: break;
        case Go::Lapse: push({Sheet::Lapse, {}}); break;
    }
}
void App::ask(const std::string& t, const std::string& s, int max, std::function<void(const std::string&)> f) {
    answer_ = std::move(f);
    if (p_.ask) p_.ask(t, s, max);
}
void App::answer(bool ok, const std::string& s) {
    if (ok && answer_) answer_(s);
    answer_ = nullptr;
}
void App::brought(const std::string& path) {
    SaveInfo i;
    if (!readInfo(path, i)) {
        toast("このファイルは、World GBOX のセーブではありません", "trash", C_BAD);
        return;
    }
    confirm("取りこんだ世界を開く", fmt("「%s」(%lld年・人口 %d人) を開きます。", i.name.c_str(), (long long)(i.tick / YEAR), i.pop), "開く",
        [this, path] {
            depart();
            tidy_ = path;
            host_.load(path);
        });
}
void App::toast(const std::string& s, const std::string& ic, u32 col, f32 life) {
    for (Toast& t : toasts_)
        if (t.text == s && t.kind == 0) {
            t.t0 = tmax(t.t0, now_ - .3);
            return;
        }
    Toast t;
    t.text = s;
    t.icon = ic;
    t.t0 = now_;
    t.life = life;
    t.col = col;
    toasts_.push_back(std::move(t));
    while (toasts_.size() > 6) toasts_.pop_front();
}
void App::confirm(const std::string& t, const std::string& s, const std::string& y, std::function<void()> f, bool danger) {
    conf_ = {t, s, y, std::move(f), danger, now_};
    snd(Snd::Open);
}
void App::setSpeed(int s) {
    paused_ = s <= 0;
    if (s > 0 && s != speed_) {
        speed_ = cfg_.speed = clamp(s, 1, 5);
        dirtyCfg_ = true;
        cfgAt_ = now_;
    }
    if (scr_ == Scr::Play) host_.speed(paused_ ? 0 : speed_);
}

// ------------------------------------------------------------ 世界に入る・離れる・戻る
void App::enter() {
    logf("遊び始めました");
    scr_ = Scr::Play;
    wantPlay_ = false;
    mine_ = true;
    stack_.clear();
    paused_ = false;
    touched_ = now_;
    flying_ = false;
    setSpeed(speed_);
    snd(Snd::Open);
    if (!tidy_.empty()) {
        host_.save(SK_AUTO, 0, true);
        tidy_.clear();
    }  // 取りこんだファイルは消えることがあるので、すぐ自分のセーブを作って続きの元にする
    if (!resuming_) return;
    resuming_ = false;
    const i64 n = cfg_.away ? missed() : 0;
    if (n <= 600) return;
    const std::string yr = fmt("%.1f 年", (f64)n / YEAR);
    if (stopped_) {
        confirm("留守の間の分", "この世界は、途中で止められていました。止まっていた間の " + yr + "ぶんを、速く進めて追いつきますか？", "追いつく",
            [this, n] { host_.owe(n); });
        conf_.no = "止まった所から";
    }  // 自分で止めたときは、勝手に進めない
    else {
        host_.owe(n);
        toast("留守の間の " + yr + "ぶんを、速く進めて追いつきます", "clock", 0, 6);
    }
}
bool App::pause(bool brief) {
    cancel();
    sound_.mix.open(false);
    if (dirtyCfg_) {
        cfg_.save(cfgPath_);
        dirtyCfg_ = false;
    }
    if (away_) return true;
    if (scr_ != Scr::Play || st_.phase != Phase::Ready) {
        host_.speed(0);
        return false;
    }
    awayYear_ = view_.now() ? view_.now()->year : 0;
    awayAt_ = nowSec();
    if (steer_) unfollow();
    host_.save(SK_AWAY, 1, true);
    if (cfg_.away && !paused_ && !brief) {
        away_ = true;
        host_.away(true, low_ ? 1 : cfg_.awaySpeed);
        logf("画面を離れました: 計算は続けます");
        return true;
    }
    logf("画面を離れました: 計算は止めます");
    host_.speed(0);
    return false;
}
void App::halt() {
    if (!away_) return;
    logf("知らせの「止める」で、計算を止めました");
    away_ = false;
    paused_ = true;
    host_.speed(0);
    host_.away(false);
    host_.save(SK_AUTO, 0, true);
}
void App::battery(int pct, bool charging) {  // 残り 15% から 1 倍、残り 5% からは 1 分ごとにセーブ
    const bool low = !charging && pct <= 15;
    if (low != low_) {
        low_ = low;
        if (away_) host_.away(true, low ? 1 : cfg_.awaySpeed);
    }
    host_.autoSec = !charging && pct <= 5 ? 60 : cfg_.autoMin * 60;
}
void App::resume() {
    logf("画面へ戻りました");
    touched_ = now_ = nowSec();
    sound_.mix.open(true);
    if (away_) {
        away_ = false;
        host_.away(false);
        leaving_ = true;
        if (!cfg_.knowAway && p_.phone) {
            stack_.clear();
            push({Sheet::Guide, {}});
        }
    }
    if (scr_ == Scr::Play)
        host_.speed(paused_ ? 0 : speed_);
    else
        host_.speed(mine_ ? 0 : 1);
}
void App::quit(f64 sec) {
    if (dirtyCfg_) cfg_.save(cfgPath_);
    if (scr_ == Scr::Play && st_.phase == Phase::Ready) {
        host_.away(false);
        host_.save(SK_AWAY, 1, true);
        host_.flushSaves(sec);
    }
    host_.stop();
}

// ------------------------------------------------------------ 計算の流れからの受けとり
void App::swapWorld() {
    world_ = st_.world;
    r_->newMap(st_.w, st_.h);
    view_.reset(st_.w, st_.h);
    owner_.reset();
    built_.assign((size_t)(st_.w / CHUNK * (st_.h / CHUNK)), {});
    tilesGot_ = 0;
    placed_ = false;
    follow_ = 0;
    steer_ = false;
    page_.reset();
    tool_ = Tool{};
    tab_ = -1;
    toasts_.clear();
    big_.clear();
    film_.reset();
    req_ = {};
    asked_ = {};
    flying_ = false;
    vel_ = {};
    minPpt_ = tmin(k_.scr.x / (f32)st_.w, k_.scr.y / (f32)st_.h) * .92f;
    cam_.pos = {(f32)st_.w * .5f, (f32)st_.h * .5f};
    cam_.ppt = clamp(k_.dp * 8, minPpt_, maxPpt_);
    to_ = cam_.pos;
}
void App::receive(f64) {
    host_.take(out_);
    st_ = out_.st;
    if (st_.phase == Phase::Ready && st_.world != world_) swapWorld();
    if (!world_) {
        out_.snaps.clear();
        out_.fresh.clear();
    }
    for (auto& f : out_.fresh) {
        for (auto& c : f.tiles) {
            r_->upload(c);
            view_.take(c);
            tilesGot_++;
        }
        for (auto& c : f.statics) {
            auto& v = built_[(size_t)(c.s.cy * (st_.w / CHUNK) + c.s.cx)];
            v.clear();
            for (const auto& q : c.s.inst)
                if (house(q.spr)) v.push_back(q);
            r_->upload(c.s);
            view_.take(c);
        }
        if (f.owner) {
            r_->uploadOwner(*f.owner);
            owner_ = f.owner;
        }
    }
    for (auto& s : out_.snaps) {
        if (s->slow) {
            for (const auto& n : s->slow->nations) r_->setTeam(n.id + 1, Color(n.c0).packed(), Color(n.c1).packed());
            if (!placed_) {
                placed_ = true;
                const view::CityV* b = nullptr;
                for (const auto& c : s->slow->cities)
                    if (!b || c.pop > b->pop) b = &c;
                if (b) {
                    to_ = b->pos;
                    cam_.pos = view_.lift(b->pos, b->z);
                } else
                    to_ = {(f32)st_.w * .5f, (f32)st_.h * .5f};
            }
        }
        if (leaving_ && scr_ == Scr::Play) {
            leaving_ = false;
            const i64 y = s->year - awayYear_;
            if (y > 0) {
                Toast t;
                t.text = fmt("留守の間に %lld 年たちました。押すと、その間の新聞が読めます", (long long)y);
                t.icon = "news";
                t.t0 = now_;
                t.life = 9;
                t.kind = 2;
                toasts_.push_back(std::move(t));
            }
        }
        if (scr_ == Scr::Play)
            for (const auto& t : s->tell) toast(t, "magic", 0, 3.6f);
        view_.push(s);
    }
    if (out_.doc) {
        page_ = std::move(out_.doc);
        out_.doc = nullptr;
        pageAt_ = now_;
    }
    if (out_.film) {
        film_ = std::move(out_.film);
        out_.film = nullptr;
        filmAt_ = -1;
        filmT_ = 0;
    }
    for (auto& n : out_.notices) {
        if (scr_ != Scr::Play && n.kind != Notice::Error) continue;
        switch (n.kind) {
            case Notice::Saved:
                toast(n.text, "save", C_GOOD);
                snd(Snd::Save);
                listFresh_ = false;
                break;
            case Notice::Error:
                toast(n.text, "trash", C_BAD, 5);
                snd(Snd::Deny);
                break;
            case Notice::Loaded: toast(n.text, "world"); break;
            case Notice::Info: toast(n.text, n.icon); break;
            case Notice::Big: {
                big_.push_front(n);
                while (big_.size() > 30) big_.pop_back();
                if (!cfg_.flash) break;
                Toast t;
                t.text = n.text;
                t.icon = n.icon;
                t.t0 = now_;
                t.life = 6.5f;
                t.kind = 1;
                t.at = n.at;
                t.id = n.id;
                int k = 0;
                for (Toast& q : toasts_)
                    if (q.kind == 1 && ++k >= 2) q.t0 = tmin(q.t0, now_ - q.life + .3);
                toasts_.push_back(std::move(t));
                snd(Snd::Notice);
                break;
            }
        }
    }
    out_.notices.clear();
    if (st_.phase == Phase::Ready && st_.world == world_ && world_ != wantFrom_ && wantPlay_ && placed_ && tilesGot_ >= st_.w * st_.h / 1024) enter();
    if (st_.phase == Phase::Failed) {
        wantPlay_ = resuming_ = mine_ = false;
        scr_ = Scr::Title;
        demo();
    }  // 開けなかったときは、見本の世界へ
}

// ------------------------------------------------------------ 1 画面
void App::frame(f64 now, f32 dt) {
    const f64 began = nowSec();
    {
        const f32 ms = clamp(dt, 0.f, 1.f) * 1000;
        gap_ += (ms - gap_) * .04f;
        gapNow_ = tmax(gapNow_, ms);
        if (now - gapAt_ > 2) {
            gapAt_ = now;
            gapMax_ = gapNow_;
            gapNow_ = 0;
        }
    }
    now_ = now;
    dt_ = clamp(dt, 0.f, .1f);
    sounds.clear();
    heard.clear();
    jolt = 0;
    k_.dp = k_.dp > 0 ? k_.dp : 2.75f;
    receive(now);
    k_.calm = cfg_.calm;
    k_.begin(k_.scr, k_.safe, k_.dp, now, dt_);
    hands(dt_);
    cine(dt_);
    camera(dt_);
    const bool live = st_.phase == Phase::Ready && st_.world == world_ && world_ > 0;
    const int cw = st_.w / CHUNK, ch = st_.h / CHUNK;
    sc_.chunks.clear();
    if (live) {  // 見えている範囲を計算の流れへ
        const int top = view_.now() ? view_.now()->topLevel : 12;
        req_ = Viewer::request(cam_, k_.scr, cw, ch, top);
        for (i32 c : req_.shown) {
            if (!r_->resident(c % cw, c / cw)) req_.need.push_back(c);
            sc_.chunks.push_back({c % cw, c / cw});
        }
        req_.follow = follow_;
        req_.followBeast = followBeast_;
        host_.look(req_);
        ui::PageReq want;
        if (scr_ == Scr::Play && !stack_.empty() && stack_.back().k == Sheet::Page) want = stack_.back().q;
        if (!(want == asked_)) {
            asked_ = want;
            host_.page(want);
            if (page_ && (page_->req.kind != want.kind || page_->req.a != want.a || page_->req.b != want.b)) page_.reset();
        }
    }
    view::Look lk;
    lk.sky = scr_ == Scr::Title && !mine_ ? 1 : cfg_.sky;  // 題名の後ろの見本の世界は、いつも明るく
    lk.amount = cfg_.amount;
    lk.calm = cfg_.calm;
    lk.border = cfg_.border;
    lk.fill = cfg_.fill;
    if (!stack_.empty() && stack_.back().k == Sheet::Page && stack_.back().q.kind == ui::PG_NATION) lk.nation = stack_.back().q.a;
    if (tool_.i >= 0 && powers()[(size_t)tool_.i].use == Use::Pick) {
        lk.fill = tmax(lk.fill, .24f);
        if (tool_.half && powers()[(size_t)tool_.i].kind != GP_CEDE) lk.nation = tool_.a;
    }
    sc_.cam = cam_;
    if (!cfg_.calm) sc_.cam.pos += view_.shake();
    sc_.brush = {};
    if (world_) {
        view_.frame(now, dt_, k_.scr, lk, sc_);
        jolt = view_.jolt;
        const f32 hx = k_.scr.x * .5f / cam_.ppt;
        for (const auto& e : view_.heard) {
            const f32 dx = (e.pos.x - cam_.pos.x) / hx, dy = (e.pos.y - cam_.pos.y) / (k_.scr.y * .5f / cam_.ppt),
                      far = tmax(std::fabs(dx), std::fabs(dy));
            heard.push_back({e, sat(1.25f - far * .55f) * sat(cam_.ppt / (k_.dp * 3)), clamp(dx, -1.f, 1.f)});
        }
    } else
        sc_.units.clear();
    if (aiming_ && tool_.i >= 0) {
        const PowerDef& d = powers()[(size_t)tool_.i];
        const vec2 g = view_.ground(Viewer::plane(cam_, k_.scr, aim_));
        f32 r = tool_.r;
        if (d.opt == Opt::Bomb) r = d.r * BOMB_R[tool_.size];
        sc_.brush.pos = g;
        sc_.brush.radius = tmax(.6f, r);
        sc_.brush.shape = 1;
        const bool bad = d.tab == Tab::Woe || d.tab == Tab::Bomb;
        sc_.brush.col = bad ? Color{255, 107, 66} : Color{255, 219, 107};
    }
    if (scr_ == Scr::Play)
        hud();
    else
        title();
    making();
    confirmBox();
    tip();
    if (cfg_.perf) perfBox(k_.safe.y + (scr_ == Scr::Play ? k_.u(64) : k_.u(8)));
    if (k_.taps && sounds.empty()) snd(Snd::Tap);
    k_.end();
    listen();
    sound_.frame(ear_, sounds, heard);
    if (dirtyCfg_ && now - cfgAt_ > 2) {
        cfg_.save(cfgPath_);
        dirtyCfg_ = false;
    }
    cpu_ += ((f32)(nowSec() - began) * 1000 - cpu_) * .04f;
}
void App::listen() {
    audio::Ear& e = ear_;
    e.dt = dt_;
    e.master = cfg_.master;
    e.music = cfg_.music;
    e.sfx = cfg_.sfx;
    e.play = scr_ == Scr::Play;
    const view::Snap* s = world_ && placed_ ? view_.now() : nullptr;
    e.world = s != nullptr;
    if (!s) {
        earAt_ = -1;
        return;
    }
    e.near = smoothstep(2.5f, 13.f, cam_.ppt / k_.dp);
    e.paused = !s->moving;
    if (now_ - earAt_ < .12) return;
    earAt_ = now_;  // 数えるのは 1 秒に 8 回ほどでよい
    const view::Land l = view_.around();
    e.water = l.water;
    e.shore = l.shore;
    e.tree = l.tree;
    e.lava = l.lava;
    e.snow = l.snow;
    e.sand = l.sand;
    e.fire = tmin(1.f, l.fire * .4f + (f32)s->flames.size() / 9.f);
    e.night = view_.nightK();
    e.day = 1 - e.night;
    e.season = s->season;
    e.rain = s->rain;
    e.storm = s->storm;
    e.cold = s->cold;
    e.top = s->topLevel;
    e.seed = world_;
    const vec2 lo = view_.lo(), hi = view_.hi(), m = (lo + hi) * .5f, half = (hi - lo) * .5f;
    const f32 R = 8 + length(half) * .6f;
    auto ear = [&](vec2 at, f32& pan) {
        const vec2 d = at - m;
        pan = clamp(d.x / tmax(half.x, 1.f), -1.f, 1.f);
        return sat(1.3f - tmax(std::fabs(d.x) / tmax(half.x, 1.f), std::fabs(d.y) / tmax(half.y, 1.f)) * .7f);
    };
    e.town = e.crowd = 0;
    if (s->slow)
        for (const auto& c : s->slow->cities) {
            const f32 k = sat(1.25f - length(view_.lift(c.pos, c.z) - m) / (R + 5 + std::sqrt((f32)c.pop) * .55f)) * sat(.3f + (f32)c.pop / 260.f);
            if (k > e.town) {
                e.town = k;
                e.crowd = sat((f32)c.pop / 420.f + .15f);
                e.era = c.level;
                e.race = c.race;
            }
        }
    int fight = 0;
    for (const auto& q : s->men) fight += q.act == (u8)sim::Act::Fight;
    e.battle = sat((f32)fight / 16.f + (f32)s->flies.size() / 60.f);
    e.doom = e.whirl = e.wave = e.quake = 0;
    f32 pan = 0;
    for (const auto& q : s->perils) {
        const f32 k = ear(q.b, pan);
        switch (q.kind) {
            case sim::Hz::Tornado:
            case sim::Hz::Storm: e.whirl = tmax(e.whirl, k); break;
            case sim::Hz::Tsunami:
                e.wave = tmax(e.wave, k);
                e.doom = tmax(e.doom, k);
                break;
            case sim::Hz::Quake: e.quake = tmax(e.quake, k); break;
            case sim::Hz::Volcano:
                e.quake = tmax(e.quake, k * .7f);
                e.doom = tmax(e.doom, k);
                break;
            case sim::Hz::BlackHole:
                e.doom = 1;
                e.whirl = tmax(e.whirl, k);
                break;
            case sim::Hz::Portal: e.doom = tmax(e.doom, k); break;
            default: break;
        }
    }
    e.calls.clear();
    const size_t step = tmax<size_t>(1, s->beastV.size() / 40);
    for (size_t i = 0; i < s->beastV.size(); i += step) {
        const auto& b = s->beastV[i];
        const bool boss = sim::beastDef(b.kind).flags & sim::BF_BOSS;
        const f32 k = ear(b.b, pan) * (boss ? 1.f : e.near);
        if (boss && k > .2f) e.doom = 1;
        if (k > .15f && !(b.fl & view::UF_SLEEP)) e.calls.push_back({b.kind, k, pan, b.state == sim::BS_STRIKE});
    }
}
std::string App::report() const {
    static const char* const Q[] = {"通常", "高画質", "超高画質"};
    std::string o;
    const auto& g = cfg_.gfx;
    o += fmt("画面 %.1f 枚/秒 (間 %.1f ミリ秒、最大 %.1f) ・ 組み立て %.2f ミリ秒\n", 1000.f / tmax(gap_, .1f), gap_, gapMax_, cpu_);
    if (r_) {
        const auto& s = r_->stats;
        o += fmt("GPU %.2f ミリ秒 (影 %.2f ・ 場面 %.2f ・ 仕上げ %.2f) ・ 物 %d ・ 区切り %d\n", s.gpuMs, s.shadowMs, s.sceneMs, s.postMs, s.sprites,
            s.chunks);
    }
    o += fmt("%s ・ 目標 %d 枚 ・ 細かさ %d%% ・ 画面 %.0fx%.0f (dp %.2f)\n", Q[clamp(g.quality, 0, 2)], g.fps,
        (int)((r_ ? r_->scaleNow() : g.scale) * 100 + .5f), k_.scr.x, k_.scr.y, k_.dp);
    if (st_.phase == Phase::Ready)
        o += fmt("世界 %d四方 ・ %lld年 ・ %s人 ・ 1 回 %.2f ミリ秒 (最大 %.1f) ・ %.0f 回/秒\n", st_.w,
            (long long)(view_.now() ? view_.now()->year : 0), view_.now() ? num(view_.now()->pop).c_str() : "0", st_.tickMs, st_.tickMax, st_.rate);
    if (p_.report) o += p_.report();
    while (!o.empty() && o.back() == '\n') o.pop_back();
    return o;
}

}  // namespace gb::app
