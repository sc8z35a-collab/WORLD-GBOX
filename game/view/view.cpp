#include "game/view/view.h"

#include "game/art/art_ids.h"

namespace gb::view {
using namespace render;
using namespace sim;
using art::Vehicle;
using P_ = art::Prop;

namespace {
// ---- 体の原点から、頭・持ち手・背中まで (横, 縦)。絵を作った時と同じ骨組みの式から、始めに 1 度だけ表にする
struct Joint {
    vec2 head, hand, back;
};
struct Joints {
    Joint j[art::RACES][2][2][3][8];
    Joints() {
        for (int r = 0; r < art::RACES; r++)
            for (int s = 0; s < 2; s++)
                for (int c = 0; c < 2; c++)
                    for (int d = 0; d < 3; d++)
                        for (int f = 0; f < 8; f++) {
                            const art::Pose p = art::poseOf(r, s, c, d, f);
                            auto flat = [](vec3 v) { return vec2{v.x, v.y + v.z}; };
                            j[r][s][c][d][f] = {flat(p.head), flat(p.handR), flat(p.chest)};
                        }
    }
};
const Joint& joint(int r, int s, bool c, int d, int f) {
    static const Joints J;
    return J.j[r][s][c][d][f];
}

int heading(vec2 d, int dir) {  // 8 方向 (0 南から反時計回り)。止まっているときは体の向き
    if (dot(d, d) < 1e-6f) {
        constexpr int H[4] = {0, 4, 2, 6};
        return H[dir & 3];
    }
    return (int)std::lround(std::atan2(d.x, -d.y) / (PI / 4)) & 7;
}
Env mixEnv(const Env& a, const Env& b, f32 k) {
    Env e = b;
    e.sunDir = normalize(lerp(a.sunDir, b.sunDir, k));
    e.sunI = lerp(a.sunI, b.sunI, k);
    e.sunCol = lerp(a.sunCol, b.sunCol, k);
    e.night = lerp(a.night, b.night, k);
    e.amb = lerp(a.amb, b.amb, k);
    e.ground = lerp(a.ground, b.ground, k);
    e.exposure = lerp(a.exposure, b.exposure, k);
    e.windowOn = lerp(a.windowOn, b.windowOn, k);
    return e;
}
f32 toward(f32 v, f32 to, f32 step) { return v < to ? tmin(to, v + step) : tmax(to, v - step); }
constexpr u32 NOCOL = 0xffffff;
u32 blend(u32 a, u32 b, f32 t) {
    const Color c = mix(Color(a), Color(b), t);
    return (u32)c.r << 16 | (u32)c.g << 8 | c.b;
}
}  // namespace

void Viewer::reset(int w, int h) {
    w_ = w;
    h_ = h;
    z_.assign((size_t)w * (size_t)h, 0);
    em_.assign((size_t)(w / CHUNK) * (size_t)(h / CHUNK), {});
    land_.assign(em_.size(), {});
    queue_.clear();
    cur_.reset();
    hit_.clear();
    hitB_.clear();
    pts_.clear();
    flash_.clear();
    wave_.clear();
    rise_.clear();
    zap_.clear();
    pops.clear();
    marks.clear();
    heard.clear();
    shakeK_ = white_ = wet_ = rain_ = storm_ = smog_ = tintK_ = 0;
    jolt = 0;
    dayK_ = 1;
}
void Viewer::take(const ChunkTiles& c) {
    int n[5]{};
    for (int y = 0; y < CHUNK; y++)
        for (int x = 0; x < CHUNK; x++) {
            const int k = y * CHUNK + x;
            const u32 t = c.tile[k], g = t & 63, sea = t >> 6 & 1, d = c.aux[k] >> 8 & 255;
            z_[(size_t)((c.cy * CHUNK + y) * w_ + c.cx * CHUNK + x)] = (u8)(t >> 8);
            n[0] += (int)sea;
            n[1] += sea && d < 128 + 20;
            n[2] += g == (u32)art::Ground::Lava;
            n[3] += (c.aux[k] >> 16 & 255) > 150;
            n[4] += g >= (u32)art::Ground::Sand && g <= (u32)art::Ground::RedDesert;
        }
    Land& l = land_[(size_t)(c.cy * (w_ / CHUNK) + c.cx)];
    constexpr f32 K = 1.f / (CHUNK * CHUNK);
    l.water = (f32)n[0] * K;
    l.shore = tmin(1.f, (f32)n[1] * K * 7);
    l.lava = tmin(1.f, (f32)n[2] * K * 12);
    l.snow = (f32)n[3] * K;
    l.sand = (f32)n[4] * K;
}
void Viewer::take(const Statics& s) {
    const size_t k = (size_t)(s.s.cy * (w_ / CHUNK) + s.s.cx);
    em_[k] = s.em;
    int tree = 0, fire = 0, lamp = 0;
    for (const Inst& i : s.s.inst) {
        const int q = (int)(i.spr & 0xffff);
        tree += q >= art::sprTree(0, 0) && q < art::sprTree(0, 0) + art::TREES * 4;
    }
    for (const Emit& e : s.em) {
        fire += e.kind == Em::Fire;
        lamp += e.kind == Em::Window || e.kind == Em::Lamp || e.kind == Em::Neon;
    }
    Land& l = land_[k];
    l.tree = tmin(1.f, (f32)tree / 190.f);
    l.fire = tmin(1.f, (f32)fire / 6.f);
    l.lamp = tmin(1.f, (f32)lamp / 60.f);
}
Land Viewer::around() const {  // 真ん中に近い区切りほど重く見る
    static constexpr f32 Land::*M[] = {&Land::water, &Land::shore, &Land::tree, &Land::lava, &Land::snow, &Land::sand, &Land::fire, &Land::lamp};
    Land o;
    if (land_.empty()) return o;
    const vec2 m = (lo_ + hi_) * .5f;
    const f32 R = tmax(26.f, length(hi_ - lo_) * .42f);
    const int cw = w_ / CHUNK, ch = h_ / CHUNK;
    f32 sum = 1e-4f;
    for (int y = tmax(0, ifloor((m.y - R) / CHUNK)); y <= tmin(ch - 1, ifloor((m.y + R) / CHUNK)); y++)
        for (int x = tmax(0, ifloor((m.x - R) / CHUNK)); x <= tmin(cw - 1, ifloor((m.x + R) / CHUNK)); x++) {
            const f32 k = sq(sat(1.25f - length(vec2{((f32)x + .5f) * CHUNK, ((f32)y + .5f) * CHUNK} - m) / (R + 12)));
            if (k <= 0) continue;
            const Land& l = land_[(size_t)(y * cw + x)];
            sum += k;
            for (auto f : M) o.*f += l.*f * k;
        }
    for (auto f : M) o.*f /= sum;
    return o;
}

ViewReq Viewer::request(const Camera& cam, vec2 screen, int cw, int ch, int top) {
    ViewReq q;
    const vec2 half = screen * (.5f / cam.ppt);
    q.ppt = cam.ppt;
    q.mid = cam.pos;
    q.lo = {cam.pos.x - half.x - 1, cam.pos.y - half.y - 5.2f};
    q.hi = {cam.pos.x + half.x + 1, cam.pos.y + half.y + 1};
    if (cam.ppt < 3) return q;
    const f32 tall = top >= 12 ? 22.f : (top >= 8 ? 14.f : 7.f);
    const int x0 = tmax(0, ifloor((q.lo.x - 5) / CHUNK)), x1 = tmin(cw - 1, ifloor((q.hi.x + 5) / CHUNK)),
              y0 = tmax(0, ifloor((q.lo.y - tall) / CHUNK)), y1 = tmin(ch - 1, ifloor((q.hi.y + 2) / CHUNK));
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) q.shown.push_back(y * cw + x);
    return q;
}

vec2 Viewer::ground(vec2 p) const {
    const int x = clamp((int)p.x, 0, tmax(0, w_ - 1));
    if (z_.empty()) return p;
    const int top = tmin(h_ - 1, ifloor(p.y));
    for (int y = tmax(0, ifloor(p.y - 5.5f)); y <= top; y++) {
        const f32 z = (f32)z_[(size_t)(y * w_ + x)] / 16.f * zs_;
        if ((f32)y + 1 + z > p.y) return {p.x, clamp(p.y - z, (f32)y + .02f, (f32)y + .98f)};
    }  // 手前から順に見て、最初に当たった面
    return {p.x, p.y};
}
bool Viewer::follow(vec2& p) const {
    if (!cur_ || !cur_->focus.on) return false;
    const Focus& f = cur_->focus;
    p = lift(lerp(f.a, f.b, t_), lerp(f.za, f.zb, t_));
    return true;
}

Pick Viewer::pick(vec2 p, f32 slack) const {
    Pick best;
    if (!cur_) return best;
    f32 bs = 1e9f;
    auto test = [&](Pick::K kind, u32 uid, vec2 at, f32 z, f32 half, f32 tall) {
        const vec2 q = lift(at, z);
        const f32 dx = tmax(0.f, std::fabs(p.x - q.x) - half), dy = p.y < q.y ? q.y - p.y : tmax(0.f, p.y - q.y - tall * tmax(.3f, zs_));
        const f32 d = std::sqrt(dx * dx + dy * dy);
        if (d > slack) return;
        const f32 s = d * 4 + at.y * .02f + std::fabs(p.x - q.x) * .3f;
        if (s < bs) {
            bs = s;
            best = {kind, uid, at, z};
        }
    };
    for (const Man& m : cur_->men) {
        const f32 s = (f32)m.sc / 64.f;
        test(Pick::Man, m.uid, lerp(m.a, m.b, t_), lerp((f32)m.za, (f32)m.zb, t_) / 16.f, (m.veh ? 1.1f : .30f) * s, (m.veh ? 1.4f : 1.f) * s);
    }
    for (const Critter& m : cur_->beastV) {
        const f32 s = beastDef(m.kind).size * (f32)m.sc / 64.f;
        test(Pick::Beast, m.uid, lerp(m.a, m.b, t_), lerp((f32)m.za, (f32)m.zb, t_) / 16.f, .34f * s + .05f,
            .85f * s + (beastDef(m.kind).flags & BF_AIR ? .9f : 0.f));
    }
    return best;
}

// ------------------------------------------------------------ 粒子の部品
Viewer::Pt& Viewer::pt(PK k, vec2 p, f32 z, f32 life, f32 s0, f32 s1, u32 col, f32 glow) {
    static Pt spare;
    if ((int)pts_.size() >= room_) {
        spare = {};
        return spare;
    }
    Pt q;
    q.kind = (u8)k;
    q.p = p;
    q.z = z;
    q.life = life;
    q.s0 = s0;
    q.s1 = s1;
    q.col = col;
    q.glow = glow;
    q.seed = (u16)r_.next();
    pts_.push_back(q);
    return pts_.back();
}
void Viewer::burst(PK k, int n, vec2 p, f32 z, f32 v, f32 up, f32 life, f32 size, u32 col, u32 col2, f32 glow, f32 grav) {
    n = (int)std::ceil((f32)n * keep_);
    const f32 g = height(p);
    for (int i = 0; i < n; i++) {
        const f32 a = r_.f() * TAU, s = v * (.35f + .65f * r_.f());
        Pt& q = pt(k, p + vec2{std::cos(a), std::sin(a)} * (size * 1.5f), z, life * (.6f + .6f * r_.f()), size * (.7f + .6f * r_.f()), size * .25f,
            colf(blend(col, col2, r_.f())), glow);
        q.v = {std::cos(a) * s, std::sin(a) * s * .8f};
        q.vz = up * (.5f + .7f * r_.f());
        q.grav = grav;
        q.vr = r_.range(-7, 7);
        q.floor = g;
        q.fade = 2;
        q.drag = .6f;
    }
}
void Viewer::smoke(int n, vec2 p, f32 z, f32 size, f32 life, u32 col, f32 rise) {
    n = (int)std::ceil((f32)n * keep_);
    for (int i = 0; i < n; i++) {
        const f32 a = r_.f() * TAU, d = r_.f() * size * .8f;
        Pt& q = pt(PK::Smoke, p + vec2{std::cos(a) * d, std::sin(a) * d * .7f}, z + r_.f() * size * .4f, life * (.7f + .6f * r_.f()),
            size * (.35f + .2f * r_.f()), size * (.9f + .5f * r_.f()), colf(col, .62f));
        q.v = {std::cos(a) * size * .5f + out_->env.windX * .25f, std::sin(a) * size * .25f};
        q.vz = rise * (.6f + .7f * r_.f());
        q.drag = 1.1f;
        q.fade = 1;
        q.depth = -.4f;
        q.vr = r_.range(-.5f, .5f);
    }
}

