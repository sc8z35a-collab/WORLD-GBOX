"""準備と点検。

doctor は何も変えずに、足りない物だけを調べる。setup は、足りない物を用意する。
Google の部品 (SDK・NDK・仮想スマホ) は、Google の公式の一覧から場所と指紋 (SHA-1) を読み、公式の置き場からだけ取ってくる。
中身はリポジトリに入れない。版は tools/project.toml の [android] で決める。
"""
from __future__ import annotations

import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path

from . import core
from .core import DROID, Fail, bad, good, note, run, say, step, work

BASE = "https://dl.google.com/android/repository/"
LISTS = {"": "repository2-3.xml", "system-images;": "sys-img/{tag}/sys-img2-5.xml"}

APT = {                                     # Ubuntu 24.04 の名前
    "host": "clang clang-format cmake ninja-build gdb zlib1g-dev libvulkan-dev vulkan-tools vulkan-validationlayers vulkan-utility-libraries-dev glslc glslang-tools spirv-tools",
    "check": "libclang-rt-{clang}-dev",     # メモリや流れの検査 (ASan ・ TSan)
    "android": "openjdk-21-jdk-headless unzip",
    "phone": "libx11-6 libbsd0 unzip",
    "art": "python3-venv",
}
PIP = ["numpy==2.5.3", "pillow==13.0.0", "astc-encoder-py==0.1.12", "archspec==0.2.9"]


# ---------------------------------------------------------------- 点検
def version_of(cmd: list[str], pattern: str = r"(\d+(?:\.\d+)+)") -> str:
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=30, env={**os.environ, "JAVA_TOOL_OPTIONS": ""})
    except (OSError, subprocess.TimeoutExpired):
        return ""
    m = re.search(pattern, r.stdout + r.stderr)
    return m.group(1) if m else ("あり" if r.returncode == 0 else "")


def clang_major() -> str:
    return version_of(["clang", "--version"], r"version (\d+)") or "18"


def revision(p: Path) -> str:
    f = p / "source.properties"
    m = re.search(r"^Pkg\.Revision\s*=\s*(\S+)", f.read_text(errors="replace"), re.M) if f.is_file() else None
    return m.group(1) if m else ""


def android_parts() -> list[str]:
    return ["platform-tools", f"build-tools;{DROID['build_tools']}", f"platforms;{DROID['platform']}", f"ndk;{DROID['ndk']}"]


def phone_parts() -> list[str]:
    return ["platform-tools", "emulator", DROID["system_image"]]


def where(part: str, sdk: Path) -> Path:
    return sdk.joinpath(*part.split(";"))


def kvm() -> bool:
    """この機械で、仮想スマホを速く動かせるか"""
    return os.access("/dev/kvm", os.R_OK | os.W_OK)


def checks() -> dict[str, list[tuple[str, str, str]]]:
    """(名前, 見つかった版, 足りないときの言葉) を、まとまりごとに返す。版が空なら、足りない"""
    out: dict[str, list[tuple[str, str, str]]] = {}
    out["host"] = [(n, version_of([n, *a]), "") for n, a in (("clang", ["--version"]), ("clang-format", ["--version"]), ("cmake", ["--version"]), ("ninja", ["--version"]), ("gdb", ["--version"]), ("glslc", ["--version"]))]
    header = any(Path(p, "vulkan/vulkan.h").exists() for p in ("/usr/include", "/usr/local/include", os.environ.get("VULKAN_SDK", "/nowhere") + "/include"))
    out["host"].append(("Vulkan のヘッダー", "あり" if header else "", ""))
    layer = any(Path("/usr/share/vulkan/explicit_layer.d").glob("*validation*")) if Path("/usr/share/vulkan/explicit_layer.d").exists() else False
    out["host"].append(("Vulkan の検査 (validation layers)", "あり" if layer else "", ""))
    try:
        soft = core.vulkan("lavapipe")["VK_DRIVER_FILES"]
    except Fail:
        soft = ""
    out["host"].append(("ソフトウェアの描画 (lavapipe)", soft, "本物の GPU があれば、なくてもよい"))

    rt = subprocess.run(["bash", "-c", f"ls /usr/lib/llvm-{clang_major()}/lib/clang/*/lib/*/libclang_rt.*san*"], capture_output=True, text=True).stdout.split()
    out["check"] = [("ASan・TSan の部品", "あり" if rt else "", "")]

    sdk = core.sdk(must=False)
    out["android"] = [("Java (javac)", version_of(["javac", "-version"], r"javac (\S+)"), "17 以上")]
    out["android"] += [(p, revision(where(p, sdk)), "") for p in android_parts()]
    out["phone"] = [(p, revision(where(p, sdk)), "") for p in phone_parts()[1:]]
    out["phone"].append(("速い動かし方 (KVM)", "使える" if kvm() else "", "なくても動く。起動に 5〜10 分、操作も 20 倍ほど遅い"))
    try:
        py = core.py_with("numpy", "PIL")
    except Fail:
        py = ""
    try:
        astc = core.py_with("astc_encoder", "archspec")
    except Fail:
        astc = ""
    out["art"] = [("numpy と Pillow", py, ""), ("端末用の圧縮 (astc-encoder-py)", astc, "")]
    return out


