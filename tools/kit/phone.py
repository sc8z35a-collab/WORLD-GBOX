"""仮想スマホ (Google の Android エミュレーター) と、USB でつないだ本物のスマホを、同じ命令で動かす。

  tools/gbox phone start                     仮想スマホを起動して、使えるようになるまで待つ (なければ作る)
  tools/gbox phone install                   いまの版を作って入れる (APK を渡せば、それを入れる)
  tools/gbox phone do "open; wait 60; shot a; tap 320 700; wait 5; shot b"
  tools/gbox phone log                       アプリの記録を見る
  tools/gbox phone stop

台本の言葉 (; か行で区切る。# から後ろは説明。場所は画素)
  dp                           これから後の場所を、画素ではなく dp で書く (tools/gbox app の台本と同じ数字になる)
  open / close / kill          アプリを開く / 完全に止める / 裏にいるときだけ片づけさせる
  wait 秒                      待つ
  until 文字 [秒]              記録にその文字 (正規表現) が出るまで待つ (既定 120 秒)
  tap x y | long x y [秒] | drag x y x y [秒] | pinch x y 幅 幅 [秒]      指 (pinch は仮想スマホだけ)
  back | home | recents | key 名前                                        ボタン (key VOLUME_UP など)
  text 文字                    文字を打つ (英数字だけ)
  rotate 0..3                  画面の向き (0 縦, 1 左に倒す, 2 逆さま, 3 右に倒す)
  battery 量 [ac|usb|off]      電池の量と充電 / heat 0..6 熱さの知らせ / calm 両方を元に戻す
  size 幅x高さ [密度]          画面の大きさを変える (size reset で元に戻す)
  shot 名前 | log 名前         画面の写真 / 記録を残す
  check alive|dead|front|service|noservice|log 文字|nolog 文字            そうなっていなければ、そこで失敗にする
  sh 命令                      スマホの中で命令を動かす

KVM (仮想化) のない機械でも動く。そのときは 1 つの CPU をまるごと真似るので、起動に 5〜10 分、アプリの計算は 20 倍ほど遅い。
画面は機械の CPU で直接描くので、そこまでは遅くない。くわしくは docs/tools/phone.md 。
"""
from __future__ import annotations

import os
import re
import shlex
import signal
import struct
import subprocess
import sys
import time
from pathlib import Path

from . import core, setup
from .core import APP, CONF, DROID, Fail, bad, good, human, note, paint, run, say, sdk_part, step, work

SHAPE = CONF["phone"]
BOOT_LIMIT = 1800


def home() -> Path:
    return work("phone", make=True)


def surroundings() -> dict[str, str]:
    d = home()
    (d / "avd").mkdir(exist_ok=True)
    (d / "home").mkdir(exist_ok=True)
    return {"ANDROID_AVD_HOME": str(d / "avd"), "ANDROID_EMULATOR_HOME": str(d / "home"), "ANDROID_SDK_ROOT": str(core.sdk()), "ANDROID_HOME": str(core.sdk())}


