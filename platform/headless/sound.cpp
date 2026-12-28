// 音の検証: 効果音を全部書き出す / 曲を計算だけで鳴らして WAV にする。スピーカーは使わない
//   gbox_sound --clips 出力先
//   gbox_sound --check 曲数            いろいろな時代・種族・季節の曲を書いて、ぶつかる音・高すぎる音・長さを数える (鳴らさない)
//   gbox_sound --song 種類 時代 種族 季節 種 出力.wav [--notes 出力.csv]      種類: 0 題名 1 昼 2 夜 3 雪 4 いくさ 5 災い 6 大きな曲
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "engine/core/jobs.h"
#include "game/audio/clips.h"
#include "game/audio/score.h"

using namespace gb;
using namespace gb::audio;

static bool wav(const std::string& path, const std::vector<i16>& s, int ch) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const u32 n = (u32)s.size() * 2;
    const u32 h[11] = {0x46464952, 36 + n, 0x45564157, 0x20746d66, 16, 1u | (u32)ch << 16, (u32)RATE, (u32)(RATE * ch * 2), (u32)(ch * 2) | 16u << 16,
        0x61746164, n};
    std::fwrite(h, 4, 11, f);
    std::fwrite(s.data(), 2, s.size(), f);
    std::fclose(f);
    return true;
}
// 半音でぶつかったまま長く残る音の割合。0 に近いほど、にごりがない
static f64 clash(const std::vector<Note>& n, f32* at = nullptr) {
    f64 all = 0, bad = 0;
    f64 w0 = 0;
    for (size_t i = 0; i < n.size(); i++) {
        const Note& a = n[i];
        if (a.clip) continue;
        all += a.len * a.vel;
        for (size_t j = i + 1; j < n.size() && n[j].t < a.t + a.len; j++) {
            const Note& b = n[j];
            if (b.clip) continue;
            const f32 d = std::fabs(a.pitch - b.pitch), o = tmin(a.t + tmin(a.len, 1.2f), b.t + tmin(b.len, 1.2f)) - b.t;
            if (o < .28f || (std::fabs(d - 1) > .01f && std::fabs(d - 13) > .01f)) continue;
            const f64 w = o * tmin(a.vel, b.vel);
            bad += w;
            if (w > w0) {
                w0 = w;
                if (at) *at = b.t;
            }
        }
    }
    return bad / tmax(all, 1e-6);
}
static int check(int count) {
    static const char* const M[] = {"題名", "昼", "夜", "雪", "いくさ", "災い", "大きな曲"};
    Rng r(9);
    int bad = 0;
    for (int m = 0; m < (int)Mood::COUNT; m++) {
        f64 sum = 0, top = 0, len = 0, lo = 1e9, hi = 0;
        int low = 0, high = 0, thick = 0, n = m == 0 ? 1 : count;
        Taste w;
        f32 wat = 0;
        for (int k = 0; k < n; k++) {
            Taste t;
            t.mood = (Mood)m;
            t.era = 1 + (int)r.below(12);
            t.race = (int)r.below(8);
            t.season = r.f();
            t.seed = r.next();
            Score s;
            s.write(t);
            f32 at = 0;
            const f64 c = clash(s.notes(), &at);
            sum += c;
            if (c > top) {
                top = c;
                w = t;
                wat = at;
            }
            len += s.length();
            lo = tmin(lo, (f64)s.length());
            hi = tmax(hi, (f64)s.length());
            std::vector<std::pair<f32, int>> ev;
            for (const Note& q : s.notes())
                if (!q.clip) {
                    low += q.pitch < 28;
                    high += q.pitch > 103;
                    ev.push_back({q.t, 1});
                    ev.push_back({q.t + q.len, -1});
                    if (!std::isfinite(q.pitch) || !std::isfinite(q.t) || q.vel <= 0 || q.vel > 1.2f) bad++;
                }
            std::sort(ev.begin(), ev.end());
            int v = 0;
            for (auto& e : ev) {
                v += e.second;
                thick = tmax(thick, v);
            }
        }
        std::printf(
            "%s: %d 曲 ・ 長さ %.0f〜%.0f 秒 (平均 %.0f) ・ にごり 平均 %.2f%% 最大 %.2f%% (時代 %d 種族 %d 季節 %.2f 種 %llu、%.1f 秒) ・ 低すぎ %d 高すぎ %d ・ 重なり最大 %d\n",
            M[m], n, lo, hi, len / n, sum / n * 100, top * 100, w.era, w.race, w.season, (unsigned long long)w.seed, wat, low, high, thick);
    }
    std::printf(bad ? "おかしな音符 %d\n" : "おかしな音符はない\n", bad);
    return bad ? 3 : 0;
}
int main(int argc, char** argv) {
    if (argc > 2 && !std::strcmp(argv[1], "--check")) return check(std::atoi(argv[2]));
    std::string clips, song, notes;
    Taste t;
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--clips") && i + 1 < argc)
            clips = argv[++i];
        else if (!std::strcmp(argv[i], "--notes") && i + 1 < argc)
            notes = argv[++i];
        else if (!std::strcmp(argv[i], "--song") && i + 6 < argc) {
            t.mood = (Mood)std::atoi(argv[i + 1]);
            t.era = std::atoi(argv[i + 2]);
            t.race = std::atoi(argv[i + 3]);
            t.season = (f32)std::atof(argv[i + 4]);
            t.seed = (u64)std::atoll(argv[i + 5]);
            song = argv[i + 6];
            i += 6;
        }
    }
    auto bank = std::make_shared<std::vector<Clip>>((size_t)S::COUNT);
    {
        const f64 t0 = nowSec();
        JobSystem js(3, "bake");
        js.parallelFor((int)S::COUNT, 1, [&](int b, int e, int) {
            for (int i = b; i < e; i++) (*bank)[(size_t)i] = std::move(bakeClips(i, (int)S::COUNT)[(size_t)i]);
        });
        std::printf("音を作る %.2f 秒\n", nowSec() - t0);
    }
    if (!clips.empty())
        for (int k = 0; k < (int)S::COUNT; k++)
            if (!wav(clips + "/" + CLIP_NAME[k] + ".wav", (*bank)[(size_t)k].s, 1)) return 1;
    if (song.empty()) return 0;
    Mixer m;
    m.bank(bank);
    Score s;
    const f64 t0 = nowSec();
    s.write(t);
    const f64 t1 = nowSec();
    s.start(m.clock() + 2400);
    std::vector<i16> o;
    std::vector<f32> buf(480 * 2);
    f64 e = 0, worst = 0, sum = 0;
    f32 pk = 0;
    int over = 0, vmax = 0;
    while (!s.over(m.clock())) {
        s.feed(m, .6f, 1);
        const f64 a = nowSec();
        m.render(buf.data(), 480);
        const f64 d = nowSec() - a;
        worst = tmax(worst, d);
        sum += d;
        vmax = tmax(vmax, m.voices());
        for (f32 v : buf) {
            if (!std::isfinite(v)) {
                std::printf("数でない値が出た\n");
                return 2;
            }
            e += (f64)v * v;
            pk = tmax(pk, std::fabs(v));
            if (std::fabs(v) > .96f) over++;
            o.push_back((i16)std::lrint(clamp(v, -1.f, 1.f) * 32767));
        }
    }
    std::printf(
        "曲「%s」 %.1f 秒 ・ 音符 %zu ・ 書く %.2f ミリ秒 ・ 平均の大きさ %.1f dB ・ 最大 %.2f ・ 割れ止めに当たった %d ・ 同時 %d ・ 計算 1 コアの %.2f%% (10 ミリ秒ぶんで最大 %.2f ミリ秒)\n",
        s.name(), (f64)o.size() / 2 / RATE, s.notes().size(), (t1 - t0) * 1000, 10 * std::log10(e / (f64)o.size() + 1e-12), pk, over, vmax,
        sum / ((f64)o.size() / 2 / RATE) * 100, worst * 1000);
    if (!notes.empty())
        if (FILE* f = std::fopen(notes.c_str(), "w")) {
            std::fprintf(f, "t,len,what,clip,layer,pitch,vel,pan\n");
            for (const Note& n : s.notes())
                std::fprintf(f, "%.3f,%.3f,%d,%d,%d,%.2f,%.3f,%.2f\n", n.t, n.len, n.what, n.clip, n.layer, n.pitch, n.vel, n.pan);
            std::fclose(f);
        }
    return wav(song, o, 2) ? 0 : 1;
}
