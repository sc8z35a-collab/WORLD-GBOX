// Android の入口。
//   画面の流れ (Java) は、用事を列に入れて起こすだけ。待つのは、画面を手放すときと、外へ出るときだけ
//   描画の流れ 1 本が、アプリと描画を全部持つ。画面が光る合図 (Choreographer) に合わせて 1 枚ずつ作る
//   世界の計算は app::Host の中の別の流れ。画面がなくても進む (WorldService が見守る)
#include <android/asset_manager_jni.h>
#include <android/choreographer.h>
#include <android/looper.h>
#include <android/native_window_jni.h>
#include <jni.h>
#include <malloc.h>
#include <sys/resource.h>
#include <sys/system_properties.h>
#include <unistd.h>

#include <deque>
#include <future>
#include <map>

#include "game/app/app.h"
#include "game/app/save.h"
#include "game/sim/data.h"
#include "platform/android/perf.h"
#include "platform/android/sound.h"

namespace gb::droid {
namespace {

JavaVM* vm = nullptr;
jclass nat = nullptr;
jmethodID upId = nullptr;
enum Up { U_ASK, U_BUZZ, U_PHONE, U_LEAVE, U_SHARE, U_BRING, U_COPY, U_RATE, U_READY, U_FAIL, U_LOADING };  // Native.java の up() と同じ順番

// Java の文字は UTF-16。絵文字や漢字がこわれないよう、自分で変える
jstring toJava(JNIEnv* e, const std::string& s) {
    std::vector<jchar> o;
    o.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        const u8 c = (u8)s[i];
        int n = c < 0x80 ? 1 : (c >> 5 == 6 ? 2 : (c >> 4 == 14 ? 3 : (c >> 3 == 30 ? 4 : 1)));
        if (i + (size_t)n > s.size()) break;
        u32 v = n == 1 ? c : c & (0xffu >> (n + 1));
        for (int k = 1; k < n; k++) v = v << 6 | ((u8)s[i + (size_t)k] & 63);
        i += (size_t)n;
        if (v < 0x10000)
            o.push_back((jchar)v);
        else {
            v -= 0x10000;
            o.push_back((jchar)(0xd800 + (v >> 10)));
            o.push_back((jchar)(0xdc00 + (v & 1023)));
        }
    }
    return e->NewString(o.data(), (jsize)o.size());
}
std::string fromJava(JNIEnv* e, jstring s) {
    std::string o;
    if (!s) return o;
    const jsize n = e->GetStringLength(s);
    const jchar* p = e->GetStringChars(s, nullptr);
    if (!p) return o;
    for (jsize i = 0; i < n; i++) {
        u32 v = p[i];
        if (v >= 0xd800 && v < 0xdc00 && i + 1 < n && p[i + 1] >= 0xdc00 && p[i + 1] < 0xe000)
            v = 0x10000 + ((v - 0xd800) << 10) + (p[++i] - 0xdc00u);
        if (v < 0x80)
            o += (char)v;
        else if (v < 0x800) {
            o += (char)(0xc0 | v >> 6);
            o += (char)(0x80 | (v & 63));
        } else if (v < 0x10000) {
            o += (char)(0xe0 | v >> 12);
            o += (char)(0x80 | (v >> 6 & 63));
            o += (char)(0x80 | (v & 63));
        } else {
            o += (char)(0xf0 | v >> 18);
            o += (char)(0x80 | (v >> 12 & 63));
            o += (char)(0x80 | (v >> 6 & 63));
            o += (char)(0x80 | (v & 63));
        }
    }
    e->ReleaseStringChars(s, p);
    return o;
}

struct Msg {
    enum K : u8 {
        Window,
        Gone,
        Layout,
        Down,
        Move,
        Up,
        Cancel,
        Back,
        Leave,
        Enter,
        Halt,
        Battery,
        Answer,
        Brought,
        Say,
        Trim,
        Save,
        Ears
    } k = Cancel;
    int a = 0, b = 0;
    f32 v[8]{};
    std::string s;
    ANativeWindow* win = nullptr;
    std::shared_ptr<std::promise<int>> done;
};

class Engine {
public:
    void start(AAssetManager* am, std::string dir, std::string cache, std::string device, bool outside, bool stopped) {
        assets_ = am;
        dir_ = std::move(dir);
        cache_ = std::move(cache);
        device_ = std::move(device);
        crash_ = lastCrash(dir_ + "/crash.txt");
        watchCrash(dir_ + "/crash.txt");
        std::promise<void> up;
        auto f = up.get_future();
        std::thread([this, &up, outside, stopped] { run(up, outside, stopped); }).detach();
        f.wait();
    }
    void post(Msg m) {
        {
            std::lock_guard l(m_);
            q_.push_back(std::move(m));
        }
        if (looper_) ALooper_wake(looper_);
    }
    int call(Msg m, int sec = 4) {
        auto p = std::make_shared<std::promise<int>>();
        auto f = p->get_future();
        m.done = std::move(p);
        post(std::move(m));
        return f.wait_for(std::chrono::seconds(sec)) == std::future_status::ready ? f.get() : -1;
    }  // 終わるまで待つ
    app::Host& host() { return app_->host(); }

private:
    AAssetManager* assets_ = nullptr;
    std::string dir_, cache_, device_, crash_;
    std::mutex m_;
    std::deque<Msg> q_;
    ALooper* looper_ = nullptr;
    AChoreographer* chor_ = nullptr;
    JNIEnv* env_ = nullptr;
    std::unique_ptr<app::App> app_;
    std::unique_ptr<render::Renderer> r_;
    VkSurfaceKHR surf_ = VK_NULL_HANDLE;
    ANativeWindow* win_ = nullptr;
    u32 w_ = 0, h_ = 0;
    Perf perf_;
    Speaker spk_;
    int ears_ = 3;
    bool visible_ = false, posted_ = false, tick_ = false, shown_ = false, cacheSaved_ = false, broken_ = false, loading_ = false;
    i64 frameNs_ = 0, periodNs_ = 0;
    f64 next_ = 0, last_ = 0, closeAt_ = 0, readyAt_ = 0;
    int fps_ = 0;
    std::map<std::string, AAsset*> open_;