TITLE = {"host": "このパソコンで組み立てて動かす", "check": "メモリと流れの検査", "android": "APK を作る", "phone": "仮想スマホ", "art": "絵を作る・並べる"}
OPTIONAL = ("KVM",)


def doctor(args=None) -> int:
    say(f"リポジトリ {core.ROOT}\n作業場     {core.WORK}  ({core.CORES} コア・空き {core.human(shutil.disk_usage(core.WORK if core.WORK.exists() else core.ROOT).free)})\nSDK        {core.sdk(must=False)}\n")
    lack: list[str] = []
    for group, rows in checks().items():
        say(core.paint(TITLE[group], "1"))
        for name, ver, extra in rows:
            if ver:
                good(f"{name}  {ver}")
            elif any(o in name for o in OPTIONAL):
                say(core.paint("△", "33"), f"{name}  なし ({extra})")
            else:
                bad(f"{name}  足りません{f' ({extra})' if extra else ''}")
                if group not in lack:
                    lack.append(group)
        say()
    if lack:
        say("次で用意できます:  " + core.paint(f"tools/gbox setup {' '.join(lack)}", "1"))
        return 1
    say("全部そろっています。次は  tools/gbox build  →  tools/gbox art  →  tools/gbox test")
    return 0


# ---------------------------------------------------------------- Google の部品
def catalog(parts: list[str]) -> dict[str, dict]:
    """公式の一覧から、部品ごとの場所・大きさ・指紋・約束の番号を読む"""
    want_os = {"linux": "linux", "darwin": "macosx", "win32": "windows"}.get(sys.platform, "linux")
    want_arch = {"x86_64": "x64", "AMD64": "x64", "arm64": "aarch64", "aarch64": "aarch64"}.get(os.uname().machine, "x64")
    files: dict[str, list[str]] = {}
    for p in parts:
        name = LISTS["system-images;"].format(tag="android" if p.split(";")[2] == "default" else p.split(";")[2]) if p.startswith("system-images;") else LISTS[""]
        files.setdefault(name, []).append(p)
    out: dict[str, dict] = {}
    for name, ps in files.items():
        with urllib.request.urlopen(BASE + name, timeout=60) as r:
            root = ET.fromstring(r.read())
        texts = {l.get("id"): l.text or "" for l in root.iter("license")}
        folder = name.rsplit("/", 1)[0] + "/" if "/" in name else ""
        for pk in root.iter("remotePackage"):
            path = pk.get("path")
            if path not in ps:
                continue
            channel = pk.find("channelRef")
            order = int(channel.get("ref").rsplit("-", 1)[1]) if channel is not None else 0
            for a in pk.iter("archive"):
                o, c = a.findtext("host-os"), a.findtext("host-arch")
                if (o and o != want_os) or (c and c != want_arch):
                    continue
                full = a.find("complete")
                rev = ".".join(pk.findtext(f"revision/{k}") or "" for k in ("major", "minor", "micro")).rstrip(".")
                lic = pk.find("uses-license")
                item = {"url": BASE + folder + full.findtext("url"), "size": int(full.findtext("size")), "sha1": full.findtext("checksum"), "rev": rev, "license": lic.get("ref") if lic is not None else "", "order": order}
                item["text"] = texts.get(item["license"], "")
                if path not in out or order < out[path]["order"]:      # 安定した版を先に選ぶ
                    out[path] = item
                break
    if gone := [p for p in parts if p not in out]:
        raise Fail("Google の一覧に、この部品がありません: " + ", ".join(gone), "tools/project.toml の [android] の版を、今ある版に変えてください")
    return out


