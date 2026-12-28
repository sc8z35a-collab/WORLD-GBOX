// 直列化 (リトルエンディアン前提) と zlib 圧縮
#pragma once
#include "engine/core/base.h"

namespace gb {

class ByteWriter {
public:
    std::vector<u8> buf;
    template<class T> void pod(const T& v) {
        static_assert(std::is_trivially_copyable_v<T>);
        size_t n = buf.size();
        buf.resize(n + sizeof(T));
        std::memcpy(buf.data() + n, &v, sizeof(T));
    }
    void raw(const void* p, size_t n) {
        if (!n) return;
        size_t o = buf.size();
        buf.resize(o + n);
        std::memcpy(buf.data() + o, p, n);
    }
    void str(const std::string& s) {
        pod((u32)s.size());
        raw(s.data(), s.size());
    }
    template<class T> void vec(const std::vector<T>& v) {
        static_assert(std::is_trivially_copyable_v<T>);
        pod((u64)v.size());
        raw(v.data(), v.size() * sizeof(T));
    }
};

class ByteReader {
public:
    const u8* p;
    const u8* end;
    bool ok = true;
    ByteReader(const u8* d, size_t n) : p(d), end(d + n) {}
    explicit ByteReader(const std::vector<u8>& v) : ByteReader(v.data(), v.size()) {}
    size_t left() const { return (size_t)(end - p); }
    template<class T> T pod() {
        T v{};
        if (left() < sizeof(T)) {
            ok = false;
            return v;
        }
        std::memcpy(&v, p, sizeof(T));
        p += sizeof(T);
        return v;
    }
    template<class T> void pod(T& v) { v = pod<T>(); }
    bool raw(void* d, size_t n) {
        if (left() < n) {
            ok = false;
            return false;
        }
        if (n) std::memcpy(d, p, n);
        p += n;
        return true;
    }
    std::string str() {
        u32 n = pod<u32>();
        if (!ok || left() < n) {
            ok = false;
            return {};
        }
        std::string s((const char*)p, n);
        p += n;
        return s;
    }
    template<class T> void vec(std::vector<T>& v) {
        u64 n = pod<u64>();
        if (!ok || n > left() / sizeof(T)) {
            ok = false;
            v.clear();
            return;
        }
        v.resize((size_t)n);
        raw(v.data(), (size_t)n * sizeof(T));
    }
};

std::vector<u8> zpack(const void* data, size_t n, int level = 3);  // 先頭 8 バイトに元サイズ
bool zunpack(const void* data, size_t n, std::vector<u8>& out);

}  // namespace gb