    void java(Up what, int n = 0, const std::string& a = {}, const std::string& b = {}) {
        if (!env_) return;
        jstring x = toJava(env_, a), y = toJava(env_, b);
        env_->CallStaticVoidMethod(nat, upId, (jint)what, (jint)n, x, y);
        if (env_->ExceptionCheck()) {
            env_->ExceptionDescribe();
            env_->ExceptionClear();
        }
        env_->DeleteLocalRef(x);
        env_->DeleteLocalRef(y);
    }
    std::span<const u8> asset(const char* n) {  // 圧縮していないので、ファイルをそのままメモリに映して使う。閉じない
        AAsset*& a = open_[n];
        if (!a) a = AAssetManager_open(assets_, n, AASSET_MODE_BUFFER);
        if (!a) return {};
        const void* p = AAsset_getBuffer(a);
        return p ? std::span<const u8>((const u8*)p, (size_t)AAsset_getLength64(a)) : std::span<const u8>{};
    }

    // ---- 描画を作る・片づける
    VkSurfaceKHR surfaceOf(VkInstance i) {
        VkAndroidSurfaceCreateInfoKHR ci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
        ci.window = win_;
        VkSurfaceKHR s = VK_NULL_HANDLE;
        if (const VkResult e = vkCreateAndroidSurfaceKHR(i, &ci, nullptr, &s)) logf("vkCreateAndroidSurfaceKHR: %s", gfx::resultName(e));
        return s;
    }
    bool openRenderer() {
        const f64 t = nowSec();
        std::vector<u8> pipes;
        app::readFile(cache_ + "/pipes.bin", pipes);
        auto n = std::make_unique<render::Renderer>();
        std::string err;
        perf_.spike("open");
        if (!n->init(false, false, [this](VkInstance i) { return surf_ = surfaceOf(i); }, [this](const char* a) { return asset(a); }, pipes, err)) {
            broken_ = true;
            java(U_FAIL, 0, err);
            return false;
        }
        char on[PROP_VALUE_MAX] = "";
        __system_property_get("debug.gbox.trace", on);
        n->trace = on[0] == '1';  // 調べるとき: adb shell setprop debug.gbox.trace 1
        r_ = std::move(n);
        cacheSaved_ = false;
        app_->attach(*r_);
        logf("描画を用意した: %.0f ミリ秒", (nowSec() - t) * 1000);
        return true;
    }
    void keepPipes() {
        if (!r_ || cacheSaved_) return;
        const auto d = r_->device().saveCache();
        if (!d.empty()) {
            app::writeFile(cache_ + "/pipes.bin", d.data(), d.size());
            cacheSaved_ = true;
        }
    }
    void closeRenderer() {
        if (!r_) return;
        keepPipes();
        app_->detach();
        r_->shutdown();
        r_.reset();
        surf_ = VK_NULL_HANDLE;
        closeAt_ = 0;
        mallopt(M_PURGE, 0);
        logf("描画を片づけた");
    }
    void dropWindow() {
        if (r_) {
            r_->dropWindow();
            if (surf_) vkDestroySurfaceKHR(r_->device().inst, surf_, nullptr);
            surf_ = VK_NULL_HANDLE;
            r_->setSurface(VK_NULL_HANDLE);
        }
        perf_.window(nullptr);
        if (win_) ANativeWindow_release(win_);
        win_ = nullptr;
    }
    void takeWindow(ANativeWindow* w, int ww, int hh) {
        if (w == win_)
            ANativeWindow_release(w);
        else {
            dropWindow();
            win_ = w;
            if (r_) {
                surf_ = surfaceOf(r_->device().inst);
                r_->setSurface(surf_);
            }
            ANativeWindow_setProducerThrottlingEnabled(win_, false);
            perf_.window(win_);
            fps_ = 0;
            shown_ = false;
        }
        w_ = (u32)ww;
        h_ = (u32)hh;
        if (!r_ && !broken_) openRenderer();
        if (r_ && surf_) r_->setWindow(w_, h_);
    }