def fetch(url: str, dst: Path, size: int, sha1: str):
    """途中からの続きと、やり直しができる取り込み。最後に指紋を確かめる"""
    if dst.exists() and dst.stat().st_size == size and digest(dst) == sha1:
        return
    part = dst.with_name(dst.name + ".part")
    for k in range(6):
        have = part.stat().st_size if part.exists() else 0
        if have < size:
            try:
                q = urllib.request.Request(url, headers={"Range": f"bytes={have}-"} if have else {})
                with urllib.request.urlopen(q, timeout=60) as r, open(part, "ab" if have and r.status == 206 else "wb") as f:
                    t = shown = time.time()
                    while b := r.read(1 << 20):
                        f.write(b)
                        if time.time() - shown > 5:
                            shown = time.time()
                            note(f"{dst.name}  {core.human(f.tell())} / {core.human(size)}  ({f.tell() / size:.0%}・{core.human((f.tell() - have) / (shown - t))}/秒)")
            except (urllib.error.URLError, OSError) as x:
                note(f"取り込みが切れました。続きからやり直します ({k + 1} 回目): {x}")
                time.sleep(2 ** k)
                continue
        if part.stat().st_size == size and digest(part) == sha1:
            part.rename(dst)
            return
        part.unlink()                                       # 中身が違う。はじめから
    raise Fail(f"取り込めませんでした: {url}")


def digest(p: Path) -> str:
    h = hashlib.sha1()
    with open(p, "rb") as f:
        while b := f.read(1 << 22):
            h.update(b)
    return h.hexdigest()


def agree(items: dict[str, dict], yes: bool, sdk: Path):
    """Google の約束を見せて、同意をもらう。同意した印は、公式の道具と同じ形で残す"""
    texts = {i["license"]: i["text"] for i in items.values() if i["license"]}
    for name, text in texts.items():
        mark = sdk / "licenses" / name
        key = hashlib.sha1(text.encode()).hexdigest()
        if mark.is_file() and key in mark.read_text():
            continue
        f = work("licenses", make=True) / f"{name}.txt"
        f.write_text(text, encoding="utf-8")
        if not yes:
            say(f"\nGoogle の部品を使うには、約束 ({name}) への同意が要ります。\n  全文: {f}\n  公式: https://developer.android.com/studio/terms")
            if not sys.stdin.isatty():
                raise Fail("同意がまだです", "全文を読んで、よければ --accept-license を付けてください")
            if input("  読んで同意しますか? [y/N] ").strip().lower() not in ("y", "yes", "はい"):
                raise Fail("同意がないので、やめました")
        mark.parent.mkdir(parents=True, exist_ok=True)
        with open(mark, "a", encoding="utf-8") as m:
            m.write(f"\n{key}")


def install(parts: list[str], yes: bool, force: bool = False):
    sdk = core.sdk(must=False)
    todo = [p for p in parts if force or not revision(where(p, sdk))]
    if not todo:
        good(f"SDK の部品は、そろっています ({sdk})")
        return
    try:
        sdk.mkdir(parents=True, exist_ok=True)
    except PermissionError:
        raise Fail(f"SDK の置き場に書けません: {sdk}", "ANDROID_HOME に、書ける場所を入れてください") from None
    items = catalog(todo)
    total = sum(i["size"] for i in items.values())
    say(f"取ってくる物: {len(items)} 個・{core.human(total)} → {sdk}")
    need = total * 5
    if shutil.disk_usage(sdk).free < need:
        raise Fail(f"空きが足りません (広げると約 {core.human(need)})")
    agree(items, yes, sdk)
    keep = work("dl", make=True)
    for p, i in items.items():
        dst = where(p, sdk)
        with step(f"{p}  {i['rev']}  {core.human(i['size'])}"):
            z = keep / i["url"].rsplit("/", 1)[1]
            fetch(i["url"], z, i["size"], i["sha1"])
            with tempfile.TemporaryDirectory(dir=sdk, prefix=".new-") as td:
                run([core.find("unzip", "android"), "-q", "-o", z, "-d", td])
                top = [x for x in Path(td).iterdir() if x.is_dir()]
                if len(top) != 1:
                    raise Fail(f"中身の形が変わっています: {z.name}")
                if dst.exists():
                    old = dst.with_name(dst.name + ".old")
                    shutil.rmtree(old, ignore_errors=True)
                    dst.rename(old)
                    shutil.rmtree(old, ignore_errors=True)
                dst.parent.mkdir(parents=True, exist_ok=True)
                top[0].rename(dst)
            z.unlink()


