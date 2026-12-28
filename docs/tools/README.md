# GBOX の道具箱

World GBOX を作るために自作した道具を、`tools/gbox` という 1 つの入口にまとめたものです。
絵を描く、音を書き出す、APK を作る、仮想スマホで動かす、まとめて試す — 全部ここから使えます。
次に作る人と、次に作る AI が、何も知らない所から始められるように書いてあります。

## はじめ方

用意する物は Linux (Ubuntu 24.04 で確かめています) と Python 3.11 以上だけです。残りは道具が用意します。

```sh
tools/gbox doctor                         # 足りない物を調べる (何も変えない)
tools/gbox setup host art                 # このパソコンで動かすのに要る物を入れる
tools/gbox art                            # ゲームの絵を全部描く (はじめの 1 回は 20 分ほど)
tools/gbox app demo "ready; wait 1; shot title"     # アプリを動かして写す → build/run/demo/title.png
```

スマホに入れる APK まで作るなら、続けて:

```sh
tools/gbox setup android phone            # Google の SDK・NDK・仮想スマホ (約束を読んで同意する)
tools/gbox apk                            # out/WorldGBOX-<版>.apk
```

困ったら `tools/gbox <道具> --help`。失敗したときは「× 何が起きたか」と「→ 次にすること」が出ます。

## 道具の地図

| したいこと | 命令 | くわしい説明 |
|---|---|---|
| 足りない物を調べる・用意する | `gbox doctor` `gbox setup` | [準備](setup.md) |
| C++ を組み立てる | `gbox build` | [試験](test.md#組み立ての種類) |
| C++ の並べ方をそろえる | `gbox format` | [試験](test.md#並べ方) |
| 画面で使う字の形を、前もって作る | `gbox font` | [絵](art.md#文字の形) |
| ゲームの絵を描く、見本を並べる | `gbox art` `gbox sheet` `gbox colors` `gbox appicon` | [絵](art.md) |
| 効果音と曲を書き出す、絵と数字で確かめる | `gbox sound` `gbox spec` `gbox roll` | [音](sound.md) |
| APK を作る、署名の鍵を作る | `gbox apk` `gbox key` | [APK と鍵](apk.md) |
| アプリを画面なしで動かして写す | `gbox app` | [動かして見る](run.md) |
| 世界を 1 枚写す、計算だけ早回しする | `gbox shot` `gbox sim` `gbox worlds` | [動かして見る](run.md) |
| 仮想スマホ・本物のスマホで動かす | `gbox phone` | [スマホ](phone.md) |
| まとめて試す | `gbox test` | [試験](test.md) |
| 絵を並べる、2 枚をくらべる | `gbox tile` `gbox compare` | [動かして見る](run.md#絵をくらべる) |
| 遅い所・落ちた場所を調べる | `gbox prof` `gbox where` | [動かして見る](run.md#遅い所と落ちた場所) |
| 公式の説明のページを文字で読む | `gbox read` | `gbox read --help` |
| 道具箱を 1 つの zip にする | `gbox bundle` | この下の「ほかのゲームで使う」 |

はまりやすい所と、その直し方は [学んだこと](lessons.md) にまとめてあります。始める前に 1 度読むと、何日も得をします。

## 毎日の流れ

1. 直して、`tools/gbox format` で並べ方をそろえる。
2. `tools/gbox app 名前 "台本" --world lv5` で動かして、写真を**自分の目で**見る。
3. `tools/gbox test` を通す (4 コアで 5 分ほど)。
4. 残す。送ると、GitHub の機械が同じ試験を x86 と ARM で行い、APK を作り、仮想スマホで動かします (`.github/workflows/check.yml`)。

## 置き場

| 場所 | 中身 | git |
|---|---|---|
| `tools/gbox` | 入口 | 入る |
| `tools/project.toml` | このゲームだけの名前・版・大きさ | 入る |
| `tools/kit/*.py` | 道具の本体。1 ファイルが 1 つのまとまり | 入る |
| `tools/artgen/` | 絵のエンジン (C++) | 入る |
| `tools/tours/` | スマホを動かす台本 | 入る |
| `tools/once/` | 1 回だけ使った道具の見本 | 入る |
| `platform/headless/` | 検証用プログラム (C++) | 入る |
| `build/` | 作業場。組み立てた物・描いた絵・記録・写真・仮想スマホ。消しても作り直せる | 入らない |
| `out/` | 出来上がり (APK・zip・記号) | 入らない |
| `~/.config/gbox/` | 署名の鍵 | **絶対に入れない** |

| 環境変数 | 意味 |
|---|---|
| `GBOX_WORK` | 作業場を別の場所にする (既定は `build/`) |
| `ANDROID_HOME` | Android SDK の場所 (なければ `/opt/android-sdk`、`~/Android/Sdk`、作業場の中の順に探す) |
| `GBOX_KEY` `GBOX_KEY_PASS` | 署名の鍵の場所と合言葉 |

## ほかのゲームで使う

道具箱は、ゲームの名前や番号を知らない作りになっています。

1. `tools/gbox bundle` で zip を作り、新しいリポジトリに広げる。
2. `tools/project.toml` を書きかえる。アプリの名前、パッケージ名、検証用プログラムの名前、Android の版、入れる素材。
3. `platform/headless/apptest.cpp` (台本でアプリを動かす所) と `play.cpp` (入口) を手本に、自分のゲームを台本で動かすプログラムを用意する。約束は次の 4 つだけです。
   - `--app --do="台本" --dir=置き場 --out=写真の置き場 --size=幅x高さ --dp=数` を受け取る
   - 台本の `shot 名前` で PNG を書く
   - おかしければ、終わりの番号を 0 以外にする
   - 環境変数 `GBOX_ASSETS` と `GBOX_DATA` から素材を読む
4. `tools/kit/test.py` の試験を、自分のゲームに合わせて入れかえる。仕組みはそのまま使えます。

そのまま使えるのは `setup` `build` `format` `font` `apk` `key` `phone` `tile` `compare` `spec` `prof` `where` `read` `bundle`。
ゲームに合わせて直すのは `art` (絵の番号) `sound` (曲の種類) `app` `shot` `sim` (検証用プログラム) `test` です。

## 道具を足すとき

`tools/kit/` に 1 ファイル作り、`add(sub)` で命令を登録し、`cli.py` の `GROUPS` と読みこみに 1 行ずつ足します。

```python
def cmd_hello(args) -> int:          # 終わりの番号を返す。0 がよし
    good("こんにちは")
    return 0

def add(sub):
    p = sub.add_parser("hello", help="あいさつする")
    p.set_defaults(run=cmd_hello)
```

- 使うのは標準ライブラリだけ。絵や数の部品が要るときは、使う所で `core.rerun_with("numpy", "PIL")` を呼ぶ。
- 失敗は `raise Fail("何が起きたか", "次にすること")`。長い仕事は `with step("何をしているか"):` で包む。
- この説明書の地図に 1 行足す (足し忘れると `gbox test` の `tools` が教えてくれる)。

## 入れていない物

Google の SDK・NDK・仮想スマホの中身は Google の物なので、リポジトリにも zip にも入れません。`gbox setup` が公式の置き場から取ってきて、指紋 (SHA-1) を確かめます。
署名の鍵も入れません。鍵が人の手に渡ると、本物そっくりの版を作られてしまいます。
