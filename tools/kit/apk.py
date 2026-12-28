"""APK を作る。Gradle は使わず、SDK と NDK の道具をそのまま順番に呼ぶ (差分だけなら 40 秒ほど)。

  tools/gbox apk                      スマホに入れる版 (arm64)
  tools/gbox apk --abi x86_64         仮想スマホに入れる版 (配らない)
  tools/gbox key new                  配る版の鍵を作る

鍵について: スマホは、前と同じ鍵の版しか、上から入れてくれない。鍵をなくすと、いちど消してから入れ直すことになり、セーブも消える。
配る版は必ず同じ鍵で作り、鍵は 2 か所以上に控えておくこと。鍵はリポジトリに入れない (.gitignore で *.jks と *.pass を外してある)。
鍵の場所は  --key  →  環境変数 GBOX_KEY  →  ~/.config/gbox/<パッケージ名>.jks  の順に探す。なければ、試し用の鍵で署名した「配らない版」になる。
"""
from __future__ import annotations

import os
import re
import secrets
import shutil
import time
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from . import art, build, core, font
from .core import APP, CONF, DROID, ROOT, Fail, build_tool, find, good, human, ndk_tool, note, run, say, sdk_part, step, work

API = str(DROID["api"])
ABIS = {"arm64-v8a": "", "x86_64": "-x86_64"}


def version() -> str:
    return (ROOT / APP["version_file"]).read_text().strip()


def home_key() -> Path:
    return Path(os.environ.get("GBOX_KEY") or f"~/.config/gbox/{APP['package']}.jks").expanduser()


# ---------------------------------------------------------------- 中身を作る
def native(abi: str, out: Path) -> Path:
    """C++ を組み立て、記号を外した .so を返す。記号つきの方は out/symbols に残す (落ちた場所を調べるため)"""
    name = f"lib{APP['library']}.so"
    so = build.build(abi, APP["library"]) / name
    lib = out / "lib" / abi / name
    lib.parent.mkdir(parents=True, exist_ok=True)
    run([ndk_tool("llvm-strip"), "--strip-unneeded", "-o", lib, so])
    sym = ROOT / "out/symbols"
    sym.mkdir(parents=True, exist_ok=True)
    shutil.copy2(so, sym / f"lib{APP['library']}-{abi}.so")
    head = run([ndk_tool("llvm-readelf"), "-lW", lib]).stdout
    off = [l for l in head.splitlines() if l.strip().startswith("LOAD") and not l.strip().endswith("0x4000")]
    if off:
        raise Fail("16KB の並びになっていません (Android 15 からの決まり):\n" + "\n".join(off))
    return lib


def assets(out: Path, abi: str) -> Path:
    d, conf = out / "assets", CONF["assets"]
    (d / "data").mkdir(parents=True, exist_ok=True)
    for n in conf["packs"]:
        # 仮想スマホの GPU は CPU でまねた物で、圧縮した絵を使う前に全部ほどく (最初の 1 枚に 6 分かかる)。ふだんの絵だけ、圧縮なしにする
        f = work("art") / n if n.endswith(".gbi") else work("art/raw" if abi == "x86_64" and n == "atlas.gbp" else "art/phone") / n
        try:
            os.link(f.resolve(), d / n)
        except OSError:
            shutil.copy2(f, d / n)
    shutil.copy2(font.TTF, d / "font.ttf")
    shutil.copy2(font.make(), d / "font.gbf")
    shutil.copy2(ROOT / conf["license"], d / "font-license.txt")
    for f in (ROOT / conf["data"]).glob("*.txt"):
        shutil.copy2(f, d / "data" / f.name)
    return d


def java(w: Path, abi: str, code: int, name: str):
    droid, jar = ROOT / DROID["dir"], sdk_part("platforms", DROID["platform"], "android.jar")
    gen, cls = w / "gen", w / "classes"
    run([build_tool("aapt2"), "compile", "--dir", droid / "res", "-o", w / "res.zip"])
    run([build_tool("aapt2"), "link", "-o", w / "base.apk", "-I", jar, "--manifest", droid / "AndroidManifest.xml", "--java", gen, "--min-sdk-version", API, "--target-sdk-version", API,
         "--version-code", code, "--version-name", name, "-A", assets(w, abi), "-0", ".gbp", "-0", ".gbi", "-0", ".ttf", "-0", ".gbf", "--auto-add-overlay", w / "res.zip"])
    src = [*gen.rglob("*.java"), *(droid / "java").rglob("*.java")]
    out = run([find("javac", "android"), "-Xlint:all,-options,-classfile", "-source", "17", "-target", "17", "-encoding", "UTF-8", "-cp", jar, "-d", cls, *src]).stdout
    warn = "\n".join(l for l in out.splitlines() if not l.startswith("Picked up "))
    if warn:
        say(warn)
    run([build_tool("d8"), "--release", "--min-api", API, "--lib", jar, "--output", w, *cls.rglob("*.class")])