void Viewer::stepParts() {
    const f32 dt = dt_;
    auto& out = out_->parts;
    for (size_t i = 0; i < pts_.size();) {
        Pt& q = pts_[i];
        q.age += dt;
        if (q.age >= q.life) {
            q = pts_.back();
            pts_.pop_back();
            continue;
        }
        q.vz -= q.grav * dt;
        const f32 k = std::exp(-q.drag * dt);
        q.v *= k;
        if (q.grav == 0) q.vz *= k;
        q.p += q.v * dt;
        q.z += q.vz * dt;
        q.rot += q.vr * dt;
        if (q.z < q.floor) {
            q.z = q.floor;
            q.vz = -q.vz * .35f;
            q.v *= .6f;
            q.vr *= .5f;
        }
        i++;
        if (!seen(lift(q.p, q.z), 4)) continue;
        const f32 u = q.age / q.life, s = q.s0 + (q.s1 - q.s0) * (1 - (1 - u) * (1 - u));
        f32 a = 1;
        switch (q.fade) {
            case 0: a = 1 - u; break;
            case 1: a = tmin(1.f, u * 7) * (1 - u); break;
            case 2: a = u < .65f ? 1.f : (1 - u) / .35f; break;
            default: break;
        }
        Particle o;
        o.pos = q.p;
        o.z = q.z;
        o.size = half2(s, s * q.asp);
        o.col = (q.col & 0xffffffu) | (u32)((f32)(q.col >> 24) * a) << 24;
        o.kind = (u32)q.kind | (u32)q.seed << 8;
        o.rotGlow = half2(q.rot, q.glow);
        o.depth = q.depth;
        out.push_back(o);
    }
    for (size_t i = 0; i < flash_.size();) {
        Flash& q = flash_[i];
        q.t += dt;
        if (q.t >= q.life) {
            q = flash_.back();
            flash_.pop_back();
            continue;
        }
        const f32 u = 1 - q.t / q.life;
        light(q.p, q.r, q.k * u * u, q.col);
        i++;
    }
    for (size_t i = 0; i < rise_.size();) {  // 空へ上がるロケット
        Riser& q = rise_[i];
        q.t += dt;
        q.vz = tmin(26.f, q.vz + dt * (3.f + q.t * 5.f));
        q.z += q.vz * dt;
        if (q.z > 90 || q.t > 9) {
            q = rise_.back();
            rise_.pop_back();
            continue;
        }
        Inst I;
        I.pos = q.p;
        I.z = q.z;
        I.spr = (u32)art::sprVehicle((int)Vehicle::Rocket, 0);
        I.team = packTeam(0, 0);
        I.fx = packFx(0, 0, 0, tmin(3.9f, q.p0), 77);
        I.depth = -1;
        out_->units.push_back(I);
        for (int k = 0; k < 3; k++)
            if (r_.chance(dt * 34 * keep_)) {
                Pt& s = pt(PK::Smoke, q.p + vec2{r_.range(-.15f, .15f), 0}, q.z - .2f, 2.6f, .22f * q.p0, .9f * q.p0, colf(0xe8e6e2, .75f));
                s.v = {r_.range(-.5f, .5f), r_.range(-.2f, .2f)};
                s.vz = -1.2f;
                s.fade = 1;
                s.depth = -1;
                Pt& f = pt(PK::Voxel, q.p + vec2{r_.range(-.12f, .12f), 0}, q.z - .1f, .35f, .16f * q.p0, .04f,
                    colf(r_.chance(.5f) ? 0xffd060 : 0xff8030), 3);
                f.vz = -5;
                f.depth = -1.1f;
            }
        light(lift(q.p, q.z * .5f), 7, 2.4f * sat(1 - q.z / 40), 0xffb060);
        i++;
    }
    for (size_t i = 0; i < zap_.size();) {  // 雷
        Zap& q = zap_[i];
        q.t += dt;
        if (q.t > .26f) {
            q = zap_.back();
            zap_.pop_back();
            continue;
        }
        Rng r(q.seed + (u32)(q.t * 14));
        vec2 a{q.p.x + r.range(-2.5f, 2.5f), 0};
        f32 za = 24;
        const f32 k = 1 - q.t / .26f;
        for (int g = 0; g < 9; g++) {
            const f32 zb = g == 8 ? 0.f : 24.f * (1 - (f32)(g + 1) / 9.f), xb = g == 8 ? q.p.x : lerp(a.x, q.p.x, .28f) + r.range(-1.1f, 1.1f);
            const vec2 d{xb - a.x, zb - za};
            const f32 l = length(d);
            Particle o;
            o.pos = {(a.x + xb) * .5f, q.p.y};
            o.z = q.z + (za + zb) * .5f;
            o.size = half2(.13f * q.k, l * .62f);
            o.col = colf(0xd8e6ff, k);
            o.kind = (u32)PK::Streak;
            o.rotGlow = half2(std::atan2(-d.x, d.y), 5);
            o.depth = -2;
            out.push_back(o);
            o.size = half2(.55f * q.k, l * .7f);
            o.col = colf(0x7090ff, k * .35f);
            out.push_back(o);
            a.x = xb;
            za = zb;
        }
        light(lift(q.p, q.z), 9 * q.k, 5 * k, 0xc0d8ff);
        i++;
    }
    int n = 0;
    while (n < 4 && out_->shocks[(size_t)n].strength != 0) n++;  // 黒い穴のゆがみは、peril() が先に入れている
    for (size_t i = 0; i < wave_.size();) {
        Wave& q = wave_[i];
        q.t += dt;
        if (q.t >= q.life) {
            q = wave_.back();
            wave_.pop_back();
            continue;
        }
        if (n < 4) {
            const f32 u = q.t / q.life;
            out_->shocks[(size_t)n++] = {q.p, .3f + q.r * (1 - sq(1 - u)), q.k * (1 - u) * (calm_ ? .3f : 1.f)};
        }
        i++;
    }
    for (size_t i = 0; i < pops.size();) {
        pops[i].t += dt;
        if (pops[i].t >= pops[i].life) {
            pops[i] = pops.back();
            pops.pop_back();
        } else
            i++;
    }
}