    // ---- 用事
    void drain() {
        for (;;) {
            Msg m;
            {
                std::lock_guard l(m_);
                if (q_.empty()) return;
                m = std::move(q_.front());
                q_.pop_front();
            }
            int out = 0;
            app::App& a = *app_;
            const vec2 p{m.v[0], m.v[1]};
            switch (m.k) {
                case Msg::Window: takeWindow(m.win, m.a, m.b); break;
                case Msg::Gone: dropWindow(); break;
                case Msg::Layout: a.resize(m.v[0], m.v[1], m.v[2], {m.v[3], m.v[4], m.v[0] - m.v[3] - m.v[5], m.v[1] - m.v[4] - m.v[6]}); break;
                case Msg::Down: a.down(m.a, p); break;
                case Msg::Move: a.move(m.a, p); break;
                case Msg::Up: a.up(m.a, p); break;
                case Msg::Cancel: a.cancel(); break;
                case Msg::Back:
                    if (!a.back()) java(U_LEAVE);
                    break;
                case Msg::Leave:
                    visible_ = false;
                    out = a.pause(m.a != 0);
                    closeAt_ = nowSec() + 30;
                    perf_.outside(true);
                    break;
                case Msg::Enter:
                    visible_ = true;
                    closeAt_ = 0;
                    last_ = 0;
                    next_ = 0;
                    perf_.outside(false);
                    a.heat(1);
                    a.resume();
                    break;
                case Msg::Halt: a.halt(); break;
                case Msg::Battery: a.battery(m.a, m.b != 0); break;
                case Msg::Answer: a.answer(m.a != 0, m.s); break;
                case Msg::Brought: a.brought(m.s); break;
                case Msg::Say: a.say(m.s, m.a != 0); break;
                case Msg::Trim:
                    if (!visible_) closeAt_ = nowSec();
                    break;
                case Msg::Ears:
                    if (m.a < 0) {
                        spk_.cut();
                        break;
                    }
                    if (m.a & 4 && ears_ & 1 && a.config().master > 0)
                        a.say("イヤホンがはずれたので、音を止めました。音量ボタンを押すと、また鳴ります", true);
                    ears_ = m.a & 3;
                    a.sound().music((ears_ & 2) != 0);
                    break;  // 1 鳴らしてよい, 2 音楽も, 4 イヤホンが抜けた / 負: 出口が切れた
                case Msg::Save:
                    if (a.playing()) {
                        a.host().save(app::SK_AWAY, 1, true);
                        a.host().flushSaves(3);
                    }
                    break;
            }
            if (m.done) m.done->set_value(out);
        }
    }

