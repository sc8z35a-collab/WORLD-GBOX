// 設定。1 行に 1 つ「名前=値」で書く。知らない名前は読み飛ばすので、版が変わっても残る
#pragma once
#include <string>
#include <vector>

#include "game/render/scene.h"

namespace gb::app {

struct Config {
    render::Settings gfx = render::Settings::preset(1);
    f32 ui = 1;                                                           // 文字と部品の大きさ .85 .. 1.3
    bool calm = false; int sky = 0, amount = 2; f32 border = .8f, fill = .10f; bool tags = true, moods = true, flash = true;   // calm: 点滅とゆれを弱くする / sky: 0 ふつう 1 いつも昼 2 いつも夜景 / tags: 街の名札 / moods: 頭の上の印 / flash: 新しい出来事の知らせ
    f32 master = .8f, music = .55f, sfx = .85f; bool buzz = true;         // 音と手ごたえ
    bool away = true, notify = true; int awaySpeed = 1, autoMin = 5;      // 留守番モード / 自動セーブの間隔 (分)
    bool cine = true; int cineWait = 30, cineKind = 0;                    // 見どころカメラ: 触らないで何秒たったら / 0 おまかせ 1 物語 2 街づくり 3 戦い 4 自然
    int speed = 1; bool knowAway = false, sameGift = false, perf = false;               // knowAway: 電池の設定の案内を見た / sameGift: 神の手で、次に押した相手にも同じ物を授ける / perf: 動きの数字を画面に出す
    std::vector<int> favPow, lastPow; std::vector<i64> favGift, lastGift; // よく使う力と、神の手の中身

    void load(const std::string& path); bool save(const std::string& path) const;
};

}  // namespace gb::app