// ------------------------------------------------------------ 出来事 33 種の見え方
void Viewer::fx(const FxEv& e) {
    const vec2 p = e.pos;
    const f32 g = height(p), z = g + e.z, k = e.p;
    const vec2 at = lift(p, z);
    const bool def = e.col == NOCOL;
    heard.push_back(e);
    const f32 far = length((at - (lo_ + hi_) * .5f)) / tmax(1.f, length(hi_ - lo_) * .5f), near = sat(1.6f - far);
    auto quake = [&](f32 v) {
        shakeK_ = tmin(.9f, shakeK_ + v * near);
        jolt = tmax(jolt, sat(v * near * 2.2f));
    };
    if (!seen(at, 9 + k * 2) && e.kind != Ev::Rocket && e.kind != Ev::Bolt) {
        if (e.kind == Ev::BigBoom) quake(k * .06f);
        return;
    }
    auto pop = [&](const char* icon, u32 col = 0xffffff, f32 px = 22) {
        if (pops.size() < 70 && ppt_ >= 11) pops.push_back({p, z, 0, 1.7f, px * (.8f + .2f * tmin(2.f, k)), icon, col});
    };
    if (coarse_) switch (e.kind) {
            case Ev::Boom:
            case Ev::BigBoom:
            case Ev::Bolt:
            case Ev::Level:
            case Ev::Warp:
            case Ev::Rocket:
            case Ev::Beam:
            case Ev::Ring:
            case Ev::Firework: break;
            default: return;
        }
    switch (e.kind) {
        case Ev::Hit:
            burst(PK::Voxel, 5, p, z, 2.6f, 1.8f, .35f, .035f, 0xfff4c0, 0xffb060, 2.6f, 7);
            {
                Pt& q = pt(PK::Star, p, z, .16f, .16f, .34f, colf(0xffffff, .9f), 1.8f);
                q.depth = -.5f;
                q.rot = r_.f() * 3;
            }
            break;
        case Ev::Smoke: smoke(1 + (int)(k * 2), p, z, .5f + k * .4f, 1.4f + k * .5f, def ? 0x6e6a66 : e.col, .9f + k * .3f); break;
        case Ev::Dust: smoke(1 + (int)(k * 3), p, z, .35f + k * .35f, .7f + k * .25f, def ? 0xb8a888 : e.col, .35f); break;
        case Ev::Fire:
            burst(PK::Voxel, 5 + (int)(k * 6), p, z, .7f + k * .4f, 1.8f + k * .6f, .55f, .06f + k * .03f, 0xffd060, 0xff5a1c, 2.8f, -.5f);
            smoke(1 + (int)k, p, z + .4f, .5f + k * .3f, 1.5f, 0x4a4442, 1.2f);
            flash_.push_back({at, 2.5f + k * 1.4f, 1.6f, 0, .5f, 0xff9040});
            break;
        case Ev::Spark:
            burst(PK::Spark, 5 + (int)(k * 6), p, z, 1.8f + k, 2.2f + k * .8f, .4f, .05f + k * .015f, def ? 0xffe090 : e.col, def ? 0xffa040 : e.col,
                2.6f, 6);
            break;
        case Ev::Boom:
        case Ev::BigBoom: {
            const bool big = e.kind == Ev::BigBoom;
            const f32 s = big ? 1.6f + k * .75f : .8f + k * .8f;
            const u32 fire = def ? 0xffb040 : e.col;
            flash_.push_back({at, 3.5f + s * 3.2f, big ? 6.f : 3.6f, 0, big ? .9f : .45f, def ? 0xffb868u : e.col});
            if (big) {
                white_ = tmax(white_, near * (calm_ ? .08f : .42f));
                wave_.push_back({at, 0, .55f + s * .08f, 4 + s * 3.4f, 1.1f});
            } else if (k > .9f)
                wave_.push_back({at, 0, .4f, 2 + s * 2.2f, .55f});
            {
                Pt& q = pt(PK::Glow, p, z + .3f, .28f + s * .05f, s * 1.1f, s * 2.4f, colf(0xfff0c8, .9f), 2.6f);
                q.depth = -2;
            }
            {
                Pt& q = pt(PK::Shock, p, g + .1f, .42f + s * .07f, s * .4f, s * 2.7f, colf(0xffe6c0, .7f), 1.1f);
                q.depth = -1;
            }
            burst(PK::Voxel, (int)(16 + s * 15), p, z, 2.4f + s * 1.9f, 3.2f + s * 1.5f, .8f + s * .1f, .07f + s * .018f, 0xffe080, fire, 2.7f, 9);
            burst(PK::Voxel, (int)(9 + s * 8), p, z, 2.2f + s * 1.5f, 3.6f + s * 1.3f, 1.3f, .07f + s * .02f, 0x4a443e, 0x8a7a68, 1, 10);
            smoke((int)(6 + s * 5), p, z, .7f + s * .75f, 1.6f + s * .35f, big ? 0x4e4844 : 0x5e5650, 1.2f + s * .5f);
            if (big) smoke((int)(5 + s * 3), p, z + 1 + s * .8f, 1 + s * .7f, 2.6f + s * .3f, 0x6a625c, 2.4f + s * .5f);
            quake(big ? .16f + s * .06f : .03f + s * .035f);
            break;
        }
        case Ev::Splash: {
            const u32 c = def ? 0xd8f0fa : e.col;
            burst(PK::Voxel, 4 + (int)(k * 7), p, z, .7f + k * .6f, 1.6f + k, .6f, .035f + k * .014f, c, def ? 0x7ab8d8 : e.col, 1.4f, 7);
            Pt& q = pt(PK::Ring, p, g + .02f, .7f, .1f, .35f + k * .5f, colf(c, .4f), .6f);
            q.fade = 0;
            break;
        }
        case Ev::Heal: {
            const u32 c = def ? 0x9af0b0 : e.col;
            for (int i = 0; i < 4 + (int)(k * 5); i++) {
                Pt& q = pt(PK::Star, p + vec2{r_.range(-1, 1), r_.range(-1, 1)} * (.3f + k * .35f), z + r_.f() * .3f, 1 + r_.f() * .5f, .05f, .13f,
                    colf(c), 1.9f);
                q.vz = .7f + r_.f() * .5f;
                q.fade = 1;
                q.depth = -.5f;
            }
            flash_.push_back({at, 2 + k, .9f, 0, .8f, c});
            break;
        }
        case Ev::Magic: {
            const u32 c = def ? 0xc8b0ff : e.col;
            for (int i = 0; i < 8 + (int)(k * 7); i++) {
                const f32 a = r_.f() * TAU, d = (.3f + k * .5f) * (.5f + .5f * r_.f());
                Pt& q = pt(
                    i & 1 ? PK::Star : PK::Spark, p + vec2{std::cos(a) * d, std::sin(a) * d * .8f}, z, .9f + r_.f() * .6f, .10f, .03f, colf(c), 2.2f);
                q.v = vec2{-std::sin(a), std::cos(a)} * (.8f + k * .3f);
                q.vz = .8f + r_.f();
                q.drag = 1;
                q.fade = 1;
                q.depth = -.5f;
            }
            {
                Pt& q = pt(PK::Ring, p, z, .6f, .2f, .6f + k * .7f, colf(c, .7f), 1.4f);
                q.depth = -.3f;
            }
            flash_.push_back({at, 2 + k * 1.2f, 1.4f, 0, .7f, c});
            break;
        }
        case Ev::Curse: {
            const u32 c = def ? 0x8a4ab8 : e.col;
            smoke(2 + (int)(k * 3), p, z, .5f + k * .35f, 1.3f, c, .8f);
            burst(PK::Voxel, 3 + (int)(k * 4), p, z, .7f, 1.3f, .9f, .04f, c, 0x30203a, 1.5f, -.6f);
            flash_.push_back({at, 2 + k, .7f, 0, .6f, c});
            break;
        }
        case Ev::Bolt:
            zap_.push_back({p, g, 0, .8f + k * .35f, r_.next()});
            white_ = tmax(white_, near * (calm_ ? .06f : .30f));
            burst(PK::Voxel, 14, p, g + .2f, 3, 3.4f, .6f, .05f, 0xffffff, 0x90b8ff, 3, 9);
            smoke(3, p, g, .6f, 1.6f, 0x4a4648, 1);
            wave_.push_back({lift(p, g), 0, .35f, 3.5f, .4f});
            quake(.08f);
            break;
        case Ev::Level: {
            const u32 c = def ? 0xffe28a : e.col;
            const f32 R = .5f + k * .6f;
            for (int i = 0; i < 3; i++) {
                Pt& q = pt(PK::Ring, p, g + .1f, 1.1f + (f32)i * .22f, R * .3f, R * (1.3f + (f32)i * .35f), colf(c, .8f), 1.5f);
                q.vz = 1.2f + (f32)i * .8f;
                q.depth = -1;
            }
            {
                Pt& q = pt(PK::Streak, p, g + 5, 1.1f, R * .6f, R * .2f, colf(c, .5f), 1.6f);
                q.asp = 9 / tmax(.2f, R);
                q.depth = -1.2f;
                q.fade = 1;
            }
            for (int i = 0; i < 10 + (int)(k * 9); i++) {
                const f32 a = r_.f() * TAU;
                Pt& q = pt(PK::Star, p + vec2{std::cos(a), std::sin(a)} * R, g + r_.f() * .4f, 1.3f + r_.f() * .6f, .12f, .05f,
                    colf(r_.chance(.3f) ? 0xffffff : c), 2.2f);
                q.vz = 1.6f + r_.f() * 1.6f;
                q.fade = 1;
                q.depth = -1;
            }
            flash_.push_back({at, 3 + k * 1.6f, 2, 0, 1.2f, c});
            break;
        }
        case Ev::Build:
            smoke(2 + (int)(k * 2), p, z - .4f, .5f + k * .25f, .9f, 0xd0c0a0, .4f);
            burst(PK::Voxel, 4 + (int)(k * 4), p, z, 1.4f, 2.4f, .6f, .05f, 0xc89a60, 0xe8d8b0, 1, 9);
            break;
        case Ev::Crumble:
            burst(PK::Voxel, 6 + (int)(k * 13), p, z, 1.2f + k * .8f, 2 + k * .7f, 1.2f, .07f + k * .016f, def ? 0x8a8278 : e.col,
                def ? 0xc0b4a0 : 0xffffff, 1, 10);
            smoke(3 + (int)(k * 5), p, z * .5f + g * .5f, .7f + k * .6f, 1.7f + k * .3f, 0xa89c8c, .5f + k * .2f);
            if (k > .9f) quake(.02f + k * .02f);
            break;
        case Ev::Chop:
            burst(PK::Voxel, 3 + (int)(k * 3), p, z, 1.3f, 1.8f, .6f, .04f, 0xb88850, 0xe0c090, 1, 9);
            burst(PK::Voxel, 2, p, z + .8f, .5f, .4f, 1.3f, .04f, 0x6a9a48, 0x90b858, 1, 2);
            break;
        case Ev::Mine:
            burst(PK::Voxel, 4, p, z, 1.3f, 2, .6f, .045f, 0x8a8a90, 0xc0c0c8, 1, 9);
            burst(PK::Spark, 2, p, z, 1.6f, 1.6f, .25f, .05f, 0xffe090, 0xffc060, 2.4f, 6);
            break;
        case Ev::Coin:
            pop("coin", 0xffffff, 20);
            burst(PK::Spark, 4, p, z, .8f, 1.4f, .5f, .05f, 0xffe070, 0xffd040, 2, 4);
            break;
        case Ev::Heart: pop("love"); break;
        case Ev::Note: pop("music"); break;
        case Ev::Zzz: pop("sleep"); break;
        case Ev::Pray: pop("faith", 0xffffff, 18); break;
        case Ev::Birth:
            pop("people", 0xffffff, 20);
            for (int i = 0; i < 7; i++) {
                Pt& q = pt(PK::Star, p + vec2{r_.range(-.5f, .5f), r_.range(-.4f, .4f)}, z, 1.1f, .10f, .04f, colf(i & 1 ? 0xffd0e0 : 0xfff0b0), 2);
                q.vz = .7f + r_.f();
                q.fade = 1;
                q.depth = -.6f;
            }
            break;
        case Ev::Death:
            for (int i = 0; i < 5; i++) {
                Pt& q = pt(PK::Smoke, p + vec2{r_.range(-.25f, .25f), 0}, z, 1.4f + r_.f() * .5f, .10f * tmax(1.f, k), .22f * tmax(1.f, k),
                    colf(0xe8f0f8, .6f));
                q.vz = .8f + r_.f() * .5f;
                q.fade = 1;
                q.depth = -.4f;
            }
            break;
        case Ev::Snow: {
            const f32 q0 = z;
            for (int i = 0; i < 3 + (int)(k * 3); i++) {
                Pt& q = pt(PK::Voxel, p + vec2{r_.range(-1.2f, 1.2f), r_.range(-1, 1)}, q0 + r_.f(), 1.6f, .04f, .03f, colf(0xf4faff), 1.3f);
                q.vz = -.8f;
                q.v = {r_.range(-.3f, .3f), 0};
                q.floor = g;
                q.fade = 2;
            }
            break;
        }
        case Ev::Beam: {
            if (def) break;
            const f32 R = tmax(.4f, k * .28f);
            Pt& q = pt(PK::Streak, p, g + 11, 1, R, R * .3f, colf(e.col, .85f), 2.6f);
            q.asp = 15 / R;
            q.depth = -2;
            Pt& u = pt(PK::Glow, p, g + .3f, 1, R * 2.4f, R * 1.4f, colf(e.col, .8f), 1.8f);
            u.depth = -1;
            flash_.push_back({at, 3 + k, 3, 0, 1, e.col});
            break;
        }
        case Ev::Ring: {
            const u32 c = def ? 0xffffff : e.col;
            for (int i = 0; i < 2; i++) {
                Pt& q = pt(PK::Ring, p, z, .7f + k * .07f + (f32)i * .15f, .2f, k * (1.15f - (f32)i * .3f), colf(c, .75f), 1.3f);
                q.depth = -.5f;
            }
            flash_.push_back({at, 1.5f + k, .8f, 0, .6f, c});
            break;
        }
        case Ev::Shot: {
            Pt& q = pt(PK::Spark, p, z, .09f, .22f * tmax(.7f, k), .1f, colf(0xffe8b0), 3.4f);
            q.depth = -.5f;
            if (k > 1.2f) {
                smoke(3, p, z, .5f * k * .6f, 1, 0xb0aca6, .5f);
                quake(.012f * k);
            } else
                smoke(1, p, z, .2f, .5f, 0xc0bcb6, .3f);
            flash_.push_back({at, 1.6f + k * .8f, 1.2f, 0, .12f, 0xffd890});
            break;
        }
        case Ev::Cheer:
            for (int i = 0; i < 6 + (int)(k * 8); i++) {
                static constexpr u32 C[5] = {0xff7a7a, 0xffd24a, 0x7ad880, 0x6ab8ff, 0xd890ff};
                Pt& q = pt(PK::Voxel, p + vec2{r_.range(-1, 1), r_.range(-.6f, .6f)} * k, z + .4f, 1.5f + r_.f() * .8f, .045f, .04f,
                    colf(C[r_.below(5)]), 1.3f);
                q.vz = 2.6f + r_.f() * 1.6f;
                q.v = {r_.range(-1, 1), r_.range(-.4f, .4f)};
                q.grav = 3.4f;
                q.vr = r_.range(-9, 9);
                q.floor = g;
                q.fade = 2;
                q.drag = .5f;
            }
            if (r_.chance(.5f)) pop("smile", 0xffffff, 20);
            break;
        case Ev::Harvest:
            burst(PK::Voxel, 3 + (int)(k * 4), p, z, .9f, 2, .7f, .04f, def ? 0xe8c850 : e.col, def ? 0x9ab850 : 0xffffff, 1.1f, 7);
            break;
        case Ev::Rocket:
            rise_.push_back({p, g + e.z, .4f, 0, 1.1f + k * .55f});
            smoke(14, p, g, 1.6f, 3.4f, 0xe0dcd6, .8f);
            flash_.push_back({at, 9, 3, 0, 2.6f, 0xffb860});
            quake(.10f);
            break;
        case Ev::Warp: {
            const u32 c = def ? 0x8ad8ff : e.col;
            for (int i = 0; i < 4; i++) {
                Pt& q = pt(PK::Ring, p, g + .1f + (f32)i * .5f, .9f + (f32)i * .12f, k * .9f, .15f, colf(i & 1 ? 0xc090ff : c, .8f), 1.8f);
                q.depth = -1;
                q.vz = 1.4f;
            }
            {
                Pt& q = pt(PK::Streak, p, g + 7, 1, .3f + k * .16f, .05f, colf(c, .8f), 2.6f);
                q.asp = 9 / (.3f + k * .16f);
                q.depth = -1.5f;
            }
            for (int i = 0; i < 8 + (int)(k * 6); i++) {
                const f32 a = r_.f() * TAU, d = .5f + k * .7f;
                Pt& q = pt(PK::Star, p + vec2{std::cos(a), std::sin(a)} * d, z, .8f, .05f, .12f, colf(c), 2.4f);
                q.v = vec2{-std::cos(a), -std::sin(a)} * (d * 1.2f);
                q.vz = 1.6f;
                q.depth = -1;
            }
            wave_.push_back({at, 0, .6f, 1.5f + k * 1.6f, .7f});
            flash_.push_back({at, 3 + k * 1.3f, 2.6f, 0, .9f, c});
            break;
        }
        case Ev::Firework: {
            const Color c0 = def ? hsv(r_.f(), .75f, 1) : Color(e.col), c1 = hsv(r_.f(), .55f, 1);
            auto hex = [](Color c) { return (u32)c.r << 16 | (u32)c.g << 8 | c.b; };
            const int n = (int)((26 + k * 16) * keep_);
            const f32 v = 2.2f + k * 1.1f;
            for (int i = 0; i < n; i++) {
                const f32 a = r_.f() * TAU, u = std::sqrt(r_.f());
                Pt& q = pt(PK::Spark, p, z, 1.1f + r_.f() * .5f, .12f, .05f, colf(hex(i % 3 ? c0 : c1)), 3);
                q.v = {std::cos(a) * u * v, 0};
                q.vz = std::sin(a) * u * v + .3f;
                q.grav = 1.3f;
                q.drag = 1.1f;
                q.fade = 2;
                q.depth = -3;
                q.p.y += 0;
            }
            {
                Pt& q = pt(PK::Glow, p, z, .3f, .5f, 1.6f + k * .4f, colf(0xffffff, .7f), 1.6f);
                q.depth = -3;
            }
            flash_.push_back({lift(p, g), 6 + k * 2, 1.2f, 0, 1.1f, hex(c0)});
            break;
        }
        default: break;
    }
}

