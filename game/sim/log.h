// 歴史ログ・名前の台帳・亡くなった人の記録・タイムラプス
// 出来事は番号だけで持ち、文章は見せるときに作る。新聞・遺跡・日記も同じ記録を読む
#pragma once
#include <unordered_map>

#include "engine/core/base.h"

namespace gb::sim {

enum Lk : u8 {
    LK_NONE,
    LK_NATION,
    LK_NATION_END,
    LK_CITY,
    LK_CITY_END,
    LK_LEVEL,
    LK_NLEVEL,
    LK_STEP,
    LK_TECH,
    LK_GROW,  // 国・街・文明
    LK_WAR,
    LK_PEACE,
    LK_CAPTURE,
    LK_BATTLE,
    LK_INDEP,
    LK_PROTEST,
    LK_ALLY,
    LK_ALLY_END,
    LK_VASSAL,
    LK_FREE,  // 戦争と外交
    LK_CROWN,
    LK_RULER_DEAD,
    LK_RETIRE,
    LK_ROYAL_WED,
    LK_ROYAL_BIRTH,
    LK_HERO,
    LK_HERO_DEAD,  // 人
    LK_WONDER_START,
    LK_WONDER,
    LK_WONDER_LOST,
    LK_CORE_START,
    LK_CORE,
    LK_HALL,
    LK_BIGLOST,  // 建物
    LK_GOD,
    LK_RULE,
    LK_DISASTER,
    LK_PLAGUE,
    LK_PLAGUE_END,
    LK_FAMINE,
    LK_SHORT,
    LK_FIRE,
    LK_STORELOST,  // 災い
    LK_PLOT,
    LK_PLOT_FAIL,
    LK_PLOT_FOUND,
    LK_SETTLE,
    LK_RUIN,
    LK_DIG,
    LK_RAID,
    LK_BOSS,
    LK_BOSS_DEAD,
    LK_AGE,  // 物語
    LK_CULTURE,
    LK_FAITH,
    LK_SECT,
    LK_LEARN,
    LK_LOST,
    LK_TRADE,
    LK_STATION,  // 社会
    LK_AUTOMA,
    LK_ROAD,
    LK_WAY,
    LK_TIER,
    LK_ROCKET,
    LK_COLONY,
    LK_WARP,
    LK_SLIP,
    LK_REVIVE,
    LK_VISIT,
    LK_BRANCH,
    LK_RETURN,  // 終わらない文明
    LK_CUSTOM,
    LKS
};

struct LogRec {
    u32 id = 0, cause = 0;                         // 番号, 原因の出来事の番号 (0 = なし)
    i32 month = 0, v = 0;                          // いつ, 数 (種類ごとに意味が違う)
    i32 na = 0, nb = 0, city = 0, pa = 0, pb = 0;  // 国・街・人の台帳番号 (0 = なし)
    i16 x = -1, y = -1;
    u8 kind = 0, big = 1;  // 大きさ 1 小さな出来事 .. 5 時代が変わる
};

// 台帳: 滅んだ国や亡くなった人の名前も、後から読める
enum class Nk : u8 { None, Nation, City, Person, Other };
struct NameRec {
    std::string s;
    Nk kind = Nk::None;
    u32 uid = 0, col = 0;
};

// 亡くなった人 32 バイト
struct Grave {
    u32 uid = 0, father = 0, mother = 0, spouse = 0, name = 0, fam = 0;
    i32 born = 0;
    u16 life = 0, bits = 0;
};
static_assert(sizeof(Grave) == 32);
constexpr u16 graveBits(int race, int sex, int cause, int job, int fame) {
    return (u16)(race | sex << 3 | cause << 4 | job << 8 | fame << 13);
}  // 3+1+4+5+3 ビット

// タイムラプス: 204x204 を 1 マス 2 バイト、前の枚との差だけを圧縮
constexpr int LAPSE = 204, LAPSE_MAX = 300;
struct LapseFrame {
    i32 year = 0;
    std::vector<u32> cols;
    std::vector<u8> z;
};  // cols: 国の番号順の色

struct YearSum {
    i32 year = 0;
    u16 n[8] = {};
};  // 100 年たった小さな出来事は、件数だけにする

class History {
public:
    std::vector<LogRec> rec;
    std::vector<NameRec> names{1};
    std::vector<Grave> graves;
    std::vector<LapseFrame> lapse;
    std::vector<YearSum> sums;
    u32 next = 1;
    int lapseEvery = 1;
    u64 dead = 0;  // dead: 記録をまとめた人も含む数

    i32 name(Nk k, u32 uid, const std::string& s, u32 col = 0);  // 台帳に入れて番号を返す (同じ物は同じ番号)
    i32 find(Nk k, u32 uid) const;
    const std::string& nameOf(i32 id) const { return names[(size_t)(id > 0 && id < (i32)names.size() ? id : 0)].s; }
    u32 add(LogRec r) {
        r.id = next++;
        rec.push_back(r);
        return r.id;
    }
    const LogRec* get(u32 id) const;                             // 番号から探す (消えていれば null)
    std::string text(const LogRec& r) const;                     // 出来事の文
    std::vector<const LogRec*> news(i32 year, int n = 5) const;  // その年の大きな出来事
    void tidy(i32 month);                                        // 古い小さな出来事をまとめる (年 1 回)
    void addLapse(i32 year, const std::vector<u16>& cells, std::vector<u32> cols);
    bool lapseAt(int i, std::vector<u16>& cells) const;
    void rebuildIndex();                              // 読みこんだ後に作り直す
    void sweepNames(const std::vector<i32*>& extra);  // どこからも使われない名前を台帳から外す
    void bury(const Grave& g);
    const Grave* grave(u32 uid) const;  // 家系図で先祖をたどる (画面からだけ呼ぶ)
    std::vector<const Grave*> childrenOf(u32 uid) const;
private:
    std::unordered_map<u64, i32> idx_;
    std::vector<u16> last_;
    mutable std::vector<std::pair<u32, u32>> gidx_;
    mutable u64 gn_ = ~0ull;
    static u64 key(Nk k, u32 uid, const std::string& s) {
        return k == Nk::Other ? hashStr(s) | 1ull << 62 : (u64)k << 32 | uid;
    }  // 自由な言葉は中身で見分ける
};

extern const char* const LK_ICON[LKS];
extern const char* const SIZE_NAME[6];  // 集落 .. 巨大都市
extern const char* const WAR_CAUSE[9];  // 戦争の理由
int logClass(u8 kind);                  // 0 国と街 1 戦争 2 外交 3 人 4 建物 5 災い 6 物語 7 社会

}  // namespace gb::sim
