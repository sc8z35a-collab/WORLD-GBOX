// アプリ本体。計算の流れ (Host) と描画 (Renderer) の間に立ち、カメラ・指の操作・画面の部品をまとめる
// 描画の流れの中だけで使う。画面へ出すか、絵として写すかは外側 (Android / 検証用プログラム) が選ぶ
#pragma once
#include <deque>
#include <functional>
#include <thread>

#include "game/app/config.h"
#include "game/app/host.h"
#include "game/audio/sound.h"
#include "game/render/renderer.h"
#include "game/sim/powers.h"
#include "game/ui/docview.h"
#include "game/view/view.h"

namespace gb::app {

enum class Phone : u8 { Battery, AutoStart, Recents, Notify };  // スマホの設定の、どの画面を開くか

struct Platform {                                                                            // 外側にしてもらうこと。なくても動く
    std::string dir;                                                                         // 書きこめる所
    std::function<void(const std::string& title, const std::string& text, int maxLen)> ask;  // 文字を入れる窓を出す。答えは App::answer で返す
    std::function<void(int strength)> buzz;                                                  // 手ごたえ 0 軽い 1 ふつう 2 強い
    std::function<void(Phone)> phone;
    std::function<void()> leave;  // スマホの設定を開く / アプリを閉じる
    std::function<void(const std::string& path, const std::string& name)> share;
    std::function<void()> bring;  // セーブを書き出す / 外のセーブを取りこむ (App::brought で返る)
    std::function<std::string()> report;
    std::function<void(const std::string&)> copy;  // 動きの記録を文にする / 文をコピーする
};

using audio::Snd;
using audio::Heard;

class App {
public:
    ~App();
    void init(Platform p, int workers, bool outside = false,
        bool stopped =
            false);  // 計算の流れを始める。描画はまだなくてよい。outside: 画面なしで続きを進める / stopped: 前は、通知の「停止」などで止められた
    void attach(render::Renderer& r);
    void detach() { r_ = nullptr; }  // 描画ができた・作り直した (地面を全部もらい直す) / 片づける前
    bool attached() const { return r_ != nullptr; }
    void resize(f32 w, f32 h, f32 dp, render::Rect safe);  // 画素, 1dp の画素数, 切り欠きや操作の帯をよけた四角
    void down(int id, vec2 p);
    void move(int id, vec2 p);
    void up(int id, vec2 p);
    void cancel();
    bool back();  // 戻る。false = もう閉じる物がない
    void answer(bool ok, const std::string& s);
    void brought(const std::string& path);
    void say(const std::string& text, bool ok) { toast(text, ok ? "save" : "trash", ok ? 0x6fd39a : 0xf07a6a); }  // say: 外側の用事の結果を画面に出す
    void frame(f64 now, f32 dt);  // 1 画面ぶんの場面と、部品の並びを作る
    const render::Scene& scene() const { return sc_; }
    const render::Draw2D& ui() const { return k_.d; }

    bool pause(bool brief = false);
    void resume();  // 画面の外へ (true = 計算を続けている。brief: 書類選びなど、すぐ戻る用事) / 戻った
    void halt();
    void battery(int percent, bool charging);  // 画面の外の計算を止める (通知の「停止」) / 電池の残り
    void quit(f64 maxSec);                     // 保存して終わる
    std::string report() const;                // 動きの記録 (速さ・大きさ・機種)
    Host& host() { return host_; }
    Config& config() { return cfg_; }
    void heat(f32 k) { host_.heat(k); }
    bool away() const { return away_; }
    bool playing() const { return scr_ == Scr::Play; }
    std::vector<Snd> sounds;
    std::vector<Heard> heard;
    f32 jolt = 0;                             // このフレームの音と、強い衝撃
    audio::Sound& sound() { return sound_; }  // 鳴らす所。外側は sound().mix.render() で音を取り出す