// ------------------------------------------------------------ 人
void Viewer::orbit(int k, vec2 at, f32 z, f32 sc, u32 seed) {
    if (k < 0 || k >= (int)cur_->orbits.size()) return;
    const Orbit& o = cur_->orbits[(size_t)k];
    for (int i = 0; i < o.n; i++) {
        const f32 a = (f32)std::fmod(clock_ * 1.1 + (f64)h01(seed) * 6.0, (f64)TAU) + (f32)i * TAU / (f32)o.n;
        Inst I;
        I.pos = at + vec2{std::cos(a) * .62f * sc, 0};
        I.z = z + (.48f + .10f * std::sin(a * 2)) * sc;
        I.depth = std::sin(a) * .45f * sc;
        I.spr = (u32)art::sprHeld(o.held[i], 0, 0) | (std::cos(a) > 0 ? IF_FLIP : 0u) | IF_GLOW;
        I.team = packTeam(0, 0);
        I.fx = packFx(0, 0, 0, tmin(3.5f, .8f * sc), seed);
        out_->units.push_back(I);
    }
}

void Viewer::body(const Man& m, vec2 at, f32 z, int hide, f32 t) {
    const Snap& s = *cur_;
    const Act act = (Act)m.act;
    const u32 h = hash32(m.uid);
    const f32 ph = h01(h), T = (f32)std::fmod(clock_, 4096.0), sc = (f32)m.sc / 64.f * (.96f + .08f * h01(h >> 7));
    const vec2 mv = m.b - m.a;
    const bool go = s.moving && dot(mv, mv) > 1e-5f;
    const int fade = m.fl & UF_HIDE ? 96 : 255;
    if (m.veh) {  // 乗り物
        const int v = tmin<int>(m.veh - 1, art::VEHICLES - 1), d8 = heading(go ? mv : vec2{}, m.dir), d5 = d8 <= 4 ? d8 : 8 - d8;
        const bool ship = v <= (int)Vehicle::Submarine, air = v >= (int)Vehicle::Airship;
        Inst I;
        I.pos = at;
        I.z = z + (ship ? .035f * std::sin(T * 1.7f + ph * 6) : (air ? .16f * std::sin(T * 1.2f + ph * 6) : 0.f));
        I.spr = (u32)art::sprVehicle(v, d5) | (d8 > 4 ? IF_FLIP : 0u);
        I.dye = m.dye;
        I.team = packTeam(m.team, hide, fade);
        I.fx = packFx(0, m.fl & UF_BURN ? 6 : 0, 0, sc, h);
        out_->units.push_back(I);
        if (!coarse_ && go) {
            const vec2 u = normalize(mv);
            if (ship) {
                if (turn(7, h)) {
                    Pt& q = pt(PK::Smoke, at - u * .8f + vec2{r_.range(-.3f, .3f), r_.range(-.2f, .2f)}, 0, 1.6f, .10f, .38f, colf(0xe4f4fa, .5f));
                    q.fade = 1;
                    q.depth = 1.5f;
                }
            } else if (v >= (int)Vehicle::Car && v <= (int)Vehicle::Artillery && v != (int)Vehicle::HoverCar && v != (int)Vehicle::HoverTank
                && turn(2.4, h))
                smoke(1, at - u * .8f, z + .2f, .22f, .8f, 0xb0aca4, .5f);
            else if (v == (int)Vehicle::Rocket || v == (int)Vehicle::Fighter) {
                if (turn(20, h)) {
                    Pt& q = pt(PK::Smoke, at - u * .9f, z + .4f, .9f, .08f, .26f, colf(0xf0f0f4, .6f));
                    q.fade = 1;
                }
            }
        }
        if (night_ > .3f && ppt_ >= 9 && v >= (int)Vehicle::Car)
            light(lift(at + (go ? normalize(mv) * .9f : vec2{}), z), 2.4f, 1.1f * night_, 0xfff0d0);
        return;
    }
    int f = 0;
    f32 hop = 0;
    const f32 w = fract(T * (1.5f + .25f * (f32)s.speed) + ph);
    if (m.fl & UF_SLEEP)
        f = 7;
    else if (m.fl & UF_STUN)
        f = 0;
    else if (go)
        f = 1 + ((int)(T * rate_ * (act == Act::Flee || act == Act::March ? 1.25f : 1.f) + ph * 4) & 3);
    else if (!s.moving)
        f = act == Act::Fight ? 5 : 0;
    else if (act == Act::Fight)
        f = m.cool > 9 ? 6 : (m.cool < 5 ? 5 : 0);
    else if (act >= Act::Farm && act <= Act::Dig && m.phase == 1)
        f = w < .55f ? 5 : 6;
    else if (act == Act::Play || act == Act::Feast || act == Act::Protest) {
        hop = std::fabs(std::sin((T * 3.1f + ph * 3) * PI)) * .13f;
        f = w < .5f ? 5 : 0;
    } else if (act == Act::Heal || act == Act::Trade || act == Act::Chat || act == Act::Court)
        f = fract(T * .35f + ph) < .22f ? 6 : 0;
    const bool west = m.dir == 3, lying = f == 7, swim = m.fl & UF_SWIM;
    const int dir = west ? 2 : m.dir & 3;
    const bool child = m.outfit <= 1;
    if (swim) {
        z += -.31f * sc + .03f * std::sin(T * 2.4f + ph * 6);
        hide = tmax(hide, (int)(5.6f * sc));
        if (go && !coarse_ && turn(3, h)) {
            Pt& q = pt(PK::Ring, at, height(at), .8f, .10f, .34f, colf(0xd8f0fa, .4f), .5f);
            q.depth = .3f;
        }
    }
    z += hop * sc;
    const u32 flip = west ? IF_FLIP : 0u;
    const int burn = m.fl & UF_BURN ? 5 : 0;
    const size_t idx = (size_t)(&m - s.men.data());
    const int flash = idx < hit_.size() && hit_[idx] && t < .9f ? 9 : 0;
    auto put = [&](int spr, vec2 off, int order, f32 k = 1) {
        Inst I;
        I.pos = {at.x + (west ? -off.x : off.x) * sc, at.y};
        I.z = z + off.y * sc;
        I.spr = (u32)spr | flip;
        I.dye = m.dye;
        const int hd = hide - (int)(off.y * sc * 16.f);
        I.team = packTeam(m.team, order == 1 ? hide : tmax(0, hd), fade);
        I.fx = packFx(0, burn, flash, sc * k, h >> 9);
        I.depth = -.0016f * (f32)order;
        out_->units.push_back(I);
    };
    const int race = tmin<int>(m.race, art::RACES - 1), sex = m.sex & 1, outfit = tmin<int>(m.outfit, art::OUTFITS - 1);
    const Joint& j = joint(race, sex, child, dir, f);
    const bool fine = !coarse_ && !lying;
    const f32 hk = child ? .9f : 1.f;
    const int pose = f == 5 ? 1 : (f == 6 ? 2 : 0);
    if (fine && m.held != 255 && dir == 1 && !swim) put(art::sprHeld(m.held, dir, pose), j.hand, 0);
    if (fine && m.back != 255 && dir != 1) put(art::sprBack(m.back, dir), j.back, 0);
    put(art::sprBody(race, sex, outfit, dir, f), {0, 0}, 1);
    if (fine) {
        int hair = m.hair;
        if (m.hat != 255 && (hair == 3 || hair == 13 || hair == 14 || hair == 16)) hair = 1;  // 逆立った髪は、帽子をかぶるとつぶれる
        put(art::sprHair(race, hair, dir), j.head, 2, hk);
        if (m.beard != 255) put(art::sprHair(race, m.beard, dir), j.head, 3, hk);
        if (m.hat != 255) put(art::sprHat(race, m.hat, dir), j.head, 4, hk);
        if (m.back != 255 && dir == 1) put(art::sprBack(m.back, dir), j.back, 5);
        if (m.held != 255 && dir != 1 && !swim) put(art::sprHeld(m.held, dir, pose), j.hand, 6);
        if (m.held == (int)art::Held::Torch) light(lift(at, z + .8f), 2.6f, (.5f + night_) * (.9f + .1f * std::sin(T * 13 + ph * 40)), 0xffa850);
    }
    if (m.orbit >= 0) orbit(m.orbit, at, z, sc, h);
    if (coarse_) return;
    if ((m.fl & UF_BURN) && turn(16, h)) {
        Pt& q = pt(
            PK::Voxel, at + vec2{r_.range(-.2f, .2f), -.05f}, z + r_.f() * .7f, .45f, .07f, .02f, colf(r_.chance(.5f) ? 0xffc040 : 0xff6a20), 2.8f);
        q.vz = 1.5f;
        q.depth = -.1f;
        light(lift(at, z), 2, .9f, 0xff9040);
    }
    if ((m.fl & UF_GOD) && turn(1.4, h)) {
        Pt& q = pt(PK::Star, at + vec2{r_.range(-.35f, .35f), 0}, z + r_.f() * .8f, 1, .03f, .09f, colf(0xffeec0), 1.8f);
        q.vz = .5f;
        q.fade = 1;
        q.depth = -.2f;
    }
    if ((m.fl & UF_STUN) && turn(5, h)) {
        const f32 a = T * 5;
        Pt& q = pt(PK::Star, at + vec2{std::cos(a) * .28f, 0}, z + .95f * sc, .5f, .07f, .03f, colf(0xffe070), 2);
        q.depth = -.3f;
    }
    if ((m.fl & UF_SICK) && turn(.8, h)) {
        Pt& q = pt(PK::Smoke, at, z + .8f * sc, 1.1f, .06f, .15f, colf(0x9ac060, .6f));
        q.vz = .5f;
        q.fade = 1;
        q.depth = -.2f;
    }
    if (lying && ppt_ >= 15 && pops.size() < 40 && turn(.32, h)) pops.push_back({at, z + .5f, 0, 1.9f, 15, "sleep", 0xffffff});
    if (ppt_ >= 14 && marks.size() < 160) {
        if (m.fl & UF_FAV) marks.push_back({at, z + 1.28f * sc, "star", -1, 0xffffff});
        if (act == Act::Fight && m.hp < 250) marks.push_back({at, z + 1.18f * sc, "", (f32)m.hp / 255.f, 0x7ade7a});
    }
}

