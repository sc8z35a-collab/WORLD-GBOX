#include "game/render/renderer.h"

#include "engine/core/bytes.h"

namespace gb::render {
using namespace gfx;

namespace {
constexpr u32 F_HD = 1, F_SHADOW = 2, F_SOFT = 4, F_AO = 8, F_WATER = 16, F_CLOUD = 32, F_SPEC = 64, F_SWAY = 128, F_BLOOM = 256, F_WEATHER = 512,
              F_A2C = 1024, F_REFLECT = 2048, F_GRADE = 4096, F_RELIEF = 8192;
constexpr VkFormat HDR = VK_FORMAT_B10G11R11_UFLOAT_PACK32;
constexpr u32 BINDINGS = 27;

struct FrameUbo {
    vec4 view, res, map, sun, sunCol, amb, ambG, shRect, shInfo, time, wind, lod, weather, leaf, grade, tint, brush, brushCol, shock[4], swap, misc;
    u32 cfg[4];
};
struct Push {
    vec4 p0, p1;
    u32 p2[4];
};

VkFormat texFormat(u32 fmt, bool srgb) {
    switch (fmt) {
        case 0: return srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
        case 2: return srgb ? VK_FORMAT_ASTC_4x4_SRGB_BLOCK : VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
        case 3: return srgb ? VK_FORMAT_ASTC_5x5_SRGB_BLOCK : VK_FORMAT_ASTC_5x5_UNORM_BLOCK;
        case 4: return srgb ? VK_FORMAT_ASTC_6x6_SRGB_BLOCK : VK_FORMAT_ASTC_6x6_UNORM_BLOCK;
        default: return srgb ? VK_FORMAT_ASTC_8x8_SRGB_BLOCK : VK_FORMAT_ASTC_8x8_UNORM_BLOCK;
    }
}
int ilog2(u32 v) { return 31 - std::countl_zero(tmax(v, 1u)); }
}  // namespace

// ------------------------------------------------------------ 起動と終了
bool Renderer::init(bool headless, bool validation, const SurfaceFn& surf, const AssetFn& assets, const std::vector<u8>& cache, std::string& err) {
    headless_ = headless;
    assets_ = assets;
    if (!cache.empty()) dev_.loadCache(cache);
    if (!dev_.init(headless, validation, surf, err)) return false;
    dev_.onSlow = [this](int sec) {
        logf("GPU の 1 枚が %d 秒たっても終わりません (%ux%u・物体 %d・地形 %d・画面の部品 %d)", sec, rw_, rh_, stats.sprites, stats.chunks,
            stats.prims);
    };

    VkDescriptorSetLayoutBinding b[BINDINGS]{};
    for (u32 i = 0; i < BINDINGS; i++) {
        b[i].binding = i;
        b[i].descriptorCount = 1;
        b[i].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        b[i].descriptorType = i == 0
            ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER
            : (i <= 4 ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : (i >= 22 && i <= 24 ? VK_DESCRIPTOR_TYPE_SAMPLER : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE));
    }
    VkDescriptorSetLayoutCreateInfo li{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, BINDINGS, b};
    VKC(vkCreateDescriptorSetLayout(dev_.dev, &li, nullptr, &setL0_));
    VkDescriptorSetLayoutBinding s1[2]{};
    for (u32 i = 0; i < 2; i++) {
        s1[i].binding = i;
        s1[i].descriptorCount = 1;
        s1[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        s1[i].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    }
    li.bindingCount = 2;
    li.pBindings = s1;
    VKC(vkCreateDescriptorSetLayout(dev_.dev, &li, nullptr, &setL1_));
    pl_ = dev_.createLayout({setL0_, setL1_}, sizeof(Push));
    for (auto& p : pool_) {
        VkDescriptorPoolSize ps[4] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 4}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 16},
            {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 220}, {VK_DESCRIPTOR_TYPE_SAMPLER, 12}};
        VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 72, 4, ps};
        VKC(vkCreateDescriptorPool(dev_.dev, &pi, nullptr, &p));
    }
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.maxLod = VK_LOD_CLAMP_NONE;
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    VKC(vkCreateSampler(dev_.dev, &si, nullptr, &sNear_));
    si.magFilter = si.minFilter = VK_FILTER_LINEAR;
    si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    VKC(vkCreateSampler(dev_.dev, &si, nullptr, &sLin_));
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    VKC(vkCreateSampler(dev_.dev, &si, nullptr, &sRep_));
    createStatic();

    auto f = assets_("font.ttf");
    if (f.empty() || !font.load(f.data(), f.size())) {
        err = "フォントを読めません";
        return false;
    }
    uploadIcons();
    wantHd_ = false;
    next_ = openPack(false);
    if (!next_) {
        err = "テクスチャパックを読めません";
        return false;
    }
    return true;
}

void Renderer::createStatic() {
    const VkImageUsageFlags U = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    dummy_ = dev_.createImage({.w = 1, .h = 1, .fmt = VK_FORMAT_R8G8B8A8_UNORM, .usage = U});
    dummyArr_ = dev_.createImage({.w = 1, .h = 1, .fmt = VK_FORMAT_R8G8B8A8_UNORM, .usage = U, .array = true});
    dummyU_ = dev_.createImage({.w = 1, .h = 1, .fmt = VK_FORMAT_R16_UINT, .usage = U});
    noise_ = dev_.createImage({.w = 256, .h = 256, .fmt = VK_FORMAT_R8G8B8A8_UNORM, .usage = U, .mips = 5});
    fontImg_ = dev_.createImage({.w = Font::SIZE, .h = Font::SIZE, .fmt = VK_FORMAT_R8_UNORM, .usage = U});
    picImg_ = dev_.createImage({.w = PICS, .h = PICS, .fmt = VK_FORMAT_R8G8B8A8_UNORM, .usage = U});
    // ノイズ: R=白色, G=滑らか(周期16), B=fbm(周期4), A=セル状
    std::vector<u32> px(256 * 256);
    for (int y = 0; y < 256; y++)
        for (int x = 0; x < 256; x++) {
            f32 r = h01(hash2(x, y, 77)), g = vnoiseTile((f32)x / 6.4f, (f32)y / 6.4f, 40, 40, 5),
                b = fbmTile((f32)x / 64.f, (f32)y / 64.f, 4, 4, 9, 6), a = sat(worleyTile((f32)x / 16.f, (f32)y / 16.f, 16, 16, 3).d1);
            b = sat((b - .5f) * 1.7f + .5f);
            auto q = [](f32 v) { return (u32)(sat(v) * 255.f + .5f); };
            px[(size_t)(y * 256 + x)] = q(r) | q(g) << 8 | q(b) << 16 | q(a) << 24;
        }
    std::vector<std::vector<u32>> mp{px};
    for (int m = 1, w = 128; m < 5; m++, w /= 2) {
        auto& s = mp.back();
        std::vector<u32> d((size_t)(w * w));
        for (int y = 0; y < w; y++)
            for (int x = 0; x < w; x++) {
                u32 o = 0;
                for (int c = 0; c < 4; c++) {
                    u32 v = 0;
                    for (int k = 0; k < 4; k++) v += (s[(size_t)((y * 2 + (k >> 1)) * w * 2 + x * 2 + (k & 1))] >> (c * 8)) & 255;
                    o |= (v / 4) << (c * 8);
                }
                d[(size_t)(y * w + x)] = o;
            }
        mp.push_back(d);
    }
    size_t tot = 0;
    for (auto& m : mp) tot += m.size() * 4;
    Buffer st = dev_.createBuffer(tot + 64, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true);
    size_t o = 0;
    for (auto& m : mp) {
        std::memcpy(st.map + o, m.data(), m.size() * 4);
        o += m.size() * 4;
    }
    std::memset(st.map + tot, 0, 64);
    dev_.immediate([&](VkCommandBuffer c) {
        for (Image* i : {&dummy_, &dummyArr_, &dummyU_, &noise_, &fontImg_, &picImg_}) transition(c, *i, Use::CopyDst, true);
        VkClearColorValue cl{};
        VkImageSubresourceRange rg{VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS};
        for (Image* i : {&dummy_, &dummyArr_, &dummyU_, &fontImg_, &picImg_})
            vkCmdClearColorImage(c, i->h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cl, 1, &rg);
        size_t q = 0;
        for (u32 m = 0; m < 5; m++) {
            u32 w = 256u >> m;
            VkBufferImageCopy bc{q, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, m, 0, 1}, {0, 0, 0}, {w, w, 1}};
            vkCmdCopyBufferToImage(c, st.h, noise_.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
            q += (size_t)w * w * 4;
        }
        for (Image* i : {&dummy_, &dummyArr_, &dummyU_, &noise_, &fontImg_, &picImg_}) transition(c, *i, Use::Sample);
    });
    dev_.destroyNow(st);
    slotCount_ = 460;
    statBuf_ = dev_.createBuffer((u64)slotCount_ * STATIC_CAP * sizeof(Inst), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true);
    slotOwner_.assign((size_t)slotCount_, -1);
    freeSlots_.clear();
    for (int i = slotCount_ - 1; i >= 0; i--) freeSlots_.push_back(i);
}