# ---------------------------------------------------------------- 仮想スマホの形
def create(name: str, size: str, density: int, ram: int, cores: int, data: int, force: bool = False):
    """仮想スマホを 1 台作る。公式の avdmanager と同じ形の設定ファイルを、必要な行だけ直接書く"""
    image = DROID["system_image"]
    folder = sdk_part(*image.split(";"), setup="phone")
    d, ini = home() / "avd" / f"{name}.avd", home() / "avd" / f"{name}.ini"
    surroundings()
    if ini.exists() and not force:
        raise Fail(f"もうあります: {name}", "作り直すときは --force (中のアプリとデータは消えます)")
    if running(name):
        raise Fail(f"動いている間は作り直せません: {name}", "tools/gbox phone stop")
    if force and d.exists():
        for f in sorted(d.rglob("*"), reverse=True):
            f.rmdir() if f.is_dir() and not f.is_symlink() else f.unlink()
    d.mkdir(parents=True, exist_ok=True)
    w, h = size.split("x")
    _, api, tag, abi = image.split(";")
    conf = {
        "AvdId": name, "avd.ini.displayname": name, "avd.ini.encoding": "UTF-8", "target": api, "abi.type": abi, "tag.id": tag, "tag.ids": tag, "PlayStore.enabled": "no",
        "image.sysdir.1": str(folder.relative_to(core.sdk())) + "/", "hw.cpu.arch": "x86_64" if abi == "x86_64" else "arm64", "hw.cpu.ncore": cores, "hw.ramSize": ram, "vm.heapSize": 512,
        "disk.dataPartition.size": f"{data}G", "hw.lcd.width": w, "hw.lcd.height": h, "hw.lcd.density": density, "hw.initialOrientation": "portrait", "hw.keyboard": "yes", "hw.mainKeys": "no",
        "hw.gpu.enabled": "yes", "hw.gpu.mode": "swiftshader", "hw.audioInput": "no", "hw.audioOutput": "no", "hw.camera.back": "none", "hw.camera.front": "none", "hw.gps": "no", "hw.sdCard": "no",
        "showDeviceFrame": "no", "fastboot.forceColdBoot": "yes", "fastboot.forceFastBoot": "no", "runtime.network.latency": "none", "runtime.network.speed": "full",
    }
    (d / "config.ini").write_text("".join(f"{k}={v}\n" for k, v in conf.items()), encoding="utf-8")
    ini.write_text(f"avd.ini.encoding=UTF-8\npath={d}\npath.rel=avd/{name}.avd\ntarget={api}\n", encoding="utf-8")
    good(f"仮想スマホを作りました: {name} (Android {DROID['release']}・{size}・密度 {density}・RAM {ram} MB)")


def pid_of(name: str) -> int:
    f = home() / f"{name}.pid"
    try:
        pid = int(f.read_text())
        with open(f"/proc/{pid}/cmdline", "rb") as c:
            return pid if name.encode() in c.read() else 0
    except (OSError, ValueError):
        return 0


def running(name: str) -> bool:
    return pid_of(name) > 0


def start(name: str, port: int, gpu: str, window: bool, extra: list[str]) -> int:
    """裏で起動する。落ちたときの様子は <作業場>/phone/<名前>.log に残る"""
    if running(name):
        good(f"もう動いています: {name}")
        return pid_of(name)
    exe = sdk_part("emulator", "emulator", setup="phone")
    fast = setup.kvm()
    env = {**os.environ, **surroundings()}
    for k in ("HTTPS_PROXY", "HTTP_PROXY", "https_proxy", "http_proxy", "ALL_PROXY", "all_proxy"):   # 仮想スマホの網の設定が、外の代理の設定で止まらないように
        env.pop(k, None)
    cmd = [str(exe), "-avd", name, "-port", str(port), "-no-audio", "-no-boot-anim", "-no-snapshot", "-no-metrics", "-show-kernel", "-gpu", gpu]
    if not window:
        cmd.append("-no-window")
    if fast:
        cmd += ["-accel", "on"]
    else:                                                                     # 命令を 1 つずつ真似る。流れは 1 本のまま (増やすと、かえって 4 倍遅い)
        cmd += ["-accel", "off"]
        env["ANDROID_I_WANT_MY_TCG"] = "yes"
    for f in (home() / "avd" / f"{name}.avd").glob("*.lock"):                 # 前に急に止まったときの残り
        f.unlink()
    log = open(home() / f"{name}.log", "wb")
    nice = (lambda: os.nice(-3)) if hasattr(os, "geteuid") and os.geteuid() == 0 else None
    p = subprocess.Popen([*cmd, *extra], stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env, cwd=home(), start_new_session=True, preexec_fn=nice)
    (home() / f"{name}.pid").write_text(str(p.pid))
    say(f"起動しています: {name}  ({'KVM で速く動きます' if fast else 'KVM がないので、5〜10 分かかります'}・記録 {log.name})")
    return p.pid