    // ---- 1 枚
    static void onVsync(const AChoreographerFrameCallbackData* d, void* u) {
        auto& e = *(Engine*)u;
        e.posted_ = false;
        e.tick_ = true;
        e.frameNs_ = AChoreographerFrameCallbackData_getFrameTimeNanos(d);
    }
    static void onRate(int64_t period, void* u) { ((Engine*)u)->periodNs_ = period; }
    void frame() {
        const f64 t = (f64)frameNs_ * 1e-9;
        const int fps = tmin(app_->config().gfx.fps, perf_.capFps);
        if (fps != fps_) {
            fps_ = fps;
            ANativeWindow_setFrameRateWithChangeStrategy(
                win_, (f32)fps, ANATIVEWINDOW_FRAME_RATE_COMPATIBILITY_DEFAULT, ANATIVEWINDOW_CHANGE_FRAME_RATE_ONLY_IF_SEAMLESS);
            perf_.target((i64)(1e9 / fps));
            java(U_RATE, fps);
            next_ = 0;
        }
        const f64 step = 1. / fps;
        if (t + .0016 < next_) return;
        next_ += step;
        if (next_ < t) next_ = t + step;  // 決めた枚数より速く光る画面では、合図をとばす
        const i64 c0 = (i64)nowNs();
        const f32 dt = last_ > 0 ? (f32)tmax(t - last_, .0005) : (f32)step;
        const bool fresh = last_ <= 0;
        last_ = t;
        app_->frame(t, dt);
        if (app_->jolt > .35f && app_->config().buzz) java(U_BUZZ, app_->jolt > .8f ? 2 : 1);
        const i64 c1 = (i64)nowNs();
        if (!r_->draw(app_->scene(), app_->ui())) {
            if (r_->lost()) {
                logf("GPU が止まりました。描画を作り直します");
                closeRenderer();
                if (win_) {
                    openRenderer();
                    if (r_) r_->setWindow(w_, h_);
                }
                return;
            }
            if (surf_) r_->setWindow(w_, h_);
        } else if (r_->windowChanged())
            r_->setWindow(w_, h_);
        if (!fresh) {
            r_->balance(dt * 1000, (f32)step * 1000);
            perf_.frame(frameNs_, (i64)nowNs() - c0, (i64)(r_->stats.gpuMs * 1e6f));
        }
        (void)c1;
        if (const bool l = r_->loading(); l != loading_) {
            loading_ = l;
            java(U_LOADING, l);
        }
        if (r_->ready()) {
            if (!shown_) {
                shown_ = true;
                java(U_READY);
            }
            if (readyAt_ <= 0) readyAt_ = t;
            if (!cacheSaved_ && t - readyAt_ > 12) keepPipes();
        } else
            readyAt_ = 0;
    }

