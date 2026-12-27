// 計算の流れ。世界 (Sim) に触れるのはこの流れだけ。画面の側は、命令を渡し、写し・区切り・情報ページを受けとる
#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

#include "game/app/save.h"
#include "game/ui/doc.h"
#include "game/view/snap.h"

namespace gb::app {

// 1 年に 1 枚の地図をつないだ記録。1 枚は 204 x 204 マスで、前の枚との差 (xor) を縮めた物。同じ差をもう一度かけると、1 枚前に戻る
struct Film { u32 world = 0; int w = 0, h = 0; std::string name; std::vector<sim::LapseFrame> frames; struct Cap { i64 year; std::string text, icon; }; std::vector<Cap> caps; };

struct NewWorld { GenParams gen; sim::Pace pace = sim::Pace::Normal; int startLv = 1, people = 300, pack = 0; std::string name; bool demo = false; };   // demo: 題名の後ろに映す世界。セーブも記録も残さない / pack: ルールのひとまとめ (0 = 標準)
enum class Phase : u8 { Empty, Making, Ready, Failed };                  // まだ世界がない, 作っている・読んでいる, 動いている, 失敗

struct Status {                                                          // 画面の側が毎フレーム見る、小さなまとめ
    Phase phase = Phase::Empty; f32 progress = 0; std::string note, name; int w = 0, h = 0; u32 world = 0;   // world: 世界が入れかわるたびに増える番号
    f32 tickMs = 0, tickMax = 0, rate = 0; i64 debt = 0; bool saving = false; int undo = 0;                  // rate: 1 秒に進めた回数 / debt: 留守の間の分で、まだ進めていない回数
};
struct Notice { enum K : u8 { Info, Saved, Error, Loaded, Big } kind = Info; std::string text, icon; vec2 at{-1, -1}; u32 id = 0; };   // 画面に短く出す知らせ。at, id: 事件の場所と、歴史の番号
struct Out {                                                             // 1 フレームぶんの受けとり
    std::vector<std::shared_ptr<const view::Snap>> snaps; std::vector<view::Fresh> fresh; std::shared_ptr<const ui::Doc> doc; std::shared_ptr<const Film> film; std::vector<Notice> notices; Status st;
};

class Host {
public:
    ~Host() { stop(); }
    void start(const std::string& dir, int workers); void stop();        // dir: セーブを置く所
    // ---- 画面の側から
    void push(const sim::Cmd& c);                                        // 世界への命令
    void look(view::ViewReq q);                                          // 見えている範囲
    void speed(int s);                                                   // 0 停止, 1..5
    void page(const ui::PageReq& q);                                     // いま開いているページ (PG_NONE = 閉じている)
    void make(const NewWorld& n); void load(const std::string& path); void close();   // 作る, 読みこむ, 世界を閉じる
    void save(SlotKind k, int slot, bool quiet = false);
    bool outside() const { return away_; }                                // いま、画面の外で進めているか (どの流れから見てもよい)
    void away(bool on, int speed = 1);                                   // 画面の外へ。絵のための物を作らず、計算だけを進める
    void heat(f32 k) { heat_ = k; }                                      // 熱いとき、速さだけを下げる (1 = ふつう)
    void owe(i64 ticks);                                                 // 留守の間の分を、速く進めて追いつく (0 = やめる)
    void rush(bool on) { rush_ = on; cv_.notify_all(); }                  // 留守の間の分を、休まず一気に進める
    void film();                                                         // タイムラプスを頼む (Out::film で届く)
    void resend();                                                       // 描画を作り直した。地面と物体を、もう一度全部もらう
    void take(Out& o);                                                   // たまった物を全部受けとる
    void wake() { cv_.notify_all(); }
    bool flushSaves(f64 maxSec);                                         // 書きこみが終わるまで待つ (アプリを閉じるとき)
    Status status(); std::string lines();                                // lines: 通知に出す 1 行 (年・人口・事件)
    std::vector<i32> threads() const { std::lock_guard l(m_); return tids_; }
    f64 played = 0; std::atomic<int> autoSec{300};                                   // played: 遊んだ長さ (秒)
    // 前に開いていた世界の続き。急に終わったときも、最後のセーブと操作の記録から同じ世界に戻れる
    struct Session { bool ok = false; std::string base, name; i64 tick = 0, when = 0; int speed = 1; bool outside = false; };   // base: 元になるセーブ / when: 最後に動いていた時刻 / outside: 画面の外で進めていた
    Session session() const; void resume(const Session& s, i64 owe = 0); void forget();   // owe: 開いた後、続けて速く進める回数
    static std::vector<sim::Cmd> readOps(const std::string& path);           // 操作の記録 (途中で切れていたら、そこまで)

    static void miniMap(const sim::Sim& s, int n, std::vector<u32>& out);   // n x n の地図の絵 (0xAABBGGRR)。国の色つき
    static void picture(const World& w, int n, std::vector<u32>& out);       // 国の色なし (世界作りの下見)
private:
    struct Job { enum K : u8 { Make, Load, Save, Close } k = Make; NewWorld n; std::string path; SlotKind sk = SK_MANUAL; int slot = 0; bool quiet = false; i64 upto = -1, owe = 0; };   // upto: 操作の記録を使って、この回まで計算し直す
    struct In { std::vector<sim::Cmd> cmds; view::ViewReq view; bool viewNew = false; ui::PageReq page; bool pageNew = false, film = false, again = false; std::deque<Job> jobs; };
    void run(); void doJob(const Job& j); bool saveNow(const Job& j); void ready(bool fresh); void journal(); void news(); void roll(); void tell(Notice::K k, const std::string& s);
    void writer();
    mutable std::mutex m_; std::condition_variable cv_; In in_; Out out_; bool quit_ = false; std::vector<i32> tids_;
    std::atomic<int> speed_{1}, awaySpeed_{1}; std::atomic<bool> away_{false}, rush_{false}, beat_{false}; std::atomic<f32> heat_{1.f}; std::atomic<i64> debt_{0};
    std::thread th_, wr_; std::string dir_; int workers_ = 4;
    // 計算の流れだけが触れる
    std::unique_ptr<JobSystem> js_; std::unique_ptr<sim::Sim> sim_; view::Feeder feed_; view::ViewReq view_; ui::PageReq page_; bool have_ = false, demo_ = false; size_t wrote_ = 0; u32 worldNo_ = 0, seen_ = 0; f64 lastAuto_ = 0, lastBeat_ = 0; int autoAt_ = 1; std::string lastNews_, lines_;
    // 書きこみの流れ
    struct Write { SaveInfo s; std::vector<u8> raw; bool quiet = false, main = false; std::vector<u8> ops; };   // ops: 操作の記録の続き
    std::deque<Write> writes_; bool writing_ = false; std::condition_variable wcv_;
};

ui::Doc makeDoc(sim::Sim& s, const ui::PageReq& q);                      // 情報ページを作る (pages.cpp)

}  // namespace gb::app