# ---------------------------------------------------------------- スマホ 1 台
class Phone:
    """adb でつながったスマホ 1 台。仮想でも本物でも、使い方は同じ"""

    def __init__(self, serial: str):
        self.serial = serial
        self.exe = str(sdk_part("platform-tools", "adb", setup="phone"))
        self.virtual = serial.startswith("emulator-")
        self.since = ""
        self.dp = 1.0                              # 台本の場所に掛ける数

    # ---- 下の道具
    def adb(self, *args, timeout: float = 120, check: bool = True) -> str:
        try:
            r = subprocess.run([self.exe, "-s", self.serial, *map(str, args)], capture_output=True, timeout=timeout)
        except subprocess.TimeoutExpired:
            if check:
                raise Fail(f"スマホの返事がありません ({timeout:.0f} 秒): {' '.join(map(str, args))[:200]}") from None
            return ""
        out = (r.stdout + r.stderr).decode("utf-8", "replace").replace("\r\n", "\n")
        if check and r.returncode:
            raise Fail(f"adb {' '.join(map(str, args))[:200]}\n{out.strip()[-1500:]}")
        return out

    def sh(self, cmd: str, timeout: float = 120, check: bool = False) -> str:
        return self.adb("shell", cmd, timeout=timeout, check=check)

    def prop(self, name: str) -> str:
        return self.sh(f"getprop {name}", timeout=20).strip()

    def online(self) -> bool:
        return self.adb("get-state", timeout=10, check=False).strip() == "device"

    def booted(self) -> bool:
        return self.online() and self.prop("sys.boot_completed") == "1"

    # ---- 起動を待つ
    def wait(self, name: str = "", limit: float = BOOT_LIMIT):
        t0, slow, said = time.time(), self.virtual and not setup.kvm(), 0.0

        def alive():
            if name and not running(name):
                tail = "\n".join((home() / f"{name}.log").read_text(errors="replace").splitlines()[-12:])
                raise Fail(f"仮想スマホが止まりました:\n{tail}", f"全部の記録: {home() / f'{name}.log'}")
            if time.time() - t0 > limit:
                raise Fail(f"{limit:.0f} 秒たっても起動しません")

        while not self.online():
            alive()
            time.sleep(1)
        note(f"つながりました ({time.time() - t0:.0f} 秒)")
        if slow:                                  # 遅い機械では、Android が「固まった」と見て自分を起こし直し続ける。早いうちに、待つ時間を 30 倍にのばしておく
            self.adb("root", timeout=60, check=False)
            while "30" not in self.sh("setprop ro.hw_timeout_multiplier 30; getprop ro.hw_timeout_multiplier", timeout=15):
                alive()
                time.sleep(1)
            note(f"待つ時間をのばしました ({time.time() - t0:.0f} 秒)")
        while not self.booted():
            alive()
            if time.time() - said > 60:
                said = time.time()
                note(f"起動中… ({time.time() - t0:.0f} 秒)")
            time.sleep(3)
        good(f"起動しました ({time.time() - t0:.0f} 秒): {self.describe()}")
        self.prepare()

    def prepare(self):
        """試しやすいように、動きの飾り・画面の眠り・はじめの案内をなくす"""
        if not self.virtual:
            return
        cmds = [f"settings put global {k} 0" for k in ("window_animation_scale", "transition_animation_scale", "animator_duration_scale", "verifier_verify_adb_installs", "package_verifier_user_consent")]
        cmds += ["settings put secure immersive_mode_confirmations confirmed", "locksettings set-disabled true", "svc power stayon true", "input keyevent KEYCODE_WAKEUP", "wm dismiss-keyguard"]
        self.sh("; ".join(cmds) + " > /dev/null 2>&1", timeout=300)

    def describe(self) -> str:
        v = self.sh("getprop ro.product.model; getprop ro.build.version.release; getprop ro.product.cpu.abi; wm size", timeout=60).split("\n")
        return f"{v[0]}・Android {v[1]}・{v[2]}・{v[3].rsplit(' ', 1)[-1]}" if len(v) > 3 else self.serial

    # ---- アプリ
    def install(self, apk: Path):
        """送ってから入れる 2 段がまえ。遅い仮想スマホでも、途中で切れない"""
        abi = self.prop("ro.product.cpu.abi")
        with step(f"入れる: {apk.name} ({human(apk.stat().st_size)}) → {self.serial}"):
            self.adb("push", apk, "/data/local/tmp/gbox.apk", timeout=900)
            out = self.sh("pm install -r /data/local/tmp/gbox.apk; rm -f /data/local/tmp/gbox.apk", timeout=2400)
        if "Success" not in out:
            if "NO_MATCHING_ABIS" in out:
                raise Fail(f"このスマホ ({abi}) 向けの APK ではありません", f"tools/gbox apk --abi {abi}")
            if "UPDATE_INCOMPATIBLE" in out:
                raise Fail("前の版と鍵が違うので、上から入れられません", f"前の版を消してから入れます (セーブも消えます): tools/gbox phone sh 'pm uninstall {APP['package']}'")
            raise Fail("入れられませんでした:\n" + out.strip())
        good("入りました")

    def pid(self) -> str:
        return self.sh(f"pidof {APP['package']}", timeout=30).strip()

    def open(self) -> str:
        self.sh("input keyevent KEYCODE_WAKEUP; wm dismiss-keyguard", timeout=60)
        out = self.sh(f"am start -W -n {APP['package']}/{APP['activity']}", timeout=600)
        if "Error" in out:
            raise Fail("開けません:\n" + out.strip(), "tools/gbox phone install で入れましたか?")
        m = re.search(r"TotalTime: (\d+)", out)
        return f"開きました ({int(m.group(1)) / 1000:.1f} 秒)" if m else "開きました"

    def log(self, lines: int = 0, everything: bool = False) -> str:
        """アプリの記録。everything=True なら、Android 全体の分も"""
        tags = "" if everything else "-s " + " ".join(f"{t}:V" for t in (*APP["log_tags"], "AndroidRuntime", "DEBUG", "libc"))
        since = f"-T '{self.since}'" if self.since and not lines else ""
        text = self.sh(f"logcat -d -v time {f'-t {lines}' if lines else since} {tags}", timeout=120)
        return "\n".join(l for l in text.splitlines() if "Access denied finding property" not in l)     # 描画部品が、ない設定を探しているだけ

    def begin(self):
        """これからの記録だけを見るための印をつける"""
        self.since = self.sh("date '+%m-%d %H:%M:%S.000'", timeout=30).strip()

    def shot(self, out: Path):
        out.parent.mkdir(parents=True, exist_ok=True)
        for _ in range(3):
            r = subprocess.run([self.exe, "-s", self.serial, "exec-out", "screencap", "-p"], capture_output=True, timeout=180)
            if r.stdout.startswith(b"\x89PNG"):
                out.write_bytes(r.stdout)
                return
            time.sleep(1)
        raise Fail("画面を写せません: " + (r.stdout + r.stderr).decode("utf-8", "replace")[:300])

    # ---- 指
    def pinch(self, x: float, y: float, a: float, b: float, sec: float):
        """2 本指。仮想スマホの画面の部品に、指の動きを直接書きこむ"""
        if not self.virtual:
            raise Fail("pinch は仮想スマホだけです")
        self.adb("root", timeout=60, check=False)
        info = self.sh("getevent -p", timeout=30)
        dev = top = ""
        for block in re.split(r"add device \d+: ", info)[1:]:
            if m := re.search(r"0035 .*?max (\d+)", block):
                dev, top = block.split()[0], m.group(1)
                break
        if not dev:
            raise Fail("画面の部品が見つかりません")
        w, h = self.screen()
        ev = lambda t, c, v: struct.pack("<qqHHi", 0, 0, t, c, v)          # noqa: E731
        sx, sy = int(top) / w, int(top) / h
        n = max(6, int(sec * 20))
        frames = []
        for k in range(n + 1):
            d = (a + (b - a) * k / n) / 2
            f = b""
            for i, dx in ((0, -d), (1, d)):
                f += ev(3, 0x2F, i) + (ev(3, 0x39, 100 + i) if k == 0 else b"") + ev(3, 0x35, int((x + dx) * sx)) + ev(3, 0x36, int(y * sy)) + (ev(3, 0x3A, 0x400) if k == 0 else b"")
            frames.append(f + (ev(1, 0x14A, 1) if k == 0 else b"") + ev(0, 0, 0))
        frames.append(ev(3, 0x2F, 0) + ev(3, 0x39, -1) + ev(3, 0x2F, 1) + ev(3, 0x39, -1) + ev(1, 0x14A, 0) + ev(0, 0, 0))
        tmp = work("run", make=True) / "pinch.bin"
        tmp.write_bytes(b"".join(f.ljust(24 * 16, b"\0") for f in frames))
        self.adb("push", tmp, "/data/local/tmp/pinch.bin")
        self.sh(f"i=0; while [ $i -lt {len(frames)} ]; do dd if=/data/local/tmp/pinch.bin of={dev} bs=384 skip=$i count=1 2>/dev/null; i=$((i+1)); sleep {sec / n:.3f}; done; rm /data/local/tmp/pinch.bin", timeout=120)

    def screen(self) -> tuple[int, int]:
        m = re.findall(r"size: (\d+)x(\d+)", self.sh("wm size", timeout=60))
        return (int(m[-1][0]), int(m[-1][1])) if m else (1080, 2400)

    # ---- 台本
    def play(self, script: str, out: Path):
        out.mkdir(parents=True, exist_ok=True)
        self.begin()
        self.dp, t0 = 1.0, time.time()
        for line in core.script(script):
            op, *a = shlex.split(line)
            t = time.time()
            try:
                told = self.act(op, a, out)
            except (IndexError, ValueError):
                raise Fail(f"台本の書き方が違います: {line}", "tools/gbox phone --help に、言葉の一覧があります") from None
            except Fail:
                self.keep(out)
                raise
            say(f"  {t - t0:6.1f} 秒  {line}{paint('  ' + told, '2') if told else ''}")
        self.keep(out)

    def keep(self, out: Path):
        (out / "log.txt").write_text(self.log(), encoding="utf-8")

    def act(self, op: str, a: list[str], out: Path) -> str | None:
        num = [float(v) if re.fullmatch(r"-?\d+(\.\d+)?", v) else v for v in a]
        if op in ("tap", "long", "drag", "pinch"):
            num = [v * self.dp if k < (2 if op in ("tap", "long") else 4) else v for k, v in enumerate(num)]
        pkg = APP["package"]
        match op:
            case "dp":
                m = re.findall(r"density: (\d+)", self.sh("wm density", timeout=60))
                self.dp = int(m[-1]) / 160 if m else 1.0
                return f"1 dp = {self.dp:.3f} 画素"
            case "open":
                return self.open()
            case "close":
                self.sh(f"am force-stop {pkg}")
            case "kill":
                self.sh(f"am kill {pkg}")
            case "wait":
                time.sleep(num[0])
            case "until":
                limit, t, words = (num[-1], time.time(), " ".join(a[:-1])) if len(a) > 1 and isinstance(num[-1], float) else (120, time.time(), " ".join(a))
                while not (m := re.search(words, self.log())):
                    if time.time() - t > limit:
                        raise Fail(f"{limit:.0f} 秒待っても、記録に出ません: {words}")
                    time.sleep(1)
                return m.group(0)
            case "tap":
                self.sh(f"input tap {num[0]:.0f} {num[1]:.0f}")
            case "long":
                self.sh(f"input swipe {num[0]:.0f} {num[1]:.0f} {num[0]:.0f} {num[1]:.0f} {(num[2] if len(num) > 2 else .8) * 1000:.0f}")
            case "drag":
                self.sh(f"input swipe {num[0]:.0f} {num[1]:.0f} {num[2]:.0f} {num[3]:.0f} {(num[4] if len(num) > 4 else .5) * 1000:.0f}")
            case "pinch":
                self.pinch(num[0], num[1], num[2], num[3], num[4] if len(num) > 4 else .8)
            case "back" | "home" | "recents" | "key":
                name = {"back": "BACK", "home": "HOME", "recents": "APP_SWITCH"}.get(op) or a[0].upper()
                self.sh(f"input keyevent KEYCODE_{name.removeprefix('KEYCODE_')}")
            case "text":
                words = " ".join(a)
                if not words.isascii():
                    raise Fail("text で打てるのは、英数字と記号だけです (Android の input の決まり)")
                self.sh("input text " + shlex.quote(words.replace(" ", "%s")))
            case "rotate":
                self.sh(f"settings put system accelerometer_rotation 0; settings put system user_rotation {int(num[0])}")
            case "battery":
                self.sh(f"dumpsys battery unplug; dumpsys battery set level {int(num[0])}" + (f"; dumpsys battery set {a[1]} 1" if len(a) > 1 and a[1] != "off" else ""))
            case "heat":
                self.sh(f"cmd thermalservice override-status {int(num[0])}")
            case "calm":
                self.sh("dumpsys battery reset; cmd thermalservice reset")
            case "size":
                self.sh("wm size reset; wm density reset" if a[0] == "reset" else f"wm size {a[0]}" + (f"; wm density {a[1]}" if len(a) > 1 else ""))
            case "shot":
                self.shot(out / f"{a[0]}.png")
            case "log":
                (out / f"{a[0]}.txt").write_text(self.log(), encoding="utf-8")
            case "sh":
                return self.sh(" ".join(a)).strip()
            case "check":
                return self.check(a)
            case _:
                raise Fail(f"知らない言葉です: {op}", "tools/gbox phone --help に、言葉の一覧があります")
        return None

    def check(self, a: list[str]) -> str:
        pkg, what, words = APP["package"], a[0], " ".join(a[1:])
        if what in ("alive", "dead"):
            ok = bool(self.pid()) == (what == "alive")
        elif what == "front":
            ok = pkg in self.sh("dumpsys activity activities | grep -E 'topResumedActivity|ResumedActivity' | head -3")
        elif what in ("service", "noservice"):
            ok = ("ServiceRecord" in self.sh(f"dumpsys activity services {pkg}")) == (what == "service")
        elif what in ("log", "nolog"):
            ok = bool(re.search(words, self.log())) == (what == "log")
        else:
            raise ValueError(what)
        if not ok:
            raise Fail(f"確かめたことが、違っていました: {' '.join(a)}")
        return "よし"

    # ---- 様子
    def facts(self) -> str:
        """アプリの今の様子を、1 つにまとめる: メモリ・CPU・サービス・通知・前に止まった理由・なめらかさ"""
        pkg, out = APP["package"], [f"スマホ      {self.describe()}"]
        up = self.sh("cat /proc/uptime /proc/loadavg", timeout=30).split()
        if len(up) > 4:
            out.append(f"動いている  {float(up[0]) / 60:.0f} 分・混み具合 {up[2]}")
        pid = self.pid()
        out.append(f"アプリ      {'動いています (番号 ' + pid + ')' if pid else '動いていません'}")
        if pid:
            mem = self.sh(f"dumpsys meminfo -s {pkg}", timeout=120)
            for k, name in (("TOTAL PSS", "メモリ (合計)"), ("Native Heap", "  C++ の分"), ("Graphics", "  絵の分"), ("TOTAL SWAP PSS", "  追い出された分")):
                if m := re.search(rf"{k}:\s+(\d+)", mem):
                    out.append(f"{name:<10}  {int(m.group(1)) / 1024:.0f} MB")
            top = [l.split() for l in self.sh(f"top -b -n 1 -H -p {pid} -o %CPU,CMDLINE,THREAD", timeout=60).splitlines()[-40:]]
            busy = [f"{l[-1]} {l[0]}%" for l in top if l and re.fullmatch(r"\d+(\.\d+)?", l[0]) and float(l[0]) > 1]
            if busy:
                out.append("いそがしい  " + "・".join(busy[:8]))
        if fps := self.smooth():
            out.append(f"なめらかさ  {fps}")
        svc = self.sh(f"dumpsys activity services {pkg}", timeout=60)
        out.append("サービス    " + ("・".join(re.findall(r"ServiceRecord\{\S+ \S+ ([^\s}]+)", svc)) or "なし"))
        text = re.findall(rf"pkg={re.escape(pkg)} .*", self.sh("dumpsys notification --noredact | grep -A 30 NotificationRecord | grep 'pkg='", timeout=60))
        out.append(f"通知        {len(text)} 件")
        why = re.findall(r"reason=(\d+) \(([^)]*)\).*?(?:description=([^\n]*))?", self.sh(f"dumpsys activity exit-info {pkg}", timeout=60))
        if why:
            out.append("前に止まった理由  " + "・".join(f"{n}({c})" for c, n, _ in why[:4]))
        return "\n".join(out)

    def smooth(self) -> str:
        """画面が何枚出たかを、Android の合成の記録から数える"""
        name = next((l.strip() for l in self.sh("dumpsys SurfaceFlinger --list", timeout=60).splitlines() if APP["package"] in l and "SurfaceView" in l and "BLAST" in l), "")
        if not name:
            return ""
        rows = [l.split() for l in self.sh(f"dumpsys SurfaceFlinger --latency {shlex.quote(name)}", timeout=60).splitlines()[1:]]
        t = [int(r[1]) for r in rows if len(r) == 3 and r[1].isdigit() and 0 < int(r[1]) < 1 << 62]
        gaps = [(b - a) / 1e6 for a, b in zip(t, t[1:]) if b > a]
        if len(gaps) < 5:
            return ""
        gaps.sort()
        return f"1 秒 {1000 * len(gaps) / sum(gaps):.1f} 枚・まん中 {gaps[len(gaps) // 2]:.1f} ミリ秒・遅い 1% {gaps[int(len(gaps) * .99)]:.1f} ミリ秒"

    def crash(self) -> str:
        """落ちたときの記録。アプリが自分で書いた物と、Android の物"""
        self.adb("root", timeout=60, check=False) if self.virtual else None
        own = self.sh(f"cat /data/data/{APP['package']}/{APP['crash_file']} 2>/dev/null", timeout=30).strip()
        sys_ = self.sh("logcat -d -b crash -v time", timeout=60).strip()
        return "\n\n".join(filter(None, (own and "---- アプリの記録\n" + own, "beginning of crash" in sys_ and "---- Android の記録\n" + sys_[-6000:])))


