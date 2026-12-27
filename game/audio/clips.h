// 効果音と環境音。全部を計算で作る (録音は 1 つも使わない)。起動のとき裏で 1 秒ほどで作り終える
#pragma once
#include "engine/audio/mixer.h"

namespace gb::audio {

enum class S : u16 {
    // 画面の部品
    Tap, Open, Close, Pick, Deny, Dab, Notice, Big, Save, Tick,
    // 出来事
    Hit1, Hit2, Hit3, Clang1, Clang2, Gun1, Gun2, Cannon, Boom1, Boom2, BigBoom, Thunder1, Thunder2, Whoosh, Spark, Splash1, Splash2, Heal, Magic, Curse, Level, Knock1, Knock2, Crumble1, Crumble2,
    Chop1, Chop2, Mine1, Mine2, Coin, Heart, Snow, Beam, Ring, Birth, Death, Cheer, Harvest, Rocket, Warp, Firework1, Firework2, Dust,
    // 生き物の声
    Bird1, Bird2, Bird3, Bird4, Bird5, Crow, Owl, Gull, Frog, Dog, Wolf, Sheep, Cow, Hen, Horse, Elephant, Roar, Whale, Pig, Monkey, Bee, Cat, Ghost, Slime, Squeak, Stomp,
    // 街の音
    Anvil, Whistle, Bell, Horn, Chime,
    // 太鼓
    FrameLow, FrameHigh, Taiko, Shaker, Wood, Clap, Kick, Rim, Hat, Swell,
    // 長い音 (つなぎ目がない)
    LWind, LLeaves, LSea, LRiver, LRain, LStorm, LNight, LFire, LLava, LTown, LMachine, LTraffic, LFuture, LSpace, COUNT
};
extern const char* const CLIP_NAME[(int)S::COUNT];

std::vector<Clip> bakeClips(int from = 0, int step = 1);                  // from から step おきに作る。ほかは空のまま (手分けして作るとき)

}  // namespace gb::audio
