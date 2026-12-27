// 情報ページ (Doc) を描く。並びは 1 つの仕組みで、どのページも同じ見た目になる
#pragma once
#include <memory>

#include "game/ui/kit.h"

namespace gb::ui {

struct Hit {                                                              // このフレームで押された物
    enum K : u8 { None, Do, Find, Tip } kind = None; Act act; std::string tip; vec2 at;   // Find: さがす言葉を入れたい / Tip: 長押しの説明
};

class DocView {
public:
    // body に、すべらせられる形で描く。slot: 同じページを 2 か所に出すときの区別
    void draw(Kit& k, const std::shared_ptr<const Doc>& d, Rect body, Hit& out, u32 slot = 0);
    void reset() { panAt_ = {}; reach_ = 1; }
private:
    f32 block(Kit& k, const Block& b, u32 id, vec2 p, f32 w, bool draw, Hit& out);
    f32 chips(Kit& k, const std::vector<Chip>& v, u32 id, vec2 p, f32 w, bool draw, Hit& out, bool tight = false);
    f32 graph(Kit& k, const Block& b, u32 id, vec2 p, f32 w, bool draw); f32 pyramid(Kit& k, const Block& b, vec2 p, f32 w, bool draw);
    f32 tree(Kit& k, const Block& b, u32 id, vec2 p, f32 w, bool draw, Hit& out);
    void press(Hit& o, const Act& a) { if (a.go != Go::None) { o.kind = Hit::Do; o.act = a; } }
    std::shared_ptr<const Doc> last_; f32 lastW_ = 0; std::vector<f32> h_; vec2 panAt_; f32 reach_ = 1; f32 bodyH_ = 0; std::unordered_map<u32, f32> probe_;   // probe_: グラフで指が止まっている所 0..1
};

std::string shortNum(f64 v);                                              // 12,345 / 1.2万

}  // namespace gb::ui