# ---------------------------------------------------------------- どのスマホを使うか
def devices() -> list[tuple[str, str]]:
    out = subprocess.run([str(sdk_part("platform-tools", "adb", setup="phone")), "devices"], capture_output=True, text=True, timeout=60).stdout
    return [tuple(l.split("\t")[:2]) for l in out.splitlines()[1:] if "\t" in l]


def pick(args) -> Phone:
    """--on があればそのスマホ、なければ、つながっている 1 台"""
    want = getattr(args, "on", None)
    have = devices()
    if want:
        want = f"emulator-{want}" if want.isdigit() and len(want) == 4 else want
        if want not in (s for s, _ in have):
            raise Fail(f"つながっていません: {want}", "tools/gbox phone list")
        return Phone(want)
    ready = [s for s, st in have if st == "device"]
    if len(ready) == 1:
        return Phone(ready[0])
    if not ready:
        raise Fail("スマホがつながっていません" + (f" ({'・'.join(f'{s} {st}' for s, st in have)})" if have else ""), "tools/gbox phone start で仮想スマホを起動できます")
    raise Fail("スマホが 2 台以上つながっています: " + "・".join(ready), "--on 番号 で選んでください")


# ---------------------------------------------------------------- 命令
def cmd_new(args) -> int:
    create(args.name, args.size, args.density, args.ram, args.cores, args.data, args.force)
    return 0


