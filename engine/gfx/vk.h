// Vulkan 1.3 の薄いラッパー。資源の生成・状態遷移・フレーム管理・パイプライン生成だけを受け持つ
#pragma once
#ifdef __ANDROID__
#define VK_USE_PLATFORM_ANDROID_KHR
#endif
#include <vulkan/vulkan.h>

#include "engine/core/base.h"

namespace gb::gfx {

constexpr int FRAMES = 2;  // 同時に進めるフレーム数

struct Buffer {
    VkBuffer h = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    u8* map = nullptr;
    u64 size = 0;
};

struct Image {
    VkImage h = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkFormat fmt = VK_FORMAT_UNDEFINED;
    u32 w = 0, ht = 0, layers = 1, mips = 1;
    VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    // 現在の状態 (画像全体でひとつ)
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkPipelineStageFlags2 stage = VK_PIPELINE_STAGE_2_NONE;
    VkAccessFlags2 access = 0;
    explicit operator bool() const { return h != VK_NULL_HANDLE; }
};

struct ImageDesc {
    u32 w = 1, h = 1;
    VkFormat fmt = VK_FORMAT_R8G8B8A8_UNORM;
    VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    u32 layers = 1, mips = 1, samples = 1;
    bool array = false;      // 1 層でも 2D_ARRAY として見せる
    bool transient = false;  // タイルメモリだけに置く (MSAA・深度)
};

enum class Blend : u8 { Opaque, Alpha, Premul, Add, Max };

struct PipelineDesc {
    std::string_view vs, fs;             // 埋め込みシェーダー名 (例 "sprite.vert")
    VkFormat color = VK_FORMAT_UNDEFINED;
    VkFormat depth = VK_FORMAT_UNDEFINED;
    Blend blend = Blend::Opaque;
    bool depthTest = false, depthWrite = false;
    VkCompareOp cmp = VK_COMPARE_OP_LESS_OR_EQUAL;
    u32 samples = 1;
    bool alphaToCoverage = false;
    bool strip = false;                  // TRIANGLE_STRIP (4 頂点の板)
    std::array<u32, 4> spec{0, 0, 0, 0};  // 特殊化定数 0..3
};

struct Caps {
    std::string name;
    u32 api = 0, driver = 0, vendor = 0;
    bool astc = false, bc = false, integrated = false;
    f32 aniso = 1, timestampNs = 0;
    u32 maxSamples = 1;
    VkDeviceSize ssboAlign = 64, uboAlign = 256;
};

using SurfaceFn = std::function<VkSurfaceKHR(VkInstance)>;

struct Frame {
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkSemaphore acquire = VK_NULL_HANDLE;
    Buffer ring;
    u64 ringPos = 0;
    VkQueryPool queries = VK_NULL_HANDLE;
    u32 queryCount = 0, queryDone = 0;                                    // queryDone: 前の回に書かれた数 (いま読める)
    std::vector<std::function<void()>> trash;  // このフレームが GPU で終わってから実行
};

struct RingAlloc { u8* p = nullptr; u32 off = 0; };

class Device {
public:
    bool init(bool headless, bool validation, const SurfaceFn& surf, std::string& err);
    void shutdown();

    // 資源
    Buffer createBuffer(u64 size, VkBufferUsageFlags usage, bool host);
    Image createImage(const ImageDesc& d);
    VkImageView createView(const Image& im, u32 baseMip, u32 mips, bool array);
    void destroyNow(Buffer& b);
    void destroyNow(Image& i);
    void destroyLater(Buffer& b);  // 使用中かもしれない資源は GPU が終わってから消す
    void destroyLater(Image& i);
    void later(std::function<void()> f) { cur().trash.push_back(std::move(f)); }

    VkPipelineLayout createLayout(std::initializer_list<VkDescriptorSetLayout> sets, u32 pushBytes);
    VkPipeline createPipeline(const PipelineDesc& d, VkPipelineLayout layout);

    // フレーム
    Frame& cur() { return frames_[frameNo_ % FRAMES]; }
    int slot() const { return (int)(frameNo_ % FRAMES); }
    Frame& beginFrame();                    // 前回の同スロットの完了を待ち、コマンド記録を始める
    void submit(VkSemaphore wait, VkSemaphore signal);
    void nextFrame() { frameNo_++; }
    u64 frameNo() const { return frameNo_; }
    RingAlloc ring(u64 bytes, u64 align);
    void waitIdle() { if (dev) vkDeviceWaitIdle(dev); }
    void setRingSize(u64 bytes) { ringSize_ = bytes; }