void Viewer::men(f32 t) {
    for (const Man& m : cur_->men) {
        const vec2 at = lerp(m.a, m.b, t);
        const f32 z = lerp((f32)m.za, (f32)m.zb, t) / 16.f;
        if (seen(lift(at, z), 2.6f)) body(m, at, z, (int)lerp((f32)m.ha, (f32)m.hb, t), t);
    }
    if (coarse_) return;
    for (const Troop& q : cur_->troops) {  // 軍の旗と開拓団
        const vec2 at = q.b;
        if (!seen(lift(at, (f32)q.zb / 16.f), 2) || q.mode == 2) continue;
        Inst I;
        I.pos = at + vec2{.34f, .05f};
        I.z = (f32)q.zb / 16.f;
        I.spr = (u32)art::sprProp(q.state == AR_SETTLE ? P_::Cart : P_::Banner) | IF_SWAY;
        I.team = packTeam(teamOf(q.nation), 0);
        I.fx = packFx(0, 0, 0, .95f, q.uid);
        out_->units.push_back(I);
    }
}

// ------------------------------------------------------------ 動物と魔物
void Viewer::beasts(f32 t) {
    const Snap& s = *cur_;
    const f32 T = (f32)std::fmod(clock_, 4096.0);
    for (size_t i = 0; i < s.beastV.size(); i++) {
        const Critter& m = s.beastV[i];
        const BeastDef& d = beastDef(m.kind);
        const vec2 at = lerp(m.a, m.b, t), mv = m.b - m.a;
        f32 z = lerp((f32)m.za, (f32)m.zb, t) / 16.f;
        const f32 sc = (f32)m.sc / 64.f;
        if (!seen(lift(at, z), 2 + d.size * sc * 1.4f)) continue;
        const u32 h = hash32(m.uid);
        const f32 ph = h01(h);
        const bool go = s.moving && dot(mv, mv) > 1e-5f, air = d.flags & BF_AIR, sea = d.flags & BF_WATER, boss = d.flags & BF_BOSS;
        const f32 step = rate_ * clamp(1.15f / std::sqrt(tmax(.3f, d.size)), .35f, 1.3f);
        int f = 0;
        if (m.state == BS_STRIKE)
            f = m.cool > (boss ? 24 : 12) ? 5 : 4;
        else if (m.fl & (UF_SLEEP | UF_STUN))
            f = 0;
        else if (go)
            f = (int)(T * step + ph * 4) & 3;
        else if (air)
            f = (int)(T * 6 + ph * 4) & 3;
        else if (sea)
            f = (int)(T * 2.4f + ph * 4) & 3;
        else if (m.state == BS_EAT)
            f = fract(T * .7f + ph) < .3f ? 1 : 0;
        int hide = (int)lerp((f32)m.ha, (f32)m.hb, t);
        if (m.fl & UF_SWIM) {
            z -= .20f * d.size * sc;
            hide = tmax(hide, (int)(3.6f * d.size * sc));
        }
        if (air) z += .06f * std::sin(T * 2 + ph * 6);
        const bool west = m.dir == 3;
        const int flash = i < hitB_.size() && hitB_[i] && t < .9f ? 9 : 0;
        Inst I;
        I.pos = at;
        I.z = z;
        I.spr = (u32)art::sprBeast(tmin<int>(m.kind, art::BEASTS - 1), west ? 2 : m.dir & 3, f) | (west ? IF_FLIP : 0u);
        I.team = packTeam(m.team, hide, m.fl & UF_HIDE ? 96 : 255);
        I.fx = packFx(0, m.fl & UF_BURN ? 5 : 0, flash, sc, h);
        I.dye = 0x60100000u;
        out_->units.push_back(I);
        if (m.orbit >= 0) orbit(m.orbit, at, z, sc * tmax(1.f, d.size * .8f), h);
        const art::Beast b = (art::Beast)m.kind;
        if (b == art::Beast::Wisp || b == art::Beast::Phoenix || b == art::Beast::Seraph || b == art::Beast::Unicorn)
            light(lift(at, z + .5f), 2 + d.size, .5f + night_, b == art::Beast::Phoenix ? 0xff9040 : 0xc8e8ff);
        if (coarse_) continue;
        if ((m.fl & UF_BURN) && turn(16, h)) {
            Pt& q = pt(PK::Voxel, at + vec2{r_.range(-.3f, .3f), -.05f} * d.size, z + r_.f() * .7f, .45f, .08f, .02f,
                colf(r_.chance(.5f) ? 0xffc040 : 0xff6a20), 2.8f);
            q.vz = 1.5f;
            q.depth = -.2f;
            light(lift(at, z), 2, .9f, 0xff9040);
        }
        if ((m.fl & UF_GOD) && turn(1.4, h)) {
            Pt& q = pt(PK::Star, at + vec2{r_.range(-.4f, .4f), 0} * d.size, z + r_.f() * .8f, 1, .03f, .09f, colf(0xffeec0), 1.8f);
            q.vz = .5f;
            q.fade = 1;
            q.depth = -.3f;
        }
        if ((m.fl & UF_STUN) && turn(5, h)) {
            Pt& q = pt(PK::Star, at + vec2{std::cos(T * 5) * .3f, 0}, z + d.size * .8f * sc, .5f, .07f, .03f, colf(0xffe070), 2);
            q.depth = -.4f;
        }
        if ((m.fl & UF_SLEEP) && ppt_ >= 17 && pops.size() < 40 && turn(.22, h))
            pops.push_back({at, z + d.size * .6f, 0, 1.9f, 14, "sleep", 0xffffff});
        if (ppt_ >= 14 && marks.size() < 160) {
            if (m.fl & UF_FAV) marks.push_back({at, z + (d.size * .9f + .35f) * sc, "star", -1, 0xffffff});
            if ((boss || m.state == BS_STRIKE || m.state == BS_FLEE) && m.hp < 250)
                marks.push_back({at, z + (d.size * .85f + .25f) * sc, "", (f32)m.hp / 255.f, boss ? 0xff8a50u : 0x7ade7au});
        }
    }
}

// ------------------------------------------------------------ 飛び道具
void Viewer::flies(f32 t) {
    auto& out = out_->parts;
    for (const Fly& f : cur_->flies) {
        const vec3 p = lerp(f.a, f.b, t), d = f.b - f.a;
        const vec2 at{p.x, p.y};
        if (!seen(lift(at, p.z), 3)) continue;
        const vec2 u{d.x, d.y + d.z * zs_};
        const f32 l = length(u), ang = std::atan2(-u.x, u.y);
        const u32 h = hash32((u32)(f.b.x * 97) ^ (u32)(f.b.y * 131) << 8);
        auto put = [&](PK k, f32 hw, f32 hh, u32 col, f32 glow, f32 back = 0) {
            Particle o;
            o.pos = {p.x - (l > 0 ? u.x / l * back : 0), p.y};
            o.z = p.z - (l > 0 ? u.y / l * back : 0);
            o.size = half2(hw, hh);
            o.col = col;
            o.kind = (u32)k | h << 8;
            o.rotGlow = half2(ang, glow);
            o.depth = -.3f;
            out.push_back(o);
        };
        switch ((Sk)f.kind) {
            case Sk::Arrow:
                put(PK::Voxel, .022f, .24f, colf(0x7a5a38), 1);
                put(PK::Voxel, .034f, .05f, colf(0xd8dce4), 1.2f, -.24f);
                break;
            case Sk::Bullet: put(PK::Streak, .05f, .42f, colf(0xffe8a0), 3); break;
            case Sk::Shell:
                put(PK::Voxel, .09f, .13f, colf(0x3a3a40), 1);
                if (turn(30, h)) {
                    Pt& q = pt(PK::Smoke, at, p.z, .7f, .07f, .22f, colf(0xb0aca8, .6f));
                    q.fade = 1;
                }
                break;
            case Sk::Laser:
                put(PK::Streak, .10f, tmax(1.2f, l * .7f), colf(0xff6a6a), 3.6f);
                put(PK::Streak, .04f, tmax(1.2f, l * .7f), colf(0xffffff), 4);
                light(lift(at, p.z), 2, 1, 0xff7070);
                break;
            case Sk::Fireball:
                put(PK::Spark, .34f, .34f, colf(0xffb050), 3.4f);
                put(PK::Voxel, .12f, .12f, colf(0xffe090), 3);
                light(lift(at, p.z), 3, 1.7f, 0xff9040);
                if (turn(26, h)) {
                    Pt& q = pt(PK::Voxel, at, p.z, .45f, .09f, .02f, colf(0xff7a28), 2.8f);
                    q.vz = .8f;
                }
                break;
            case Sk::Missile:
                put(PK::Voxel, .06f, .20f, colf(0xe0e4ea), 1.1f);
                put(PK::Spark, .16f, .22f, colf(0xffc060), 3.4f, .26f);
                if (turn(34, h)) {
                    Pt& q = pt(PK::Smoke, at - vec2{u.x, 0} * (l > 0 ? .3f / l : 0), p.z, 1.1f, .08f, .30f, colf(0xf0eeea, .7f));
                    q.fade = 1;
                }
                break;
            case Sk::Rock: {
                Particle o;
                o.pos = at;
                o.z = p.z;
                o.size = half2(.16f, .16f);
                o.col = colf(0x6a625a);
                o.kind = 0;
                o.rotGlow = half2((f32)std::fmod(clock_ * 9, 64.0), 1);
                o.depth = -.3f;
                out.push_back(o);
                if (turn(18, h)) {
                    Pt& q = pt(PK::Voxel, at, p.z, .4f, .05f, .02f, colf(0xffa040), 2);
                    q.vz = .4f;
                }
                break;
            }
            case Sk::Ice:
                put(PK::Star, .20f, .20f, colf(0xc0ecff), 2.6f);
                if (turn(24, h)) {
                    Pt& q = pt(PK::Voxel, at, p.z, .5f, .045f, .02f, colf(0xd8f4ff), 1.6f);
                    q.vz = -.3f;
                }
                break;
            case Sk::Holy:
                put(PK::Star, .24f, .24f, colf(0xffeaa0), 3);
                light(lift(at, p.z), 2.2f, 1, 0xffe8a0);
                break;
            case Sk::Bomb:
                put(PK::Disc, .15f, .15f, colf(0x2a2a32), 1);
                if (turn(20, h)) {
                    Pt& q = pt(PK::Spark, at, p.z + .18f, .25f, .06f, .02f, colf(0xffd070), 3);
                    q.vz = .8f;
                }
                break;
            default: put(PK::Spark, .1f, .1f, colf(0xffffff), 2); break;
        }
    }
}

// ------------------------------------------------------------ 災いと爆弾
void Viewer::clouds(vec2 at, f32 r, f32 z, u32 col, u32 seed, f32 a, int n) {
    const f32 T = (f32)std::fmod(clock_, 4096.0);
    for (int i = 0; i < n; i++) {
        const u32 h = hash32(seed * 31u + (u32)i);
        const f32 an = h01(h) * TAU, d = std::sqrt(h01(hash32(h + 1))) * r, s = 1.1f + h01(hash32(h + 2)) * .9f + r * .10f;
        Particle o;
        o.pos = at + vec2{std::cos(an) * d + .4f * std::sin(T * .25f + an), std::sin(an) * d * .8f};
        o.z = z + .5f * h01(hash32(h + 3)) + .15f * std::sin(T * .5f + an * 3);
        o.size = half2(s, s * .62f);
        o.col = colf(col, a);
        o.kind = (u32)PK::Smoke | (h & 0xffff) << 8;
        o.rotGlow = half2(0, 1);
        o.depth = -6;
        if (seen(lift(o.pos, o.z), 3)) out_->parts.push_back(o);
    }
}