def cmd_start(args) -> int:
    if not (home() / "avd" / f"{args.name}.ini").exists():
        create(args.name, SHAPE["size"], SHAPE["density"], SHAPE["ram"], SHAPE["cores"], SHAPE["data"])
    start(args.name, args.port, args.gpu, args.window, args.extra)
    if not args.no_wait:
        Phone(f"emulator-{args.port}").wait(args.name)
    return 0


def cmd_wait(args) -> int:
    Phone(f"emulator-{args.port}").wait(args.name)
    return 0


def cmd_stop(args) -> int:
    pid = pid_of(args.name)
    if not pid:
        good(f"動いていません: {args.name}")
        return 0
    Phone(f"emulator-{args.port}").adb("emu", "kill", timeout=20, check=False)
    end = time.time() + 40
    while running(args.name) and time.time() < end:
        time.sleep(.5)
    if running(args.name):
        os.killpg(pid, signal.SIGKILL)
    (home() / f"{args.name}.pid").unlink(missing_ok=True)
    good(f"止めました: {args.name}")
    return 0


def cmd_list(args) -> int:
    for f in sorted((home() / "avd").glob("*.ini")):
        say(f"仮想スマホ {f.stem}: {'動いています' if running(f.stem) else '止まっています'}")
    for s, st in devices():
        say(f"つながっている {s}: {Phone(s).describe() if st == 'device' else st}")
    return 0


