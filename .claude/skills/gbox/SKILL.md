---
name: gbox
description: World GBOX を組み立てる・動かして写真を撮る・絵や音を作る・試験する・APK を作る・仮想スマホで試すときに使う。画面なしの機械でも、アプリの全部の画面を台本で動かして見られる。
---

# 道具箱 tools/gbox

入口は 1 つ。`tools/gbox` で一覧、`tools/gbox <道具> --help` でくわしい使い方が出る。

## 直した所を、動かして見る

```sh
tools/gbox app 名前 "wait 1; load; wait 1; tap 433 65; wait 1; shot menu" --world lv5
```

1. 場所は dp。画面は 465×1008。よく使う場所は `docs/tools/run.md` にある。
2. 出来た写真 `build/run/名前/*.png` を**必ず開いて見る**。多いときは `--tile 4` で 1 枚に並べる。
3. 描画を触ったら `--window --validate` を付け、Vulkan のまちがいが 0 件かを見る。
4. 世界の決まりを触ったら `tools/gbox sim -- --size 384 --seed 21 --years 300 --every 20` で、何百年かの数字を見る。

## 絵を足す・直す

`tools/artgen/models_*.cpp` に形を書き、`tools/gbox sheet <種類> <番号>` ですぐ見る。よければ `tools/gbox art` (裏で動かす。変わった束だけで 2〜20 分)。手順は `docs/tools/art.md`。

## 残す前

`tools/gbox test`。落ちた試験は `build/run/test/` の記録を読む。スマホの落ちた記録は `tools/gbox where`。

## 仮想スマホ

`tools/gbox phone start` → `phone install` → `phone do tools/tours/phone-first.txt`。KVM のない機械ではとても遅い (`doctor` で分かる)。急ぐなら、送って GitHub の自動試験に任せる。
