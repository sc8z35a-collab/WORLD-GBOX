// セーブのファイル。見出し (名前・年・人口・地図の絵) と、縮めた本体。書き終えてから入れかえ、こわれた物は読む前に弾く
#pragma once
#include "engine/core/base.h"

namespace gb::app {

constexpr int MANUAL = 20, AUTOS = 3, THUMB = 96;
enum SlotKind : u8 { SK_MANUAL, SK_AUTO, SK_AWAY, SK_CHARM };            // 手動 20, 自動 3, 出かける前 1, お守り 1
struct SaveInfo {
    bool ok = false; std::string path, name, big; SlotKind kind = SK_MANUAL; int slot = 0;   // big: 一番大きな国
    i64 tick = 0, when = 0; i32 pop = 0, cities = 0, nations = 0, level = 1, size = 0; u32 col = 0; f64 played = 0;   // when: 保存した時刻 (1970 年からの秒) / col: 一番大きな国の色 / played: 遊んだ秒数
    std::vector<u32> thumb;                                              // 96 x 96 の地図
};
std::string slotPath(const std::string& dir, SlotKind k, int slot);
bool writeSave(const SaveInfo& s, const std::vector<u8>& raw, std::string& err);   // s.path に書く
bool readInfo(const std::string& path, SaveInfo& s);                     // 見出しだけを読む
bool readSave(const std::string& path, SaveInfo& s, std::vector<u8>& raw, std::string& err);
std::vector<SaveInfo> listSaves(const std::string& dir);                 // 手動・自動・出かける前・お守りの順

bool writeFile(const std::string& path, const void* p, size_t n);        // 書き終えてから入れかえる
bool readFile(const std::string& path, std::vector<u8>& out);

}  // namespace gb::app
