#include "engine/core/base.h"

#include <cstdarg>
#include <ctime>
#ifdef __ANDROID__
#include <android/log.h>
#endif

namespace gb {

Color hsv(f32 h, f32 s, f32 v) {
    h = fract(h) * 6.f;
    int i = (int)h;
    f32 f = h - (f32)i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    f32 r, g, b;
    switch (i) {
        case 0:
            r = v;
            g = t;
            b = p;
            break;
        case 1:
            r = q;
            g = v;
            b = p;
            break;
        case 2:
            r = p;
            g = v;
            b = t;
            break;
        case 3:
            r = p;
            g = q;
            b = v;
            break;
        case 4:
            r = t;
            g = p;
            b = v;
            break;
        default:
            r = v;
            g = p;
            b = q;
            break;
    }
    return {(int)(r * 255.f + .5f), (int)(g * 255.f + .5f), (int)(b * 255.f + .5f)};
}

f32 vnoise(f32 x, f32 y, u32 seed) {
    int ix = ifloor(x), iy = ifloor(y);
    f32 fx = smooth(x - (f32)ix), fy = smooth(y - (f32)iy);
    f32 a = h01(hash2(ix, iy, seed)), b = h01(hash2(ix + 1, iy, seed));
    f32 c = h01(hash2(ix, iy + 1, seed)), d = h01(hash2(ix + 1, iy + 1, seed));
    return lerp(lerp(a, b, fx), lerp(c, d, fx), fy);
}

static GB_INLINE f32 gradDot(u32 h, f32 x, f32 y) {
    // 8 方向の勾配
    static constexpr f32 G[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {.7071f, .7071f}, {-.7071f, .7071f}, {.7071f, -.7071f}, {-.7071f, -.7071f}};
    const f32* g = G[(h >> 13) & 7];
    return g[0] * x + g[1] * y;
}

f32 gnoise(f32 x, f32 y, u32 seed) {
    int ix = ifloor(x), iy = ifloor(y);
    f32 fx = x - (f32)ix, fy = y - (f32)iy;
    f32 u = fx * fx * fx * (fx * (fx * 6 - 15) + 10), v = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
    f32 a = gradDot(hash2(ix, iy, seed), fx, fy), b = gradDot(hash2(ix + 1, iy, seed), fx - 1, fy);
    f32 c = gradDot(hash2(ix, iy + 1, seed), fx, fy - 1), d = gradDot(hash2(ix + 1, iy + 1, seed), fx - 1, fy - 1);
    return lerp(lerp(a, b, u), lerp(c, d, u), v) * 1.5f;
}

f32 fbm(f32 x, f32 y, u32 seed, int oct, f32 lac, f32 gain) {
    f32 s = 0, a = 1, n = 0;
    for (int i = 0; i < oct; i++) {
        s += gnoise(x, y, seed + (u32)i * 1013u) * a;
        n += a;
        a *= gain;
        // 軸揃いの縞を避けるため回転しながら拡大
        f32 nx = (x * 0.8f - y * 0.6f) * lac + 17.3f, ny = (x * 0.6f + y * 0.8f) * lac - 9.1f;
        x = nx;
        y = ny;
    }
    return s / n;
}

f32 ridged(f32 x, f32 y, u32 seed, int oct) {
    f32 s = 0, a = .5f, prev = 1;
    for (int i = 0; i < oct; i++) {
        f32 n = 1.f - std::fabs(gnoise(x, y, seed + (u32)i * 733u));
        n *= n;
        s += n * a * prev;
        prev = n;
        a *= .5f;
        x = x * 2.03f + 5.2f;
        y = y * 2.03f + 1.3f;
    }
    return sat(s * 1.1f);
}

static GB_INLINE int wrapi(int v, int p) {
    v %= p;
    return v < 0 ? v + p : v;
}

f32 vnoiseTile(f32 x, f32 y, int px, int py, u32 seed) {
    int ix = ifloor(x), iy = ifloor(y);
    f32 fx = smooth(x - (f32)ix), fy = smooth(y - (f32)iy);
    int x0 = wrapi(ix, px), x1 = wrapi(ix + 1, px), y0 = wrapi(iy, py), y1 = wrapi(iy + 1, py);
    return lerp(lerp(h01(hash2(x0, y0, seed)), h01(hash2(x1, y0, seed)), fx), lerp(h01(hash2(x0, y1, seed)), h01(hash2(x1, y1, seed)), fx), fy);
}

f32 fbmTile(f32 x, f32 y, int px, int py, u32 seed, int oct) {
    f32 s = 0, a = 1, n = 0;
    for (int i = 0; i < oct; i++) {
        s += vnoiseTile(x, y, px, py, seed + (u32)i * 911u) * a;
        n += a;
        a *= .5f;
        x *= 2;
        y *= 2;
        px *= 2;
        py *= 2;
    }
    return s / n;
}

template<class W> static Worley worleyImpl(f32 x, f32 y, u32 seed, W wrap) {
    int ix = ifloor(x), iy = ifloor(y);
    Worley w{1e9f, 1e9f, 0, {}};
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            u32 h = wrap(ix + i, iy + j);
            f32 cx = (f32)(ix + i) + h01(h), cy = (f32)(iy + j) + h01(hash32(h ^ 0x5bd1e995u));
            f32 d = sq(cx - x) + sq(cy - y);
            if (d < w.d1) {
                w.d2 = w.d1;
                w.d1 = d;
                w.id = h;
                w.center = {cx, cy};
            } else if (d < w.d2)
                w.d2 = d;
        }
    w.d1 = std::sqrt(w.d1);
    w.d2 = std::sqrt(w.d2);
    return w;
}
Worley worley(f32 x, f32 y, u32 seed) {
    return worleyImpl(x, y, seed, [&](int a, int b) { return hash2(a, b, seed); });
}
Worley worleyTile(f32 x, f32 y, int px, int py, u32 seed) {
    return worleyImpl(x, y, seed, [&](int a, int b) { return hash2(wrapi(a, px), wrapi(b, py), seed); });
}

static void vlog(int prio, const char* f, va_list ap) {
#ifdef __ANDROID__
    __android_log_vprint(prio, "GBOX", f, ap);
#else
    (void)prio;
    std::vfprintf(stderr, f, ap);
    std::fputc('\n', stderr);
#endif
}
void logf(const char* f, ...) {
    va_list ap;
    va_start(ap, f);
    vlog(4, f, ap);
    va_end(ap);
}
void fatal(const char* f, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, f);
    std::vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
#ifdef __ANDROID__
    __android_log_assert("fatal", "GBOX", "%s", buf);
#else
    std::fprintf(stderr, "FATAL: %s\n", buf);
    std::abort();
#endif
}
u64 nowNs() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (u64)t.tv_sec * 1000000000ULL + (u64)t.tv_nsec;
}
f64 nowSec() { return (f64)nowNs() * 1e-9; }
f64 bootSec() {
    timespec t;
    clock_gettime(CLOCK_BOOTTIME, &t);
    return (f64)t.tv_sec + (f64)t.tv_nsec * 1e-9;
}
std::string fmt(const char* f, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, f);
    int n = std::vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
    if (n < (int)sizeof buf) return std::string(buf, (size_t)tmax(n, 0));
    std::string s((size_t)n, 0);
    va_start(ap, f);
    std::vsnprintf(s.data(), (size_t)n + 1, f, ap);
    va_end(ap);
    return s;
}

}  // namespace gb