void Renderer::shutdown() {
    if (!dev_.dev) return;
    dev_.waitIdle();
    for (auto* p : {&next_, &pack_}) freePack(*p);
    for (int i = 0; i < FRAMES; i++) {
        for (auto& t : dev_.cur().trash) t();
        dev_.cur().trash.clear();
        dev_.nextFrame();
    }
    destroyTargets();
    destroyPipelines();
    swap_.destroy(dev_);
    for (Image* i : {&tile_, &aux_, &color_, &owner_, &zmax_, &noise_, &dummy_, &dummyArr_, &dummyU_, &iconImg_, &fontImg_, &picImg_, &off_})
        dev_.destroyNow(*i);
    dev_.destroyNow(statBuf_);
    dev_.destroyNow(crumbs_);
    for (auto p : pool_) vkDestroyDescriptorPool(dev_.dev, p, nullptr);
    for (auto s : {sNear_, sLin_, sRep_}) vkDestroySampler(dev_.dev, s, nullptr);
    vkDestroyPipelineLayout(dev_.dev, pl_, nullptr);
    vkDestroyDescriptorSetLayout(dev_.dev, setL0_, nullptr);
    vkDestroyDescriptorSetLayout(dev_.dev, setL1_, nullptr);
    dev_.shutdown();
}

// ------------------------------------------------------------ テクスチャパック
std::unique_ptr<Renderer::Pack> Renderer::openPack(bool hd) {
    auto d = assets_(hd ? "atlas_hd.gbp" : "atlas.gbp");
    if (d.size() < sizeof(art::AtlasHeader)) return nullptr;
    auto p = std::make_unique<Pack>();
    p->data = d;
    ByteReader r(d.data(), d.size());
    p->h = r.pod<art::AtlasHeader>();
    if (p->h.magic != 0x41584247 || p->h.version != 2 || p->h.sprites != (u32)art::SPRITE_COUNT) {
        logf("atlas mismatch: sprites %u / %d", p->h.sprites, art::SPRITE_COUNT);
        return nullptr;
    }
    if (p->h.format == 1 && !dev_.caps.astc) {
        logf("ASTC not supported");
        return nullptr;
    }
    p->defs.resize(p->h.sprites);
    r.raw(p->defs.data(), p->defs.size() * sizeof(art::SpriteDef));
    u32 n = r.pod<u32>();
    r.pod<u32>();
    p->blobs.resize(n);
    for (auto& b : p->blobs) {
        b.kind = r.pod<u32>();
        b.layer = r.pod<u32>();
        b.mip = r.pod<u32>();
        b.w = r.pod<u32>();
        b.h = r.pod<u32>();
        b.fmt = r.pod<u32>();
        b.off = r.pod<u64>();
        b.zn = r.pod<u64>();
        b.raw = r.pod<u64>();
    }
    if (!r.ok) return nullptr;
    const VkImageUsageFlags U = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    for (auto& b : p->blobs)
        if (b.mip == 0 && b.layer == 0) {
            VkFormat f = b.kind == 2 ? VK_FORMAT_R8_UINT : (b.kind == 3 ? VK_FORMAT_R8_UNORM : texFormat(b.fmt, b.kind == 0 || b.kind == 4));
            u32 layers = b.kind < 3 ? p->h.layers : (b.kind == 3 ? 1 : (u32)art::GROUNDS),
                mips = b.kind < 3 ? p->h.mips : (b.kind == 3 ? 1 : p->h.groundMips);
            p->img[b.kind] = dev_.createImage({.w = b.w, .h = b.h, .fmt = f, .usage = U, .layers = layers, .mips = mips, .array = b.kind != 3});
        }
    // GPU 用の絵の表
    p->sprBuf = dev_.createBuffer(p->defs.size() * 32, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true);
    u32* o = (u32*)p->sprBuf.map;
    for (auto& s : p->defs) {
        *o++ = s.layer | (u32)s.ppt << 16;
        *o++ = s.x | (u32)s.y << 16;
        *o++ = s.w | (u32)s.h << 16;
        *o++ = (u32)(u16)s.ox | (u32)(u16)s.oy << 16;
        *o++ = s.hx | (u32)s.hy << 16;
        *o++ = s.hw | (u32)s.hh << 16;
        *o++ = (u32)(u16)s.hox | (u32)(u16)s.hoy << 16;
        *o++ = half2(s.maxZ, s.depthY);
    }
    Pack* pp = p.get();
    int nt = clamp((int)std::thread::hardware_concurrency() / 2, 2, 4);
    for (int t = 0; t < nt; t++)
        p->workers.emplace_back([pp] {
            while (!pp->stop) {
                if (pp->inFlight.load() > 10) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    continue;
                }
                int i = pp->nextBlob.fetch_add(1);
                if (i >= (int)pp->blobs.size()) break;
                pp->inFlight++;
                std::vector<u8> v;
                const Blob& b = pp->blobs[(size_t)i];
                if (b.off + b.zn > pp->data.size() || !zunpack(pp->data.data() + b.off, b.zn, v) || v.size() != b.raw) {
                    logf("atlas blob %d broken", i);
                    v.assign(b.raw, 0);
                }
                std::lock_guard lk(pp->m);
                pp->readyQ.emplace_back(i, std::move(v));
            }
        });
    return p;
}
void Renderer::freePack(std::unique_ptr<Pack>& p) {
    if (!p) return;
    p->stop = true;
    for (auto& t : p->workers) t.join();
    for (auto& i : p->img) dev_.destroyLater(i);
    dev_.destroyLater(p->sprBuf);
    p.reset();
}
f32 Renderer::loadProgress() const { return next_ ? (f32)next_->done / (f32)tmax<size_t>(1, next_->blobs.size()) : 1.f; }

void Renderer::stepLoad(VkCommandBuffer cmd) {
    if (!next_) return;
    Pack& p = *next_;
    if (p.done == 0)
        for (auto& i : p.img)
            if (i && i.layout == VK_IMAGE_LAYOUT_UNDEFINED) transition(cmd, i, Use::CopyDst, true);
    u64 budget = 26u << 20;
    for (;;) {
        std::pair<int, std::vector<u8>> it;
        {
            std::lock_guard lk(p.m);
            if (p.readyQ.empty() || (p.readyQ.back().second.size() > budget && budget < (26u << 20))) break;
            it = std::move(p.readyQ.back());
            p.readyQ.pop_back();
        }
        RingAlloc a = dev_.ring(it.second.size(), 16);
        if (!a.p) {
            std::lock_guard lk(p.m);
            p.readyQ.push_back(std::move(it));
            break;
        }
        std::memcpy(a.p, it.second.data(), it.second.size());
        const Blob& b = p.blobs[(size_t)it.first];
        VkBufferImageCopy bc{a.off, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, b.mip, b.layer, 1}, {0, 0, 0}, {b.w, b.h, 1}};
        vkCmdCopyBufferToImage(cmd, dev_.cur().ring.h, p.img[b.kind].h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
        p.inFlight--;
        p.done++;
        budget -= tmin<u64>(budget, it.second.size());
        if (!budget) break;
    }
    if (p.done == (int)p.blobs.size()) {
        for (auto& i : p.img)
            if (i) transition(cmd, i, Use::Sample);
        freePack(pack_);
        for (auto& t : p.workers) t.join();
        p.workers.clear();
        pack_ = std::move(next_);
        pipesDirty_ = true;
        logf("texture pack ready: %s, %u layers", pack_->h.hd ? "ultra" : "standard", pack_->h.layers);
        if ((pack_->h.hd != 0) != wantHd_) next_ = openPack(wantHd_);
    }
}

