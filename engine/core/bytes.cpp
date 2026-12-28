#include "engine/core/bytes.h"

#include <zlib.h>

namespace gb {

std::vector<u8> zpack(const void* data, size_t n, int level) {
    uLongf cap = compressBound((uLong)n);
    std::vector<u8> out(8 + cap);
    u64 n64 = n;
    std::memcpy(out.data(), &n64, 8);
    int r = compress2(out.data() + 8, &cap, (const Bytef*)data, (uLong)n, level);
    GB_CHECK(r == Z_OK, "zlib compress failed %d", r);
    out.resize(8 + cap);
    return out;
}

bool zunpack(const void* data, size_t n, std::vector<u8>& out) {
    if (n < 8) return false;
    u64 n64;
    std::memcpy(&n64, data, 8);
    if (n64 > (1ull << 32) || n64 > (u64)(n - 8) * 1040 + 1024)
        return false;  // 縮め方の決まりで、1,032 倍より大きくはならない。うその大きさで、メモリを取りすぎない
    out.resize((size_t)n64);
    uLongf len = (uLongf)n64;
    int r = uncompress(out.data(), &len, (const Bytef*)data + 8, (uLong)(n - 8));
    return r == Z_OK && len == n64;
}

}  // namespace gb
