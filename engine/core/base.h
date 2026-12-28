// World GBOX engine - 基本型と数学
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gb {

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using i8 = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;
using f32 = float;
using f64 = double;

#define GB_INLINE inline __attribute__((always_inline))
#define GB_NOINLINE __attribute__((noinline))
#define GB_LIKELY(x) __builtin_expect(!!(x), 1)
#define GB_UNLIKELY(x) __builtin_expect(!!(x), 0)

constexpr int CHUNK = 32;  // 地図の更新・描画の単位 (タイル)
constexpr f32 PI = 3.14159265358979f;
constexpr f32 TAU = 6.28318530717959f;

template<class T> constexpr T tmin(T a, T b) { return a < b ? a : b; }
template<class T> constexpr T tmax(T a, T b) { return a > b ? a : b; }
template<class T> constexpr T clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
constexpr f32 sat(f32 v) { return clamp(v, 0.f, 1.f); }
constexpr f32 lerp(f32 a, f32 b, f32 t) { return a + (b - a) * t; }
constexpr f32 smooth(f32 t) { return t * t * (3.f - 2.f * t); }
constexpr f32 smoothstep(f32 a, f32 b, f32 v) { return smooth(sat((v - a) / (b - a))); }
constexpr f32 remap(f32 v, f32 a, f32 b, f32 c, f32 d) { return c + (d - c) * sat((v - a) / (b - a)); }
GB_INLINE int ifloor(f32 v) {
    int i = (int)v;
    return i - (v < (f32)i);
}
GB_INLINE f32 fract(f32 v) { return v - std::floor(v); }
template<class T> constexpr T sq(T v) { return v * v; }

struct vec2 {
    f32 x = 0, y = 0;
    constexpr vec2() = default;
    constexpr vec2(f32 a, f32 b) : x(a), y(b) {}
    constexpr explicit vec2(f32 a) : x(a), y(a) {}
    constexpr vec2 operator+(vec2 o) const { return {x + o.x, y + o.y}; }
    constexpr vec2 operator-(vec2 o) const { return {x - o.x, y - o.y}; }
    constexpr vec2 operator*(vec2 o) const { return {x * o.x, y * o.y}; }
    constexpr vec2 operator/(vec2 o) const { return {x / o.x, y / o.y}; }
    constexpr vec2 operator*(f32 s) const { return {x * s, y * s}; }
    constexpr vec2 operator/(f32 s) const { return {x / s, y / s}; }
    constexpr vec2 operator-() const { return {-x, -y}; }
    vec2& operator+=(vec2 o) {
        x += o.x;
        y += o.y;
        return *this;
    }
    vec2& operator-=(vec2 o) {
        x -= o.x;
        y -= o.y;
        return *this;
    }
    vec2& operator*=(f32 s) {
        x *= s;
        y *= s;
        return *this;
    }
    constexpr bool operator==(const vec2&) const = default;
};
struct vec3 {
    f32 x = 0, y = 0, z = 0;
    constexpr vec3() = default;
    constexpr vec3(f32 a, f32 b, f32 c) : x(a), y(b), z(c) {}
    constexpr explicit vec3(f32 a) : x(a), y(a), z(a) {}
    constexpr bool operator==(const vec3&) const = default;
    constexpr vec3 operator+(vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr vec3 operator-(vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr vec3 operator*(vec3 o) const { return {x * o.x, y * o.y, z * o.z}; }
    constexpr vec3 operator*(f32 s) const { return {x * s, y * s, z * s}; }
    constexpr vec3 operator/(f32 s) const { return {x / s, y / s, z / s}; }
    constexpr vec3 operator-() const { return {-x, -y, -z}; }
    vec3& operator+=(vec3 o) {
        x += o.x;
        y += o.y;
        z += o.z;
        return *this;
    }
    vec3& operator*=(f32 s) {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }
};
struct vec4 {
    f32 x = 0, y = 0, z = 0, w = 0;
    constexpr vec4() = default;
    constexpr vec4(f32 a, f32 b, f32 c, f32 d) : x(a), y(b), z(c), w(d) {}
    constexpr vec4(vec3 v, f32 d) : x(v.x), y(v.y), z(v.z), w(d) {}
    constexpr vec4(vec2 a, vec2 b) : x(a.x), y(a.y), z(b.x), w(b.y) {}
    constexpr vec4 operator*(f32 s) const { return {x * s, y * s, z * s, w * s}; }
    constexpr vec4 operator+(vec4 o) const { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
    constexpr vec3 xyz() const { return {x, y, z}; }
};
struct ivec2 {
    i32 x = 0, y = 0;
    constexpr ivec2() = default;
    constexpr ivec2(i32 a, i32 b) : x(a), y(b) {}
    constexpr ivec2 operator+(ivec2 o) const { return {x + o.x, y + o.y}; }
    constexpr ivec2 operator-(ivec2 o) const { return {x - o.x, y - o.y}; }
    constexpr bool operator==(const ivec2&) const = default;
};

constexpr f32 dot(vec2 a, vec2 b) { return a.x * b.x + a.y * b.y; }
constexpr f32 dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr vec3 cross(vec3 a, vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
GB_INLINE f32 length(vec2 v) { return std::sqrt(dot(v, v)); }
GB_INLINE f32 length(vec3 v) { return std::sqrt(dot(v, v)); }
GB_INLINE vec2 normalize(vec2 v) {
    f32 l = length(v);
    return l > 1e-8f ? v / l : vec2{0, 0};
}
GB_INLINE vec3 normalize(vec3 v) {
    f32 l = length(v);
    return l > 1e-8f ? v / l : vec3{0, 0, 1};
}
constexpr vec2 lerp(vec2 a, vec2 b, f32 t) { return a + (b - a) * t; }
constexpr vec3 lerp(vec3 a, vec3 b, f32 t) { return a + (b - a) * t; }
constexpr vec4 lerp(vec4 a, vec4 b, f32 t) { return {lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.z, b.z, t), lerp(a.w, b.w, t)}; }
constexpr f32 dist2(vec2 a, vec2 b) { return sq(a.x - b.x) + sq(a.y - b.y); }

// ---- 色 ----
struct Color {
    u8 r = 255, g = 255, b = 255, a = 255;
    constexpr Color() = default;
    constexpr Color(int R, int G, int B, int A = 255) : r((u8)R), g((u8)G), b((u8)B), a((u8)A) {}
    constexpr explicit Color(u32 hex, int A = 255) : r((u8)(hex >> 16)), g((u8)(hex >> 8)), b((u8)hex), a((u8)A) {}
    constexpr Color alpha(f32 f) const { return {r, g, b, (int)((f32)a * sat(f) + 0.5f)}; }
    constexpr u32 packed() const { return (u32)r | ((u32)g << 8) | ((u32)b << 16) | ((u32)a << 24); }
    constexpr bool operator==(const Color&) const = default;
};
constexpr Color mix(Color a, Color b, f32 t) {
    t = sat(t);
    return {(int)lerp(a.r, b.r, t), (int)lerp(a.g, b.g, t), (int)lerp(a.b, b.b, t), (int)lerp(a.a, b.a, t)};
}
constexpr Color scaleColor(Color c, f32 s) {
    return {(int)clamp((f32)c.r * s, 0.f, 255.f), (int)clamp((f32)c.g * s, 0.f, 255.f), (int)clamp((f32)c.b * s, 0.f, 255.f), c.a};
}
GB_INLINE f32 srgbToLin(f32 c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }
GB_INLINE f32 linToSrgb(f32 c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.f / 2.4f) - 0.055f; }
GB_INLINE vec3 toLin(Color c) { return {srgbToLin(c.r / 255.f), srgbToLin(c.g / 255.f), srgbToLin(c.b / 255.f)}; }
Color hsv(f32 h, f32 s, f32 v);

// ---- ハッシュと乱数 ----
constexpr u32 hash32(u32 x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
constexpr u32 hash2(i32 x, i32 y, u32 seed = 0) { return hash32((u32)x * 0x9E3779B1U ^ hash32((u32)y * 0x85EBCA77U ^ seed)); }
constexpr u32 hash3(i32 x, i32 y, i32 z, u32 seed = 0) { return hash32((u32)z * 0xC2B2AE3DU ^ hash2(x, y, seed)); }
constexpr f32 h01(u32 h) { return (f32)(h >> 8) * (1.f / 16777216.f); }
constexpr u64 hashStr(std::string_view s) {
    u64 h = 1469598103934665603ULL;
    for (char c : s) {
        h ^= (u8)c;
        h *= 1099511628211ULL;
    }
    return h;
}

struct Rng {
    u64 s = 0x853c49e6748fea9bULL;
    Rng() = default;
    explicit Rng(u64 seed) { reseed(seed); }
    void reseed(u64 seed) {
        s = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        next();
        next();
    }
    GB_INLINE u32 next() {
        u64 old = s;
        s = old * 6364136223846793005ULL + 1442695040888963407ULL;
        u32 x = (u32)(((old >> 18u) ^ old) >> 27u);
        u32 r = (u32)(old >> 59u);
        return (x >> r) | (x << ((-r) & 31));
    }
    GB_INLINE f32 f() { return (f32)(next() >> 8) * (1.f / 16777216.f); }
    GB_INLINE f32 range(f32 a, f32 b) { return a + (b - a) * f(); }
    GB_INLINE int irange(int a, int b) { return b <= a ? a : a + (int)(((u64)next() * (u64)(u32)(b - a + 1)) >> 32); }  // 両端含む
    GB_INLINE u32 below(u32 n) { return n ? (u32)(((u64)next() * n) >> 32) : 0; }
    GB_INLINE bool chance(f32 p) { return f() < p; }
    f32 gauss() {  // 標準正規に近い三角和
        return (f() + f() + f() + f() + f() + f() - 3.f) * 1.4142f;
    }
    template<class C> auto& pick(C& c) { return c[below((u32)c.size())]; }
};

// ---- ノイズ ----
f32 vnoise(f32 x, f32 y, u32 seed);                                       // 0..1 値ノイズ
f32 gnoise(f32 x, f32 y, u32 seed);                                       // -1..1 勾配ノイズ
f32 fbm(f32 x, f32 y, u32 seed, int oct, f32 lac = 2.f, f32 gain = .5f);  // -1..1 くらい
f32 ridged(f32 x, f32 y, u32 seed, int oct);                              // 0..1
f32 vnoiseTile(f32 x, f32 y, int px, int py, u32 seed);                   // 周期付き 0..1
f32 fbmTile(f32 x, f32 y, int px, int py, u32 seed, int oct);             // 周期付き 0..1
struct Worley {
    f32 d1, d2;
    u32 id;
    vec2 center;
};
Worley worley(f32 x, f32 y, u32 seed);
Worley worleyTile(f32 x, f32 y, int px, int py, u32 seed);

// ---- ログ・時間 ----
void logf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
[[noreturn]] void fatal(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
f64 nowSec();
f64 bootSec();  // スマホが眠っている間も進む時計
u64 nowNs();
std::string fmt(const char* f, ...) __attribute__((format(printf, 1, 2)));

#define GB_CHECK(c, ...) \
    do { \
        if (GB_UNLIKELY(!(c))) ::gb::fatal(__VA_ARGS__); \
    } while (0)

template<class E> constexpr int idx(E e) { return (int)e; }

}  // namespace gb