# ---------------------------------------------------------------- 鍵と署名
def secret(key: Path) -> str:
    pw = os.environ.get("GBOX_KEY_PASS", "")
    f = key.with_suffix(".pass")
    if not pw and f.exists():
        pw = f.read_text().strip()
    if not pw:
        raise Fail(f"鍵の合言葉がありません: {key}", f"{f.name} を同じ場所に置くか、環境変数 GBOX_KEY_PASS に入れてください")
    return pw


def make_key(key: Path, pw: str, name: str):
    key.parent.mkdir(parents=True, exist_ok=True)
    env = {"GBOX_PW": pw}                                    # 画面や、動いている物の一覧に出ないよう、環境変数でわたす
    run([find("keytool", "android"), "-genkeypair", "-keystore", key, "-storepass:env", "GBOX_PW", "-keypass:env", "GBOX_PW", "-alias", "world", "-keyalg", "RSA", "-keysize", "4096", "-validity", "12000", "-dname", f"CN={name}"], env=env)
    key.chmod(0o600)


def sign(src: Path, dst: Path, key: Path | None) -> bool:
    """署名する。配る版の鍵なら True"""
    real = key is not None
    if real:
        if not key.exists():
            raise Fail(f"鍵がありません: {key}")
        pw = secret(key)
    else:
        key, pw = work("trial.jks"), "gbox-trial"
        if not key.exists():
            make_key(key, pw, f"{APP['name']} trial")
    env = {"GBOX_PW": pw}
    run([build_tool("apksigner"), "sign", "--ks", key, "--ks-pass", "env:GBOX_PW", "--key-pass", "env:GBOX_PW", "--min-sdk-version", API, "--v4-signing-enabled", "false", "--out", dst, src], env=env)
    return real


def owner(apk: Path) -> str:
    """APK の鍵の指紋"""
    out = run([build_tool("apksigner"), "verify", "--verbose", "--print-certs", apk]).stdout
    if not re.search(r"Verified using v3(\.\d)? scheme .*: true", out):
        raise Fail("署名を確かめられません:\n" + out)
    m = re.search(r"certificate SHA-256 digest: *([0-9a-f]+)", out)
    return m.group(1) if m else "?"


# ---------------------------------------------------------------- 外から確かめる
def inspect(apk: Path, abi: str) -> str:
    """出来た物を、もう一度外から確かめる。だめなら止まる。鍵の指紋を返す"""
    run([build_tool("zipalign"), "-c", "-P", "16", "4", apk])
    who = owner(apk)
    info = run([build_tool("aapt2"), "dump", "badging", apk]).stdout
    for need in (f"package: name='{APP['package']}'", f"minSdkVersion:'{API}'", f"targetSdkVersion:'{API}'", f"native-code: '{abi}'"):
        if need not in info:
            raise Fail(f"中身が違います: {need}\n{info[:1500]}")
    with zipfile.ZipFile(apk) as z:
        if broken := z.testzip():
            raise Fail(f"こわれたファイルが入っています: {broken}")
        packed = [i.filename for i in z.infolist() if i.compress_type and re.search(r"\.(gbp|gbi|gbf|ttf|so|dex)$", i.filename)]
        if packed:
            raise Fail(f"圧縮されています (メモリにそのまま映せません): {packed}")
        names = set(z.namelist())
    lost = [n for n in (f"lib/{abi}/lib{APP['library']}.so", "classes.dex", "assets/font.ttf", "assets/font.gbf", *(f"assets/{n}" for n in CONF["assets"]["packs"])) if n not in names]
    if lost:
        raise Fail(f"入っていない物があります: {lost}")
    return who