void Renderer::pumpLoading() {
    Frame& f = dev_.beginFrame();
    stepLoad(f.cmd);
    dev_.submit(VK_NULL_HANDLE, VK_NULL_HANDLE);
    dev_.nextFrame();
    if (next_) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

void Renderer::uploadIcons() {
    auto d = assets_("icons.gbi");
    if (d.empty()) return;
    ByteReader r(d.data(), d.size());
    if (r.pod<u32>() != 0x49584247u) return;
    u32 n = r.pod<u32>(), layers = r.pod<u32>(), S = r.pod<u32>(), sz = r.pod<u32>(), mips = r.pod<u32>();
    r.pod<u32>();
    r.pod<u32>();
    u32 cols = S / sz;
    for (u32 i = 0; i < n; i++) {
        iconNames_.push_back(r.str());
        u32 k = i % (cols * cols);
        f32 u = (f32)(k % cols * sz) / (f32)S, v = (f32)(k / cols * sz) / (f32)S, e = (f32)sz / (f32)S;
        iconInfo_.push_back({(int)(i / (cols * cols)), u, v, u + e, v + e});
    }
    iconImg_ = dev_.createImage({.w = S, .h = S, .fmt = VK_FORMAT_R8G8B8A8_SRGB, .layers = layers, .mips = mips, .array = true});
    for (u32 l = 0; l < layers; l++) {
        Buffer st = dev_.createBuffer((u64)S * S * 6, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true);
        u64 o = 0;
        std::vector<VkBufferImageCopy> bc;
        for (u32 m = 0; m < mips; m++) {
            u32 s = r.pod<u32>(), zn = r.pod<u32>();
            std::vector<u8> v;
            if (!r.ok || r.left() < zn || !zunpack(r.p, zn, v)) break;
            r.p += zn;
            std::memcpy(st.map + o, v.data(), v.size());
            bc.push_back({o, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, m, l, 1}, {0, 0, 0}, {s, s, 1}});
            o += v.size();
        }
        dev_.immediate([&](VkCommandBuffer c) {
            if (l == 0) transition(c, iconImg_, Use::CopyDst, true);
            vkCmdCopyBufferToImage(c, st.h, iconImg_.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, (u32)bc.size(), bc.data());
            if (l + 1 == layers) transition(c, iconImg_, Use::Sample);
        });
        dev_.destroyNow(st);
    }
}
void Renderer::picture(int x, int y, int w, int h, const u32* px) {
    if (w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > PICS || y + h > PICS) return;
    for (Pic& q : pics_)
        if (q.x == x && q.y == y && q.w == w && q.h == h) {
            q.px.assign(px, px + (size_t)(w * h));
            return;
        }
    pics_.push_back({x, y, w, h, {px, px + (size_t)(w * h)}});
}
void Renderer::loadIcons(Draw2D& d) {
    d.icons = iconInfo_;
    d.iconIndex.clear();
    for (size_t i = 0; i < iconNames_.size(); i++) d.iconIndex[iconNames_[i]] = (int)i;
    d.font = &font;
}

// ------------------------------------------------------------ 設定と描画先
void Renderer::apply(const Settings& s) {
    Settings o = set_;
    set_ = s;
    bool hd = s.quality == 2;
    const f32 before = o.scale * dyn_;
    if (o.quality != s.quality || o.fps != s.fps || !s.autoScale) {
        dyn_ = 1;
        wait_ = 12;
        balT_ = calmT_ = 0;
        balN_ = lateN_ = 0;
    }
    if (hd != wantHd_) {
        wantHd_ = hd;
        if (!next_ && (!pack_ || (pack_->h.hd != 0) != hd)) {
            next_ = openPack(hd);
            if (!next_) {
                logf("この品質のテクスチャは使えません");
                set_.quality = 1;
                wantHd_ = false;
            }
        }
    }
    auto key = [](const Settings& q) {
        return std::tuple(q.shadow, q.soft, q.ao, q.water, q.clouds, q.spec, q.sway, q.bloom, q.weather, q.msaa, q.reflect, q.relief, q.grade);
    };
    if (key(o) != key(s)) pipesDirty_ = true;
    if (before != s.scale * dyn_ || o.msaa != s.msaa || o.reflect != s.reflect) {
        if (dev_.dev && outW_) createTargets(outW_, outH_);
    }
}

// 1 秒ごとに、間に合わなかった枚数を数える。続けて遅れたら細かさを 1 段下げ、しばらく遅れなければ 1 段上げてみる。上げてすぐ遅れたら、次に試すまでの時間をのばす
// (GPU の時間だけでは決めない。空いているときは GPU の速さ自体が下がり、いつも忙しく見えるため)
void Renderer::balance(f32 gap, f32 budget) {
    if (!set_.autoScale || !pack_ || next_ || budget <= 0) return;
    if (gap > 400) {
        balT_ = 0;
        balN_ = lateN_ = 0;
        return;
    }  // 止まっていた後は数え直す
    balT_ += gap * .001f;
    balN_++;
    if (gap > budget * 1.4f) lateN_ += clamp((int)(gap / budget + .4f) - 1, 1, 4);
    if (balT_ < 1) return;
    const f32 late = (f32)lateN_ / (f32)tmax(1, balN_ + lateN_), span = balT_;
    balT_ = 0;
    balN_ = lateN_ = 0;
    upT_ += span;
    f32 to = dyn_;
    if (late > .12f && stats.gpuMs > budget * .7f) {
        calmT_ = 0;
        to = tmax(.55f, dyn_ * (late > .4f ? .78f : .88f));
        if (upT_ < 8) wait_ = tmin(wait_ * 2, 240.f);
    } else if (late < .03f) {
        calmT_ += span;
        if (dyn_ < 1 && calmT_ > wait_) {
            to = tmin(1.f, dyn_ * 1.13f);
            calmT_ = upT_ = 0;
        }
    } else
        calmT_ = 0;
    if (to != dyn_) {
        dyn_ = to;
        if (outW_) createTargets(outW_, outH_);
        logf("scale %.2f (late %.0f%%, gpu %.1f / %.1f ms)", scaleNow(), late * 100, stats.gpuMs, budget);
    }
}

bool Renderer::setWindow(u32 w, u32 h) {
    if (!swap_.create(dev_, w, h)) return false;
    if (swap_.fmt != outFmt_) {
        outFmt_ = swap_.fmt;
        pipesDirty_ = true;
    }
    outW_ = swap_.rot & 1 ? swap_.h : swap_.w;
    outH_ = swap_.rot & 1 ? swap_.w : swap_.h;
    createTargets(outW_, outH_);
    return true;
}

void Renderer::destroyTargets() {
    for (Image* i : {&scene_, &depth_, &msC_, &msD_, &light_, &refl_, &reflD_, &h0_, &sw_[0], &sw_[1], &ao_}) dev_.destroyNow(*i);
    for (auto& i : bloom_) dev_.destroyNow(i);
    for (auto& i : bloomU_) dev_.destroyNow(i);
    bloom_.clear();
    bloomU_.clear();
}
void Renderer::createTargets(u32 w, u32 h) {
    dev_.waitIdle();
    destroyTargets();
    f32 k = tmin(scaleNow(), 1.f);
    rw_ = tmax(16u, (u32)((f32)w * k) & ~1u);
    rh_ = tmax(16u, (u32)((f32)h * k) & ~1u);
    const VkImageUsageFlags C = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, D = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    u32 ms = set_.msaa ? tmin(4u, dev_.caps.maxSamples) : 1;
    scene_ = dev_.createImage({.w = rw_, .h = rh_, .fmt = HDR, .usage = C});
    depth_ = dev_.createImage({.w = rw_, .h = rh_, .fmt = VK_FORMAT_D32_SFLOAT, .usage = D, .transient = true});
    if (ms > 1) {
        msC_ = dev_.createImage({.w = rw_, .h = rh_, .fmt = HDR, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, .samples = ms, .transient = true});
        msD_ = dev_.createImage({.w = rw_, .h = rh_, .fmt = VK_FORMAT_D32_SFLOAT, .usage = D, .samples = ms, .transient = true});
    }
    light_ = dev_.createImage({.w = tmax(4u, rw_ / 6), .h = tmax(4u, rh_ / 6), .fmt = HDR, .usage = C});
    if (set_.reflect) {
        refl_ = dev_.createImage({.w = rw_ / 2, .h = rh_ / 2, .fmt = VK_FORMAT_R16G16B16A16_SFLOAT, .usage = C});
        reflD_ = dev_.createImage({.w = rw_ / 2, .h = rh_ / 2, .fmt = VK_FORMAT_D32_SFLOAT, .usage = D, .transient = true});
    }
    bool land = w > h;
    shW_ = land ? 2048 : 1024;
    shH_ = land ? 1024 : 2048;
    h0_ = dev_.createImage({.w = (u32)shW_, .h = (u32)shH_, .fmt = VK_FORMAT_R16_SFLOAT, .usage = C});
    for (auto& s : sw_) s = dev_.createImage({.w = (u32)shW_, .h = (u32)shH_, .fmt = VK_FORMAT_R16G16_SFLOAT, .usage = C});
    ao_ = dev_.createImage({.w = (u32)shW_ / 2, .h = (u32)shH_ / 2, .fmt = VK_FORMAT_R16G16_SFLOAT, .usage = C});
    u32 bw = rw_ / 2, bh = rh_ / 2;
    for (int i = 0; i < 6 && bw > 8 && bh > 8; i++) {
        bloom_.push_back(dev_.createImage({.w = bw, .h = bh, .fmt = HDR, .usage = C}));
        bloomU_.push_back(dev_.createImage({.w = bw, .h = bh, .fmt = HDR, .usage = C}));
        bw /= 2;
        bh /= 2;
    }
}

