// 画面で使う字の形を、前もって全部作っておく道具。tools/gbox font から呼ばれる
//   gbox_font 書体.ttf 使う字.txt 出力.gbf
#include <algorithm>
#include <cstdio>
#include <thread>

#include "game/render/ui_draw.h"
#include "platform/headless/common.h"

int main(int argc, char** argv) {
    using namespace gb;
    if (argc != 4) {
        std::printf("使い方: gbox_font 書体.ttf 使う字.txt 出力.gbf\n");
        return 2;
    }
    const std::vector<u8> ttf = check::readAll(argv[1]), raw = check::readAll(argv[2]);
    const std::string text(raw.begin(), raw.end());
    std::vector<u32> cps;
    for (const char* p = text.c_str(); *p;) cps.push_back(render::nextCp(p));
    std::sort(cps.begin(), cps.end());
    cps.erase(std::unique(cps.begin(), cps.end()), cps.end());
    render::Font font;
    if (cps.empty() || !font.load(ttf.data(), ttf.size())) {
        std::printf("× 書体か、使う字の一覧を読めません\n");
        return 1;
    }
    JobSystem jobs((int)std::clamp(std::thread::hardware_concurrency(), 1u, 6u) - 1, "font");
    const std::vector<u8> out = font.bake(cps, jobs);
    if (out.empty()) {
        std::printf(
            "× %zu 字は、文字の置き場 (%dx%d) に入りません。ui_draw.h の H を増やしてください\n", cps.size(), render::Font::W, render::Font::H);
        return 1;
    }
    std::ofstream f(argv[3], std::ios::binary);
    f.write((const char*)out.data(), (long)out.size());
    std::printf("%zu 字\n", cps.size());
    return f.good() ? 0 : 1;
}
