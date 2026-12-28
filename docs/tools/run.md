# 動かして見る

スマホも画面も要りません。ゲームと同じ C++ と同じシェーダーを、このパソコンの中で動かします。

## アプリ全体を台本で動かす — `gbox app`

```sh
tools/gbox app menu "wait 1; load; wait 1; tap 433 65; wait 1; shot menu" --world lv5
```

写真と記録が `build/run/menu/` に入ります。題名・世界作り・指・情報のページ・セーブ・音まで、本物のアプリと同じ物が動きます。
落ちたときは、落ちた場所 (ファイルと行) が記録の最後に自動で書き足されます。

台本は `;` か行で区切ります。ファイルに書いてもよく、`#` から後ろは説明になります。場所は dp (画面は 465×1008 dp が基準)。
言葉の一覧は `tools/gbox app --help`。

- **できなかったことは、見のがさず失敗にします。** 知らない言葉、知らない力の名前、撮れない写真、待っても来ない画面、遊んでいる最中に作った字があると、終わりの番号が 1 になります。
- `shot` は、絵の読みこみが終わるまで待ってから写します。

| よく使う引数 | 意味 |
|---|---|
| `--world lv1` `lv5` `lv9` | 台本の `load` で開く世界。なければ自動で作る。セーブのファイルも渡せる |
| `--size 1512x698` | 横向き |
| `--window --validate` | スマホと同じ「窓に出す道」を通し、Vulkan の使い方のまちがいを調べる |
| `--kind check` / `--kind tsan` | メモリのまちがい / 流れの取り合いを調べる |
| `--wav` | 鳴った音を `sound.wav` に書く |
| `--keep` | 前の回のセーブと設定を残して続きから始める (付けなければ、いつもはじめて開いた状態) |
| `--tile 4` | 写真を 1 枚に並べる |
| `-- --trace` | GPU の仕事を 1 段ずつ計る |

画面の場所 (dp): 題名の「新しい世界」232,628 ／「この世界を作る」232,951 ／ 遊ぶ画面の停止 328,65・倍速 377,65・☰ 433,65 ／
下の帯は y=945 で、よく使う 30・大地 70・自然 111・人々 152・動物 192・魔物 232・恵み 272・災い 313・爆弾 353・国 394・世界 434。

## 世界を 1 枚写す — `gbox shot`

```sh
tools/gbox shot near  --world lv5 -- --city=0 --day=.45 --ppt=40 --size=900x900
tools/gbox shot night --world lv9 -- --city=0 --day=0 --ppt=26
tools/gbox shot boom  --world lv9 -- --city=1 --power=噴火 --ticks=60 --ppt=26
```

絵や光を直すときは、これが一番速いです。`--ppt` は 1 マスの画素。季節・時刻・画質・神の力を選べます。

## 世界の計算だけを早回しする — `gbox sim`

```sh
tools/gbox sim -- --size 384 --seed 21 --years 300 --every 20 --log 2       # 300 年の歴史を見る
tools/gbox sim -- --load lv5 --years 50 --why 1                             # なぜ亡くなったか、何が起きたか
tools/gbox sim -- --size 256 --seed 7 --check 20000                         # 同じ種なら同じ世界になるか
tools/gbox sim -- --powers 1 --part 0                                       # 神の力を全部使ってみる (part は 0〜5)
```

絵がないので、1 年が 1 秒もかかりません。人口の増え方や文明の速さを直したら、必ず何百年か回して数字を見ます。

試験用の世界 `lv1` `lv5` `lv9` は `tools/project.toml` の `[worlds]` で決まります。計算の決まりを変えたら `tools/gbox worlds --force` で作り直します。

## 絵をくらべる

```sh
tools/gbox tile all.png 4 build/run/menu/*.png          # 4 列に並べる
tools/gbox compare before.png after.png -o diff.png     # ちがう画素の割合。ちがう所が光る絵も書く
```

## 遅い所と落ちた場所

```sh
tools/gbox prof --skip 5 -- build/cxx-host/gbox_sim --size 384 --seed 21 --years 200
```

動いているプログラムを何十回も止めて、どの関数にいたかを数えます。特別な権限も、組み立て直しも要りません。

```sh
tools/gbox phone log --crash | tools/gbox where - --abi x86_64
tools/gbox where crash.txt                              # 本物のスマホから届いた記録
```

スマホの「落ちた記録」には番地しかありません。`where` が、APK を作ったときに残した記号を使って、関数の名前とソースの行に直します。
**配った版の `out/symbols/` は捨てないこと。** 同じ中身から作った記号でないと、行が合いません。
