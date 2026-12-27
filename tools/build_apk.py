#!/usr/bin/env python3
"""World GBOX の APK を作る。Gradle は使わず、SDK と NDK の道具をそのまま順番に呼ぶ。

  python3 tools/build_apk.py                           いちばん簡単な形。絵がなければ自作の絵のエンジンで描く (初回は 15 分ほど)
  python3 tools/build_apk.py --art DIR                 できている絵 (atlas.gbp, atlas_hd.gbp, icons.gbi) を使う
  python3 tools/build_apk.py --key KEY.jks             この鍵で署名する。パスワードは同じ名前の .pass か、環境変数 WGBOX_KEY_PASS
  python3 tools/build_apk.py --abi x86_64              検証用のエミュレーター向け (配らない)

鍵がないときは、その場かぎりの試し用の鍵で署名する。鍵が変わると、スマホは前の版の上に入れてくれない (セーブも消える) ので、
配る版は必ず同じ鍵で作ること。鍵はリポジトリに入れない。
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import time
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
API = 37                      # Android 17。これより前の版は、最初から相手にしない
NDK_VER, TOOLS_VER, PLATFORM = "30.0.16248370", "37.0.0", "android-37.0"
PKG = "app.worldgbox"


def run(cmd, **kw):
    cmd = [str(c) for c in cmd]
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, **kw)
    if r.returncode:
        sys.stderr.write(r.stdout[-6000:])
        raise SystemExit(f"\n失敗: {' '.join(cmd)[:300]}")
    return r.stdout


def native(a, out: Path) -> Path:
    """C++ を組み立て、記号を外した .so を返す。記号つきの方は out/symbols に残す (落ちた場所を調べるため)"""
    b = a.build / f"cxx-{a.abi}"
    ndk = a.sdk / "ndk" / NDK_VER
    if not (b / "build.ninja").exists():
        run(["cmake", "-S", ROOT, "-B", b, "-G", "Ninja", f"-DCMAKE_TOOLCHAIN_FILE={ndk}/build/cmake/android.toolchain.cmake", f"-DANDROID_NDK={ndk}",
             f"-DANDROID_ABI={a.abi}", f"-DANDROID_PLATFORM=android-{API}", "-DANDROID_STL=c++_static", "-DCMAKE_BUILD_TYPE=Release"])
    run(["ninja", "-C", b, "worldgbox"])
    so, lib = b / "libworldgbox.so", out / "lib" / a.abi / "libworldgbox.so"
    lib.parent.mkdir(parents=True, exist_ok=True)
    tool = ndk / "toolchains/llvm/prebuilt/linux-x86_64/bin"
    run([tool / "llvm-strip", "--strip-unneeded", "-o", lib, so])
    sym = ROOT / "out/symbols"
    sym.mkdir(parents=True, exist_ok=True)
    shutil.copy2(so, sym / f"libworldgbox-{a.abi}.so")
    head = run([tool / "llvm-readelf", "-lW", lib])
    bad = [l for l in head.splitlines() if l.strip().startswith("LOAD") and not l.strip().endswith("0x4000")]
    if bad:
        raise SystemExit("16KB の並びになっていません:\n" + "\n".join(bad))
    return lib


def art(a) -> Path:
    """絵のパック。--art がなければ、自作の絵のエンジン (artgen) で描いて、端末用の形 (ASTC) にする"""
    if a.art:
        return a.art
    d = a.build / "art"
    d.mkdir(parents=True, exist_ok=True)
    want = {"icons.gbi": None, "atlas.gbp": 0, "atlas_hd.gbp": 1}
    if all((d / n).exists() for n in want):
        return d
    h = a.build / "host"
    if not (h / "build.ninja").exists():
        run(["cmake", "-S", ROOT, "-B", h, "-G", "Ninja", "-DCMAKE_CXX_COMPILER=clang++", "-DCMAKE_C_COMPILER=clang"])
    run(["ninja", "-C", h, "artgen"])
    for n, k in want.items():
        t = time.time()
        if (d / n).exists():
            continue
        if k is None:
            run([h / "artgen", "icons", d / n])
        else:
            run([h / "artgen", "pack", d / (n + ".raw"), k])
            run([sys.executable, ROOT / "tools/pack_astc.py", d / (n + ".raw"), d / n, "--jobs", os.cpu_count() or 4])
            (d / (n + ".raw")).unlink()
        print(f"  絵 {n}: {time.time() - t:.0f} 秒")
    return d


def assets(a, out: Path) -> Path:
    src, d = art(a), out / "assets"
    (d / "data").mkdir(parents=True, exist_ok=True)
    for n in ("atlas.gbp", "atlas_hd.gbp", "icons.gbi"):
        f = src / n
        if not f.exists():
            raise SystemExit(f"絵がありません: {f}")
        t = d / n
        if t.exists():
            t.unlink()
        try:
            os.link(f.resolve(), t)
        except OSError:
            shutil.copy2(f, t)
    shutil.copy2(ROOT / "assets/fonts/ZenMaruGothic-Bold.ttf", d / "font.ttf")
    for f in (ROOT / "assets/data").glob("*.txt"):
        shutil.copy2(f, d / "data" / f.name)
    for f in (ROOT / "assets/fonts").glob("OFL*"):
        shutil.copy2(f, d / "font-license.txt")
    return d


def sign(a, src: Path, dst: Path, tools: Path):
    key, pw = a.key, os.environ.get("WGBOX_KEY_PASS", "")
    if key:
        if not pw and key.with_suffix(".pass").exists():
            pw = key.with_suffix(".pass").read_text().strip()
        if not pw:
            raise SystemExit("鍵のパスワードがありません (.pass か WGBOX_KEY_PASS)")
    else:
        key, pw = a.build / "trial.jks", "worldgbox-trial"
        if not key.exists():
            run(["keytool", "-genkeypair", "-keystore", key, "-storepass", pw, "-keypass", pw, "-alias", "world", "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000", "-dname", "CN=World GBOX trial"])
        print("  鍵がないので、試し用の鍵で署名します (配らない版)")
    env = dict(os.environ, GBOX_PW=pw)                        # 画面や、動いている物の一覧に出ないよう、環境変数でわたす
    run([tools / "apksigner", "sign", "--ks", key, "--ks-pass", "env:GBOX_PW", "--key-pass", "env:GBOX_PW", "--min-sdk-version", API, "--v4-signing-enabled", "false", "--out", dst, src], env=env)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--sdk", type=Path, default=Path(os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT") or "/opt/android-sdk"))
    p.add_argument("--build", type=Path, default=ROOT / "build/android")
    p.add_argument("--art", type=Path)
    p.add_argument("--key", type=Path)
    p.add_argument("--abi", default="arm64-v8a", choices=["arm64-v8a", "x86_64"])
    p.add_argument("--name", default=(ROOT / "platform/android/version.txt").read_text().strip())
    p.add_argument("--code", type=int, default=int((time.time() - 1767225600) // 60), help="版の番号。入れかえのたびに大きくする (既定は 2026 年の初めからの分)")
    p.add_argument("--out", type=Path)
    a = p.parse_args()
    a.build = a.build.resolve()
    t0, tools, jar = time.time(), a.sdk / "build-tools" / TOOLS_VER, a.sdk / "platforms" / PLATFORM / "android.jar"
    w = a.build / f"apk-{a.abi}"
    shutil.rmtree(w, ignore_errors=True)
    w.mkdir(parents=True)
    droid = ROOT / "platform/android"

    def java():
        gen, cls = w / "gen", w / "classes"
        run([tools / "aapt2", "compile", "--dir", droid / "res", "-o", w / "res.zip"])
        ad = assets(a, w)
        run([tools / "aapt2", "link", "-o", w / "base.apk", "-I", jar, "--manifest", droid / "AndroidManifest.xml", "--java", gen, "--min-sdk-version", API, "--target-sdk-version", API,
             "--version-code", a.code, "--version-name", a.name, "-A", ad, "-0", ".gbp", "-0", ".gbi", "-0", ".ttf", "--auto-add-overlay", w / "res.zip"])
        src = list(gen.rglob("*.java")) + list((droid / "java").rglob("*.java"))
        out = run(["javac", "-Xlint:all,-options,-classfile", "-source", "17", "-target", "17", "-encoding", "UTF-8", "-cp", jar, "-d", cls, *src])
        warn = "\n".join(l for l in out.splitlines() if not l.startswith("Picked up "))
        if warn:
            print(warn)
        run([tools / "d8", "--release", "--min-api", API, "--lib", jar, "--output", w, *cls.rglob("*.class")])

    with ThreadPoolExecutor(2) as ex:
        n, j = ex.submit(native, a, w), ex.submit(java)
        j.result()
        lib = n.result()

    raw = w / "raw.apk"
    shutil.copy2(w / "base.apk", raw)
    with zipfile.ZipFile(raw, "a", zipfile.ZIP_STORED) as z:              # どちらも圧縮しない。入れたときに広げ直さず、そのままメモリに映して使う
        z.write(w / "classes.dex", "classes.dex")
        z.write(lib, f"lib/{a.abi}/libworldgbox.so")
    run([tools / "zipalign", "-P", "16", "-f", "4", raw, w / "aligned.apk"])
    dst = a.out or ROOT / "out" / f"WorldGBOX-{a.name}{'' if a.abi == 'arm64-v8a' else '-' + a.abi}.apk"
    dst.parent.mkdir(parents=True, exist_ok=True)
    sign(a, w / "aligned.apk", dst, tools)

    # ---- 出来た物を、もう一度外から確かめる
    run([tools / "zipalign", "-c", "-P", "16", "4", dst])
    cert = run([tools / "apksigner", "verify", "--verbose", "--print-certs", dst])
    info = run([tools / "aapt2", "dump", "badging", dst])
    if "Verified using v3 scheme (APK Signature Scheme v3): true" not in cert and "Verified using v3.1" not in cert:
        raise SystemExit("署名を確かめられません:\n" + cert)
    for need in (f"package: name='{PKG}'", f"minSdkVersion:'{API}'", f"targetSdkVersion:'{API}'", f"native-code: '{a.abi}'"):
        if need not in info:
            raise SystemExit(f"中身が違います: {need}\n{info[:1500]}")
    with zipfile.ZipFile(dst) as z:
        if z.testzip():
            raise SystemExit("こわれたファイルが入っています")
        packed = [i.filename for i in z.infolist() if i.compress_type and re.search(r"\.(gbp|gbi|ttf|so|dex)$", i.filename)]
        if packed:
            raise SystemExit(f"圧縮されています: {packed}")
    who = next((l.rsplit(":", 1)[1].strip() for l in cert.splitlines() if "certificate SHA-256" in l), "?")
    print(f"{dst}  {dst.stat().st_size / 1e6:.1f} MB  版 {a.name} ({a.code})  鍵 {who[:16]}…  {time.time() - t0:.0f} 秒")


if __name__ == "__main__":
    main()
