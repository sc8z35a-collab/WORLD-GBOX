#include "tools/artgen/vox.h"

namespace gb::vox {

void Grid::reset(f32 r, vec3 lo_, vec3 hi_, u32 seed_) {
    R = r;
    lo = lo_;
    hi = hi_;
    seed = seed_;
    rng.reseed(seed_);
    nx = (int)std::ceil((hi.x - lo.x) * R - 1e-3f);
    ny = (int)std::ceil((hi.y - lo.y) * R - 1e-3f);
    nz = (int)std::ceil((hi.z - lo.z) * R - 1e-3f);
    v.assign((size_t)nx * (size_t)ny * (size_t)nz, 0);
    mats.assign(1, Mat{});
    depthY = 0;
    mode = Set;
}
M Grid::mat(const Mat& m) {
    for (size_t i = 1; i < mats.size(); i++)
        if (mats[i] == m) return (M)i;  // 同じ素材は使い回す
    GB_CHECK(mats.size() < 255, "too many materials");
    mats.push_back(m);
    return (M)(mats.size() - 1);
}
M Grid::mat(u32 hex, Pat p, f32 scale, f32 var, u8 code) {
    Mat m;
    m.col = rgb(hex);
    m.col2 = m.col * .62f;
    m.pat = p;
    m.scale = scale;
    m.var = var;
    m.code = code;
    return mat(m);
}

void Grid::box(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1, M m) {
    // ボクセル中心で判定 (薄い板でも最低 1 ボクセルは残す)
    f32 e = .5f / R;
    if (x1 - x0 < 2 * e) {
        f32 c = (x0 + x1) * .5f;
        x0 = c - e;
        x1 = c + e;
    }
    if (y1 - y0 < 2 * e) {
        f32 c = (y0 + y1) * .5f;
        y0 = c - e;
        y1 = c + e;
    }
    if (z1 - z0 < 2 * e) {
        f32 c = (z0 + z1) * .5f;
        z0 = c - e;
        z1 = c + e;
    }
    fill({x0, y0, z0}, {x1, y1, z1}, [&](vec3 p) { return (p.x >= x0 && p.x < x1 && p.y >= y0 && p.y < y1 && p.z >= z0 && p.z < z1) ? (int)m : -1; });
}
void Grid::rbox(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1, f32 r, M m) {
    fill({x0, y0, z0}, {x1, y1, z1}, [&](vec3 p) {
        f32 dx = tmax(tmax(x0 + r - p.x, p.x - (x1 - r)), 0.f), dy = tmax(tmax(y0 + r - p.y, p.y - (y1 - r)), 0.f),
            dz = tmax(tmax(z0 + r - p.z, p.z - (z1 - r)), 0.f);
        return (p.x >= x0 && p.x < x1 && p.y >= y0 && p.y < y1 && p.z >= z0 && p.z < z1 && dx * dx + dy * dy + dz * dz <= r * r) ? (int)m : -1;
    });
}
void Grid::cyl(f32 cx, f32 cy, f32 z0, f32 z1, f32 r, M m, f32 r2) {
    if (r2 < 0) r2 = r;
    f32 rm = tmax(r, r2);
    fill({cx - rm, cy - rm, z0}, {cx + rm, cy + rm, z1}, [&](vec3 p) {
        if (p.z < z0 || p.z >= z1) return -1;
        f32 rr = lerp(r, r2, (p.z - z0) / tmax(z1 - z0, 1e-4f));
        rr = tmax(rr, .5f / R);
        return sq(p.x - cx) + sq(p.y - cy) <= rr * rr ? (int)m : -1;
    });
}
void Grid::ring(f32 cx, f32 cy, f32 z0, f32 z1, f32 r, f32 thick, M m) {
    fill({cx - r, cy - r, z0}, {cx + r, cy + r, z1}, [&](vec3 p) {
        if (p.z < z0 || p.z >= z1) return -1;
        f32 d = std::sqrt(sq(p.x - cx) + sq(p.y - cy));
        return d <= r && d >= r - tmax(thick, 1.f / R) ? (int)m : -1;
    });
}
void Grid::ell(f32 cx, f32 cy, f32 cz, f32 rx, f32 ry, f32 rz, M m) {
    rx = tmax(rx, .6f / R);
    ry = tmax(ry, .6f / R);
    rz = tmax(rz, .6f / R);
    fill({cx - rx, cy - ry, cz - rz}, {cx + rx, cy + ry, cz + rz},
        [&](vec3 p) { return sq((p.x - cx) / rx) + sq((p.y - cy) / ry) + sq((p.z - cz) / rz) <= 1.f ? (int)m : -1; });
}
void Grid::dome(f32 cx, f32 cy, f32 z0, f32 rx, f32 ry, f32 rz, M m) {
    fill({cx - rx, cy - ry, z0}, {cx + rx, cy + ry, z0 + rz},
        [&](vec3 p) { return p.z >= z0 && sq((p.x - cx) / rx) + sq((p.y - cy) / ry) + sq((p.z - z0) / rz) <= 1.f ? (int)m : -1; });
}
void Grid::beam(vec3 a, vec3 b, f32 r, M m, f32 r2) {
    if (r2 < 0) r2 = r;
    f32 rm = tmax(tmax(r, r2), .5f / R);
    vec3 mn{tmin(a.x, b.x) - rm, tmin(a.y, b.y) - rm, tmin(a.z, b.z) - rm}, mx{tmax(a.x, b.x) + rm, tmax(a.y, b.y) + rm, tmax(a.z, b.z) + rm};
    vec3 ab = b - a;
    f32 l2 = tmax(dot(ab, ab), 1e-8f);
    fill(mn, mx, [&](vec3 p) {
        f32 t = sat(dot(p - a, ab) / l2);
        vec3 d = p - (a + ab * t);
        f32 rr = tmax(lerp(r, r2, t), .55f / R);
        return dot(d, d) <= rr * rr ? (int)m : -1;
    });
}
void Grid::prism(f32 cx, f32 cy, f32 z0, f32 z1, f32 r, int sides, M m, f32 r2, f32 rot) {
    if (r2 < 0) r2 = r;
    f32 rm = tmax(r, r2) * 1.05f;
    f32 ap = std::cos(PI / (f32)sides);
    fill({cx - rm, cy - rm, z0}, {cx + rm, cy + rm, z1}, [&](vec3 p) {
        if (p.z < z0 || p.z >= z1) return -1;
        f32 rr = lerp(r, r2, (p.z - z0) / tmax(z1 - z0, 1e-4f));
        f32 dx = p.x - cx, dy = p.y - cy, d = std::sqrt(dx * dx + dy * dy);
        f32 an = std::atan2(dy, dx) - rot, st = TAU / (f32)sides;
        an = an - st * std::floor(an / st + .5f);
        return d * std::cos(an) <= tmax(rr * ap, .5f / R) ? (int)m : -1;
    });
}
void Grid::gableX(f32 x0, f32 y0, f32 x1, f32 y1, f32 z0, f32 h, M m, f32 thick) {
    f32 cy = (y0 + y1) * .5f, hy = (y1 - y0) * .5f;
    fill({x0, y0, z0}, {x1, y1, z0 + h}, [&](vec3 p) {
        if (p.x < x0 || p.x >= x1 || p.y < y0 || p.y >= y1 || p.z < z0) return -1;
        f32 top = z0 + h * (1 - std::fabs(p.y - cy) / hy);
        return p.z < top && (thick <= 0 || p.z > top - thick) ? (int)m : -1;
    });
}
void Grid::gableY(f32 x0, f32 y0, f32 x1, f32 y1, f32 z0, f32 h, M m, f32 thick) {
    f32 cx = (x0 + x1) * .5f, hx = (x1 - x0) * .5f;
    fill({x0, y0, z0}, {x1, y1, z0 + h}, [&](vec3 p) {
        if (p.x < x0 || p.x >= x1 || p.y < y0 || p.y >= y1 || p.z < z0) return -1;
        f32 top = z0 + h * (1 - std::fabs(p.x - cx) / hx);
        return p.z < top && (thick <= 0 || p.z > top - thick) ? (int)m : -1;
    });
}
void Grid::hip(f32 x0, f32 y0, f32 x1, f32 y1, f32 z0, f32 h, f32 inset, M m) {
    fill({x0, y0, z0}, {x1, y1, z0 + h}, [&](vec3 p) {
        if (p.z < z0 || p.z >= z0 + h) return -1;
        f32 t = (p.z - z0) / h * inset;
        return p.x >= x0 + t && p.x < x1 - t && p.y >= y0 + t && p.y < y1 - t ? (int)m : -1;
    });
}
void Grid::pagoda(f32 x0, f32 y0, f32 x1, f32 y1, f32 z0, f32 h, f32 curl, M m) {
    f32 cx = (x0 + x1) * .5f, cy = (y0 + y1) * .5f, hx = (x1 - x0) * .5f, hy = (y1 - y0) * .5f;
    fill({x0, y0, z0 - .02f}, {x1, y1, z0 + h + curl}, [&](vec3 p) {
        f32 u = std::fabs(p.x - cx) / hx, w = std::fabs(p.y - cy) / hy;
        if (u > 1 || w > 1) return -1;
        f32 e = tmax(u, w);
        f32 corner = sq(sat(tmin(u, w) * 1.3f - .3f)) * sq(e);
        f32 top = z0 + h * std::pow(1 - e, 1.45f) + .10f + curl * corner;
        f32 bot = z0 + curl * corner * .8f;
        return p.z < top && p.z >= bot ? (int)m : -1;
    });
}
void Grid::torus(f32 cx, f32 cy, f32 cz, f32 r, f32 t, M m, int axis) {
    f32 e = r + t;
    t = tmax(t, .6f / R);
    fill({cx - e, cy - e, cz - e}, {cx + e, cy + e, cz + e}, [&](vec3 p) {
        vec3 d{p.x - cx, p.y - cy, p.z - cz};
        f32 a, b;
        if (axis == 2) {
            a = std::sqrt(d.x * d.x + d.y * d.y) - r;
            b = d.z;
        } else if (axis == 1) {
            a = std::sqrt(d.x * d.x + d.z * d.z) - r;
            b = d.y;
        } else {
            a = std::sqrt(d.y * d.y + d.z * d.z) - r;
            b = d.x;
        }
        return a * a + b * b <= t * t ? (int)m : -1;
    });
}
f32 noise3(vec3 p, u32 seed) {
    int ix = ifloor(p.x), iy = ifloor(p.y), iz = ifloor(p.z);
    f32 fx = smooth(p.x - (f32)ix), fy = smooth(p.y - (f32)iy), fz = smooth(p.z - (f32)iz);
    auto H = [&](int a, int b, int c) { return h01(hash3(ix + a, iy + b, iz + c, seed)); };
    f32 a = lerp(lerp(H(0, 0, 0), H(1, 0, 0), fx), lerp(H(0, 1, 0), H(1, 1, 0), fx), fy);
    f32 b = lerp(lerp(H(0, 0, 1), H(1, 0, 1), fx), lerp(H(0, 1, 1), H(1, 1, 1), fx), fy);
    return lerp(a, b, fz);
}
void Grid::blob(f32 cx, f32 cy, f32 cz, f32 rx, f32 ry, f32 rz, f32 rough, M m) {
    u32 s = rng.next();
    f32 k = 1.f + rough;
    fill({cx - rx * k, cy - ry * k, cz - rz * k}, {cx + rx * k, cy + ry * k, cz + rz * k}, [&](vec3 p) {
        vec3 q{(p.x - cx) / rx, (p.y - cy) / ry, (p.z - cz) / rz};
        f32 n = noise3(q * 2.1f + vec3{9.1f, 3.7f, 1.3f}, s) * .65f + noise3(q * 4.7f, s + 7) * .35f;
        return length(q) <= 1.f + (n - .5f) * 2.f * rough ? (int)m : -1;
    });
}
void Grid::leaves(f32 cx, f32 cy, f32 cz, f32 r, f32 rz, M a, M b, f32 dens) {
    u32 s = rng.next();
    f32 fr = 5.5f;
    fill({cx - r, cy - r, cz - rz}, {cx + r, cy + r, cz + rz}, [&](vec3 p) {
        vec3 q{(p.x - cx) / r, (p.y - cy) / r, (p.z - cz) / rz};
        f32 d = length(q);
        if (d > 1) return -1;
        f32 n = noise3(p * fr, s) * .6f + noise3(p * (fr * 2.3f), s + 3) * .4f;
        if (d > .62f && n < (d - .62f) * 2.0f / dens) return -1;
        return n + q.z * .18f > .56f ? (int)b : (int)a;
    });
}
f32 Grid::topAt(f32 x, f32 y) const {
    int ix = (int)((x - lo.x) * R), iy = (int)((y - lo.y) * R);
    for (int z = nz - 1; z >= 0; z--)
        if (get(ix, iy, z)) return lo.z + (f32)(z + 1) / R;
    return 0;
}

// ================================================================ レイトレース
struct Accel {
    const Grid& g;
    static constexpr int B = 8;
    int bx, by, bz;
    std::vector<u8> occ;
    explicit Accel(const Grid& gr) : g(gr) {
        bx = (g.nx + B - 1) / B;
        by = (g.ny + B - 1) / B;
        bz = (g.nz + B - 1) / B;
        occ.assign((size_t)bx * (size_t)by * (size_t)bz, 0);
        for (int z = 0; z < g.nz; z++)
            for (int y = 0; y < g.ny; y++) {
                const u8* row = &g.v[g.at(0, y, z)];
                u8* o = &occ[((size_t)(z / B) * (size_t)by + (size_t)(y / B)) * (size_t)bx];
                for (int x = 0; x < g.nx; x++)
                    if (row[x]) o[x / B] = 1;
            }
    }
    // ボクセル座標系でのレイ。距離 maxD 以内で当たれば true
    bool hit(vec3 o, vec3 d, f32 maxD) const {
        int x = (int)std::floor(o.x), y = (int)std::floor(o.y), z = (int)std::floor(o.z);
        int sx = d.x > 0 ? 1 : -1, sy = d.y > 0 ? 1 : -1, sz = d.z > 0 ? 1 : -1;
        f32 ix = std::fabs(d.x) > 1e-6f ? 1 / std::fabs(d.x) : 1e9f, iy = std::fabs(d.y) > 1e-6f ? 1 / std::fabs(d.y) : 1e9f,
            iz = std::fabs(d.z) > 1e-6f ? 1 / std::fabs(d.z) : 1e9f;
        f32 tx = (sx > 0 ? (f32)(x + 1) - o.x : o.x - (f32)x) * ix, ty = (sy > 0 ? (f32)(y + 1) - o.y : o.y - (f32)y) * iy,
            tz = (sz > 0 ? (f32)(z + 1) - o.z : o.z - (f32)z) * iz;
        f32 t = 0;
        while (t < maxD) {
            if ((unsigned)x >= (unsigned)g.nx || (unsigned)y >= (unsigned)g.ny || (unsigned)z >= (unsigned)g.nz) return false;
            if (!occ[((size_t)(z / B) * (size_t)by + (size_t)(y / B)) * (size_t)bx + (size_t)(x / B)]) {
                // 空ブロックを丸ごと飛ばす
                f32 ex = d.x > 0 ? (f32)((x / B + 1) * B) : (f32)(x / B * B), ey = d.y > 0 ? (f32)((y / B + 1) * B) : (f32)(y / B * B),
                    ez = d.z > 0 ? (f32)((z / B + 1) * B) : (f32)(z / B * B);
                f32 qx = ix < 1e8f ? std::fabs(ex - o.x) * ix : 1e9f, qy = iy < 1e8f ? std::fabs(ey - o.y) * iy : 1e9f,
                    qz = iz < 1e8f ? std::fabs(ez - o.z) * iz : 1e9f;
                t = tmax(t, tmin(qx, tmin(qy, qz))) + 2e-3f;  // 必ず前へ進める
                vec3 p = o + d * t;
                x = (int)std::floor(p.x);
                y = (int)std::floor(p.y);
                z = (int)std::floor(p.z);
                tx = t + (sx > 0 ? (f32)(x + 1) - p.x : p.x - (f32)x) * ix;
                ty = t + (sy > 0 ? (f32)(y + 1) - p.y : p.y - (f32)y) * iy;
                tz = t + (sz > 0 ? (f32)(z + 1) - p.z : p.z - (f32)z) * iz;
                continue;
            }
            if (g.v[g.at(x, y, z)]) return true;
            if (tx < ty && tx < tz) {
                t = tx;
                tx += ix;
                x += sx;
            } else if (ty < tz) {
                t = ty;
                ty += iy;
                y += sy;
            } else {
                t = tz;
                tz += iz;
                z += sz;
            }
        }
        return false;
    }
};

static std::vector<vec3> cosineDirs(int n) {  // z 上向き半球の余弦分布 (R2 列)
    std::vector<vec3> v((size_t)n);
    for (int i = 0; i < n; i++) {
        f32 a = fract(.5f + (f32)i * .7548776662f), b = fract(.5f + (f32)i * .5698402910f);
        f32 r = std::sqrt(a), ph = TAU * b;
        v[(size_t)i] = {r * std::cos(ph), r * std::sin(ph), std::sqrt(tmax(0.f, 1 - a))};
    }
    return v;
}

struct Hit {
    bool ok = false;
    int x, y, z;
    bool top;
    vec3 p;
};

// 斜投影の一次レイ: 向き (0, +1, -1)
static Hit primary(const Grid& g, const Accel& ac, f32 vx, f32 vp) {
    // vx: ボクセル x (実数), vp: 投影縦座標 (y+z, ボクセル, グリッド内座標)
    Hit h;
    int x = (int)std::floor(vx);
    if (x < 0 || x >= g.nx) return h;
    f32 z = (f32)g.nz - 1e-3f, y = vp - z;
    if (y < 0) {
        z += y;
        y = 0;
    }  // z を下げて y=0 から入る
    if (z <= 0) return h;
    int iy = (int)std::floor(y), iz = (int)std::floor(z);
    bool top = true;
    if (y <= 0) top = false;
    constexpr int B = Accel::B;
    while (iy < g.ny && iz >= 0) {
        if (!ac.occ[((size_t)(iz / B) * (size_t)ac.by + (size_t)(iy / B)) * (size_t)ac.bx + (size_t)(x / B)]) {
            f32 dy = (f32)((iy / B + 1) * B) - y, dz = z - (f32)(iz / B * B);
            f32 t = tmin(dy, dz) + 1e-3f;
            top = dz < dy;
            y += t;
            z -= t;
            iy = (int)std::floor(y);
            iz = (int)std::floor(z);
            if (z < 0) break;
            continue;
        }
        if (g.v[g.at(x, iy, iz)]) {
            h.ok = true;
            h.x = x;
            h.y = iy;
            h.z = iz;
            h.top = top;
            h.p = {vx, y, z};
            return h;
        }
        f32 dy = (f32)(iy + 1) - y, dz = z - (f32)iz;
        if (dy < dz) {
            y = (f32)(iy + 1) + 1e-5f;
            z -= dy;
            iy++;
            top = false;
        } else {
            z = (f32)iz - 1e-5f;
            y += dz;
            iz--;
            top = true;
        }
    }
    return h;
}

static vec3 smoothNormal(const Grid& g, const Hit& h, int r) {
    vec3 s{0, 0, 0};
    for (int k = -r; k <= r; k++)
        for (int j = -r; j <= r; j++)
            for (int i = -r; i <= r; i++) {
                int zz = h.z + k;
                bool solid = (zz < 0 && g.lo.z >= 0) || g.get(h.x + i, h.y + j, zz) != 0;
                if (solid) {
                    s.x -= (f32)i;
                    s.y -= (f32)j;
                    s.z -= (f32)k;
                }
            }
    if (dot(s, s) < 1e-4f) return h.top ? vec3{0, 0, 1} : vec3{0, -1, 0};
    return normalize(s);
}

struct Sample {
    vec3 col;
    vec3 n;
    f32 z;
    f32 spec;
    u8 code;
    bool ok;
};

static Sample shade(const Grid& g, const Accel& ac, const RenderOpts& o, const std::vector<vec3>& dirs, const Hit& h, u32 px, f32 ppt) {
    Sample s{};
    if (!h.ok) return s;
    const Mat& m = g.mats[g.v[g.at(h.x, h.y, h.z)]];
    vec3 fn = h.top ? vec3{0, 0, 1} : vec3{0, -1, 0};
    vec3 sn = smoothNormal(g, h, g.R > 30 ? 2 : 1);
    if (sn.z < 0) sn.z = 0;
    if (sn.y > .55f) sn.y = .55f;
    vec3 n = normalize(lerp(fn, sn, o.smoothN));
    vec3 pt{g.lo.x + h.p.x / g.R, g.lo.y + h.p.y / g.R, g.lo.z + h.p.z / g.R};
    bool emis = m.code >= art::CODE_EMIS;
    // ---- 環境遮蔽
    vec3 t = std::fabs(n.x) < .9f ? normalize(cross({1, 0, 0}, n)) : normalize(cross({0, 1, 0}, n)), b = cross(n, t);
    f32 rot = h01(hash32(px * 2654435761u)) * TAU, cr = std::cos(rot), srr = std::sin(rot);
    vec3 org = h.p + n * 1.05f + fn * .15f;
    f32 occl = 0, maxD = o.aoDist * g.R;
    for (const vec3& d0 : dirs) {
        f32 dx = d0.x * cr - d0.y * srr, dy = d0.x * srr + d0.y * cr;
        vec3 d = t * dx + b * dy + n * d0.z;
        if (o.ground && d.z < -.02f) {  // 地面へ向かう: 地面は明るめの反射面とみなす
            f32 dist = org.z / -d.z;
            if (ac.hit(org, d, tmin(maxD, dist)))
                occl += 1;
            else
                occl += .40f;
        } else if (ac.hit(org, d, maxD))
            occl += .92f;
    }
    f32 ao = sat((1 - occl / (f32)dirs.size()) * 1.10f);
    // ---- 角・溝 (ボクセルの面取り)
    f32 fx = fract(h.p.x), fw = h.top ? fract(h.p.y) : fract(h.p.z);
    auto E = [&](int i, int j, int k) { return g.get(h.x + i, h.y + j, h.z + k) == 0; };
    f32 bw = o.bevel ? .24f : .5f, convex = 0, concave = 0;
    vec3 tilt{0, 0, 0};
    auto side = [&](f32 dist, bool open, bool wall, vec3 dir) {
        if (dist > bw) return;
        f32 k = 1 - dist / bw;
        if (open) {
            convex = tmax(convex, k);
            tilt = tilt + dir * k;
        } else if (wall)
            concave = tmax(concave, k);
    };
    if (h.top) {
        side(fx, E(-1, 0, 0), !E(-1, 0, 1), {-1, 0, 0});
        side(1 - fx, E(1, 0, 0), !E(1, 0, 1), {1, 0, 0});
        side(fw, E(0, -1, 0), !E(0, -1, 1), {0, -1, 0});
        side(1 - fw, E(0, 1, 0), !E(0, 1, 1), {0, .4f, 0});
    } else {
        side(fx, E(-1, 0, 0), !E(-1, -1, 0), {-1, 0, 0});
        side(1 - fx, E(1, 0, 0), !E(1, -1, 0), {1, 0, 0});
        side(fw, h.z > 0 && E(0, 0, -1), h.z > 0 && !E(0, -1, -1), {0, 0, -.2f});
        side(1 - fw, E(0, 0, 1), !E(0, -1, 1), {0, 0, 1});
    }
    if (o.bevel) n = normalize(n + tilt * .55f);
    if (n.z < 0) n.z = 0;
    // ---- 素材
    MatCtx cx;
    cx.R = ppt;
    cx.hd = o.hd;
    cx.seed = g.seed * 31u + (u32)g.v[g.at(h.x, h.y, h.z)] * 977u;
    cx.edge = convex;
    cx.cav = sat(.62f - ao) * 1.2f;
    // ボクセルらしさを保つため、模様はボクセル中心寄りの座標で評価する
    vec3 pe = pt;
    if (o.bevel) {
        vec3 c{g.lo.x + ((f32)h.x + .5f) / g.R, g.lo.y + ((f32)h.y + .5f) / g.R, g.lo.z + ((f32)h.z + .5f) / g.R};
        pe = lerp(pt, c, .35f);
        if (h.top)
            pe.z = pt.z;
        else
            pe.y = pt.y;
    }
    Shade sh = evalMat(m, pe, n, cx);
    if (o.hd && m.bump > 0) {  // 凹凸から法線を傾ける
        f32 e = .7f / ppt;
        Shade hx = evalMat(m, {pe.x + e, pe.y, pe.z}, n, cx);
        Shade hy = n.z > .55f ? evalMat(m, {pe.x, pe.y + e, pe.z}, n, cx) : evalMat(m, {pe.x, pe.y, pe.z + e}, n, cx);
        f32 k = .30f;
        f32 dx = clamp((hx.height - sh.height) * k, -.45f, .45f), dy = clamp((hy.height - sh.height) * k, -.45f, .45f);
        vec3 up = n.z > .55f ? vec3{0, 1, 0} : vec3{0, 0, 1};
        n = normalize(n - vec3{1, 0, 0} * dx - up * dy);
        if (n.z < 0) n.z = 0;
    }
    f32 vr = h01(hash3(h.x, h.y, h.z, g.seed)) - .5f;
    sh.col = sh.col * (1 + vr * 2 * m.var * (o.hd && !o.bevel ? .55f : 1.f));
    // 遮蔽を明るさに変える。照り返しで暗部にも素材の色が残る (多重反射の近似)
    f32 k = lerp(o.aoMin, 1.f, std::pow(ao, .85f));
    if (emis) k = lerp(k, 1.f, .5f);
    auto bounce = [&](f32 a) {
        f32 A = 2.0404f * a - .3324f, B = -4.7951f * a + .6417f, C = 2.7552f * a + .6903f;
        return tmax(k, ((k * A + B) * k + C) * k);
    };
    vec3 col{sh.col.x * bounce(sat(sh.col.x) * .9f), sh.col.y * bounce(sat(sh.col.y) * .85f), sh.col.z * bounce(sat(sh.col.z) * .9f)};
    if (!emis) {
        if (o.bevel) {
            col = col * (1 + convex * (h.top ? .10f : .16f) - concave * .20f);
        } else {
            bool up = E(0, 0, 1), fr = E(0, -1, 0);
            if (up && fr) col = col * (o.hd ? 1.07f : 1.12f);
            if (!h.top && h.z > 0 && !E(0, -1, -1)) col = col * .88f;
        }
    }
    s.col = {sat(col.x), sat(col.y), sat(col.z)};
    s.n = n;
    s.z = pt.z;
    s.spec = sh.spec;
    s.ok = true;
    s.code = m.code;
    if (emis && (m.code & 127) == 0) {  // 窓ごとの乱数 (点灯時刻)
        int wx = (int)std::floor((pt.x + 50) / .42f), wz = (int)std::floor((pt.z + pt.y * .2f) / .36f);
        s.code = (u8)(art::CODE_EMIS | (8 + hash2(wx, wz, g.seed) % 118));
    }
    return s;
}

static u32 packN(vec3 n, f32 z01, f32 spec) {
    auto q = [](f32 v) { return (u32)clamp((int)(v * 255.f + .5f), 0, 255); };
    return q(n.x * .5f + .5f) | (q(n.y * .5f + .5f) << 8) | (q(z01) << 16) | (q(spec) << 24);
}

void render(const Grid& g, const RenderOpts& o, SpriteImg& out) {
    Accel ac(g);
    auto dirs = cosineDirs(o.aoRays);
    const f32 ppt = o.ppt ? (f32)o.ppt : g.R;
    // 使用範囲を先に求める
    int bx0 = g.nx, bx1 = -1, by0 = g.ny, by1 = -1, bz0 = g.nz, bz1 = -1;
    for (int z = 0; z < g.nz; z++)
        for (int y = 0; y < g.ny; y++) {
            const u8* r = &g.v[g.at(0, y, z)];
            for (int x = 0; x < g.nx; x++)
                if (r[x]) {
                    bx0 = tmin(bx0, x);
                    bx1 = tmax(bx1, x);
                    by0 = tmin(by0, y);
                    by1 = tmax(by1, y);
                    bz0 = tmin(bz0, z);
                    bz1 = tmax(bz1, z);
                }
        }
    out = SpriteImg{};
    out.depthY = g.depthY;
    if (bx1 < 0) {
        out.w = out.h = out.hw = out.hh = 1;
        out.A.assign(1, 0);
        out.B.assign(1, 0);
        out.C.assign(1, 0);
        out.H.assign(1, 0);
        return;
    }
    f32 topZ = g.lo.z + (f32)(bz1 + 1) / g.R;
    f32 maxZ = tmax(.25f, std::ceil(topZ * 4.f - 1e-3f) / 4.f);
    // 画素範囲 (原点基準)
    int X0 = (int)std::floor((g.lo.x + (f32)bx0 / g.R) * ppt), X1 = (int)std::ceil((g.lo.x + (f32)(bx1 + 1) / g.R) * ppt);
    f32 pl = g.lo.y + g.lo.z;
    int Y0 = (int)std::floor((pl + (f32)(by0 + bz0) / g.R) * ppt), Y1 = (int)std::ceil((pl + (f32)(by1 + bz1 + 2) / g.R) * ppt);
    int W = X1 - X0, H = Y1 - Y0;
    std::vector<u32> A((size_t)W * (size_t)H, 0), B((size_t)W * (size_t)H, 0);
    std::vector<u8> C((size_t)W * (size_t)H, 0);
    int x0 = W, x1 = -1, y0 = H, y1 = -1;
    int ss = o.ss;
    std::vector<Sample> smp((size_t)(ss * ss));
    for (int py = 0; py < H; py++)
        for (int px = 0; px < W; px++) {
            int cnt = 0;
            for (int j = 0; j < ss; j++)
                for (int i = 0; i < ss; i++) {
                    f32 fx = (((f32)(X0 + px) + ((f32)i + .5f) / (f32)ss) / ppt - g.lo.x) * g.R,
                        fy = (((f32)(Y0 + py) + ((f32)j + .5f) / (f32)ss) / ppt - pl) * g.R;
                    Hit h = primary(g, ac, fx, fy);
                    Sample& s = smp[(size_t)(j * ss + i)];
                    s.ok = false;
                    if (h.ok && !g.mats[g.v[g.at(h.x, h.y, h.z)]].hole) {
                        s = shade(g, ac, o, dirs, h, (u32)(py * W + px) * 4u + (u32)(j * ss + i), ppt);
                        cnt++;
                    }
                }
            if (!cnt) continue;
            vec3 col{0, 0, 0}, n{0, 0, 0};
            f32 z = 0, sp = 0;
            int bestCode = 0, bestN = 0;
            for (auto& s : smp)
                if (s.ok) {
                    col += vec3{srgbToLin(s.col.x), srgbToLin(s.col.y), srgbToLin(s.col.z)};
                    n += s.n;
                    z += s.z;
                    sp += s.spec;
                    int k = 0;
                    for (auto& q : smp) k += q.ok && q.code == s.code;
                    if (k > bestN) {
                        bestN = k;
                        bestCode = s.code;
                    }
                }
            f32 inv = 1.f / (f32)cnt;
            col *= inv;
            n = normalize(n);
            z *= inv;
            sp *= inv;
            u32 a = (u32)(255 * cnt / (ss * ss));
            auto q = [](f32 v) { return (u32)clamp((int)(linToSrgb(v) * 255.f + .5f), 0, 255); };
            size_t k = (size_t)(H - 1 - py) * (size_t)W + (size_t)px;
            A[k] = q(col.x) | (q(col.y) << 8) | (q(col.z) << 16) | (a << 24);
            B[k] = packN(n, sat(z / maxZ), sp);
            C[k] = (u8)bestCode;
            x0 = tmin(x0, px);
            x1 = tmax(x1, px);
            y0 = tmin(y0, py);
            y1 = tmax(y1, py);
        }
    if (o.rim > 0) {
        std::vector<u32> src = A;
        auto op = [&](int x, int y) { return x >= 0 && y >= 0 && x < W && y < H && (src[(size_t)y * (size_t)W + (size_t)x] >> 24) > 127; };
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (op(x, y)) {
                    f32 k = 0;
                    if (!op(x - 1, y) || !op(x + 1, y)) k = .8f;
                    if (!op(x, y + 1)) k = 1.f;
                    if (!op(x, y - 1)) k = tmax(k, .35f);
                    size_t q = (size_t)y * (size_t)W + (size_t)x;
                    if (k <= 0 || C[q] >= art::CODE_EMIS) continue;
                    f32 m = 1 - o.rim * k;
                    u32 v = src[q];
                    A[q] = (u32)((f32)(v & 255) * m) | ((u32)((f32)((v >> 8) & 255) * m) << 8) | ((u32)((f32)((v >> 16) & 255) * m) << 16)
                        | (v & 0xff000000u);
                }
    }
    out.maxZ = maxZ;
    if (x1 < 0) {
        out.w = out.h = out.hw = out.hh = 1;
        out.A.assign(1, 0);
        out.B.assign(1, 0);
        out.C.assign(1, 0);
        out.H.assign(1, 0);
        return;
    }
    out.w = x1 - x0 + 1;
    out.h = y1 - y0 + 1;
    out.ox = X0 + x0;
    out.oy = Y0 + y0;
    out.A.resize((size_t)out.w * (size_t)out.h);
    out.B.resize(out.A.size());
    out.C.resize(out.A.size());
    for (int y = 0; y < out.h; y++) {
        size_t src = (size_t)(H - 1 - y1 + y) * (size_t)W + (size_t)x0, dst = (size_t)y * (size_t)out.w;
        std::memcpy(&out.A[dst], &A[src], (size_t)out.w * 4);
        std::memcpy(&out.B[dst], &B[src], (size_t)out.w * 4);
        std::memcpy(&out.C[dst], &C[src], (size_t)out.w);
    }
    // 俯瞰の高さマップ (先頭行 = 北)
    const f32 HP = (f32)art::HEIGHT_PPT;
    int hx0 = (int)std::floor((g.lo.x + (f32)bx0 / g.R) * HP), hx1 = (int)std::ceil((g.lo.x + (f32)(bx1 + 1) / g.R) * HP);
    int hy0 = (int)std::floor((g.lo.y + (f32)by0 / g.R) * HP), hy1 = (int)std::ceil((g.lo.y + (f32)(by1 + 1) / g.R) * HP);
    out.hw = tmax(1, hx1 - hx0);
    out.hh = tmax(1, hy1 - hy0);
    out.hox = hx0;
    out.hoy = hy0;
    out.H.assign((size_t)out.hw * (size_t)out.hh, 0);
    for (int y = by0; y <= by1; y++)
        for (int x = bx0; x <= bx1; x++)
            for (int z = bz1; z >= bz0; z--)
                if (u8 mv = g.v[g.at(x, y, z)]; mv && !g.mats[mv].hole) {
                    int qx = clamp((int)std::floor((g.lo.x + ((f32)x + .5f) / g.R) * HP) - hx0, 0, out.hw - 1),
                        qy = clamp((int)std::floor((g.lo.y + ((f32)y + .5f) / g.R) * HP) - hy0, 0, out.hh - 1);
                    u8& q = out.H[(size_t)(out.hh - 1 - qy) * (size_t)out.hw + (size_t)qx];
                    q = tmax(q, (u8)clamp((int)((g.lo.z + (f32)(z + 1) / g.R) / maxZ * 255.f), 1, 255));
                    break;
                }
}

void renderIcon(const Grid& g, int size, std::vector<u32>& out, bool outline) {
    Accel ac(g);
    auto dirs = cosineDirs(24);
    RenderOpts o;
    o.hd = true;
    o.aoRays = 24;
    o.smoothN = .6f;
    o.aoMin = .34f;
    o.bevel = true;
    out.assign((size_t)size * (size_t)size, 0);
    // 実際に使っている範囲を画面いっぱいに収める
    int vx0 = g.nx, vx1 = -1, vp0 = g.ny + g.nz, vp1 = -1;
    for (int z = 0; z < g.nz; z++)
        for (int y = 0; y < g.ny; y++) {
            const u8* r = &g.v[g.at(0, y, z)];
            for (int x = 0; x < g.nx; x++)
                if (r[x]) {
                    vx0 = tmin(vx0, x);
                    vx1 = tmax(vx1, x);
                    vp0 = tmin(vp0, y + z);
                    vp1 = tmax(vp1, y + z + 1);
                }
        }
    if (vx1 < 0) return;
    f32 W = (f32)(vx1 - vx0 + 1), H = (f32)(vp1 - vp0 + 1), cx = (f32)vx0 + W * .5f, cy = (f32)vp0 + H * .5f;
    f32 sc = tmax(W, H) / (f32)(size - tmax(4, size / 12));
    vec3 L = normalize(vec3{-.55f, -.62f, .78f});
    const int SS = 3;
    std::vector<f32> acc((size_t)size * (size_t)size * 4, 0.f);
    for (int py = 0; py < size; py++)
        for (int px = 0; px < size; px++) {
            f32* d = &acc[((size_t)py * (size_t)size + (size_t)px) * 4];
            for (int j = 0; j < SS; j++)
                for (int i = 0; i < SS; i++) {
                    f32 fx = ((f32)px + ((f32)i + .5f) / SS - (f32)size * .5f) * sc + cx;
                    f32 fy = ((f32)(size - 1 - py) + ((f32)j + .5f) / SS - (f32)size * .5f) * sc + cy;
                    if (fy < 0) continue;
                    Hit h = primary(g, ac, fx, fy);
                    if (!h.ok) continue;
                    Sample s = shade(g, ac, o, dirs, h, (u32)(py * size + px) * 9u + (u32)(j * SS + i), g.R / sc);
                    vec3 c{srgbToLin(s.col.x), srgbToLin(s.col.y), srgbToLin(s.col.z)};
                    bool em = s.code >= art::CODE_EMIS;
                    f32 nl = tmax(0.f, dot(s.n, L));
                    if (nl > 0 && ac.hit(h.p + s.n * 1.2f, L, 400.f)) nl *= .12f;
                    vec3 v = normalize(vec3{0, -1, 1}), hv = normalize(v + L);
                    f32 sp = std::pow(tmax(0.f, dot(s.n, hv)), 36.f) * s.spec * nl;
                    vec3 li = em ? vec3{1.7f, 1.6f, 1.4f} : vec3{1.55f, 1.46f, 1.30f} * nl + vec3{.44f, .52f, .66f} * (.55f + .45f * s.n.z);
                    f32 rim = std::pow(1 - sat(dot(s.n, v)), 3.f) * .22f;
                    c = c * li + vec3{1, 1, 1} * sp * .8f + vec3{.6f, .8f, 1.f} * rim * .4f;
                    d[0] += tmin(c.x, 1.4f);
                    d[1] += tmin(c.y, 1.4f);
                    d[2] += tmin(c.z, 1.4f);
                    d[3] += 1;
                }
        }
    for (size_t k = 0; k < (size_t)size * (size_t)size; k++) {
        f32 a = acc[k * 4 + 3];
        if (a <= 0) continue;
        auto q = [&](f32 v) { return (u32)clamp((int)(linToSrgb(sat(v / a)) * 255.f + .5f), 0, 255); };
        out[k] = q(acc[k * 4]) | (q(acc[k * 4 + 1]) << 8) | (q(acc[k * 4 + 2]) << 16) | ((u32)(a / (SS * SS) * 255.f) << 24);
    }
    if (outline) {  // 視認性のための暗い縁取り
        std::vector<u32> src = out;
        int r = tmax(1, size / 48);
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++) {
                u32 c = src[(size_t)(y * size + x)];
                f32 a = (f32)(c >> 24) / 255.f;
                if (a >= .99f) continue;
                f32 m = 0;
                for (int j = -r; j <= r; j++)
                    for (int i = -r; i <= r; i++) {
                        int xx = x + i, yy = y + j;
                        if (xx < 0 || yy < 0 || xx >= size || yy >= size || i * i + j * j > r * r + 1) continue;
                        m = tmax(m, (f32)(src[(size_t)(yy * size + xx)] >> 24) / 255.f);
                    }
                f32 oa = a + (1 - a) * m * .72f;
                if (oa <= 0) continue;
                auto ch = [&](int sft) { return (u32)((f32)((c >> sft) & 255) * a / oa); };
                out[(size_t)(y * size + x)] = ch(0) | (ch(8) << 8) | (ch(16) << 16) | ((u32)(oa * 255.f) << 24);
            }
    }
}

}  // namespace gb::vox
