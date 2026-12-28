// 計算側から描画側へ渡す写し。1 tick ごとに、見える範囲の人・動物・飛び道具・災いだけを写す
// 描画側は Sim に触れず、この写しと区切りごとの物だけを見る
#pragma once
#include <memory>

#include "game/render/scene.h"
#include "game/sim/sim.h"

namespace gb::view {

enum UnitFlag : u8 {
    UF_SWIM = 1,
    UF_BURN = 2,
    UF_SICK = 4,
    UF_GOD = 8,
    UF_FAV = 16,
    UF_SLEEP = 32,
    UF_STUN = 64,
    UF_HIDE = 128
};  // GOD: 神が授けた物がある / HIDE: 姿を消している

struct Man {
    vec2 a, b;
    u32 uid = 0, dye = 0;
    u16 za = 0, zb = 0, team = 0, sc = 64;
    u8 ha = 0, hb = 0;  // a → b: 1 tick の動き / za, zb: 地面の高さ (1/16) / ha, hb: 手前の丘に隠れる高さ / sc: 大きさ (64 = 1 倍)
    u8 race = 0, sex = 0, child = 0, outfit = 0, hair = 0, beard = 255, hat = 255, held = 255, back = 255;
    u8 dir = 0, act = 0, phase = 0, anim = 0, cool = 0, veh = 0, hp = 255, fl = 0, title = 0;
    i16 orbit = -1;  // orbit: まわりに浮かぶ武器の並びの番号
};
struct Critter {
    vec2 a, b;
    u32 uid = 0;
    u16 za = 0, zb = 0, team = 0, sc = 64;
    u8 ha = 0, hb = 0, kind = 0, dir = 0, state = 0, anim = 0, cool = 0, hp = 255, fl = 0;
    i16 orbit = -1;
};
struct Orbit {
    u8 n = 0, more = 0, held[8] = {};
};  // まわりに浮かぶ武器 (8 本まで)。more: 残りの数
struct Fly {
    vec3 a, b;
    u8 kind = 0;
    u16 team = 0;
};  // 飛び道具
struct Peril {
    sim::Hz kind = sim::Hz::Cloud;
    vec2 a, b, to;
    f32 life = 0, r = 0, p = 0, z = 0;
    u32 seed = 0;
    i32 k = 0;
    u8 what = 0, size = 3;
    u16 z16 = 0;
};
struct Flame {
    vec2 at;
    u16 z16 = 0;
    u8 power = 0, big = 0;
};  // 燃えているタイル (big = 0) と建物 (big = 一辺)
struct Troop {
    vec2 a, b;
    u32 uid = 0;
    u16 za = 0, zb = 0;
    i16 nation = -1;
    u16 n = 0;
    u8 state = 0, mode = 0, race = 0;
};  // 軍と開拓団
struct Focus {
    bool on = false, inside = false;
    vec2 a, b;
    f32 za = 0, zb = 0;
};  // カメラが追いかけている相手

// ゆっくり変わる物。約 1 秒ごとに作り直す
struct CityV {
    i32 id = -1;
    std::string name;
    vec2 pos;
    f32 z = 0;
    i16 nation = -1;
    u8 race = 0, level = 1, size = 0;
    bool capital = false, siege = false, dark = false, famine = false, plague = false, rebel = false;
    int pop = 0;
};
struct NatV {
    i32 id = -1;
    std::string name;
    u32 c0 = 0, c1 = 0;
    u8 banner = 0;
    vec2 at;
    int pop = 0, cities = 0;
    u8 level = 1, race = 0;
    u32 tier = 0;
};
struct Slow {
    std::vector<CityV> cities;
    std::vector<NatV> nations;
    std::string world;
};

struct Snap {
    i64 tick = 0;
    f64 due = 0;
    f32 dt = .1f;
    int speed = 1;
    bool moving = true;  // due: この写しを見せ始める時刻 / dt: 1 tick の長さ (秒) / moving: 時間が進んでいる
    // 世界全体
    i64 year = 0;
    int month = 0, pop = 0, beasts = 0, automa = 0, nations = 0, cities = 0, wars = 0, topLevel = 1;
    f32 day = .5f, season = 0;
    sim::Age age = sim::Age::Sun;
    int ageLeft = 0;
    f32 rain = 0, storm = 0, smog = 0, cold = 0;
    bool steer = false;  // cold: 画面の真ん中の寒さ 0..1
    std::vector<Man> men;
    std::vector<Critter> beastV;
    std::vector<Orbit> orbits;
    std::vector<Fly> flies;
    std::vector<Peril> perils;
    std::vector<Flame> flames;
    std::vector<Troop> troops;
    std::vector<sim::FxEv> fx;
    std::vector<std::string> tell;
    Focus focus;
    std::shared_ptr<const Slow> slow;
};

// 区切りに置いてある光と煙のもと
enum class Em : u8 { Smoke, Steam, Lamp, Window, Neon, Fire, Lava, Magic, Bubble, Dust };
struct Emit {
    vec2 pos;
    f32 z = 0;
    Em kind = Em::Smoke;
    u8 power = 128;
    u32 col = 0xffffff, seed = 0;
};
struct Statics {
    render::ChunkStatics s;
    std::vector<Emit> em;
};

struct ViewReq {
    vec2 lo, hi, mid;
    f32 ppt = 24;  // 見える地面の範囲と真ん中
    u32 follow = 0;
    bool followBeast = false;
    std::vector<i32> shown, need;  // 見えている区切り (手前から) / そのうち、まだ手元にない物
};
struct Fresh {
    std::vector<render::ChunkTiles> tiles;
    std::vector<Statics> statics;
    std::shared_ptr<const std::vector<u16>> owner;
};  // 作り直した区切り

class Feeder {  // 計算側の流れの中だけで使う
public:
    void attach(sim::Sim* s);  // 世界を作った・読みこんだとき
    void snap(const ViewReq& q, Snap& o);
    void fresh(const ViewReq& q, Fresh& o, int maxTiles, int maxStatics);  // 変わった区切りを作り直す
    bool allSent() const { return left_ == 0; }                            // 最初の地面を全部わたしたか
    void buildStatics(int c, Statics& o) const;

private:
    void bins();
    u32 sign(int c) const;
    void slow(Snap& o);
    void house(const sim::Building& q, int b, Statics& o) const;
    void yard(const sim::Building& q, int b, Statics& o) const;
    sim::Sim* s_ = nullptr;
    int left_ = 0;
    std::vector<u8> stale_;
    std::vector<u32> sig_;
    std::vector<i64> sent_;
    i64 round_ = 0, lastSlow_ = -1, lastSign_ = -1;  // stale_: 物体の作り直しが要る / sig_: 建物の様子の印
    std::vector<i32> b0_, bl_, r0_, rl_;             // 区切りごとの建物と残骸
    std::shared_ptr<const Slow> slow_;
};

inline int teamOf(int nation) { return nation >= 0 ? nation + 1 : 0; }

}  // namespace gb::view