void Renderer::destroyPipelines() {
    for (auto& p : pipe_) {
        if (p) vkDestroyPipeline(dev_.dev, p, nullptr);
        p = VK_NULL_HANDLE;
    }
}
void Renderer::buildPipelines() {
    dev_.waitIdle();
    destroyPipelines();
    const Settings& s = set_;
    u32 ms = s.msaa ? tmin(4u, dev_.caps.maxSamples) : 1;
    u32 f = (pack_ && pack_->h.hd ? F_HD : 0) | (s.shadow ? F_SHADOW : 0) | (s.soft ? F_SOFT : 0) | (s.ao ? F_AO : 0) | (s.water ? F_WATER : 0)
        | (s.clouds ? F_CLOUD : 0) | (s.spec ? F_SPEC : 0) | (s.sway ? F_SWAY : 0) | (s.bloom ? F_BLOOM : 0) | (s.weather ? F_WEATHER : 0)
        | (ms > 1 ? F_A2C : 0) | (s.reflect ? F_REFLECT : 0) | (s.grade ? F_GRADE : 0) | (s.relief ? F_RELIEF : 0);
    auto mk = [&](P id, const char* vs, const char* fs, VkFormat col, Blend bl, u32 mode = 0, VkFormat dep = VK_FORMAT_UNDEFINED, bool dt = false,
                  bool dw = false, u32 samples = 1, u32 drop = 0) {
        PipelineDesc d;
        d.vs = vs;
        d.fs = fs;
        d.color = col;
        d.blend = bl;
        d.depth = dep;
        d.depthTest = dt;
        d.depthWrite = dw;
        d.samples = samples;
        d.spec = {f & ~drop, mode, 0, 0};
        d.alphaToCoverage = samples > 1 && dw;
        pipe_[id] = dev_.createPipeline(d, pl_);
    };
    const VkFormat Z = VK_FORMAT_D32_SFLOAT;
    mk(P_HEIGHT, "full.vert", "height.frag", VK_FORMAT_R16_SFLOAT, Blend::Opaque);
    mk(P_HSTAT, "hsprite.vert", "hsprite.frag", VK_FORMAT_R16_SFLOAT, Blend::Max, 1);
    mk(P_HDYN, "hsprite.vert", "hsprite.frag", VK_FORMAT_R16_SFLOAT, Blend::Max, 0);
    mk(P_SWEEP, "full.vert", "sweep.frag", VK_FORMAT_R16G16_SFLOAT, Blend::Opaque);
    mk(P_AO, "full.vert", "aoblur.frag", VK_FORMAT_R16G16_SFLOAT, Blend::Opaque);
    mk(P_LIGHT, "light.vert", "light.frag", HDR, Blend::Add);
    mk(P_SSTAT, "sprite.vert", "sprite.frag", HDR, Blend::Opaque, 1, Z, true, true, ms);
    mk(P_SDYN, "sprite.vert", "sprite.frag", HDR, Blend::Opaque, 0, Z, true, true, ms);
    if (s.reflect) {
        mk(P_RSTAT, "sprite.vert", "sprite.frag", VK_FORMAT_R16G16B16A16_SFLOAT, Blend::Opaque, 3, Z, true, true, 1, F_A2C);
        mk(P_RDYN, "sprite.vert", "sprite.frag", VK_FORMAT_R16G16B16A16_SFLOAT, Blend::Opaque, 2, Z, true, true, 1, F_A2C);
    }
    mk(P_TERRAIN, "full.vert", "terrain.frag", HDR, Blend::Opaque, 0, Z, true, false, ms);
    mk(P_PART, "particle.vert", "particle.frag", HDR, Blend::Premul, 0, Z, true, false, ms);
    mk(P_BDOWN, "full.vert", "bloomdown.frag", HDR, Blend::Opaque);
    mk(P_BUP, "full.vert", "bloomup.frag", HDR, Blend::Opaque);
    mk(P_COMP, "full.vert", "composite.frag", outFmt_, Blend::Opaque);
    mk(P_UI, "ui.vert", "ui.frag", outFmt_, Blend::Alpha);
    pipesDirty_ = false;
}

// ------------------------------------------------------------ 地図の転送
void Renderer::newMap(int w, int h) {
    dev_.waitIdle();
    for (Image* i : {&tile_, &aux_, &color_, &owner_, &zmax_}) dev_.destroyNow(*i);
    mw_ = w;
    mh_ = h;
    cw_ = w / CHUNK;
    ch_ = h / CHUNK;
    u32 W = (u32)w, H = (u32)h;
    tile_ = dev_.createImage({.w = W, .h = H, .fmt = VK_FORMAT_R8G8_UINT});
    aux_ = dev_.createImage({.w = W, .h = H, .fmt = VK_FORMAT_R8G8B8A8_UNORM});
    color_ = dev_.createImage({.w = W, .h = H, .fmt = VK_FORMAT_R8G8B8A8_SRGB, .mips = 6});
    owner_ = dev_.createImage({.w = W / 4, .h = H / 4, .fmt = VK_FORMAT_R16_UINT});
    zmax_ = dev_.createImage({.w = W / 8, .h = H / 8, .fmt = VK_FORMAT_R8_UNORM});
    zraw_.assign((size_t)(w / 8) * (size_t)(h / 8), 0);
    mapFresh_ = true;
    mapGen_++;
    pendTiles_.clear();
    pendOwner_.clear();
    zDirty_.clear();
    slots_.assign((size_t)(cw_ * ch_), Slot{});
    slotOwner_.assign((size_t)slotCount_, -1);
    freeSlots_.clear();
    for (int i = slotCount_ - 1; i >= 0; i--) freeSlots_.push_back(i);
}
void Renderer::upload(const ChunkTiles& c) { pendTiles_.push_back(c); }
void Renderer::uploadOwner(const std::vector<u16>& z) {
    if ((int)z.size() == (mw_ / 4) * (mh_ / 4)) pendOwner_ = z;
}
void Renderer::dropStatics() {
    for (auto& s : slots_)
        if (s.slot >= 0) {
            int k = s.slot;
            dev_.later([this, k, g = mapGen_] {
                if (g == mapGen_) freeSlots_.push_back(k);
            });
            slotOwner_[(size_t)k] = -1;
            s = Slot{};
        }
}

void Renderer::upload(const ChunkStatics& c) {
    if (c.cx < 0 || c.cy < 0 || c.cx >= cw_ || c.cy >= ch_) return;
    Slot& s = slots_[(size_t)(c.cy * cw_ + c.cx)];
    if (freeSlots_.empty()) {  // いちばん長く使っていない枠を空ける
        int best = -1;
        u64 bu = ~0ull;
        for (int i = 0; i < slotCount_; i++)
            if (slotOwner_[(size_t)i] >= 0) {
                u64 u = slots_[(size_t)slotOwner_[(size_t)i]].used;
                if (u < bu) {
                    bu = u;
                    best = i;
                }
            }
        if (best < 0 || bu + FRAMES >= dev_.frameNo()) return;
        slots_[(size_t)slotOwner_[(size_t)best]] = Slot{};
        slotOwner_[(size_t)best] = -1;
        freeSlots_.push_back(best);
    }
    int k = freeSlots_.back();
    freeSlots_.pop_back();
    if (s.slot >= 0) {
        int old = s.slot;
        slotOwner_[(size_t)old] = -1;
        dev_.later([this, old, g = mapGen_] {
            if (g == mapGen_) freeSlots_.push_back(old);
        });
    }
    s.slot = k;
    s.count = tmin((int)c.inst.size(), STATIC_CAP);
    s.used = dev_.frameNo();
    slotOwner_[(size_t)k] = c.cy * cw_ + c.cx;
    if (s.count) std::memcpy(statBuf_.map + (size_t)k * STATIC_CAP * sizeof(Inst), c.inst.data(), (size_t)s.count * sizeof(Inst));
}