    // 検証用プログラムから使う
    void open(const ui::PageReq& q) { push({Sheet::Page, q}); }
    render::Camera& camera() { return cam_; }
    bool settled() const;
    const ui::Kit& kit() const { return k_; }
    bool pick(const std::string& power);
    u32 firstUid() const;
    void openSave(const std::string& path) {
        depart();
        host_.load(path);
    }

private:
    enum class Scr : u8 { Title, Play };
    struct Sheet {
        enum K : u8 { Page, Menu, New, Saves, Settings, Lapse, Guide, Map, Tools } k = Page;
        ui::PageReq q;
        bool operator==(const Sheet&) const = default;
    };
    struct Tool {
        int i = -1;
        f32 r = 4;
        int strength = 3, count = 1, level = 1, size = 3, mode = 0, wait = 6;
        i32 a = -1;
        vec2 at;
        bool half = false;
    };  // i: powers() の番号 / half: 1 つ目を選んだ。a, at: その相手と場所
    struct Finger {
        int id;
        vec2 p0, p;
        f64 t0;
    };
    struct Toast {
        std::string text, icon;
        f64 t0;
        f32 life;
        u32 col;
        vec2 at{-1, -1};
        u32 id = 0;
        int kind = 0;
    };  // kind 0 短い言葉 1 新しい出来事

    // ---- app.cpp
    void listen();  // いまの場面を、音のために書き出す
    void swapWorld();
    void receive(f64 now);
    void camera(f32 dt);
    void hands(f32 dt);
    vec2 middle() const;
    void clampCam();
    void tapWorld(vec2 px);
    void longWorld(vec2 px);
    void dab(vec2 px, bool first);
    void usePower(vec2 ground, vec2 from);
    void useWorld(int i);
    void choose(int i, bool quiet = false);
    void pickFor(vec2 px);
    i32 nationAt(vec2 g) const;
    int cityNear(vec2 px, f32 dp) const;
    bool houseAt(vec2 plane, ivec2& tile) const;
    void fly(vec2 g, f32 ppt = 0);
    void follow(u32 uid, bool beast);
    void unfollow();
    void steer(u32 uid, bool beast);
    void act(const ui::Act& a);
    void push(Sheet s);
    void pop();
    void shut();
    void ask(const std::string& title, const std::string& text, int max, std::function<void(const std::string&)> f);
    void toast(const std::string& s, const std::string& icon = "", u32 col = 0, f32 life = 3.2f);
    void snd(Snd s) { sounds.push_back(s); }
    void enter();
    void demo();
    void play();
    void depart();
    void confirm(const std::string& title, const std::string& text, const std::string& yes, std::function<void()> f, bool danger = false);
    void setSpeed(int s);
    void applyConfig(bool save = true);
    i64 missed() const;
    std::shared_ptr<const view::Slow> slow() const { return view_.now() ? view_.now()->slow : nullptr; }
    // ---- hud.cpp: 遊んでいる間の画面
    void perfBox(f32 y);
    void hud();
    void topBar();
    void dock();
    f32 toolStrip(f32 x, f32 w, f32 bottom);
    void tags();
    void toasts(f32 y);
    void capsule(f32& y);
    void pad();
    void subtitle();
    void sheets();
    void sheetHead(render::Rect r, const std::string& title);
    void menu(render::Rect r);
    void mapSheet(render::Rect r);
    void tip();
    void cine(f32 dt);
    void giftBar(render::Rect& r);
    void fav(int i);
    // ---- screens.cpp: 題名・世界作り・セーブ・設定・タイムラプス
    void title();
    void making();
    void newWorld(render::Rect r);
    void saves(render::Rect r);
    void settings(render::Rect r);
    void lapse(render::Rect r);
    void guide(render::Rect r);
    void confirmBox();
    void logo(vec2 c, f32 s);
    void preview();
    void thumbs();
    void lapseTo(int i);