# ---------------------------------------------------------------- 準備
def apt(groups: list[str]):
    names = sorted({n for g in groups for n in APT.get(g, "").format(clang=clang_major()).split()})
    if "host" in groups:
        try:
            core.vulkan("lavapipe")
        except Fail:
            names.append("mesa-vulkan-drivers")
    if not shutil.which("dpkg-query"):
        note("apt のない機械なので、次の物は自分で入れてください: " + " ".join(names))
        return
    have = subprocess.run(["dpkg-query", "-W", "-f", "${db:Status-Abbrev} ${Package}\n", *names], capture_output=True, text=True).stdout
    lack = [n for n in names if not re.search(rf"^ii +{re.escape(n)}$", have, re.M)]
    if "openjdk-21-jdk-headless" in lack and version_of(["javac", "-version"], r"javac (\d+)"):
        lack.remove("openjdk-21-jdk-headless")
    if "unzip" in lack and shutil.which("unzip"):
        lack.remove("unzip")
    if not lack:
        good("apt の部品は、そろっています")
        return
    sudo = [] if os.geteuid() == 0 else ["sudo"]
    env = {"DEBIAN_FRONTEND": "noninteractive"}
    with step("apt で入れる: " + " ".join(lack)):
        run([*sudo, "apt-get", "update", "-qq"], log="apt-update", env=env, check=False)
        run([*sudo, "apt-get", "install", "-y", "-qq", "--no-install-recommends", *lack], log="apt-install", env=env)


def python_parts():
    try:
        core.py_with("numpy", "PIL")
        core.py_with("astc_encoder", "archspec")
        good("Python の部品は、そろっています")
        return
    except Fail:
        pass
    with step("Python の部品を、専用の置き場に入れる: " + " ".join(PIP)):
        v = work("venv")
        run([sys.executable, "-m", "venv", v], log="venv")
        run([v / "bin/python", "-m", "pip", "install", "-q", "--disable-pip-version-check", *PIP], log="pip")


def setup(args) -> int:
    groups = list(dict.fromkeys(args.group or ["host"]))
    if "all" in groups:
        groups = ["host", "check", "android", "phone", "art"]
    say("用意する物: " + "・".join(TITLE[g] for g in groups))
    if not args.no_apt:
        apt(groups)
    parts: list[str] = []
    if "android" in groups:
        parts += android_parts()
    if "phone" in groups:
        parts += [p for p in phone_parts() if p not in parts]
    if parts:
        install(parts, args.accept_license, args.force)
    if "art" in groups:
        python_parts()
    say()
    left = [(g, n) for g, rows in checks().items() if g in groups for n, v, _ in rows if not v and not any(o in n for o in OPTIONAL)]
    for g, n in left:
        bad(f"まだ足りません: {n} ({TITLE[g]})")
    if not left:
        good("用意ができました")
    return 1 if left else 0


def add(sub):
    p = sub.add_parser("doctor", help="足りない物がないかを調べる (何も変えない)")
    p.set_defaults(run=doctor)
    p = sub.add_parser("setup", help="足りない物を用意する", description="足りない物だけを用意します。もうある物には触りません。")
    p.add_argument("group", nargs="*", choices=[*TITLE, "all"], help="host このパソコンで動かす (既定) / check 検査 / android APK / phone 仮想スマホ / art 絵 / all 全部")
    p.add_argument("--accept-license", action="store_true", help="Google の部品の約束を読んで、同意した")
    p.add_argument("--no-apt", action="store_true", help="apt は使わない (SDK と Python の部品だけ)")
    p.add_argument("--force", action="store_true", help="SDK の部品を、もうあっても入れ直す")
    p.set_defaults(run=setup)