void Renderer::flushUploads(VkCommandBuffer cmd) {
    if (font.dirty0 < font.dirty1) {
        int h = font.dirty1 - font.dirty0;
        RingAlloc a = dev_.ring((u64)h * Font::SIZE, 16);
        if (a.p) {
            std::memcpy(a.p, &font.pix[(size_t)font.dirty0 * Font::SIZE], (size_t)h * Font::SIZE);
            transition(cmd, fontImg_, Use::CopyDst);
            VkBufferImageCopy bc{a.off, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, font.dirty0, 0}, {(u32)Font::SIZE, (u32)h, 1}};
            vkCmdCopyBufferToImage(cmd, dev_.cur().ring.h, fontImg_.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
            transition(cmd, fontImg_, Use::Sample);
            font.dirty0 = Font::SIZE;
            font.dirty1 = 0;
        }
    }
    if (!pics_.empty()) {  // 画面の部品が使う小さな絵 (セーブの写真・世界の下見・タイムラプス)
        transition(cmd, picImg_, Use::CopyDst);
        size_t k = 0;
        for (; k < pics_.size(); k++) {
            const Pic& q = pics_[k];
            const RingAlloc a = dev_.ring(q.px.size() * 4, 16);
            if (!a.p) break;
            std::memcpy(a.p, q.px.data(), q.px.size() * 4);
            const VkBufferImageCopy bc{a.off, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {q.x, q.y, 0}, {(u32)q.w, (u32)q.h, 1}};
            vkCmdCopyBufferToImage(cmd, dev_.cur().ring.h, picImg_.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
        }
        transition(cmd, picImg_, Use::Sample);
        pics_.erase(pics_.begin(), pics_.begin() + (long)k);
    }
    if (!tile_) return;
    if (mapFresh_) {
        for (Image* i : {&tile_, &aux_, &color_, &owner_, &zmax_}) {
            transition(cmd, *i, Use::CopyDst, true);
            VkClearColorValue cl{};
            VkImageSubresourceRange rg{VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, 1};
            vkCmdClearColorImage(cmd, i->h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cl, 1, &rg);
        }
        mapFresh_ = false;
    }
    VkBuffer rb = dev_.cur().ring.h;
    if (!pendTiles_.empty()) {
        for (Image* i : {&tile_, &aux_, &color_, &zmax_}) transition(cmd, *i, Use::CopyDst);
        static const std::array<f32, 256> L = [] {
            std::array<f32, 256> t{};
            for (int i = 0; i < 256; i++) t[(size_t)i] = srgbToLin((f32)i / 255.f);
            return t;
        }();
        std::vector<VkBufferImageCopy> cT, cA, cC;
        size_t done = 0;
        for (auto& c : pendTiles_) {
            RingAlloc a = dev_.ring(sizeof c.tile + sizeof c.aux + sizeof(u32) * (1024 + 256 + 64 + 16 + 4 + 1), 16);
            if (!a.p) break;
            u8* p = a.p;
            u32 off = a.off;
            i32 X = c.cx * CHUNK, Y = c.cy * CHUNK;
            VkImageSubresourceLayers sl{VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            std::memcpy(p, c.tile, sizeof c.tile);
            cT.push_back({off, 0, 0, sl, {X, Y, 0}, {CHUNK, CHUNK, 1}});
            p += sizeof c.tile;
            off += sizeof c.tile;
            std::memcpy(p, c.aux, sizeof c.aux);
            cA.push_back({off, 0, 0, sl, {X, Y, 0}, {CHUNK, CHUNK, 1}});
            p += sizeof c.aux;
            off += sizeof c.aux;
            std::memcpy(p, c.color, sizeof c.color);
            for (int m = 0, n = CHUNK; m < 6; m++, n /= 2) {
                sl.mipLevel = (u32)m;
                cC.push_back({off, 0, 0, sl, {X >> m, Y >> m, 0}, {(u32)n, (u32)n, 1}});
                u32* s = (u32*)p;
                p += (size_t)(n * n) * 4;
                off += (u32)(n * n) * 4;
                if (n > 1)
                    for (int y = 0; y < n / 2; y++)
                        for (int x = 0; x < n / 2; x++) {
                            f32 r = 0, g = 0, b = 0;
                            u32 al = 0;
                            for (int k = 0; k < 4; k++) {
                                u32 v = s[(y * 2 + (k >> 1)) * n + x * 2 + (k & 1)];
                                r += L[v & 255];
                                g += L[(v >> 8) & 255];
                                b += L[(v >> 16) & 255];
                                al += v >> 24;
                            }
                            auto q = [](f32 v) { return (u32)(linToSrgb(v * .25f) * 255.f + .5f); };
                            ((u32*)p)[y * (n / 2) + x] = q(r) | q(g) << 8 | q(b) << 16 | (al / 4) << 24;
                        }
            }
            for (int by = 0; by < 4; by++)
                for (int bx = 0; bx < 4; bx++) {
                    u8 m = 0;
                    for (int y = 0; y < 8; y++)
                        for (int x = 0; x < 8; x++) m = tmax(m, (u8)(c.tile[(by * 8 + y) * CHUNK + bx * 8 + x] >> 8));
                    u8& z = zraw_[(size_t)((c.cy * 4 + by) * (mw_ / 8) + c.cx * 4 + bx)];
                    if (z != m) {
                        z = m;
                        if (zDirty_.empty() || !(zDirty_.back() == ivec2{c.cx, c.cy})) zDirty_.push_back({c.cx, c.cy});
                    }
                }
            done++;
        }
        if (!cT.empty()) {
            vkCmdCopyBufferToImage(cmd, rb, tile_.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, (u32)cT.size(), cT.data());
            vkCmdCopyBufferToImage(cmd, rb, aux_.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, (u32)cA.size(), cA.data());
            vkCmdCopyBufferToImage(cmd, rb, color_.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, (u32)cC.size(), cC.data());
        }
        pendTiles_.erase(pendTiles_.begin(), pendTiles_.begin() + (long)done);
        if (!zDirty_.empty()) {  // 周囲を含めた最大の高さ (マーチの開始行を決める)
            int W = mw_ / 8, H = mh_ / 8;
            RingAlloc a = dev_.ring((u64)W * (u64)H, 16);
            if (a.p) {
                std::vector<u8> t(zraw_.size());
                for (int y = 0; y < H; y++)
                    for (int x = 0; x < W; x++) {
                        u8 m = 0;
                        for (int i = tmax(0, x - 2); i <= tmin(W - 1, x + 2); i++) m = tmax(m, zraw_[(size_t)(y * W + i)]);
                        t[(size_t)(y * W + x)] = m;
                    }
                for (int y = 0; y < H; y++)
                    for (int x = 0; x < W; x++) {
                        u8 m = 0;
                        for (int j = tmax(0, y - 3); j <= tmin(H - 1, y + 2); j++) m = tmax(m, t[(size_t)(j * W + x)]);
                        a.p[y * W + x] = m;
                    }
                VkBufferImageCopy bc{a.off, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {(u32)W, (u32)H, 1}};
                vkCmdCopyBufferToImage(cmd, rb, zmax_.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
                zDirty_.clear();
            }
        }
    }
    if (!pendOwner_.empty()) {
        RingAlloc a = dev_.ring(pendOwner_.size() * 2, 16);
        if (a.p) {
            std::memcpy(a.p, pendOwner_.data(), pendOwner_.size() * 2);
            transition(cmd, owner_, Use::CopyDst);
            VkBufferImageCopy bc{a.off, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {(u32)mw_ / 4, (u32)mh_ / 4, 1}};
            vkCmdCopyBufferToImage(cmd, rb, owner_.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
            pendOwner_.clear();
        }
    }
    for (Image* i : {&tile_, &aux_, &color_, &owner_, &zmax_}) transition(cmd, *i, Use::Sample);
}

// ------------------------------------------------------------ 1 フレーム
VkDescriptorSet Renderer::srcSet(const Image& a, const Image& b) {
    VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, pool_[dev_.slot()], 1, &setL1_};
    VkDescriptorSet s;
    VKC(vkAllocateDescriptorSets(dev_.dev, &ai, &s));
    VkDescriptorImageInfo ii[2] = {
        {VK_NULL_HANDLE, a.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}, {VK_NULL_HANDLE, b.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    VkWriteDescriptorSet w[2];
    for (u32 i = 0; i < 2; i++)
        w[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, s, i, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &ii[i], nullptr, nullptr};
    vkUpdateDescriptorSets(dev_.dev, 2, w, 0, nullptr);
    return s;
}
void Renderer::bindGlobals(VkCommandBuffer cmd) {
    VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, pool_[dev_.slot()], 1, &setL0_};
    VkDescriptorSet s;
    VKC(vkAllocateDescriptorSets(dev_.dev, &ai, &s));
    Frame& f = dev_.cur();
    Pack& p = *pack_;
    VkDescriptorBufferInfo bi[5] = {{f.ring.h, uboOff_, sizeof(FrameUbo)}, {f.ring.h, 0, VK_WHOLE_SIZE}, {statBuf_.h, 0, VK_WHOLE_SIZE},
        {p.sprBuf.h, 0, VK_WHOLE_SIZE}, {f.ring.h, tabOff_, sizeof tabPal_ + sizeof tabTeam_ + 256}};
    auto v = [&](const Image& i, const Image& d) { return i ? i.view : d.view; };
    VkImageView iv[BINDINGS]{};
    iv[5] = p.img[0].view;
    iv[6] = p.img[1].view;
    iv[7] = p.img[2].view;
    iv[8] = p.img[3].view;
    iv[9] = p.img[4].view;
    iv[10] = p.img[5].view;
    iv[11] = v(iconImg_, dummyArr_);
    iv[12] = fontImg_.view;
    iv[13] = v(tile_, dummyU_);
    iv[14] = v(aux_, dummy_);
    iv[15] = v(color_, dummy_);
    iv[16] = v(owner_, dummyU_);
    iv[17] = v(zmax_, dummy_);
    iv[18] = noise_.view;
    int last = shSc_.offset.x;  // 影の最終結果が入っている側
    iv[19] = sw_[last & 1].view;
    iv[20] = ao_.view;
    iv[21] = light_.view;
    iv[25] = v(refl_, dummy_);
    iv[26] = picImg_.view;
    VkSampler sm[3] = {sNear_, sLin_, sRep_};
    VkWriteDescriptorSet w[BINDINGS];
    VkDescriptorImageInfo ii[BINDINGS]{};
    for (u32 i = 0; i < BINDINGS; i++) {
        w[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, s, i, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &ii[i], nullptr, nullptr};
        if (i < 5) {
            w[i].descriptorType = i ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            w[i].pBufferInfo = &bi[i];
        } else if (i >= 22 && i <= 24) {
            w[i].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
            ii[i].sampler = sm[i - 22];
        } else
            ii[i] = {VK_NULL_HANDLE, iv[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    }
    vkUpdateDescriptorSets(dev_.dev, BINDINGS, w, 0, nullptr);
    curSet0_ = s;
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pl_, 0, 1, &s, 0, nullptr);
}
void Renderer::full(VkCommandBuffer cmd, VkPipeline p, const Image& a, const Image& b, const void* push) {
    VkDescriptorSet s = srcSet(a, b);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pl_, 1, 1, &s, 0, nullptr);
    if (push) vkCmdPushConstants(cmd, pl_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push), push);
    vkCmdDraw(cmd, 3, 1, 0, 0);
}
void Renderer::stamp(VkCommandBuffer cmd, int i) {
    if (dev_.caps.timestampNs > 0) {
        vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, dev_.cur().queries, (u32)i);
        dev_.cur().queryCount = tmax(dev_.cur().queryCount, (u32)i + 1);
    }
}
void Renderer::crumb(VkCommandBuffer cmd, Step s) {
    if (!trace) return;
    if (s == S_LOAD) crumbNo_++;
    if (!crumbs_.h) crumbs_ = dev_.createBuffer(S_COUNT * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
    VkMemoryBarrier2 mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, nullptr, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT,
        VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};
    VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    di.memoryBarrierCount = 1;
    di.pMemoryBarriers = &mb;
    vkCmdPipelineBarrier2(cmd, &di);
    vkCmdFillBuffer(cmd, crumbs_.h, s * 4, 4, crumbNo_);
}
void Renderer::watch(Frame& f) {
    constexpr const char* NAME[S_COUNT] = {"送りこみ", "高さ", "影", "すき間の影", "光", "映りこみ", "物体", "地面", "粒", "にじみ", "仕上げ"};
    const f64 t0 = nowSec();
    f64 last = t0;
    u32 at = 0;
    int told = 3;
    std::string s;
    const volatile u32* c = (const volatile u32*)crumbs_.map;
    for (bool done = false; !done;) {
        const VkResult r = vkWaitForFences(dev_.dev, 1, &f.fence, VK_TRUE, 500'000);
        done = r != VK_TIMEOUT;
        const f64 t = nowSec();
        for (; at < S_COUNT && c[at] == crumbNo_; at++) {
            s += fmt(" %s %.1f", NAME[at], (t - last) * 1000);
            last = t;
        }
        if (done && r != VK_SUCCESS) {
            logf("GPU が止まりました (%s):%s → %s の途中", gfx::resultName(r), s.c_str(), at < S_COUNT ? NAME[at] : "終わり");
            return;
        }
        if (!done && t - t0 > told) {
            logf("GPU の 1 枚が %d 秒たっても終わりません:%s → %s の途中", told, s.c_str(), at < S_COUNT ? NAME[at] : "終わり");
            told *= 2;
        }
    }
    logf("GPU %.1f ミリ秒:%s  (%ux%u・物体 %d・地形 %d・画面の部品 %d)", (nowSec() - t0) * 1000, s.c_str(), rw_, rh_, stats.sprites, stats.chunks,
        stats.prims);
}

void Renderer::fillFrame(const Scene& sc, u32 rw, u32 rh) {
    FrameUbo u{};
    const Env& e = sc.env;
    f32 ppt = sc.cam.ppt * (f32)rw / (f32)outW_, inv = 1.f / ppt;
    f32 far = 1 - smoothstep(3.f, 4.2f, sc.cam.ppt), zs = smoothstep(3.2f, 6.5f, sc.cam.ppt);  // 引いたら高さを平らにしてから遠景へ
    u.view = {sc.cam.pos.x, sc.cam.pos.y, ppt, inv};
    u.res = {(f32)rw, (f32)rh, 1.f / (f32)rw, 1.f / (f32)rh};
    u.map = {(f32)tmax(mw_, 1), (f32)tmax(mh_, 1), 1.f / (f32)tmax(mw_, 1), 1.f / (f32)tmax(mh_, 1)};
    u.sun = {e.sunDir, e.sunI};
    u.sunCol = {e.sunCol, e.night};
    u.amb = {e.amb, zs};
    u.ambG = {e.ground, e.exposure * set_.brightness};
    // 影マップの範囲: 画素の格子に合わせて動かし、ちらつきを防ぐ
    f32 vw = (f32)rw * inv, vh = (f32)rh * inv;
    const f32 pad = 11.f, top = 18.f;
    int tpt = 16;
    while (tpt > 1 && ((vw + pad * 2) * (f32)tpt > (f32)shW_ || (vh + pad + top) * (f32)tpt > (f32)shH_)) tpt /= 2;
    f32 tw = (f32)(shW_ / tpt), th = (f32)(shH_ / tpt);
    f32 x0 = std::floor(sc.cam.pos.x - tw * .5f), y0 = std::floor(sc.cam.pos.y - vh * .5f - top);
    shRect_ = {x0, y0, 1.f / tw, 1.f / th};
    shTpt_ = tpt;
    u.shRect = shRect_;
    u.shInfo = {(f32)tpt, 1.f / (f32)shW_, 1.f / (f32)shH_, set_.shadowK * (1 - far)};
    u.time = {(f32)std::fmod(sc.time, 3600.0), (f32)std::fmod(sc.time * 1.6, 3600.0), 0, 0};
    u.wind = {e.windX, e.windY, e.wind, e.cloud};
    u.lod = {far, sc.overlay.border, sc.overlay.fill, zs};
    u.weather = {e.rain, e.snow, e.fog, e.flash};
    u.leaf = {e.leaf, e.leafK};
    u.grade = {set_.saturation, set_.contrast, set_.vignette, set_.bloomAmt};
    u.tint = {e.tint, e.tintK};
    auto col = [](Color c) { return vec4{toLin(c), 1}; };
    u.brush = {sc.brush.pos.x, sc.brush.pos.y, sc.brush.radius, (f32)sc.brush.shape};
    u.brushCol = col(sc.brush.col);
    for (int i = 0; i < 4; i++)
        u.shock[i] = {sc.shocks[(size_t)i].pos.x, sc.shocks[(size_t)i].pos.y, sc.shocks[(size_t)i].radius, sc.shocks[(size_t)i].strength};
    constexpr vec4 INV[4] = {{1, 0, 0, 1}, {0, 1, -1, 0}, {-1, 0, 0, -1}, {0, -1, 1, 0}};
    u.swap = INV[swap_.valid() ? swap_.rot : 0];
    u.misc = {e.windowOn, 0, e.wet, e.snowLine};
    u.cfg[0] = pack_->h.groundTiles;
    u.cfg[1] = pack_->h.size;
    u.cfg[2] = (u32)sc.overlay.selected;
    RingAlloc a = dev_.ring(sizeof u, dev_.caps.uboAlign);
    std::memcpy(a.p, &u, sizeof u);
    uboOff_ = a.off;
    a = dev_.ring(sizeof tabPal_ + sizeof tabTeam_ + 256, dev_.caps.ssboAlign);
    tabOff_ = a.off;
    std::memcpy(a.p, tabPal_, sizeof tabPal_);
    std::memcpy(a.p + sizeof tabPal_, tabTeam_, sizeof tabTeam_);
    using G = art::Ground;
    u32* g = (u32*)(a.p + sizeof tabPal_ + sizeof tabTeam_);
    for (int i = 0; i < 64; i++) {
        G k = (G)i, c = G::CliffSoil;
        bool veg = false;
        switch (k) {
            case G::Grass:
            case G::Meadow:
            case G::Clover:
            case G::FlowerField:
            case G::Moss:
            case G::Forest:
            case G::Jungle:
            case G::PineFloor: veg = true; break;
            case G::Rock:
            case G::Mountain:
            case G::Peak:
            case G::Granite:
            case G::Slate:
            case G::Gravel:
            case G::Pebble:
            case G::Limestone:
            case G::Cobble:
            case G::Paved:
            case G::SnowDrift: c = G::CliffRock; break;
            case G::Sand:
            case G::WhiteSand:
            case G::Desert:
            case G::Salt: c = G::CliffSand; break;
            case G::RedDesert:
            case G::Clay:
            case G::Terracotta:
            case G::Savanna: c = G::CliffClay; break;
            case G::Snow:
            case G::Ice:
            case G::Glacier: c = G::CliffIce; break;
            case G::Basalt:
            case G::Ember:
            case G::Blight:
            case G::Ash:
            case G::Lava:
            case G::Obsidian:
            case G::Star:
            case G::Asphalt:
            case G::Smart: c = G::CliffDark; break;
            case G::Crystal: c = G::CliffCrystal; break;
            case G::Candy: c = G::CliffCandy; break;
            default: break;
        }
        g[i] = (u32)c | (veg ? 256u : 0u);
    }
}

void Renderer::record(VkCommandBuffer cmd, const Scene& sc, const Draw2D& ui, Image& out, int rot) {
    auto put = [&](const void* p, size_t n, size_t stride) {
        RingAlloc a = dev_.ring(tmax<size_t>(n * stride, 16), 256);
        if (a.p && n) std::memcpy(a.p, p, n * stride);
        return a.p ? a.off / 16 : ~0u;
    };
    u32 uOff = put(sc.units.data(), sc.units.size(), sizeof(Inst)), pOff = put(sc.parts.data(), sc.parts.size(), sizeof(Particle)),
        lOff = put(sc.lights.data(), sc.lights.size(), sizeof(Light)), qOff = put(ui.prims.data(), ui.prims.size(), sizeof(UiPrim));
    f32 far = 1 - smoothstep(3.f, 4.2f, sc.cam.ppt);
    bool detail = far < 1 && tile_, shadows = detail && (set_.shadow || set_.ao);
    // 影の掃引回数と最終面を先に決めておく (記述子に使う)
    int passes = 0;
    if (shadows) {
        int reach = shTpt_ >= 16 ? 9 : 11;
        passes = ilog2((u32)(reach * shTpt_)) + 1;
    }
    shSc_.offset.x = passes ? (passes - 1) & 1 : 0;
    for (Image* i : {&sw_[0], &sw_[1], &ao_, &light_})
        if (i->layout == VK_IMAGE_LAYOUT_UNDEFINED) transition(cmd, *i, Use::Sample, true);
    if (refl_ && refl_.layout == VK_IMAGE_LAYOUT_UNDEFINED) transition(cmd, refl_, Use::Sample, true);
    bindGlobals(cmd);
    Push pc{};
    const VkShaderStageFlags ST = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    auto push = [&] { vkCmdPushConstants(cmd, pl_, ST, 0, sizeof pc, &pc); };
    auto bind = [&](P p) { vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_[p]); };
    stats.sprites = (int)sc.units.size();
    stats.chunks = 0;
    stats.prims = (int)ui.prims.size();
    auto statics = [&](P p) {
        bind(p);
        push();
        for (auto c : sc.chunks) {
            if (c.x < 0 || c.y < 0 || c.x >= cw_ || c.y >= ch_) continue;
            Slot& s = slots_[(size_t)(c.y * cw_ + c.x)];
            if (s.slot < 0 || !s.count) {
                if (s.slot >= 0) s.used = dev_.frameNo();
                continue;
            }
            s.used = dev_.frameNo();
            vkCmdDraw(cmd, (u32)s.count * 6, 1, (u32)(s.slot * STATIC_CAP) * 6, 0);
            if (p == P_SSTAT) {
                stats.sprites += s.count;
                stats.chunks++;
            }
        }
    };
    auto dyn = [&](P p) {
        if (uOff == ~0u || sc.units.empty()) return;
        bind(p);
        pc.p2[0] = uOff;
        push();
        vkCmdDraw(cmd, (u32)sc.units.size() * 6, 1, 0, 0);
    };
    stamp(cmd, 0);
    crumb(cmd, S_LOAD);
    if (shadows) {
        // 使う範囲だけを計算する
        f32 vw = (f32)rw_ / (sc.cam.ppt * (f32)rw_ / (f32)outW_), vh = (f32)rh_ / (sc.cam.ppt * (f32)rw_ / (f32)outW_);
        int uw = tmin(shW_, (int)((vw + 24) * (f32)shTpt_)), uh = tmin(shH_, (int)((vh + 31) * (f32)shTpt_));
        VkRect2D scis{{(shW_ - uw) / 2, shH_ - uh}, {(u32)uw, (u32)uh}};
        transition(cmd, h0_, Use::Color, true);
        beginRender(cmd, {.color = &h0_});
        vkCmdSetScissor(cmd, 0, 1, &scis);
        full(cmd, pipe_[P_HEIGHT], dummy_, dummy_, &pc);
        statics(P_HSTAT);
        dyn(P_HDYN);
        vkCmdEndRendering(cmd);
        transition(cmd, h0_, Use::Sample);
        crumb(cmd, S_HEIGHT);
        vec2 d = normalize(vec2{sc.env.sunDir.x, sc.env.sunDir.y});
        f32 tan = sc.env.sunDir.z / tmax(.05f, length(vec2{sc.env.sunDir.x, sc.env.sunDir.y}));
        if (set_.shadow)
            for (int i = 0; i < passes; i++) {
                f32 st = (f32)(1 << i), drop = st * tan / (f32)shTpt_;
                Push q{};
                q.p0 = {d.x * st / (f32)shW_, -d.y * st / (f32)shH_, drop * 1.16f, drop * .84f};
                q.p1.x = i == 0 ? 1.f : 0.f;
                Image& dst = sw_[i & 1];
                transition(cmd, dst, Use::Color, true);
                beginRender(cmd, {.color = &dst});
                vkCmdSetScissor(cmd, 0, 1, &scis);
                full(cmd, pipe_[P_SWEEP], i ? sw_[(i - 1) & 1] : h0_, dummy_, &q);
                vkCmdEndRendering(cmd);
                transition(cmd, dst, Use::Sample);
            }
        crumb(cmd, S_SWEEP);
        if (set_.ao) {
            Push q{};
            f32 r1 = 1.05f * (f32)shTpt_, r2 = 3.6f * (f32)shTpt_;
            q.p0 = {r1 / (f32)shW_, r1 / (f32)shH_, r2 / (f32)shW_, r2 / (f32)shH_};
            VkRect2D s2{{scis.offset.x / 2, scis.offset.y / 2}, {scis.extent.width / 2, scis.extent.height / 2}};
            transition(cmd, ao_, Use::Color, true);
            beginRender(cmd, {.color = &ao_});
            vkCmdSetScissor(cmd, 0, 1, &s2);
            full(cmd, pipe_[P_AO], h0_, dummy_, &q);
            vkCmdEndRendering(cmd);
            transition(cmd, ao_, Use::Sample);
        }
    } else {
        crumb(cmd, S_HEIGHT);
        crumb(cmd, S_SWEEP);
    }
    crumb(cmd, S_AO);
    transition(cmd, light_, Use::Color, true);
    beginRender(cmd, {.color = &light_, .clear = true});
    if (lOff != ~0u && !sc.lights.empty()) {
        bind(P_LIGHT);
        pc.p2[0] = lOff;
        push();
        vkCmdDraw(cmd, (u32)sc.lights.size() * 6, 1, 0, 0);
    }
    vkCmdEndRendering(cmd);
    transition(cmd, light_, Use::Sample);
    crumb(cmd, S_LIGHT);
    if (refl_ && set_.reflect) {
        transition(cmd, refl_, Use::Color, true);
        transition(cmd, reflD_, Use::Depth, true);
        beginRender(cmd, {.color = &refl_, .depth = &reflD_, .clear = true});
        if (detail && far < .5f) {
            statics(P_RSTAT);
            dyn(P_RDYN);
        }
        vkCmdEndRendering(cmd);
        transition(cmd, refl_, Use::Sample);
    }
    stamp(cmd, 1);
    crumb(cmd, S_REFLECT);
    // 本番: 物体を先に描き、隠れた地面の計算を省く
    bool ms = (bool)msC_;
    Image &c0 = ms ? msC_ : scene_, &z0 = ms ? msD_ : depth_;
    transition(cmd, scene_, Use::Color, true);
    if (ms) transition(cmd, msC_, Use::Color, true);
    transition(cmd, z0, Use::Depth, true);
    const bool cut = trace && !ms;  // 調べるときは、物体・地面・粒を別々に測る (4 倍なめらかのときは分けられない)
    beginRender(cmd, {.color = &c0, .resolve = ms ? &scene_ : nullptr, .depth = &z0, .clear = true, .keep = cut});
    auto split = [&](Step s) {
        if (cut) {
            vkCmdEndRendering(cmd);
            crumb(cmd, s);
            beginRender(cmd, {.color = &c0, .depth = &z0, .load = true, .keep = true});
        }
    };
    if (tile_ && detail) {
        statics(P_SSTAT);
        dyn(P_SDYN);
    }
    split(S_OBJECTS);
    if (tile_) full(cmd, pipe_[P_TERRAIN], dummy_, dummy_, &pc);
    split(S_GROUND);
    if (pOff != ~0u && !sc.parts.empty()) {
        bind(P_PART);
        pc.p2[0] = pOff;
        push();
        vkCmdDraw(cmd, (u32)sc.parts.size() * 6, 1, 0, 0);
    }
    vkCmdEndRendering(cmd);
    transition(cmd, scene_, Use::Sample);
    stamp(cmd, 2);
    crumb(cmd, S_PARTS);
    // ブルーム (すりガラスにも使う)
    int nb = (int)bloom_.size();
    for (int i = 0; i < nb; i++) {
        const Image& s = i ? bloom_[(size_t)i - 1] : scene_;
        Push q{};
        q.p0 = {1.f / (f32)s.w, 1.f / (f32)s.ht, 0, 0};
        q.p1.x = i == 0 ? 1.f : 0.f;
        transition(cmd, bloom_[(size_t)i], Use::Color, true);
        beginRender(cmd, {.color = &bloom_[(size_t)i]});
        full(cmd, pipe_[P_BDOWN], s, dummy_, &q);
        vkCmdEndRendering(cmd);
        transition(cmd, bloom_[(size_t)i], Use::Sample);
    }
    for (int i = nb - 2; i >= 0; i--) {
        const Image& s = i == nb - 2 ? bloom_[(size_t)i + 1] : bloomU_[(size_t)i + 1];
        Push q{};
        q.p0 = {1.f / (f32)s.w, 1.f / (f32)s.ht, 0, 0};
        q.p1.x = i >= 2 ? .72f : .62f;
        transition(cmd, bloomU_[(size_t)i], Use::Color, true);
        beginRender(cmd, {.color = &bloomU_[(size_t)i]});
        full(cmd, pipe_[P_BUP], s, bloom_[(size_t)i], &q);
        vkCmdEndRendering(cmd);
        transition(cmd, bloomU_[(size_t)i], Use::Sample);
    }
    crumb(cmd, S_BLOOM);
    transition(cmd, out, Use::Color, true);
    beginRender(cmd, {.color = &out});
    const Image& bl = nb > 1 ? bloomU_[0] : scene_;
    const Image& gl = nb > 4 ? bloomU_[2] : bl;
    Push q{};
    q.p0 = {0, 0, 1, 1};
    q.p1 = {0, scaleNow() < .99f ? .35f : 0.f, 0, 0};
    full(cmd, pipe_[P_COMP], scene_, bl, &q);
    if (qOff != ~0u && !ui.prims.empty()) {
        constexpr vec4 ROT[4] = {{1, 0, 0, 1}, {0, -1, 1, 0}, {-1, 0, 0, -1}, {0, 1, -1, 0}};
        VkDescriptorSet s = srcSet(scene_, gl);
        bind(P_UI);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pl_, 1, 1, &s, 0, nullptr);
        Push u{};
        u.p0 = {0, 0, 1.f / (f32)outW_, 1.f / (f32)outH_};
        u.p1 = ROT[rot];
        u.p2[0] = qOff;
        vkCmdPushConstants(cmd, pl_, ST, 0, sizeof u, &u);
        vkCmdDraw(cmd, (u32)ui.prims.size() * 6, 1, 0, 0);
    }
    vkCmdEndRendering(cmd);
    stamp(cmd, 3);
    crumb(cmd, S_POST);
}

bool Renderer::draw(const Scene& sc, const Draw2D& ui) {
    if (!swap_.valid() || dev_.lost) return false;
    Frame& f = dev_.beginFrame();
    if (f.queryDone >= 4) {
        u64 t[4];
        if (vkGetQueryPoolResults(dev_.dev, f.queries, 0, 4, sizeof t, t, 8, VK_QUERY_RESULT_64_BIT) == VK_SUCCESS) {
            f32 k = dev_.caps.timestampNs * 1e-6f;
            auto mixv = [](f32& v, f32 n) {
                if (n >= 0 && n < 500) v = v * .9f + n * .1f;
            };
            mixv(stats.gpuMs, (f32)(t[3] - t[0]) * k);
            mixv(stats.shadowMs, (f32)(t[1] - t[0]) * k);
            mixv(stats.sceneMs, (f32)(t[2] - t[1]) * k);
            mixv(stats.postMs, (f32)(t[3] - t[2]) * k);
        }
    }
    vkResetDescriptorPool(dev_.dev, pool_[dev_.slot()], 0);
    int img = swap_.acquire(dev_, f.acquire);
    if (img < 0) {
        dev_.submit(VK_NULL_HANDLE, VK_NULL_HANDLE);
        dev_.nextFrame();
        return swap_.late && !dev_.lost;
    }
    stepLoad(f.cmd);
    flushUploads(f.cmd);
    Image& out = swap_.image((u32)img);
    if (pack_) {
        if (pipesDirty_) buildPipelines();
        fillFrame(sc, rw_, rh_);
        record(f.cmd, sc, ui, out, swap_.rot);
    } else {
        transition(f.cmd, out, Use::Color, true);
        beginRender(f.cmd, {.color = &out, .clear = true, .clearColor = {.03f, .05f, .10f, 1}});
        vkCmdEndRendering(f.cmd);
    }
    transition(f.cmd, out, Use::Present);
    dev_.submit(f.acquire, swap_.renderDone((u32)img));
    if (trace && pack_) watch(f);
    bool ok = swap_.present(dev_, (u32)img);
    dev_.nextFrame();
    return ok && !dev_.lost;
}

bool Renderer::drawOffscreen(const Scene& sc, const Draw2D& ui, u32 w, u32 h, std::vector<u8>& rgba) {
    if (outW_ != w || outH_ != h || !off_ || off_.w != w || off_.ht != h) {
        dev_.waitIdle();
        dev_.destroyNow(off_);
        outW_ = w;
        outH_ = h;
        off_ = dev_.createImage({.w = w, .h = h, .fmt = outFmt_, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT});
        createTargets(w, h);
    }
    if (!pack_) return false;
    Frame& f = dev_.beginFrame();
    vkResetDescriptorPool(dev_.dev, pool_[dev_.slot()], 0);
    stepLoad(f.cmd);
    flushUploads(f.cmd);
    if (pipesDirty_) buildPipelines();
    fillFrame(sc, rw_, rh_);
    record(f.cmd, sc, ui, off_, 0);
    Buffer rb;
    if (!rgba.empty() || rgba.capacity()) {
        rb = dev_.createBuffer((u64)w * h * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
        transition(f.cmd, off_, Use::CopySrc);
        VkBufferImageCopy bc{0, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {w, h, 1}};
        vkCmdCopyImageToBuffer(f.cmd, off_.h, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.h, 1, &bc);
    }
    dev_.submit(VK_NULL_HANDLE, VK_NULL_HANDLE);
    dev_.nextFrame();
    if (rb.h) {
        dev_.waitIdle();
        rgba.assign(rb.map, rb.map + (size_t)w * h * 4);
        dev_.destroyNow(rb);
    }
    return true;
}

}  // namespace gb::render