    void run(std::promise<void>& up, bool outside, bool stopped) {
        pthread_setname_np(pthread_self(), "gbox-draw");
        setpriority(PRIO_PROCESS, 0, -8);
        JavaVMAttachArgs at{JNI_VERSION_1_6, "gbox-draw", nullptr};
        vm->AttachCurrentThread(&env_, &at);
        looper_ = ALooper_prepare(0);
        chor_ = AChoreographer_getInstance();
        AChoreographer_registerRefreshRateCallback(chor_, onRate, this);
        if (!sim::loadData([this](const char* n) {
                const auto d = asset((std::string("data/") + n).c_str());
                return std::string((const char*)d.data(), d.size());
            })) {
            broken_ = true;
            java(U_FAIL, 0, "データを読めません");
        }
        app_ = std::make_unique<app::App>();
        app::Platform p;
        p.dir = dir_;
        p.ask = [this](const std::string& t, const std::string& s, int n) { java(U_ASK, n, t, s); };
        p.buzz = [this](int k) {
            if (app_->config().buzz) java(U_BUZZ, k);
        };
        p.phone = [this](app::Phone k) { java(U_PHONE, (int)k); };
        p.leave = [this] { java(U_LEAVE); };
        p.share = [this](const std::string& f, const std::string& n) { java(U_SHARE, 0, f, n); };
        p.bring = [this] { java(U_BRING); };
        p.copy = [this](const std::string& s) { java(U_COPY, 0, s); };
        p.report = [this] { return report(); };
        const int cores = (int)std::thread::hardware_concurrency();
        app_->init(std::move(p), clamp(cores - 3, 2, 5), outside, stopped);
        for (int i = 0; i < 200 && app_->host().threads().size() < 2; i++) usleep(1000);
        perf_.start(gettid(), app_->host().threads());
        spk_.init(&app_->sound().mix, [this] {
            Msg m;
            m.k = Msg::Ears;
            m.a = -1;
            post(std::move(m));
        });
        bool fading = false;
        up.set_value();
        for (;;) {
            int wait = -1;
            if (r_ && !visible_ && closeAt_ > 0)
                wait = (int)clamp((closeAt_ - nowSec()) * 1000 + 1, 0., 60000.);
            else if (app_->away())
                wait = 10000;
            else if (visible_ && win_ && r_ && !r_->hasWindow())
                wait = 60;
            if (fading) wait = wait < 0 ? 15 : tmin(wait, 15);
            ALooper_pollOnce(tick_ ? 0 : wait, nullptr, nullptr, nullptr);
            drain();
            fading = spk_.poll(visible_ && ears_ & 1 && app_->config().master > 0, nowSec());  // 画面の外では鳴らさない
            const bool live = visible_ && win_ && r_ && surf_ && r_->hasWindow();
            if (live && !posted_) {
                posted_ = true;
                AChoreographer_postVsyncCallback(chor_, onVsync, this);
            }  // 次の合図を先に頼んでおく
            if (tick_) {
                tick_ = false;
                if (live) frame();
            }
            if (visible_ && win_ && r_ && surf_ && !r_->hasWindow()) {
                r_->setWindow(w_, h_);
                if (!r_->hasWindow()) usleep(50000);
            }
            if (r_ && !visible_ && closeAt_ > 0 && nowSec() >= closeAt_) closeRenderer();  // 画面の外では、絵のメモリを全部返す
            if (perf_.poll(nowSec())) {
                logf("%s", perf_.text().c_str());
                app_->heat(perf_.heat);
            }
        }
    }
    std::string report() {
        std::string o = perf_.text() + fmt(" ・ 画面 %.0f Hz\n", periodNs_ > 0 ? 1e9 / (f64)periodNs_ : 0.);
        std::vector<u8> b;
        long rss = 0, swap = 0, anon = 0;
        if (FILE* f = fopen("/proc/self/status", "r")) {
            char l[256];
            while (fgets(l, sizeof l, f)) {
                sscanf(l, "VmRSS: %ld", &rss);
                sscanf(l, "RssAnon: %ld", &anon);
                sscanf(l, "VmSwap: %ld", &swap);
            }
            fclose(f);
        }
        o += fmt("メモリ %ld MB (自分の分 %ld ・ 退避 %ld)\n", rss >> 10, anon >> 10, swap >> 10);
        if (r_) {
            const auto& c = r_->device().caps;
            o += fmt("%s ・ Vulkan %u.%u.%u ・ ドライバー %x\n", c.name.c_str(), VK_API_VERSION_MAJOR(c.api), VK_API_VERSION_MINOR(c.api),
                VK_API_VERSION_PATCH(c.api), c.driver);
        }
        o += spk_.text() + "\n" + device_ + "\n";
        if (!crash_.empty()) o += "前に落ちたときの記録:\n" + crash_;
        return o;
    }
};
Engine* eng = nullptr;  // 作ったら、アプリが終わるまで消さない
Msg msg(Msg::K k, int a = 0, int b = 0) {
    Msg m;
    m.k = k;
    m.a = a;
    m.b = b;
    return m;
}

}  // namespace
}  // namespace gb::droid