def make(abi: str = "arm64-v8a", key: Path | None = None, out: Path | None = None, name: str = "", code: int = 0, draw: bool = True) -> Path:
    t0 = time.time()
    name, code = name or version(), code or int((time.time() - 1767225600) // 60)
    if draw:
        art.make()
    elif old := art.stale():
        note("古い絵のまま作ります: " + "・".join(old))
    w = work(f"apk-{abi}")
    shutil.rmtree(w, ignore_errors=True)
    w.mkdir(parents=True)
    with step(f"APK を組み立てる ({abi}・版 {name})"):
        with ThreadPoolExecutor(2) as ex:
            n, j = ex.submit(native, abi, w), ex.submit(java, w, abi, code, name)
            j.result()
            lib = n.result()
        raw = w / "raw.apk"
        shutil.copy2(w / "base.apk", raw)
        with zipfile.ZipFile(raw, "a", zipfile.ZIP_STORED) as z:          # 圧縮しない。入れたときに広げ直さず、そのままメモリに映して使う
            z.write(w / "classes.dex", "classes.dex")
            z.write(lib, f"lib/{abi}/{lib.name}")
        run([build_tool("zipalign"), "-P", "16", "-f", "4", raw, w / "aligned.apk"])
        dst = (out or ROOT / "out" / f"{APP['file_name']}-{name}{ABIS[abi]}.apk").resolve()
        dst.parent.mkdir(parents=True, exist_ok=True)
        if key is None and abi != "x86_64" and home_key().exists():        # 仮想スマホの版は配らないので、試し用の鍵のまま
            key = home_key()
        real = sign(w / "aligned.apk", dst, key)
        who = inspect(dst, abi)
    good(f"{dst}  {human(dst.stat().st_size)}  版 {name} ({code})  鍵 {who[:16]}…{'' if real else '  ← 試し用の鍵 (配らない版)'}  {time.time() - t0:.0f} 秒")
    return dst


# ---------------------------------------------------------------- 命令
def cmd_apk(args) -> int:
    if args.verify:
        for f in args.verify:
            info = run([build_tool("aapt2"), "dump", "badging", f]).stdout
            abi = re.search(r"native-code: '([^']+)'", info)
            good(f"{f}: 検査に合格。鍵 {inspect(Path(f), abi.group(1) if abi else '')}")
        return 0
    f = make(args.abi, args.key, args.out, args.name, args.code, not args.no_art)
    if args.install:
        from . import phone
        phone.pick(args).install(f)
    return 0


def cmd_key(args) -> int:
    key = (args.path or home_key()).expanduser()
    if args.what == "show":
        r = run([find("keytool", "android"), "-list", "-v", "-keystore", key, "-storepass:env", "GBOX_PW"], env={"GBOX_PW": secret(key)}).stdout
        m = re.search(r"SHA256: *(\S+)", r)
        good(f"{key}\n  指紋 (SHA-256) {m.group(1).replace(':', '').lower() if m else '?'}")
        return 0
    if key.exists():
        raise Fail(f"もう鍵があります: {key}", "上書きはしません。新しい鍵で作った版は、前の版の上に入りません")
    if core.in_repo(key) and run([find("git"), "-C", ROOT, "check-ignore", "-q", key], check=False).returncode:
        raise Fail("リポジトリの中の、git に入る場所には作りません", "公開すると、だれでも本物そっくりの版を作れてしまいます")
    pw = secrets.token_urlsafe(24)
    make_key(key, pw, args.owner)
    f = key.with_suffix(".pass")
    f.write_text(pw + "\n")
    f.chmod(0o600)
    good(f"鍵     {key}\n  合言葉 {f}")
    say("この 2 つのファイルを、ほかの場所にも控えてください。なくすと、次の版を上から入れられなくなります (セーブも消えます)。人には見せないでください。")
    return 0


def add(sub):
    p = sub.add_parser("apk", help="APK を作る", description=__doc__, formatter_class=core.Doc)
    p.add_argument("--abi", default="arm64-v8a", choices=list(ABIS), help="arm64-v8a 本物のスマホ (既定) / x86_64 仮想スマホ")
    p.add_argument("--key", type=Path, help="この鍵で署名する")
    p.add_argument("--name", default="", help="版の名前 (既定は version.txt)")
    p.add_argument("--code", type=int, default=0, help="版の番号。入れかえのたびに大きくする (既定は 2026 年の初めからの分)")
    p.add_argument("--out", type=Path, help="書き出す場所")
    p.add_argument("--no-art", action="store_true", help="絵が古くても、描き直さずに作る")
    p.add_argument("--install", action="store_true", help="できたら、つながっているスマホに入れる")
    p.add_argument("--on", metavar="番号", help="スマホの番号 (tools/gbox phone list)")
    p.add_argument("--verify", nargs="+", metavar="APK", help="作らずに、この APK を検査する")
    p.set_defaults(run=cmd_apk)
    p = sub.add_parser("key", help="署名の鍵を作る・見る")
    p.add_argument("what", choices=["new", "show"])
    p.add_argument("path", nargs="?", type=Path, help=f"鍵の場所 (既定は {home_key()})")
    p.add_argument("--owner", default=APP["name"], help="鍵に書く名前。だれでも読めるので、本名は入れない")
    p.set_defaults(run=cmd_key)