def cmd_install(args) -> int:
    p = pick(args)
    if args.apk:
        p.install(args.apk)
    else:
        from . import apk
        p.install(apk.make(p.prop("ro.product.cpu.abi")))
    return 0


def cmd_do(args) -> int:
    out = (args.out or work("run", "phone", make=True)).resolve()
    pick(args).play(args.script, out)
    good(f"写真と記録: {out}")
    return 0


def cmd_shot(args) -> int:
    pick(args).shot(args.out.resolve())
    good(str(args.out.resolve()))
    return 0


def cmd_log(args) -> int:
    p = pick(args)
    if args.crash:
        t = p.crash()
        say(t or "落ちた記録はありません")
        if t:
            note("番地をソースの行に直すには:  tools/gbox phone log --crash | tools/gbox where -")
        return 0
    if args.follow:
        tags = [] if args.all else ["-s", *(f"{t}:V" for t in (*APP["log_tags"], "AndroidRuntime", "DEBUG"))]
        return subprocess.call([p.exe, "-s", p.serial, "logcat", "-v", "time", *tags])
    say(p.log(args.lines, args.all).rstrip())
    return 0


def cmd_facts(args) -> int:
    say(pick(args).facts())
    return 0


def cmd_sh(args) -> int:
    p = pick(args)
    return subprocess.call([p.exe, "-s", p.serial, "shell", *args.cmd])


