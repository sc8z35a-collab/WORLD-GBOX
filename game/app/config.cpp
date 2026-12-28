#include "game/app/config.h"

#include <cstdlib>
#include <map>

#include "game/app/save.h"
#include "game/sim/powers.h"

namespace gb::app {
namespace {
// 名前と場所の表。読み書きの両方がこれを使う
template<class F> void each(Config& c, F& f) {
    auto& g = c.gfx;
    f("quality", g.quality);
    f("fps", g.fps);
    f("scale", g.scale);
    f("autoScale", g.autoScale);
    f("shadow", g.shadow);
    f("soft", g.soft);
    f("ao", g.ao);
    f("water", g.water);
    f("clouds", g.clouds);
    f("spec", g.spec);
    f("sway", g.sway);
    f("bloom", g.bloom);
    f("weather", g.weather);
    f("msaa", g.msaa);
    f("reflect", g.reflect);
    f("relief", g.relief);
    f("grade", g.grade);
    f("bloomAmt", g.bloomAmt);
    f("saturation", g.saturation);
    f("contrast", g.contrast);
    f("vignette", g.vignette);
    f("brightness", g.brightness);
    f("shadowK", g.shadowK);
    f("ui", c.ui);
    f("calm", c.calm);
    f("sky", c.sky);
    f("amount", c.amount);
    f("border", c.border);
    f("fill", c.fill);
    f("tags", c.tags);
    f("moods", c.moods);
    f("flash", c.flash);
    f("master", c.master);
    f("music", c.music);
    f("sfx", c.sfx);
    f("buzz", c.buzz);
    f("away", c.away);
    f("notify", c.notify);
    f("awaySpeed", c.awaySpeed);
    f("autoMin", c.autoMin);
    f("cine", c.cine);
    f("cineWait", c.cineWait);
    f("cineKind", c.cineKind);
    f("speed", c.speed);
    f("knowAway", c.knowAway);
    f("sameGift", c.sameGift);
    f("perf", c.perf);
    f("favGift", c.favGift);
    f("lastGift", c.lastGift);
}
struct Put {
    std::string o;
    void operator()(const char* n, const int& v) { o += fmt("%s=%d\n", n, v); }
    void operator()(const char* n, const bool& v) { o += fmt("%s=%d\n", n, v ? 1 : 0); }
    void operator()(const char* n, const f32& v) { o += fmt("%s=%.4f\n", n, v); }
    template<class T> void operator()(const char* n, const std::vector<T>& v) {
        o += n;
        o += '=';
        for (size_t i = 0; i < v.size(); i++) o += fmt(i ? ",%lld" : "%lld", (long long)v[i]);
        o += '\n';
    }
};
struct Get {
    std::map<std::string, std::string> m;
    const char* at(const char* n) {
        auto it = m.find(n);
        return it == m.end() ? nullptr : it->second.c_str();
    }
    void operator()(const char* n, int& v) {
        if (const char* s = at(n)) v = std::atoi(s);
    }
    void operator()(const char* n, bool& v) {
        if (const char* s = at(n)) v = std::atoi(s) != 0;
    }
    void operator()(const char* n, f32& v) {
        if (const char* s = at(n)) {
            const f32 q = (f32)std::atof(s);
            if (std::isfinite(q)) v = q;
        }
    }
    template<class T> void operator()(const char* n, std::vector<T>& v) {
        if (const char* s = at(n)) {
            v.clear();
            while (*s && v.size() < 200) {
                char* e = nullptr;
                const long long q = std::strtoll(s, &e, 10);
                if (e == s) break;
                v.push_back((T)q);
                s = *e == ',' ? e + 1 : e;
            }
        }
    }
};
// よく使う力は、並び順ではなく「種類と中身」で覚える。あとから力を足しても、ずれない
std::vector<i64> keysOf(const std::vector<int>& v) {
    std::vector<i64> o;
    const auto& L = sim::powers();
    for (int i : v)
        if (i >= 0 && i < (int)L.size()) o.push_back((i64)L[(size_t)i].kind << 32 | (u32)L[(size_t)i].arg);
    return o;
}
std::vector<int> powersOf(const std::vector<i64>& v) {
    std::vector<int> o;
    const auto& L = sim::powers();
    for (i64 k : v)
        for (size_t i = 0; i < L.size(); i++)
            if (((i64)L[i].kind << 32 | (u32)L[i].arg) == k) {
                o.push_back((int)i);
                break;
            }
    return o;
}
}  // namespace

void Config::load(const std::string& path) {
    std::vector<u8> f;
    if (!readFile(path, f)) return;
    Get g;
    std::string line;
    f.push_back('\n');
    for (u8 c : f) {
        if (c != '\n') {
            line += (char)c;
            continue;
        }
        const size_t e = line.find('=');
        if (e != std::string::npos) g.m[line.substr(0, e)] = line.substr(e + 1);
        line.clear();
    }
    each(*this, g);
    std::vector<i64> k;
    g("favPower", k);
    favPow = powersOf(k);
    k.clear();
    g("lastPower", k);
    lastPow = powersOf(k);
    gfx.quality = clamp(gfx.quality, 0, 2);
    gfx.fps = clamp(gfx.fps, 30, 120);
    gfx.scale = clamp(gfx.scale, .4f, 1.25f);
    ui = clamp(ui, .8f, 1.35f);
    sky = clamp(sky, 0, 2);
    amount = clamp(amount, 0, 2);
    awaySpeed = clamp(awaySpeed, 1, 5);
    autoMin = clamp(autoMin, 1, 30);
    cineWait = clamp(cineWait, 10, 600);
    cineKind = clamp(cineKind, 0, 4);
    speed = clamp(speed, 1, 5);
    for (f32* v : {&master, &music, &sfx, &border, &fill}) *v = sat(*v);
}
bool Config::save(const std::string& path) const {
    Put p;
    each(const_cast<Config&>(*this), p);
    p("favPower", keysOf(favPow));
    p("lastPower", keysOf(lastPow));
    return writeFile(path, p.o.data(), p.o.size());
}

}  // namespace gb::app