using namespace gb;
using namespace gb::droid;
#define J(ret, name) extern "C" JNIEXPORT ret JNICALL Java_app_worldgbox_Native_##name
J(void, start)(JNIEnv* e, jclass, jobject am, jstring dir, jstring cache, jstring device, jboolean outside, jboolean stopped) {
    if (eng) return;
    Engine* n = new Engine;
    n->start(AAssetManager_fromJava(e, e->NewGlobalRef(am)), fromJava(e, dir), fromJava(e, cache), fromJava(e, device), outside, stopped);
    eng = n;
}
J(void, surface)(JNIEnv* e, jclass, jobject s, jint w, jint h) {
    if (!eng) return;
    Msg m = msg(Msg::Window, w, h);
    m.win = ANativeWindow_fromSurface(e, s);
    if (m.win) eng->post(std::move(m));
}
J(void, surfaceGone)(JNIEnv*, jclass) {
    if (eng) eng->call(msg(Msg::Gone));
}
J(void, layout)(JNIEnv*, jclass, jint w, jint h, jfloat dp, jint l, jint t, jint r, jint b) {
    if (!eng) return;
    Msg m = msg(Msg::Layout);
    const f32 v[7] = {(f32)w, (f32)h, dp, (f32)l, (f32)t, (f32)r, (f32)b};
    std::copy(v, v + 7, m.v);
    eng->post(std::move(m));
}
J(void, touch)(JNIEnv*, jclass, jint kind, jint id, jfloat x, jfloat y) {
    if (!eng) return;
    Msg m = msg(kind == 0 ? Msg::Down : (kind == 1 ? Msg::Move : Msg::Up), id);
    m.v[0] = x;
    m.v[1] = y;
    eng->post(std::move(m));
}
J(void, cancel)(JNIEnv*, jclass) {
    if (eng) eng->post(msg(Msg::Cancel));
}
J(void, back)(JNIEnv*, jclass) {
    if (eng) eng->post(msg(Msg::Back));
}
J(jboolean, leave)(JNIEnv*, jclass, jboolean brief) { return eng && eng->call(msg(Msg::Leave, brief)) == 1; }
J(void, enter)(JNIEnv*, jclass) {
    if (eng) eng->post(msg(Msg::Enter));
}
J(void, halt)(JNIEnv*, jclass) {
    if (eng) eng->call(msg(Msg::Halt));
}
J(void, battery)(JNIEnv*, jclass, jint pct, jboolean charging) {
    if (eng) eng->post(msg(Msg::Battery, pct, charging));
}
J(void, answer)(JNIEnv* e, jclass, jboolean ok, jstring s) {
    if (!eng) return;
    Msg m = msg(Msg::Answer, ok);
    m.s = fromJava(e, s);
    eng->post(std::move(m));
}
J(void, brought)(JNIEnv* e, jclass, jstring s) {
    if (!eng) return;
    Msg m = msg(Msg::Brought);
    m.s = fromJava(e, s);
    eng->post(std::move(m));
}
J(void, say)(JNIEnv* e, jclass, jstring s, jboolean ok) {
    if (!eng) return;
    Msg m = msg(Msg::Say, ok);
    m.s = fromJava(e, s);
    eng->post(std::move(m));
}
J(void, ears)(JNIEnv*, jclass, jint bits) {
    if (eng) eng->post(msg(Msg::Ears, bits));
}
J(void, trim)(JNIEnv*, jclass) {
    if (eng) eng->post(msg(Msg::Trim));
}
J(void, save)(JNIEnv*, jclass) {
    if (eng) eng->call(msg(Msg::Save));
}
J(jstring, name)(JNIEnv* e, jclass) { return toJava(e, eng ? eng->host().status().name : std::string()); }
J(jstring, line)(JNIEnv* e, jclass) {
    return toJava(e, eng && eng->host().outside() ? eng->host().lines() : std::string());
}  // 画面の外で進んでいないときは空

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* v, void*) {
    vm = v;
    JNIEnv* e = nullptr;
    if (v->GetEnv((void**)&e, JNI_VERSION_1_6) != JNI_OK) return JNI_ERR;
    jclass c = e->FindClass("app/worldgbox/Native");
    if (!c) return JNI_ERR;
    nat = (jclass)e->NewGlobalRef(c);
    upId = e->GetStaticMethodID(nat, "up", "(IILjava/lang/String;Ljava/lang/String;)V");
    return upId ? JNI_VERSION_1_6 : JNI_ERR;
}