def add(sub):
    top = sub.add_parser("phone", help="仮想スマホ・つないだスマホで試す", description=__doc__, formatter_class=core.Doc)
    s = top.add_subparsers(dest="what", required=True, metavar="すること")

    def new(name, fn, text, virtual=False):
        p = s.add_parser(name, help=text, description=text)
        p.set_defaults(run=fn)
        if virtual:
            p.add_argument("--name", default=SHAPE["name"], help=f"仮想スマホの名前 (既定 {SHAPE['name']})")
            p.add_argument("--port", type=int, default=SHAPE["port"], help=f"つなぎ口 (既定 {SHAPE['port']}。2 台目は +2)")
        else:
            p.add_argument("--on", metavar="番号", help="スマホを選ぶ (phone list に出る番号)")
        return p

    p = new("new", cmd_new, "仮想スマホを作る (start が自動で作るので、形を変えたいときだけ)", True)
    for k, t in (("size", str), ("density", int), ("ram", int), ("cores", int), ("data", int)):
        p.add_argument(f"--{k}", type=t, default=SHAPE[k], help=f"既定 {SHAPE[k]}")
    p.add_argument("--force", action="store_true", help="あっても作り直す (中のデータは消える)")
    p = new("start", cmd_start, "仮想スマホを起動して、使えるまで待つ", True)
    p.add_argument("--gpu", default="swiftshader", choices=["swiftshader", "lavapipe", "host", "auto"], help="描画の部品 (既定 swiftshader)。host は本物の GPU")
    p.add_argument("--window", action="store_true", help="画面を出す (画面のあるパソコンだけ)")
    p.add_argument("--no-wait", action="store_true", help="待たずに戻る (あとで phone wait)")
    p.add_argument("extra", nargs="*", help="エミュレーターにそのまま渡す引数 (-- の後ろに書く)")
    new("wait", cmd_wait, "起動が終わるまで待つ", True)
    new("stop", cmd_stop, "仮想スマホを止める", True)
    new("list", cmd_list, "使えるスマホの一覧")
    p = new("install", cmd_install, "アプリを入れる")
    p.add_argument("apk", nargs="?", type=Path, help="APK。なければ、つながっているスマホに合う版を今作る")
    p = new("do", cmd_do, "台本どおりに動かす (言葉は tools/gbox phone --help)")
    p.add_argument("script", help="台本、または台本を書いたファイル")
    p.add_argument("--out", type=Path, help="写真と記録の置き場")
    p = new("shot", cmd_shot, "画面を写す")
    p.add_argument("out", type=Path)
    p = new("log", cmd_log, "アプリの記録を見る")
    p.add_argument("-n", "--lines", type=int, default=200, help="最後の何行か (既定 200)")
    p.add_argument("-f", "--follow", action="store_true", help="出続ける記録を見る")
    p.add_argument("--all", action="store_true", help="Android 全体の記録も")
    p.add_argument("--crash", action="store_true", help="落ちたときの記録")
    new("facts", cmd_facts, "今の様子 (メモリ・CPU・なめらかさ・サービス・通知・止まった理由)")
    p = new("sh", cmd_sh, "スマホの中で命令を動かす")
    p.add_argument("cmd", nargs="+")
