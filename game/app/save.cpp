#include "game/app/save.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "engine/core/bytes.h"

namespace gb::app {
namespace {
constexpr u32 MAGIC = 0x53584247, FORMAT = 1;  // "GBXS"
u64 sum64(const u8* p, size_t n) {             // こわれていないかを見るための合計
    u64 h = 0x9e3779b97f4a7c15ull ^ n;
    size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        u64 v;
        std::memcpy(&v, p + i, 8);
        h = (h ^ v) * 0xff51afd7ed558ccdull;
        h ^= h >> 32;
    }
    for (; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull;
    return h ^ h >> 29;
}
struct Head {
    u32 magic = MAGIC, format = FORMAT, head = 0, flags = 0;
    u64 raw = 0, zn = 0, sum = 0, headSum = 0;
};
bool parse(const std::vector<u8>& b, SaveInfo& s) {
    ByteReader r(b);
    s.name = r.str();
    s.big = r.str();
    s.kind = (SlotKind)r.pod<u8>();
    r.pod(s.slot);
    r.pod(s.tick);
    r.pod(s.when);
    r.pod(s.pop);
    r.pod(s.cities);
    r.pod(s.nations);
    r.pod(s.level);
    r.pod(s.size);
    r.pod(s.col);
    r.pod(s.played);
    std::vector<u8> z, t;
    r.vec(z);
    if (!r.ok || !zunpack(z.data(), z.size(), t) || t.size() != (size_t)THUMB * THUMB * 4) return false;
    s.thumb.resize((size_t)THUMB * THUMB);
    std::memcpy(s.thumb.data(), t.data(), t.size());
    return true;
}
struct File {
    int fd = -1;
    ~File() {
        if (fd >= 0) ::close(fd);
    }
};
bool readAt(int fd, void* p, size_t n) {
    u8* q = (u8*)p;
    while (n) {
        const ssize_t k = ::read(fd, q, tmin<size_t>(n, 1u << 24));
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return false;
        q += k;
        n -= (size_t)k;
    }
    return true;
}
bool headOf(int fd, Head& h, std::vector<u8>& hb) {
    if (!readAt(fd, &h, sizeof h) || h.magic != MAGIC || h.format > FORMAT || h.head > (1u << 20)) return false;
    hb.resize(h.head);
    return readAt(fd, hb.data(), h.head) && sum64(hb.data(), hb.size()) == h.headSum;
}
}  // namespace

bool writeFile(const std::string& path, const void* p, size_t n) {
    const std::string tmp = path + ".tmp";
    {
        File f;
        f.fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (f.fd < 0) return false;
        const u8* q = (const u8*)p;
        while (n) {
            const ssize_t k = ::write(f.fd, q, tmin<size_t>(n, 1u << 24));
            if (k < 0 && errno == EINTR) continue;
            if (k <= 0) {
                ::unlink(tmp.c_str());
                return false;
            }
            q += k;
            n -= (size_t)k;
        }
        if (::fsync(f.fd) != 0) {
            ::unlink(tmp.c_str());
            return false;
        }
    }
    return ::rename(tmp.c_str(), path.c_str()) == 0;
}
bool readFile(const std::string& path, std::vector<u8>& out) {
    File f;
    f.fd = ::open(path.c_str(), O_RDONLY);
    if (f.fd < 0) return false;
    struct stat st {};
    if (::fstat(f.fd, &st) != 0 || st.st_size < 0) return false;
    out.resize((size_t)st.st_size);
    return readAt(f.fd, out.data(), out.size());
}
std::string slotPath(const std::string& dir, SlotKind k, int slot) {
    switch (k) {
        case SK_AUTO: return fmt("%s/auto_%d.gbs", dir.c_str(), slot);
        case SK_AWAY: return dir + "/away.gbs";
        case SK_CHARM: return dir + "/charm.gbs";
        default: return fmt("%s/slot_%02d.gbs", dir.c_str(), slot);
    }
}
bool writeSave(const SaveInfo& s, const std::vector<u8>& raw, std::string& err) {
    ByteWriter h;
    h.str(s.name);
    h.str(s.big);
    h.pod((u8)s.kind);
    h.pod(s.slot);
    h.pod(s.tick);
    h.pod(s.when);
    h.pod(s.pop);
    h.pod(s.cities);
    h.pod(s.nations);
    h.pod(s.level);
    h.pod(s.size);
    h.pod(s.col);
    h.pod(s.played);
    std::vector<u32> t = s.thumb;
    t.resize((size_t)THUMB * THUMB);
    h.vec(zpack(t.data(), t.size() * 4, 6));
    const auto z = zpack(raw.data(), raw.size(), 1);
    Head hd;
    hd.head = (u32)h.buf.size();
    hd.raw = raw.size();
    hd.zn = z.size();
    hd.sum = sum64(z.data(), z.size());
    hd.headSum = sum64(h.buf.data(), h.buf.size());
    std::vector<u8> all;
    all.reserve(sizeof hd + h.buf.size() + z.size());
    auto add = [&](const void* p, size_t n) {
        const u8* q = (const u8*)p;
        all.insert(all.end(), q, q + n);
    };
    add(&hd, sizeof hd);
    add(h.buf.data(), h.buf.size());
    add(z.data(), z.size());
    if (!writeFile(s.path, all.data(), all.size())) {
        err = std::string("書きこめませんでした: ") + std::strerror(errno);
        return false;
    }
    return true;
}
bool readInfo(const std::string& path, SaveInfo& s) {
    s = {};
    s.path = path;
    File f;
    f.fd = ::open(path.c_str(), O_RDONLY);
    if (f.fd < 0) return false;
    Head h;
    std::vector<u8> hb;
    if (!headOf(f.fd, h, hb) || !parse(hb, s)) return false;
    struct stat st {};
    s.ok = ::fstat(f.fd, &st) == 0 && (u64)st.st_size == sizeof h + h.head + h.zn;
    return s.ok;
}
bool readSave(const std::string& path, SaveInfo& s, std::vector<u8>& raw, std::string& err) {
    s = {};
    s.path = path;
    File f;
    f.fd = ::open(path.c_str(), O_RDONLY);
    if (f.fd < 0) {
        err = "セーブが見つかりません";
        return false;
    }
    Head h;
    std::vector<u8> hb;
    if (!headOf(f.fd, h, hb) || !parse(hb, s)) {
        err = "このセーブは、こわれているか、新しい版の物です";
        return false;
    }
    struct stat st {};
    if (::fstat(f.fd, &st) != 0 || (u64)st.st_size != sizeof h + h.head + h.zn || h.raw > (1ull << 31)) {
        err = "このセーブは、途中で切れています";
        return false;
    }
    std::vector<u8> z((size_t)h.zn);
    if (!readAt(f.fd, z.data(), z.size()) || sum64(z.data(), z.size()) != h.sum || !zunpack(z.data(), z.size(), raw) || raw.size() != h.raw) {
        err = "このセーブは、こわれています";
        return false;
    }
    s.ok = true;
    return true;
}
std::vector<SaveInfo> listSaves(const std::string& dir) {
    std::vector<SaveInfo> v;
    auto add = [&](SlotKind k, int i) {
        SaveInfo s;
        readInfo(slotPath(dir, k, i), s);
        s.kind = k;
        s.slot = i;
        v.push_back(std::move(s));
    };
    for (int i = 1; i <= MANUAL; i++) add(SK_MANUAL, i);
    for (int i = 1; i <= AUTOS; i++) add(SK_AUTO, i);
    add(SK_AWAY, 0);
    add(SK_CHARM, 0);
    return v;
}
}  // namespace gb::app
