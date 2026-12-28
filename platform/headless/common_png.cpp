#include "platform/headless/common.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "third_party/stb/stb_image_write.h"

namespace gb::check {

bool writePng(const std::string& path, std::vector<u8>& rgba, u32 w, u32 h) {
    if (rgba.size() != (size_t)w * h * 4) {
        logf("× 写真を書けません: %s (画素 %zu 個。%ux%u なら %zu 個のはず)", path.c_str(), rgba.size() / 4, w, h, (size_t)w * h);
        return false;
    }
    for (size_t i = 3; i < rgba.size(); i += 4) rgba[i] = 255;
    return stbi_write_png(path.c_str(), (int)w, (int)h, 4, rgba.data(), (int)w * 4) != 0;
}

}  // namespace gb::check
