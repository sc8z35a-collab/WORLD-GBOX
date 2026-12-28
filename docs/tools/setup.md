# 準備

```sh
tools/gbox doctor                         # 調べるだけ
tools/gbox setup [種類 …]                 # 足りない物だけを入れる
```

| 種類 | 何ができるようになるか | 入れる物 | 大きさ |
|---|---|---|---|
| `host` (既定) | このパソコンで組み立てて動かす | clang・clang-format・cmake・ninja・glslc・Vulkan の検査・ソフトウェアの描画 (lavapipe) | 約 1 GB |
| `check` | メモリと流れの検査 | ASan・TSan の部品 | 数十 MB |
| `art` | 絵の圧縮、絵や音を数字で見る | numpy・Pillow・astc-encoder (作業場の中の専用の置き場へ) | 約 200 MB |
| `android` | APK を作る | Java・SDK・NDK | 約 4 GB |
| `phone` | 仮想スマホ | エミュレーターと Android 17 | 約 4 GB |
| `all` | 全部 | | |

- もうある物には触りません。途中で切れても、続きから取り直します。
- 版は `tools/project.toml` の `[android]` で決まります。新しくするときは、そこを変えて `setup` をやり直すだけです。
- Google の部品を取るときは、約束 (ライセンス) の全文が作業場に書き出されます。読んで、よければ同意します。人が答えられない所では `--accept-license` を付けます。
- `--no-apt` で、apt を使わず SDK と Python の部品だけを入れます。

## GPU がなくても動く

画面の絵は、CPU で描く「ソフトウェアの Vulkan」で出します。本物の GPU も画面も要りません。

| 名前 | 速さ | 使いどころ |
|---|---|---|
| `lavapipe` (既定) | 速い | ふだんの確認と、Vulkan の使い方の検査 |
| `swiftshader` | 遅い | 仮想スマホの中と同じ部品。スマホ用に圧縮した絵 (ASTC) をそのまま試せる |
| `host` | 本物の速さ | GPU のあるパソコン |

`tools/gbox app … --gpu swiftshader` のように選びます。**どちらも検証専用で、ゲームには入れません。**

## 仮想スマホの速さは KVM で決まる

`doctor` の「速い動かし方 (KVM)」が ○ なら、仮想スマホは 1 分ほどで起動します。
× の機械 (多くのクラウドの中) では CPU を 1 命令ずつ真似るので、起動に 10 分、アプリの計算は 20 倍ほど遅くなります。
GitHub の機械は KVM が使えるので、急ぐときは送って任せるのが一番速いです。