    render::Renderer* r_ = nullptr;
    Platform p_;
    Config cfg_;
    Host host_;
    ui::Kit k_;
    view::Viewer view_;
    ui::DocView doc_;
    audio::Sound sound_;
    audio::Ear ear_;
    f64 earAt_ = -1;
    std::string cfgPath_;
    bool dirtyCfg_ = false;
    f64 cfgAt_ = 0;
    Scr scr_ = Scr::Title;
    Out out_;
    Status st_;
    u32 world_ = 0;
    render::Scene sc_;
    render::Camera cam_;
    view::ViewReq req_;
    std::shared_ptr<const std::vector<u16>> owner_;
    std::vector<std::vector<render::Inst>> built_;
    int tilesGot_ = 0;
    bool placed_ = false;
    f64 now_ = 0;
    f32 dt_ = .016f;
    // カメラ
    vec2 vel_;
    bool flying_ = false;
    vec2 to_;
    f32 toPpt_ = 0;
    u32 follow_ = 0;
    bool followBeast_ = false;
    f64 followAt_ = 0;
    bool steer_ = false;
    vec2 stick_;
    f64 stickAt_ = 0;
    f32 minPpt_ = 1, maxPpt_ = 160;
    // 世界の上の指
    enum class Hand : u8 { None, Pan0, Pan, Dab0, Dab, Aim, Many, Done };
    std::vector<Finger> fingers_;
    Hand hand_ = Hand::None;
    vec2 last_, mid_;
    f32 span_ = 0;
    f64 tapAt_ = -9;
    vec2 tapP_;
    size_t tapDepth_ = 0;
    vec2 dabAt_;
    f64 dabT_ = 0;
    vec2 aim_;
    bool aiming_ = false;
    f64 touched_ = 0;
    // 画面の部品
    std::vector<Sheet> stack_;
    Sheet shown_;
    f32 sheetH_ = 0;
    bool tall_ = false, pulling_ = false;
    f32 sheetPull_ = 0;
    struct Tag {
        render::Rect r;
        ui::PageReq q;
    };
    std::vector<Tag> tagHits_;
    std::vector<i64> giftRow_;
    u32 giftUid_ = 0;
    std::shared_ptr<const ui::Doc> page_;
    ui::PageReq asked_;
    f64 pageAt_ = 0;
    Tool tool_;
    int tab_ = -1;
    std::unordered_map<int, f32> radius_;
    bool speedOpen_ = false;
    int speed_ = 1;
    bool paused_ = false;
    std::deque<Toast> toasts_;
    std::string tip_;
    vec2 tipAt_;
    f64 tipT_ = -9;
    int tipPow_ = -1;
    std::function<void(const std::string&)> answer_;
    struct Confirm {
        std::string title, text, yes;
        std::function<void()> f;
        bool danger = false;
        f64 t0 = 0;
        std::string no;
    } conf_;
    std::string query_;
    f32 dockH_ = 0;
    std::vector<std::vector<int>> byTab_;
    std::string find_;
    // 題名・世界作り・セーブ
    Host::Session was_;
    bool resuming_ = false, wantPlay_ = false, mine_ = false;
    u32 wantFrom_ = 0;
    NewWorld new_;
    bool peopleSet_ = false;  // mine_: いまの世界は遊べる世界 (見本ではない) / wantFrom_: この番号の次の世界に入る
    std::thread pre_;
    std::atomic<int> preState_{0};
    std::vector<u32> prePix_;
    GenParams preFor_;
    bool preAsked_ = false, preShown_ = false;
    f64 preAt_ = 0;
    std::vector<SaveInfo> list_;
    bool listFresh_ = false, saveMode_ = false;
    int setTab_ = 0;
    bool leaving_ = false;
    std::string tidy_;  // tidy_: 外から取りこんだファイル。開けたら、自分のセーブに置きかえる
    // タイムラプス・見どころカメラ・留守番
    std::shared_ptr<const Film> film_;
    std::vector<u16> cells_;
    int filmAt_ = -1;
    f32 filmT_ = 0;
    bool filmPlay_ = true;
    f32 filmV_ = 1;
    bool cine_ = false;
    f64 cineAt_ = 0;
    vec2 cineFrom_;
    f32 cinePpt_ = 0;
    std::string cineText_, cineIcon_;
    std::deque<Notice> big_;
    int cineNo_ = 0;
    size_t cineSeen_ = 0;
    bool away_ = false, low_ = false, stopped_ = false;
    f64 awayAt_ = 0;
    i64 awayYear_ = 0;
    f32 cpu_ = 0, gap_ = 0, gapMax_ = 0, gapNow_ = 0;
    f64 gapAt_ = 0;
    std::string rep_;
    f64 repAt_ =
        -9;  // low_: 電池が残り少ない / stopped_: 自分で止めた後の続き / cpu_, gap_, gapMax_: 1 画面の計算・画面の間・この 2 秒で一番長い間 (ミリ秒)
};

}  // namespace gb::app
