# APK と署名の鍵

```sh
tools/gbox apk                            # スマホに入れる版 (arm64)
tools/gbox apk --abi x86_64 --install     # 仮想スマホ用を作って、そのまま入れる
tools/gbox apk --verify out/*.apk         # 作らずに検査だけ
```

Gradle は使いません。SDK の道具を順番に呼ぶだけなので、何をしているかが `tools/kit/apk.py` の 200 行で全部読めます。差分だけなら 1 分ほどです。

1. 絵が古ければ描き直す
2. C++ を NDK で組み立て、記号を外す (記号つきの方は `out/symbols/` に残す。落ちた場所を調べるのに要る)
3. Java を組み立てる (起動口・留守番のサービス・通知だけ)
4. 束ねて、16 KB にそろえ、署名する
5. **出来た物を外からもう一度検査する**: 署名・Android の版・CPU の種類・並び・圧縮していないこと・入れ忘れ

絵と `.so` は圧縮しません。メモリにそのまま映して使うので、起動が速く、メモリも少なくてすみます。

## 鍵

スマホは「前と同じ鍵で署名された版」しか上から入れてくれません。**鍵をなくすと、いちど消して入れ直すことになり、セーブも消えます。**

```sh
tools/gbox key new                        # ~/.config/gbox/<パッケージ名>.jks と .pass を作る
tools/gbox key show                       # 指紋を見る
```

- 鍵 (`.jks`) と合言葉 (`.pass`) の 2 つを、2 か所以上に控える。
- リポジトリには入れない。`.gitignore` と `gbox key` と `gbox bundle` の 3 つが、まちがって入るのを止める。
- 鍵がないときと、仮想スマホ用 (x86_64) は「試し用の鍵」で署名し、`← 試し用の鍵 (配らない版)` と出る。

### GitHub で配る版を作る

リポジトリの Settings → Secrets and variables → Actions に、次の 2 つを入れます。なければ試し用の鍵になります。

| 名前 | 中身 |
|---|---|
| `GBOX_KEY_FILE` | `base64 -w0 鍵.jks` の結果 |
| `GBOX_KEY_PASS` | `.pass` の中身 |

## 版の番号

人に見せる版は `platform/android/version.txt`。入れかえの順番を決める番号は、2026 年の初めからの分で自動で増えます。