void Viewer::peril(const Peril& q, vec2 at, f32 z, f32 t) {
    const f32 T = (f32)std::fmod(clock_, 4096.0), r = q.r;
    auto& out = out_->parts;
    const bool run = cur_->moving;
    const f32 sp = run ? 1.f : 0.f;
    auto many = [&](f32 rate) {
        const f32 n = rate * dt_ * keep_ * sp;
        return (int)n + (r_.f() < fract(n));
    };
    auto spot = [&](f32 k) {
        const f32 a = r_.f() * TAU, d = std::sqrt(r_.f()) * k;
        return at + vec2{std::cos(a) * d, std::sin(a) * d};
    };
    auto draw = [&](PK k, vec2 p, f32 pz, f32 hw, f32 hh, u32 col, f32 glow, f32 rot = 0, f32 depth = 0) {
        Particle o;
        o.pos = p;
        o.z = pz;
        o.size = half2(hw, hh);
        o.col = col;
        o.kind = (u32)k | (q.seed & 0xffff) << 8;
        o.rotGlow = half2(rot, glow);
        o.depth = depth;
        out.push_back(o);
    };
    auto prop = [&](P_ p, vec2 a, f32 pz, f32 sc, u32 fl = 0, int rot = 0, int fade = 255, int burn = 0) {
        Inst I;
        I.pos = a;
        I.z = pz;
        I.spr = (u32)art::sprProp(p) | fl;
        I.team = packTeam(0, 0, fade);
        I.fx = packFx(0, burn, rot, tmin(3.95f, sc), q.seed);
        out_->units.push_back(I);
    };
    auto rain = [&](f32 rate, u32 col, f32 top) {
        for (int i = many(tmin(900.f, r * r * rate)); i > 0; i--) {
            const vec2 p = spot(r);
            Pt& d = pt(PK::Streak, p, z + top, .42f, .022f, .022f, colf(col, .55f), .9f);
            d.asp = 15;
            d.vz = -top / .42f;
            d.fade = 3;
            d.depth = -1;
        }
    };
    auto flakes = [&](f32 rate, u32 col, f32 top, f32 v) {
        for (int i = many(tmin(420.f, r * r * rate)); i > 0; i--) {
            const vec2 p = spot(r);
            Pt& d = pt(PK::Voxel, p, z + top, top / v, .045f, .045f, colf(col), 1.2f);
            d.vz = -v;
            d.v = {r_.range(-.5f, .5f) + .3f, 0};
            d.fade = 2;
            d.vr = r_.range(-2, 2);
            d.depth = -1;
        }
    };
    const f32 near = sat(1.4f - length(lift(at, z) - (lo_ + hi_) * .5f) / tmax(1.f, length(hi_ - lo_) * .5f));
    const int nc = clamp((int)(r * 1.6f), 6, 26);
    switch (q.kind) {
        case Hz::Tornado: {
            const f32 sc = clamp(r * .66f, .8f, 3.9f);
            const int f = (int)(T * 11);
            prop(P_::Tornado0, at + vec2{std::sin(T * 7) * .10f * sc, 0}, z, sc, f & 1 ? IF_FLIP : 0u, 0, 235);
            prop(P_::Tornado0, at + vec2{std::sin(T * 5 + 2) * .16f * sc, .1f}, z + .1f, sc * 1.08f, f & 2 ? IF_FLIP : 0u, 0, 120);
            for (int i = 0; i < 30; i++) {
                const f32 s = h01(hash32(q.seed + (u32)i * 7u)), u = fract(T * (.35f + .3f * s) + s * 9), R = (.3f + u * 1.1f) * sc,
                          a = T * (7 - 3 * u) + s * 40;
                draw(PK::Voxel, at + vec2{std::cos(a) * R, std::sin(a) * R * .5f}, z + u * 4.4f * sc, .05f + .05f * s, .05f + .05f * s,
                    colf(i % 3 ? 0x8a7a60u : 0x6a8a48u), 1, a, std::sin(a) * R);
            }
            for (int i = many(16); i > 0; i--) smoke(1, spot(r * .8f), z, .6f * sc, 1.1f, 0xb0a488, .5f);
            shakeK_ = tmax(shakeK_, .03f * near);
            break;
        }
        case Hz::Meteor: {
            const f32 h = lerp(q.z + 1.1f, q.z, t), s = clamp(r * .55f, .8f, 3.6f);
            const vec2 p = at + vec2{h * .42f, 0};
            const f32 pz = z + h;
            prop(P_::Meteor, p, pz, s, 0, 0, 255, 2);
            draw(PK::Glow, p, pz + s * .5f, s * 1.7f, s * 1.7f, colf(0xff9a40, .9f), 2.4f, 0, -1);
            for (int i = many(90); i > 0; i--) {
                Pt& d = pt(PK::Voxel, p + vec2{r_.range(-.4f, .4f), 0} * s, pz + s * .6f + r_.f() * s * .5f, .7f, .13f * s, .03f,
                    colf(r_.chance(.5f) ? 0xffd070 : 0xff6a24), 2.9f);
                d.v = {2.6f, 0};
                d.vz = 5;
                d.depth = -.6f;
            }
            for (int i = many(30); i > 0; i--) {
                Pt& d = pt(PK::Smoke, p, pz + s, 1.6f, .3f * s, 1.1f * s, colf(0x4a4440, .6f));
                d.v = {1.6f, 0};
                d.vz = 2.6f;
                d.fade = 1;
            }
            light(lift(at, z), 4 + r, 3 * sat(1 - h / 30), 0xffa050);
            draw(PK::Ring, at, z + .05f, r, r, colf(0xff7050, .35f + .2f * sat(1 - h / 40)), 1);
            break;
        }
        case Hz::Quake:
            shakeK_ = tmax(shakeK_, (.10f + .05f * q.p) * near * sat(q.life / 20));
            jolt = tmax(jolt, .5f * near);
            for (int i = many(14); i > 0; i--) smoke(1, spot(r), z, .7f, 1.2f, 0xb8a888, .4f);
            for (int i = many(10); i > 0; i--) burst(PK::Voxel, 3, spot(r), z, 1, 2.4f, .7f, .06f, 0x8a7a68, 0xb0a488, 1, 9);
            break;
        case Hz::BlackHole: {
            const f32 R = r * .42f, c = 1.6f;
            draw(PK::Glow, at, z + c, R * 3, R * 3, colf(0x8050ff, .55f), 1.6f, 0, -3);
            for (int i = 0; i < 46; i++) {
                const f32 s = h01(hash32(q.seed + (u32)i * 13u)), u = 1 - fract(T * (.22f + .2f * s) + s * 7), d = R * (.8f + u * 2.6f),
                          a = T * (1.5f + 2.4f * (1 - u)) + s * 40;
                draw(PK::Voxel, at + vec2{std::cos(a) * d, 0}, z + c + std::sin(a) * d * .55f, .05f + .05f * u, .05f + .05f * u,
                    colf(i % 3 == 0 ? 0xffb070u : 0xa080ffu, sat(u * 4) * sat((1 - u) * 5)), 2.2f, a, -3.1f);
            }
            draw(PK::Ring, at, z + c, R * 1.5f, R * .62f, colf(0xffc890, .9f), 2.4f, .18f, -3.2f);
            draw(PK::Disc, at, z + c, R, R, colf(0x020104), 0, 0, -3.3f);
            draw(PK::Ring, at, z + c, R * 1.12f, R * 1.12f, colf(0xffe0b0, .9f), 2, 0, -3.4f);
            light(lift(at, z), r * 1.4f, 1.6f, 0x9060ff);
            for (auto& s : out_->shocks)
                if (s.strength == 0) {
                    s = {lift(at, z + c), R * 2.2f, calm_ ? .3f : .9f};
                    break;
                }
            shakeK_ = tmax(shakeK_, .025f * near);
            break;
        }
        case Hz::Cloud:
        case Hz::Rain:
            clouds(at, r, z + 6.5f, 0x9aa4b4, q.seed, .62f * sat(q.life / 25), nc);
            rain(2.4f, 0xb8d4f0, 6.4f);
            break;
        case Hz::Storm:
            clouds(at, r, z + 6.8f, 0x4a4e5e, q.seed, .78f * sat(q.life / 25), nc + 4);
            rain(3.4f, 0xa8c4e8, 6.6f);
            break;
        case Hz::Acid:
            clouds(at, r, z + 6.2f, 0x86a04c, q.seed, .62f * sat(q.life / 25), nc);
            rain(2.2f, 0xb8f060, 6);
            break;
        case Hz::Snow:
            clouds(at, r, z + 7, 0xd8e2ee, q.seed, .5f * sat(q.life / 25), nc);
            flakes(.9f, 0xf8fcff, 6.5f, 2.2f);
            break;
        case Hz::Ash:
            clouds(at, r, z + 7, 0x3e3836, q.seed, .7f * sat(q.life / 40), nc);
            flakes(.5f, 0x5a5250, 6.5f, 1.5f);
            break;
        case Hz::Laser: {
            const f32 w = tmax(.35f, r * .42f), k = .9f + .1f * std::sin(T * 40);
            draw(PK::Streak, at, z + 13, w * 2.6f, 17, colf(0xff5a40, .55f), 2.2f * k, 0, -2);
            draw(PK::Streak, at, z + 13, w, 17, colf(0xfff0d8), 4 * k, 0, -2.1f);
            draw(PK::Glow, at, z + .2f, w * 4.4f, w * 3.2f, colf(0xffa060, .9f), 2.6f * k, 0, -2);
            burst(PK::Voxel, many(60), at, z + .2f, 3.4f, 4, .6f, .06f, 0xffe0a0, 0xff7030, 3, 9);
            for (int i = many(14); i > 0; i--) smoke(1, spot(r), z, .7f, 1.6f, 0x4a4440, 1.4f);
            light(lift(at, z), 7 + r, 4, 0xffa060);
            shakeK_ = tmax(shakeK_, .05f * near);
            break;
        }
        case Hz::Tsunami: {
            const vec2 v = q.b - q.a, u = dot(v, v) > 1e-6f ? normalize(v) : vec2{1, 0}, side{-u.y, u.x};
            const f32 H = 1.5f + .7f * q.p, k = sat(q.life / 40);
            const int n = tmin(90, (int)(r * 4));
            for (int i = 0; i < n; i++) {
                const f32 s = ((f32)i + .5f) / (f32)n * 2 - 1, e = sat((1 - s * s * s * s)), w = std::sin(T * 3 + (f32)i * .7f),
                          h = H * e * k * (.86f + .14f * w);
                const vec2 p = at + side * (s * r) + u * (.22f * w);
                const f32 g = height(p);
                for (int j = 0; j < 4; j++) {
                    const f32 f = (f32)j / 3;
                    draw(PK::Voxel, p - u * (.35f * (1 - f)), g + h * (f * .84f + .12f), .22f + r / (f32)n * .4f, h * .16f + .05f,
                        colf(j == 3 ? 0xeaf8ffu : (j == 2 ? 0x68b4d8u : 0x2a7ab0u), .93f), j == 3 ? 1.3f : 1.05f, 0, -.05f * f);
                }
                if (r_.chance(dt_ * 5 * sp)) {
                    Pt& d = pt(PK::Smoke, p + u * .3f, g + h, .9f, .16f, .5f, colf(0xf4fbff, .8f));
                    d.v = u * 1.6f;
                    d.fade = 1;
                    d.depth = -.5f;
                }
            }
            shakeK_ = tmax(shakeK_, .04f * near);
            break;
        }
        case Hz::Volcano: {
            const int fade = (int)(255 * sat(q.life / 24));
            prop(P_::Volcano, at + vec2{0, -2.6f}, z - .9f, 1, 0, 0, fade);
            const f32 top = z + 3.4f;
            for (int i = many(18); i > 0; i--) {
                Pt& d = pt(PK::Smoke, at + vec2{r_.range(-.4f, .4f), .4f}, top, 4.5f, .5f, 2.4f, colf(r_.chance(.4f) ? 0x6a6260 : 0x3a3432, .75f));
                d.vz = 3 + r_.f();
                d.v = {.4f + r_.f() * .6f, 0};
                d.fade = 1;
                d.depth = -4;
            }
            burst(PK::Voxel, many(26), at + vec2{0, .3f}, top - .4f, 2, 6.5f, 1.4f, .09f, 0xffd060, 0xff5018, 3, 8);
            draw(PK::Glow, at, top - .2f, 1.5f, 1.1f, colf(0xff8030, .9f), 2.4f, 0, -4.2f);
            light(lift(at, top - 1), 9, 2.4f, 0xff8a40);
            shakeK_ = tmax(shakeK_, .035f * near);
            break;
        }
        case Hz::Portal:
            prop(P_::Portal, at, z, 1.9f);
            draw(PK::Glow, at, z + 1.3f, 1.7f, 2, colf(0xa060ff, .6f), 1.6f + .3f * std::sin(T * 3), 0, -.3f);
            for (int i = 0; i < 14; i++) {
                const f32 s = h01(hash32(q.seed + (u32)i)), u = fract(T * .5f + s * 5), a = s * 40 + T * 2;
                draw(PK::Star, at + vec2{std::cos(a) * (1.6f - u * 1.3f), 0}, z + 1.3f + std::sin(a) * (1.8f - u * 1.5f), .07f, .07f,
                    colf(0xd8a8ff, sat(u * 4) * (1 - u)), 2.4f, 0, -.5f);
            }
            light(lift(at, z), 4.5f, 1.8f, 0xa060ff);
            break;
        case Hz::Heal:
            draw(PK::Ring, at, z + .05f, r, r, colf(0x9af0b0, .5f), 1.2f);
            draw(PK::Glow, at, z, r * 1.1f, r * 1.1f, colf(0x90f0a8, .22f), 1);
            for (int i = many(tmin(60.f, r * 5)); i > 0; i--) {
                Pt& d = pt(PK::Star, spot(r), z, 1.5f, .05f, .13f, colf(0xb0ffc0), 2);
                d.vz = 1;
                d.fade = 1;
            }
            light(lift(at, z), r * 1.2f, .9f, 0x90f0a8);
            break;
        case Hz::Virus:
            for (int i = many(tmin(40.f, r * 3)); i > 0; i--) smoke(1, spot(r), z, .8f, 2, r_.chance(.5f) ? 0x7a9a48 : 0x6a4a80, .5f);
            break;
        case Hz::Locust:
            for (int i = 0; i < 110; i++) {
                const f32 s = h01(hash32(q.seed + (u32)i * 3u)) * 50;
                const vec2 p = at + vec2{vnoise(T * .8f, s, 1) - .5f, vnoise(T * .8f, s, 2) - .5f} * (r * 2.1f);
                const f32 f = .03f + .025f * std::fabs(std::sin(T * 30 + s));
                draw(PK::Voxel, p, z + .6f + vnoise(T, s, 3) * 2.2f, f, .035f, colf(i & 1 ? 0x5a5a28 : 0x7a7434), 1, 0, -.4f);
            }
            break;
        case Hz::Quell: {
            const f32 u = fract(T * .8f);
            draw(PK::Ring, at, z + .1f, r * u, r * u, colf(0xe8f8ff, 1 - u), 1.6f);
            light(lift(at, z), r, .8f, 0xe0f4ff);
            break;
        }
        case Hz::Fuse:
        case Hz::Boom: {  // 置いた爆弾: 丸い体、火花、範囲の輪
            if (q.what == 1 || q.what == 4 || q.what == 11) break;
            const f32 s = .24f + .05f * (f32)q.size, u = sat(q.life / 60), beat = calm_ ? .5f : .5f + .5f * std::sin(T * (5 + 12 * (1 - u))),
                      pz = z + s * .95f;
            draw(PK::Disc, at, pz, s, s, colf(0x23242e), 1, 0, -.1f);
            draw(PK::Disc, at + vec2{-s * .32f, 0}, pz + s * .34f, s * .30f, s * .24f, colf(0x6c7084), 1.2f, 0, -.12f);
            draw(PK::Voxel, at + vec2{s * .55f, 0}, pz + s * .92f, .05f, .09f, colf(0x8a6a48), 1, -.5f, -.12f);
            draw(PK::Spark, at + vec2{s * .78f, 0}, pz + s * 1.25f, .16f + .06f * beat, .16f + .06f * beat, colf(0xffd070), 3.4f, 0, -.14f);
            if (turn(16, q.seed)) {
                Pt& d = pt(PK::Spark, at + vec2{s * .78f, 0}, pz + s * 1.25f, .35f, .05f, .02f, colf(0xffe090), 3);
                d.v = {r_.range(-1, 1), 0};
                d.vz = 1 + r_.f();
                d.grav = 5;
                d.depth = -.2f;
            }
            draw(PK::Ring, at, z + .04f, r, r, colf(0xff7a50, .22f + .30f * beat * (1 - u)), 1);
            light(lift(at, pz), 2, .8f + beat * .5f, 0xffc070);
            break;
        }
        case Hz::Mine: {
            draw(PK::Disc, at, z + .06f, .30f, .17f, colf(0x4a4e42), 1);
            draw(PK::Disc, at, z + .12f, .20f, .11f, colf(0x6a6e5c), 1);
            const f32 b = calm_ ? .7f : (fract(T * .8f) < .5f ? 1.f : .3f);
            draw(PK::Spark, at, z + .17f, .10f, .10f, colf(0xff5040, b), 3);
            break;
        }
        case Hz::Barrel:
            prop(P_::Barrel, at, z, 1.1f, IF_ROT, (int)(T * 14) & 15);
            if (turn(12, q.seed)) {
                Pt& d = pt(PK::Spark, at, z + .5f, .3f, .06f, .02f, colf(0xffd070), 3);
                d.vz = 1.4f;
            }
            break;
        case Hz::Mist:
            for (int i = 0; i < clamp((int)(r * 5), 10, 60); i++) {
                const u32 h = hash32(q.seed + (u32)i * 17u);
                const f32 a = h01(h) * TAU, d = std::sqrt(h01(hash32(h))) * r, s = .9f + h01(h >> 3) * .8f;
                draw(PK::Smoke, at + vec2{std::cos(a) * d + .5f * std::sin(T * .3f + a), std::sin(a) * d},
                    z + .35f + .25f * std::sin(T * .6f + a * 2), s, s * .7f, colf(i & 1 ? 0x9ab860 : 0x8a78a8, .34f * sat(q.life / 60)), 1, 0, -.6f);
            }
            break;
        case Hz::Still:
            draw(PK::Disc, at, z + .02f, r, r, colf(0x9088d8, .16f), 1.4f);
            draw(PK::Ring, at, z + .05f, r, r, colf(0xc0b0ff, .9f), 1.6f);
            for (int i = 0; i < 12; i++) {
                const f32 a = (f32)i * TAU / 12;
                draw(PK::Voxel, at + vec2{std::sin(a), std::cos(a)} * (r * .92f), z + .05f, .05f, i % 3 ? .12f : .24f, colf(0xd8ccff, .9f), 1.8f, -a);
            }
            {
                const f32 a = T * .2f;
                draw(PK::Voxel, at + vec2{std::sin(a), std::cos(a)} * (r * .35f), z + .05f, .05f, r * .35f, colf(0xe8e0ff, .5f), 1.6f, -a);
            }
            for (int i = 0; i < 26; i++) {
                const u32 h = hash32(q.seed + (u32)i * 5u);
                draw(PK::Star, at + vec2{h01(h) - .5f, h01(hash32(h)) - .5f} * (r * 1.4f), z + h01(h >> 5) * 2.4f, .06f, .06f,
                    colf(0xe0d8ff, .5f + .3f * std::sin(T + (f32)i)), 1.8f);
            }
            light(lift(at, z), r, .7f, 0xb0a0ff);
            break;
        case Hz::Ward: {
            draw(PK::Ring, at, z + .05f, r, r, colf(0x9ad4ff, .8f), 1.4f);
            draw(PK::Glow, at, z, r * 1.05f, r * 1.05f, colf(0x90c8ff, .12f), 1);
            for (int i = 1; i < 4; i++) {
                const f32 f = (f32)i / 4;
                draw(PK::Ring, at, z + r * .55f * std::sin(f * PI * .5f), r * std::cos(f * PI * .5f), r * std::cos(f * PI * .5f),
                    colf(0xb0e0ff, .22f + .08f * std::sin(T + (f32)i)), 1.1f, 0, -r);
            }
            light(lift(at, z), r, .5f, 0xa0d8ff);
            break;
        }
        default: break;
    }
}
void Viewer::perils(f32 t) {
    for (const Peril& q : cur_->perils) {
        const vec2 at = lerp(q.a, q.b, t);
        peril(q, at, (f32)q.z16 / 16.f, t);
    }
}

