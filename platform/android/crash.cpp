// 落ちたときの記録。止まった流れの名前と、呼び出しの順番 (このアプリの中での番地) だけを書く
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/prctl.h>
#include <unistd.h>
#include <unwind.h>

#include <cstdio>
#include <cstring>
#include <ctime>

#include "game/app/save.h"
#include "platform/android/perf.h"

namespace gb::droid {
namespace {
char where[512];
struct sigaction before[32];
volatile sig_atomic_t busy = 0;
struct Walk {
    char* p;
    char* e;
    int n;
};
void put(Walk& w, const char* s) {
    while (*s && w.p < w.e) *w.p++ = *s++;
}
void hex(Walk& w, uintptr_t v) {
    char b[17];
    int i = 16;
    b[16] = 0;
    do {
        b[--i] = "0123456789abcdef"[v & 15];
        v >>= 4;
    } while (v && i);
    put(w, b + i);
}
_Unwind_Reason_Code step(_Unwind_Context* c, void* u) {
    auto& w = *(Walk*)u;
    const uintptr_t pc = _Unwind_GetIP(c);
    if (!pc || w.n >= 28) return _URC_END_OF_STACK;
    Dl_info d{};
    w.n++;
    if (dladdr((void*)pc, &d) && d.dli_fname) {
        const char* f = strrchr(d.dli_fname, '/');
        put(w, f ? f + 1 : d.dli_fname);
        put(w, "+");
        hex(w, pc - (uintptr_t)d.dli_fbase);
    } else
        hex(w, pc);
    put(w, "\n");
    return _URC_NO_REASON;
}
void onSignal(int sig, siginfo_t* si, void* ctx) {
    if (!busy) {
        busy = 1;
        static char buf[4096];
        Walk w{buf, buf + sizeof buf - 1, 0};
        char nm[17]{};
        prctl(PR_GET_NAME, nm);
        char h[96];
        snprintf(
            h, sizeof h, "%lld 信号 %d (%d) 番地 %p 流れ %s\n", (long long)time(nullptr), sig, si ? si->si_code : 0, si ? si->si_addr : nullptr, nm);
        put(w, h);
        _Unwind_Backtrace(step, &w);
        const int fd = open(where, O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd >= 0) {
            (void)!write(fd, buf, (size_t)(w.p - buf));
            close(fd);
        }
    }
    sigaction(sig, &before[sig], nullptr);
    if (!si || si->si_code <= 0) raise(sig);  // 元の仕組みにも、同じことをさせる
    (void)ctx;
}
}  // namespace

void watchCrash(const std::string& path) {
    snprintf(where, sizeof where, "%s", path.c_str());
    static char stack[SIGSTKSZ * 4];
    stack_t ss{};
    ss.ss_sp = stack;
    ss.ss_size = sizeof stack;
    sigaltstack(&ss, nullptr);
    struct sigaction a {};
    a.sa_sigaction = onSignal;
    a.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&a.sa_mask);
    for (int s : {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL, SIGTRAP}) sigaction(s, &a, &before[s]);
}
std::string lastCrash(const std::string& path, bool keep) {
    std::vector<u8> b;
    if (!app::readFile(path, b)) return {};
    if (!keep) ::unlink(path.c_str());
    return {b.begin(), b.end()};
}

}  // namespace gb::droid
