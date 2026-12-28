// アプリの側の検証用プログラム
//   gbox_play --host --dir=置き場                計算の流れだけ: 作る → 進める → 急に落ちる → 続きを開く → 同じ世界か (hosttest.cpp)
//   gbox_play --app --do="台本" --dir=置き場     アプリ全体を、台本の指の動きで動かして写す (apptest.cpp)
#include "game/sim/data.h"
#include "platform/headless/play.h"

int main(int argc, char** argv) {
    using namespace gb;
    const check::Args a(argc, argv);
    if (!sim::loadData(check::dataFile)) {
        logf("assets/data を読めません (環境変数 GBOX_DATA)");
        return 1;
    }
    if (a.has("host")) return check::hostTest(a);
    if (a.has("app")) return check::appTest(a);
    logf("使い方: gbox_play --host か --app --do=\"台本\"。ふだんは tools/gbox app から使います");
    return 2;
}