// ------------------------------------------------------------ 火と、区切りに置いてある光と煙
void Viewer::flames() {
    const auto& L = cur_->flames;
    if (L.empty()) return;
    const f32 T = (f32)std::fmod(clock_, 4096.0), rate = tmin(15.f, 3600.f / (f32)L.size()) * (coarse_ ? .3f : 1.f);
    int n = 0;
    const int skip = 1 + (int)L.size() / 260;
    for (const Flame& f : L) {
        n++;
        const f32 z = (f32)f.z16 / 16.f;
        if (!seen(lift(f.at, z), 4)) continue;
        const u32 h = hash32((u32)n * 91u + (u32)(f.at.x * 7) * 31u + (u32)(f.at.y * 7));
        const bool big = f.big;
        const f32 w = big ? (f32)f.big * .42f : .38f, k = big ? 1.5f : 1.f, tall = big ? (f32)f.big * .55f : 0.f;
        const int e = big ? 4 : 1;
        for (int i = 0; i < e; i++)
            if (turn(rate, h + (u32)i * 7u)) {
                Pt& q =
                    pt(PK::Voxel, f.at + vec2{r_.range(-w, w), big ? -.15f : r_.range(-.3f, .3f)}, z + r_.f() * (.15f + tall), .45f + r_.f() * .35f,
                        (.10f + r_.f() * .08f) * k, .02f, colf(r_.chance(.35f) ? 0xffe080 : (r_.chance(.6f) ? 0xff9a30 : 0xff5a18)), 2.9f);
                q.vz = 1.5f + r_.f() * 1.1f;
                q.v = {out_->env.windX * .3f, 0};
                q.depth = -.2f;
            }
        if (turn(rate * .16f, h + 99)) smoke(1, f.at, z + .6f + tall, .55f * k, 2.2f, 0x3e3a38, 1.3f);
        if (n % skip == 0) light(lift(f.at, z + .4f), (2.6f + w) * (1 + .1f * std::sin(T * 11 + (f32)(h & 63))), 1.5f + .4f * night_, 0xff9440);
    }
}
void Viewer::emits() {
    const f32 T = (f32)std::fmod(clock_, 4096.0), day = 1 - night_;
    const int cw = w_ / CHUNK;
    int lamps = 0;
    if (ppt_ < 3.2f) return;
    const bool dark = night_ > .12f || windowOn_ > .05f;
    if (dark)
        for (ivec2 c : out_->chunks)
            for (const Emit& e : em_[(size_t)(c.y * cw + c.x)]) lamps += e.kind == Em::Window || e.kind == Em::Lamp || e.kind == Em::Neon;
    const f32 share = lamps > 460 ? 460.f / (f32)lamps : 1.f;
    for (ivec2 c : out_->chunks)
        for (const Emit& e : em_[(size_t)(c.y * cw + c.x)]) {
            const vec2 at = lift(e.pos, e.z);
            if (!seen(at, 3.5f)) continue;
            const f32 k = (f32)e.power / 255.f, h = h01(e.seed);
            switch (e.kind) {
                case Em::Window:
                    if (dark && h < share && fract(h * 7.3f) < windowOn_ + .1f)
                        light(at, 2.3f + k * 1.6f, 1.05f * k * night_ / std::sqrt(share), e.col);
                    break;
                case Em::Lamp:
                    if (dark && h < share) light(at, 3.1f, 1.5f * k * night_ / std::sqrt(share), e.col);
                    break;
                case Em::Neon:
                    if (dark && h < share)
                        light(at, 2.6f + k * 1.4f, (1.15f + .1f * std::sin(T * 1.7f + h * 40)) * k * night_ / std::sqrt(share), e.col);
                    break;
                case Em::Fire:
                    light(at, 2.8f * (1 + .07f * std::sin(T * 12 + h * 60)), (.5f + night_) * k * 1.7f, e.col);
                    if (!coarse_) {
                        if (turn(11, e.seed)) {
                            Pt& q = pt(PK::Voxel, e.pos + vec2{r_.range(-.12f, .12f), -.05f}, e.z + .15f, .5f, .07f, .02f,
                                colf(r_.chance(.5f) ? 0xffd060 : 0xff7a28), 2.8f);
                            q.vz = 1.2f;
                            q.depth = -.1f;
                        }
                        if (turn(.8, e.seed + 3)) smoke(1, e.pos, e.z + .6f, .25f, 1.6f, 0x8a8682, .8f);
                    }
                    break;
                case Em::Lava:
                    light(at, 1.6f + k * 2, k * (.7f + .5f * night_), e.col);
                    if (!coarse_ && turn(.9 + k, e.seed)) {
                        Pt& q = pt(PK::Voxel, e.pos + vec2{r_.range(-.4f, .4f), r_.range(-.4f, .4f)}, e.z, .8f, .05f, .02f, colf(0xffa040), 2.8f);
                        q.vz = 1.1f;
                    }
                    break;
                case Em::Magic:
                    light(at, 1.4f + k * 2.2f, k * (.35f + .8f * night_) * (.85f + .15f * std::sin(T * 1.3f + h * 30)), e.col);
                    if (!coarse_ && turn(.35 + k * 1.4, e.seed)) {
                        Pt& q = pt(PK::Star, e.pos + vec2{r_.range(-.4f, .4f), 0}, e.z + r_.range(-.2f, .3f), 1.6f, .02f, .07f, colf(e.col), 2);
                        q.vz = .35f;
                        q.fade = 1;
                        q.depth = -.5f;
                    }
                    break;
                case Em::Smoke:
                    if (ppt_ >= 6 && cur_->moving && turn(.5 + k * 3.2, e.seed)) {
                        Pt& q = pt(PK::Smoke, e.pos + vec2{r_.range(-.08f, .08f), 0}, e.z, 2.2f + k * 2, .10f + k * .22f, .36f + k * .95f,
                            colf(e.col, .34f + k * .30f));
                        q.vz = .75f + k * .7f;
                        q.v = {out_->env.windX * (.25f + .2f * r_.f()), 0};
                        q.fade = 1;
                        q.depth = -2;
                        q.drag = .25f;
                    }
                    break;
                case Em::Steam:
                    if (ppt_ >= 6 && turn(1 + k * 4, e.seed)) {
                        Pt& q = pt(PK::Smoke, e.pos + vec2{r_.range(-.2f, .2f), 0}, e.z, 1.7f, .12f + k * .1f, .4f + k * .5f, colf(e.col, .5f));
                        q.vz = 1 + k * 1.6f;
                        q.fade = 1;
                        q.depth = -.5f;
                        q.drag = .5f;
                    }
                    break;
                case Em::Bubble:
                    if (!coarse_ && turn(.25, e.seed)) {
                        Pt& q = pt(PK::Ring, e.pos + vec2{r_.range(-.3f, .3f), r_.range(-.3f, .3f)}, 0, 1.2f, .02f, .09f, colf(e.col, .6f), .7f);
                        q.fade = 1;
                    }
                    break;
                case Em::Dust:
                    if (!coarse_ && turn(.6, e.seed)) smoke(1, e.pos, e.z, .3f, 1, e.col, .3f);
                    break;
            }
        }
    (void)day;
}

