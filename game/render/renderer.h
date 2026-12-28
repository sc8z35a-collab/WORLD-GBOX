// 描画本体 "Projected Voxel Renderer"
#pragma once
#include <mutex>
#include <span>
#include <thread>

#include "engine/gfx/vk.h"
#include "game/art/art_ids.h"
#include "game/render/scene.h"
#include "game/render/ui_draw.h"

namespace gb::render {

using AssetFn = std::function<std::span<const u8>(const char* name)>;  // 常駐するメモリを返す

struct GpuStats {
    f32 gpuMs = 0, shadowMs = 0, sceneMs = 0, postMs = 0;
    int sprites = 0, chunks = 0, prims = 0;
};

class Renderer {
public:
    bool init(bool headless, bool validation, const gfx::SurfaceFn& surf, const AssetFn& assets, const std::vector<u8>& cache, std::string& err);
    void shutdown();
    gfx::Device& device() { return dev_; }

    // 表示先
    bool setWindow(u32 w, u32 h);  // 画面ができた・大きさが変わった
    void dropWindow() {
        if (dev_.dev) swap_.destroy(dev_);
    }
    void setSurface(VkSurfaceKHR s) { dev_.surface = s; }
    bool hasWindow() const { return swap_.valid(); }
    bool windowChanged() { return swap_.stale && swap_.changed(dev_); }  // 画面の向きが変わったので、setWindow をやり直す
    bool trace = false;                                                  // 1 枚ごとに、GPU がどこで時間を使ったかを記録に書く
    bool lost() const { return dev_.lost; }                              // GPU が止まった。描画を丸ごと作り直す
    u32 width() const { return outW_; }                                  // 論理的な (回転後の) 大きさ
    u32 height() const { return outH_; }

    // 設定
    void apply(const Settings& s);
    const Settings& settings() const { return set_; }
    bool loading() const { return next_ != nullptr; }
    f32 loadProgress() const;
    bool ready() const { return pack_ != nullptr; }
    void pumpLoading();  // 読み込みだけを進める (ヘッドレスと起動画面用)

    // マップ
    void newMap(int w, int h);
    void upload(const ChunkTiles& c);
    void upload(const ChunkStatics& c);
    void uploadOwner(const std::vector<u16>& zones);
    bool resident(int cx, int cy) const { return !slots_.empty() && slots_[(size_t)(cy * cw_ + cx)].slot >= 0; }
    void dropStatics();
    std::vector<vec4>& palette() { return pal_; }
    void setPalette(const u32* pal256) { std::memcpy(tabPal_, pal256, sizeof tabPal_); }
    void setTeam(int i, u32 c0, u32 c1) {
        if (i >= 0 && i < 2048) {
            tabTeam_[i][0] = c0;
            tabTeam_[i][1] = c1;
        }
    }

    // 重いときは自動で軽くする (Settings::autoScale)。画面へ出した 1 枚ごとに呼ぶ。gap: 前の 1 枚との間, budget: 目標の間 (ミリ秒)
    void balance(f32 gap, f32 budget);
    f32 scaleNow() const { return clamp(set_.scale * dyn_, .4f, 1.25f); }
    // 1 フレーム。false = 画面の作り直しが必要
    bool draw(const Scene& sc, const Draw2D& ui);
    bool drawOffscreen(const Scene& sc, const Draw2D& ui, u32 w, u32 h, std::vector<u8>& rgba);
    const art::SpriteDef* sprite(int id) const { return pack_ ? &pack_->defs[(size_t)id] : nullptr; }
    Font font;
    void loadIcons(Draw2D& d);
    void picture(int x, int y, int w, int h, const u32* px);  // PICS x PICS の置き場へ、小さな絵を入れる (Draw2D::pic で描く)
    GpuStats stats;

private:
    struct Blob {
        u32 kind, layer, mip, w, h, fmt;
        u64 off, zn, raw;
    };
    struct Pack {
        art::AtlasHeader h;
        std::vector<art::SpriteDef> defs;
        std::vector<Blob> blobs;
        std::span<const u8> data;
        gfx::Image img[6];
        gfx::Buffer sprBuf;
        std::vector<std::thread> workers;
        std::mutex m;
        std::vector<std::pair<int, std::vector<u8>>> readyQ;
        std::atomic<int> nextBlob{0}, inFlight{0};
        std::atomic<bool> stop{false};
        int done = 0;
    };
    struct Slot {
        int slot = -1, count = 0;
        u64 used = 0;
    };

