# World GBOX

小さな村が、王国になり、星へ届く街になるまでを見守り、ときどき手を出す、ボクセル風の世界サンドボックス。
絵も、音も、エンジンも、全部 1 から自作した、Android 17 専用のゲームです。

> 開発の途中です。頼まれたことと、できた所・まだの所は [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md) にあります。

## どんなゲームか

- **ひとりひとりが考えて生きる世界。** 住民には気質・技能・記憶・家族があり、なぜそうするのかを、押せば読めます。
- **7 つの種族と、終わらない文明。** 天幕の村から、マンション街、空に浮かぶ都市へ。その先は、星・時・命・心・からくり・次元の 6 本の道に分かれ、終わりなく続きます。
- **神の力 298 種。** 大地を作り、雨を降らせ、生き物に力を授け、爆弾を落とす。87 のルールで、世界の決まりそのものも変えられます。
- **画面を閉じても世界は進む。** 戻ると、留守の間の新聞が届いています。
- **最大 1632×1632 の地図。** 全部の機能が最初から無料。広告もありません。

## 動く端末

Android 17 (API 37) 以上・ARM64・Vulkan 1.3。POCO F7 に合わせて作っています。それより古い Android には入りません。

## 作りかた

Linux と Python 3.11 以上があれば、残りは道具がそろえます。

```sh
tools/gbox setup host art                 # 用意する
tools/gbox art                            # ゲームの絵を描く (はじめの 1 回は 20 分ほど)
tools/gbox app demo "ready; wait 1; shot title"     # このパソコンで動かして写す
tools/gbox setup android && tools/gbox apk          # スマホに入れる APK
```

くわしくは **[道具箱の説明書](docs/tools/README.md)** へ。

## 中身

| 場所 | 何があるか |
|---|---|
| `engine/` | 自作エンジン: 数学・仕事の分担・圧縮・Vulkan・音の合成 |
| `game/sim/` | 世界の計算: 住民・街・国・戦争・歴史 |
| `game/render/` `shaders/` | 描画: 地形・影・光・水・粒 |
| `game/app/` `game/ui/` `game/view/` | 画面とアプリの流れ |
| `game/audio/` | 効果音と作曲。録音は 1 つも使っていない |
| `tools/` | 絵のエンジンと道具箱 |
| `platform/android/` | スマホの入口 |
| `platform/headless/` | 画面なしで動かす検証用プログラム |
| `docs/` | [設計書](docs/DESIGN.md)・[追加計画書 V2](docs/ADDITION_PLAN.md)・[頼まれたことの一覧](docs/REQUIREMENTS.md)・[道具箱](docs/tools/README.md) |

## 使っている物

- 文字: [Zen Maru Gothic](https://fonts.google.com/specimen/Zen+Maru+Gothic) (SIL Open Font License 1.1。`assets/fonts/ZenMaruGothic-OFL.txt`)
- 画像と文字の読み書き: [stb](https://github.com/nothings/stb) (`third_party/stb`)

それ以外の絵・音・プログラムは自作です。