// ------------------------------------------------------------ 空と天気
void Viewer::weather(const Look& look, f32 t) {
    const Snap& s = *cur_;
    Env& e = out_->env;
    f32 day = s.day - (s.moving ? (1 - t) / (f32)MONTH : 0.f);
    if (day < 0) day += 1;
    // 速く進めるほど昼夜の明るさの差を小さくして、点滅に見えないようにする
    static constexpr f32 K[6] = {1, 1, .85f, .42f, .28f, .20f};
    const f32 to = K[clamp(s.speed, 0, 5)] * (look.calm && s.speed >= 2 ? .6f : 1.f);
    dayK_ += (to - dayK_) * (1 - std::exp(-dt_ * .8f));
    if (look.sky == 1)
        e = makeEnv(.44f, s.season);
    else if (look.sky == 2)
        e = makeEnv(.86f, s.season);
    else {
        e = makeEnv(day, s.season);
        if (dayK_ < .995f) e = mixEnv(makeEnv(.41f, s.season), e, dayK_);
    }
    rain_ = toward(rain_, sat((s.rain - .28f) / .5f), dt_ * .35f);
    storm_ = toward(storm_, s.storm, dt_ * .4f);
    smog_ = toward(smog_, s.smog, dt_ * 12);
    cold_ += (s.cold - cold_) * (1 - std::exp(-dt_ * 3));
    const f32 snow = smoothstep(e.snowLine - .12f, e.snowLine + .02f, cold_);
    e.rain = rain_ * (1 - snow);
    e.snow = rain_ * snow;
    const f32 grey = rain_ * .8f + storm_ * .4f;
    e.sunI *= 1 - .34f * tmin(1.f, grey);
    e.amb = e.amb * (1 + .10f * grey);
    e.cloud = .35f + .30f * rain_ + .22f * storm_;
    e.wind = .8f + .6f * rain_ + 1.3f * storm_;
    const f32 wa = (f32)std::fmod(clock_ * .01, (f64)TAU) + .4f;
    e.windX = std::cos(wa * .3f);
    e.windY = std::sin(wa * .3f) * .5f;
    const AgeDef& a = AGE_DEF[(int)s.age];
    const vec3 tc = toLin(Color(a.tint));
    const f32 k = 1 - std::exp(-dt_ * .6f);
    tint_ = lerp(tint_, tc, k);
    tintK_ += (a.tintK - tintK_) * k;
    e.tint = tint_;
    e.tintK = tintK_;
    const f32 haze = sat((smog_ - 38) / 62);
    e.fog = haze * .75f + rain_ * .10f;
    if (haze > 0) {
        e.tint = lerp(e.tint, vec3{.62f, .54f, .38f}, haze * .7f);
        e.tintK = tmax(e.tintK, haze * .30f);
    }
    wet_ = sat(wet_ + dt_ * (e.rain > .15f ? .14f * e.rain : -.045f));
    e.wet = wet_;
    white_ *= std::exp(-dt_ * 6.5f);
    if (white_ < .004f) white_ = 0;
    e.flash = white_;
    night_ = e.night;
    windowOn_ = e.windowOn;
    if (storm_ > .55f && !look.calm && s.moving && turn(.09, 5)) white_ = tmax(white_, .16f);
}

// ------------------------------------------------------------ 1 画面
void Viewer::frame(f64 now, f32 dt, vec2 screen, const Look& look, Scene& out) {
    out_ = &out;
    clock_ = now;
    dt_ = clamp(dt, 0.f, .1f);
    calm_ = look.calm;
    out.time = now;
    out.units.clear();
    out.parts.clear();
    out.lights.clear();
    out.shocks = {};
    marks.clear();
    heard.clear();
    jolt = 0;
    lit_ = 0;
    const Camera& cam = out.cam;
    ppt_ = cam.ppt;
    zs_ = smoothstep(3.2f, 6.5f, cam.ppt);
    coarse_ = cam.ppt < 9;
    const vec2 half = screen * (.5f / cam.ppt);
    lo_ = cam.pos - half;
    hi_ = cam.pos + half;
    room_ = look.amount >= 2 ? 6000 : (look.amount == 1 ? 3000 : 1200);
    keep_ = sat(1.35f - (f32)pts_.size() / (f32)room_ * 1.2f) * (look.amount >= 2 ? 1.f : (look.amount == 1 ? .6f : .3f));
    // 次の写しへ進む。少しだけ遅らせて、届く時刻のゆれを吸収する
    auto lag = [](const Snap& s) { return (f64)tmin(s.dt * .5f, .025f); };
    bool moved = false;
    while (!queue_.empty() && (!cur_ || now >= queue_.front()->due + lag(*queue_.front()) || queue_.size() > 4)) {
        cur_ = queue_.front();
        queue_.pop_front();
        moved = true;
        static constexpr f32 RATE[6] = {8, 8, 10, 12, 13, 14};
        rate_ = RATE[clamp(cur_->speed, 0, 5)];
        if (heard.size() < 400)
            for (const FxEv& e : cur_->fx) fx(e);
    }
    if (!cur_) return;
    const Snap& s = *cur_;
    t_ = s.moving ? (f32)clamp((now - s.due - lag(s)) / (f64)tmax(.001f, s.dt), 0.0, 1.0) : 1.f;
    if (moved) {  // 打たれた相手を一瞬光らせる
        hit_.assign(s.men.size(), 0);
        hitB_.assign(s.beastV.size(), 0);
        int n = 0;
        for (const FxEv& e : s.fx)
            if (e.kind == Ev::Hit && n++ < 60) {
                f32 bd = .35f;
                int bi = -1;
                for (size_t i = 0; i < s.men.size(); i++)
                    if (const f32 d = dist2(s.men[i].b, e.pos); d < bd) {
                        bd = d;
                        bi = (int)i;
                    }
                if (bi >= 0)
                    hit_[(size_t)bi] = 1;
                else {
                    bd = 1.2f;
                    for (size_t i = 0; i < s.beastV.size(); i++)
                        if (const f32 d = dist2(s.beastV[i].b, e.pos); d < bd) {
                            bd = d;
                            bi = (int)i;
                        }
                    if (bi >= 0) hitB_[(size_t)bi] = 1;
                }
            }
    }
    weather(look, t_);
    {
        const f32 off = 1 - smoothstep(8, 17, ppt_);
        out.overlay = {look.border * (.45f + .55f * off), look.fill * (.10f + .90f * off), look.nation >= 0 ? look.nation + 1 : 0};
    }  // 国の色は、引いたときほどはっきり
    men(t_);
    beasts(t_);
    flies(t_);
    perils(t_);
    flames();
    emits();
    stepParts();
    shakeK_ = tmin(shakeK_, .7f) * std::exp(-dt_ * 5.5f);
    if (shakeK_ < .002f) shakeK_ = 0;
    const f32 a = shakeK_ * (calm_ ? .15f : 1.f), T = (f32)std::fmod(now * 31, 4096.0);
    shakeAt_ = vec2{vnoise(T, 1.5f, 21) - .5f, vnoise(T, 7.5f, 22) - .5f} * (2.4f * a);
}

}  // namespace gb::view