    // 1 回きりの転送 (起動時やヘッドレスの読み戻し)
    void immediate(const std::function<void(VkCommandBuffer)>& f);

    // パイプラインキャッシュ
    void loadCache(const std::vector<u8>& data) { cacheData_ = data; }
    std::vector<u8> saveCache();

    VkInstance inst = VK_NULL_HANDLE;
    VkPhysicalDevice pd = VK_NULL_HANDLE;
    VkDevice dev = VK_NULL_HANDLE;
    VkQueue q = VK_NULL_HANDLE;
    u32 qf = 0;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    Caps caps;
    bool lost = false;
    std::function<void(int)> onSlow;                                      // 1 枚が 3・6・12・24… 秒たっても終わらないときに呼ばれる

private:
    u32 memType(u32 bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags avoid = 0);
    Frame frames_[FRAMES];
    u64 frameNo_ = 0, ringSize_ = 48u << 20;
    VkPhysicalDeviceMemoryProperties mp_{};
    VkPipelineCache cache_ = VK_NULL_HANDLE;
    std::vector<u8> cacheData_;
    VkDebugUtilsMessengerEXT dbg_ = VK_NULL_HANDLE;
    VkCommandPool immPool_ = VK_NULL_HANDLE;
};

// 画像の状態遷移
enum class Use : u8 { Sample, Color, Depth, CopyDst, CopySrc, Present };
void transition(VkCommandBuffer cmd, Image& im, Use u, bool discard = false);
void transition(VkCommandBuffer cmd, std::initializer_list<std::pair<Image*, Use>> list);

// 描画先。clear が null なら load / dontCare
struct Target {
    Image* color = nullptr;
    Image* resolve = nullptr;
    Image* depth = nullptr;
    bool clear = false, load = false, keep = false;                       // load: 前の続きから描く / keep: 奥行きも残す (続きを描くため)
    vec4 clearColor{0, 0, 0, 0};
    f32 clearDepth = 1.f;
};
void beginRender(VkCommandBuffer cmd, const Target& t);

// 表示先 (Android のウィンドウ、またはヘッドレスの画像)
class Swapchain {
public:
    bool create(Device& d, u32 w, u32 h, bool vsync = true);
    void destroy(Device& d);
    // -1 = 作り直しが必要 (late なら、待てば出せる)
    int acquire(Device& d, VkSemaphore sem);
    bool present(Device& d, u32 index);
    VkSemaphore renderDone(u32 i) const { return done_[i]; }
    Image& image(u32 i) { return imgs_[i]; }
    u32 count() const { return (u32)imgs_.size(); }
    u32 w = 0, h = 0;           // 画像の大きさ (回転前)
    int rot = 0;                // 画面の回転 (0/1/2/3 = 0/90/180/270 度)
    VkFormat fmt = VK_FORMAT_UNDEFINED;
    bool valid() const { return sc_ != VK_NULL_HANDLE; }
    bool late = false;          // 前の acquire() は、時間切れなだけ (作り直さなくてよい)
    bool stale = false;         // 「いまの画面に合っていない」と言われた (向きが 180 度変わったときなど)
    bool changed(Device& d);    // 本当に向きか大きさが変わっているか

private:
    VkSwapchainKHR sc_ = VK_NULL_HANDLE;
    std::vector<Image> imgs_;
    std::vector<VkSemaphore> done_;
};

// 埋め込み SPIR-V (tools/gen_shaders.py が作る)
struct ShaderBlob { std::string_view name; const u32* code; size_t bytes; };
extern const ShaderBlob SHADERS[];
extern const int SHADER_COUNT;

u32 formatBlockBytes(VkFormat f, u32& bx, u32& by);  // 1 ブロックのバイト数と大きさ
const char* resultName(VkResult r);
#define VKC(x) do { VkResult r_ = (x); if (GB_UNLIKELY(r_ != VK_SUCCESS)) ::gb::fatal("%s -> %s (%s:%d)", #x, ::gb::gfx::resultName(r_), __FILE__, __LINE__); } while (0)

}  // namespace gb::gfx
