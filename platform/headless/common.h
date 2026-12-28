// 検証用プログラムが共通で使う部品: 引数・データの読みこみ・素材の読みこみ・写真
#pragma once
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdlib>
#include <fstream>
#include <map>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "engine/core/base.h"

namespace gb::check {

// --名前=値 の形の引数。値がなければ "1"
struct Args {
    std::map<std::string, std::string> all;

    Args(int argc, char** argv) {
        for (int i = 1; i < argc; i++) {
            const std::string s = argv[i];
            if (s.rfind("--", 0) != 0) continue;
            const size_t eq = s.find('=');
            all[s.substr(2, eq == std::string::npos ? eq : eq - 2)] = eq == std::string::npos ? "1" : s.substr(eq + 1);
        }
    }
    bool has(const char* name) const { return all.count(name) > 0; }
    std::string text(const char* name, const std::string& otherwise = "") const {
        auto it = all.find(name);
        return it == all.end() ? otherwise : it->second;
    }
    f64 num(const char* name, f64 otherwise) const { return has(name) ? std::atof(text(name).c_str()) : otherwise; }
    void size(u32& w, u32& h) const {  // --size=幅x高さ
        if (has("size")) std::sscanf(text("size").c_str(), "%ux%u", &w, &h);
    }
};

inline std::string folder(const char* env, const char* otherwise) {
    const char* d = std::getenv(env);
    return d ? d : otherwise;
}

// assets/data の一覧ファイル (特性・ルールなど)。場所は環境変数 GBOX_DATA
inline std::string dataFile(const char* name) {
    std::ifstream f(folder("GBOX_DATA", "assets/data") + "/" + name, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

// 絵や文字の形。大きいので、読まずにメモリへ映す。場所は環境変数 GBOX_ASSETS
inline std::span<const u8> assetFile(const char* name) {
    static std::map<std::string, std::span<const u8>> known;
    const std::string path = folder("GBOX_ASSETS", "build/assets/raw") + "/" + name;
    if (auto it = known.find(path); it != known.end()) return it->second;
    const int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) return {};
    struct stat st {};
    ::fstat(fd, &st);
    void* m = ::mmap(nullptr, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    ::close(fd);
    if (m == MAP_FAILED) return {};
    return known[path] = {(const u8*)m, (size_t)st.st_size};
}

inline std::vector<u8> readAll(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// 画素を PNG に書く。大きさが合わない (= まだ描けていない) ときは書かない。common_png.cpp
bool writePng(const std::string& path, std::vector<u8>& rgba, u32 w, u32 h);

}  // namespace gb::check