    std::unique_ptr<Pack> openPack(bool hd);
    void stepLoad(VkCommandBuffer cmd);
    void freePack(std::unique_ptr<Pack>& p);
    void uploadIcons();
    void createStatic();
    void createTargets(u32 w, u32 h);
    void destroyTargets();
    void buildPipelines();
    void destroyPipelines();
    void flushUploads(VkCommandBuffer cmd);
    VkDescriptorSet srcSet(const gfx::Image& a, const gfx::Image& b);
    void bindGlobals(VkCommandBuffer cmd);
    void full(VkCommandBuffer cmd, VkPipeline p, const gfx::Image& a, const gfx::Image& b, const void* push);
    void record(VkCommandBuffer cmd, const Scene& sc, const Draw2D& ui, gfx::Image& out, int rot);
    void fillFrame(const Scene& sc, u32 rw, u32 rh);
    void stamp(VkCommandBuffer cmd, int i);
    // 調べるとき (trace): GPU が 1 段終わるごとにメモリへ印を置かせ、CPU から見張る。時刻の印を持たない描画部品でも、止まったときでも、どこにいるかが分かる
    enum Step : u32 { S_LOAD, S_HEIGHT, S_SWEEP, S_AO, S_LIGHT, S_REFLECT, S_OBJECTS, S_GROUND, S_PARTS, S_BLOOM, S_POST, S_COUNT };
    void crumb(VkCommandBuffer cmd, Step s);
    void watch(gfx::Frame& f);
    gfx::Buffer crumbs_;
    u32 crumbNo_ = 0;

    gfx::Device dev_;
    gfx::Swapchain swap_;
    AssetFn assets_;
    bool headless_ = false;
    Settings set_;
    f32 dyn_ = 1, balT_ = 0, calmT_ = 0, upT_ = 99, wait_ = 12;
    int balN_ = 0, lateN_ = 0;  // dyn_: 自動で下げた細かさ / calmT_: 遅れていない時間 / upT_: 上げてからの時間 / wait_: 次に上げてみるまで (秒)
    u32 outW_ = 0, outH_ = 0, rw_ = 0, rh_ = 0;
    std::unique_ptr<Pack> pack_, next_;
    bool wantHd_ = false;

    VkDescriptorSetLayout setL0_ = VK_NULL_HANDLE, setL1_ = VK_NULL_HANDLE;
    VkDescriptorPool pool_[gfx::FRAMES]{};
    VkPipelineLayout pl_ = VK_NULL_HANDLE;
    VkSampler sNear_ = VK_NULL_HANDLE, sLin_ = VK_NULL_HANDLE, sRep_ = VK_NULL_HANDLE;
    enum P {
        P_HEIGHT,
        P_HSTAT,
        P_HDYN,
        P_SWEEP,
        P_AO,
        P_LIGHT,
        P_SSTAT,
        P_SDYN,
        P_RSTAT,
        P_RDYN,
        P_TERRAIN,
        P_PART,
        P_BDOWN,
        P_BUP,
        P_COMP,
        P_UI,
        P_COUNT
    };
    VkPipeline pipe_[P_COUNT]{};
    bool pipesDirty_ = true;
    VkFormat outFmt_ = VK_FORMAT_R8G8B8A8_UNORM;

    // 地図
    int mw_ = 0, mh_ = 0, cw_ = 0, ch_ = 0;
    gfx::Image tile_, aux_, color_, owner_, zmax_, noise_, dummy_, dummyArr_, dummyU_, iconImg_, fontImg_, picImg_, off_;
    struct Pic {
        int x, y, w, h;
        std::vector<u32> px;
    };
    std::vector<Pic> pics_;
    std::vector<u8> zraw_;
    struct Copy {
        gfx::Image* img;
        u32 off, x, y, w, h, mip;
    };
    std::vector<Copy> copies_;
    u32 mapGen_ = 0;
    bool mapFresh_ = false;
    std::vector<ChunkTiles> pendTiles_;
    std::vector<u16> pendOwner_;
    std::vector<ivec2> zDirty_;

    // 静的な物体
    gfx::Buffer statBuf_;
    int slotCount_ = 0;
    std::vector<int> freeSlots_;
    std::vector<Slot> slots_;
    std::vector<int> slotOwner_;

    // 描画先
    gfx::Image scene_, depth_, msC_, msD_, light_, refl_, reflD_, h0_, sw_[2], ao_;
    std::vector<gfx::Image> bloom_, bloomU_;
    std::vector<u8> cpuFrame_;
    u32 uboOff_ = 0, tabOff_ = 0;
    u32 tabPal_[256]{}, tabTeam_[2048][4]{};
    std::vector<vec4> pal_;
    vec4 shRect_;
    int shTpt_ = 8, shW_ = 0, shH_ = 0;
    VkRect2D shSc_{};
    VkDescriptorSet curSet0_ = VK_NULL_HANDLE;
    std::vector<Draw2D::IconInfo> iconInfo_;
    std::vector<std::string> iconNames_;
};

}  // namespace gb::render
