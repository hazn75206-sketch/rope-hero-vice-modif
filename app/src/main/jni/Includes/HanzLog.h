#ifndef HANZMOD_HANZLOG_H
#define HANZMOD_HANZLOG_H

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <ucontext.h>
#include <pthread.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/syscall.h>
#include <android/log.h>

#define HANZ_RING_SIZE 64

static volatile int g_hanz_log_fd = -1;
static char g_hanz_log_path[512] = {0};
static pthread_mutex_t g_hanz_log_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t g_hanz_log_once = PTHREAD_ONCE_INIT;
static volatile sig_atomic_t g_hanz_in_crash = 0;

static volatile uintptr_t g_hanz_self_base = 0;
static volatile uintptr_t g_hanz_self_end = 0;
static volatile uintptr_t g_hanz_target_base = 0;
static volatile uintptr_t g_hanz_target_end = 0;

static const char * volatile g_hanz_ring[HANZ_RING_SIZE];
static volatile uint32_t g_hanz_ring_seq = 0;

static unsigned char g_hanz_alt_stack[65536] __attribute__((aligned(16)));

static inline void hanzWriteAll(int fd, const char *buf, size_t len) {
    if (fd < 0 || buf == NULL || len == 0) return;
    size_t off = 0;
    while (off < len) {
        ssize_t n = write(fd, buf + off, len - off);
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (n == 0) break;
        off += (size_t) n;
    }
}

static inline void hanzMkdirs(const char *path) {
    if (path == NULL) return;
    char tmp[512];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp)) return;
    memcpy(tmp, path, len + 1);
    for (size_t i = 1; i < len; i++) {
        if (tmp[i] == '/') {
            tmp[i] = '\0';
            mkdir(tmp, 0775);
            tmp[i] = '/';
        }
    }
    mkdir(tmp, 0775);
}

static inline int hanzOpenLogFile() {
    const char *dirs[] = {
        "/storage/emulated/0/Android/media/com.mgc.RopeHero.ViceTown/HanzMod",
        "/storage/emulated/0/Android/data/com.mgc.RopeHero.ViceTown/files/HanzMod",
        "/storage/emulated/0/Download/HanzMod",
        "/storage/emulated/0/Documents/HanzMod",
        "/data/data/com.mgc.RopeHero.ViceTown/files/HanzMod",
        "/data/local/tmp/HanzMod"
    };

    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        hanzMkdirs(dirs[i]);
        char filePath[512];
        int n = snprintf(filePath, sizeof(filePath), "%s/hanzmod.log", dirs[i]);
        if (n <= 0 || (size_t) n >= sizeof(filePath)) continue;
        int fd = open(filePath, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0666);
        if (fd >= 0) {
            memcpy(g_hanz_log_path, filePath, (size_t) n + 1);
            return fd;
        }
    }
    return -1;
}

static inline void hanzScanLibs() {
    FILE *f = fopen("/proc/self/maps", "r");
    if (f == NULL) return;

    uintptr_t selfBase = (uintptr_t) -1, selfEnd = 0;
    uintptr_t targetBase = (uintptr_t) -1, targetEnd = 0;
    char line[512];

    while (fgets(line, sizeof(line), f) != NULL) {
        unsigned long start = 0, end = 0;
        if (sscanf(line, "%lx-%lx", &start, &end) != 2) continue;
        if (strstr(line, "libHanzMod.so") != NULL) {
            if ((uintptr_t) start < selfBase) selfBase = (uintptr_t) start;
            if ((uintptr_t) end > selfEnd) selfEnd = (uintptr_t) end;
        }
        if (strstr(line, "libil2cpp.so") != NULL) {
            if ((uintptr_t) start < targetBase) targetBase = (uintptr_t) start;
            if ((uintptr_t) end > targetEnd) targetEnd = (uintptr_t) end;
        }
    }
    fclose(f);

    if (selfBase != (uintptr_t) -1 && selfEnd > selfBase) {
        g_hanz_self_base = selfBase;
        g_hanz_self_end = selfEnd;
    }
    if (targetBase != (uintptr_t) -1 && targetEnd > targetBase) {
        g_hanz_target_base = targetBase;
        g_hanz_target_end = targetEnd;
    }
}

static inline void hanzCrashWrite(int fd, const char *fmt, ...) {
    if (fd < 0) return;
    char buf[1536];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) hanzWriteAll(fd, buf, (size_t) (n < (int) sizeof(buf) ? n : (int) sizeof(buf) - 1));
}

static inline void hanzCrashAddr(int fd, const char *name, uintptr_t addr) {
    uintptr_t selfBase = g_hanz_self_base;
    uintptr_t selfEnd = g_hanz_self_end;
    uintptr_t targetBase = g_hanz_target_base;
    uintptr_t targetEnd = g_hanz_target_end;

    if (targetBase && targetEnd > targetBase && addr >= targetBase && addr < targetEnd) {
        hanzCrashWrite(fd, "%s=%p (libil2cpp.so+0x%llx)\n", name, (void *) addr,
                       (unsigned long long) (addr - targetBase));
    } else if (selfBase && selfEnd > selfBase && addr >= selfBase && addr < selfEnd) {
        hanzCrashWrite(fd, "%s=%p (libHanzMod.so+0x%llx)\n", name, (void *) addr,
                       (unsigned long long) (addr - selfBase));
    } else {
        hanzCrashWrite(fd, "%s=%p\n", name, (void *) addr);
    }
}

static inline const char *hanzSignalName(int sig) {
    switch (sig) {
        case SIGSEGV: return "SIGSEGV";
        case SIGABRT: return "SIGABRT";
        case SIGBUS: return "SIGBUS";
        case SIGILL: return "SIGILL";
        case SIGFPE: return "SIGFPE";
        case SIGTRAP: return "SIGTRAP";
        case SIGSYS: return "SIGSYS";
        default: return "SIGNAL";
    }
}

static inline void hanzCrashHandler(int sig, siginfo_t *info, void *uctx) {
    if (g_hanz_in_crash) _exit(128 + sig);
    g_hanz_in_crash = 1;

    int fd = g_hanz_log_fd;
    uintptr_t pc = 0, sp = 0, fp = 0, lr = 0;
    uint64_t x[8] = {0, 0, 0, 0, 0, 0, 0, 0};

#if defined(__aarch64__)
    if (uctx != NULL) {
        ucontext_t *uc = (ucontext_t *) uctx;
        pc = (uintptr_t) uc->uc_mcontext.pc;
        sp = (uintptr_t) uc->uc_mcontext.sp;
        for (int i = 0; i < 8; i++) x[i] = (uint64_t) uc->uc_mcontext.regs[i];
        fp = (uintptr_t) uc->uc_mcontext.regs[29];
        lr = (uintptr_t) uc->uc_mcontext.regs[30];
    }
#endif

    if (fd >= 0) {
        hanzCrashWrite(fd, "\n===== HANZMOD CRASH =====\n");
        hanzCrashWrite(fd, "signal=%d (%s) code=%d addr=%p pid=%d tid=%ld\n",
                       sig, hanzSignalName(sig), info ? info->si_code : -1,
                       info ? info->si_addr : NULL, getpid(), (long) syscall(SYS_gettid));
        hanzCrashAddr(fd, "pc", pc);
        hanzCrashAddr(fd, "lr", lr);
        hanzCrashAddr(fd, "sp", sp);
        hanzCrashWrite(fd, "fp=%p x0=%p x1=%p x2=%p x3=%p\n", (void *) fp,
                       (void *) x[0], (void *) x[1], (void *) x[2], (void *) x[3]);
        hanzCrashWrite(fd, "x4=%p x5=%p x6=%p x7=%p\n",
                       (void *) x[4], (void *) x[5], (void *) x[6], (void *) x[7]);

        uint32_t seq = g_hanz_ring_seq;
        uint32_t count = seq < HANZ_RING_SIZE ? seq : HANZ_RING_SIZE;
        hanzCrashWrite(fd, "--- last active hooks (%u) ---\n", count);
        for (uint32_t i = 0; i < count; i++) {
            uint32_t idx = (seq - count + i) & (HANZ_RING_SIZE - 1);
            const char *name = g_hanz_ring[idx];
            if (name != NULL) hanzCrashWrite(fd, "HOOKCALL %s\n", name);
        }

        hanzCrashWrite(fd, "--- relevant maps ---\n");
        int mfd = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
        if (mfd >= 0) {
            char mbuf[4096];
            char line[512];
            size_t lineLen = 0;
            ssize_t rn;
            while ((rn = read(mfd, mbuf, sizeof(mbuf))) > 0) {
                for (ssize_t i = 0; i < rn; i++) {
                    char c = mbuf[i];
                    if (c == '\n') {
                        line[lineLen] = '\0';
                        if (strstr(line, "libil2cpp.so") || strstr(line, "libHanzMod.so") ||
                            strstr(line, "[stack]") || strstr(line, "libc.so")) {
                            hanzWriteAll(fd, line, lineLen);
                            hanzWriteAll(fd, "\n", 1);
                        }
                        lineLen = 0;
                    } else if (lineLen < sizeof(line) - 1) {
                        line[lineLen++] = c;
                    }
                }
            }
            close(mfd);
        }
        hanzCrashWrite(fd, "===== END HANZMOD CRASH =====\n");
        fsync(fd);
    }

    _exit(128 + sig);
}

static inline void hanzLogInit() {
    g_hanz_log_fd = hanzOpenLogFile();
    hanzScanLibs();

    stack_t ss;
    memset(&ss, 0, sizeof(ss));
    ss.ss_sp = g_hanz_alt_stack;
    ss.ss_size = sizeof(g_hanz_alt_stack);
    ss.ss_flags = 0;
    sigaltstack(&ss, NULL);

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = hanzCrashHandler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    int signals[] = {SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGSYS};
    for (size_t i = 0; i < sizeof(signals) / sizeof(signals[0]); i++) {
        sigaction(signals[i], &sa, NULL);
    }

    if (g_hanz_log_fd >= 0) {
        char head[512];
        time_t now = time(NULL);
        struct tm tmNow;
        localtime_r(&now, &tmNow);
        char tbuf[64];
        strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", &tmNow);
        int n = snprintf(head, sizeof(head),
                         "\n===== HANZMOD SESSION START %s pid=%d log=%s target=%p self=%p =====\n",
                         tbuf, getpid(), g_hanz_log_path,
                         (void *) g_hanz_target_base, (void *) g_hanz_self_base);
        if (n > 0) hanzWriteAll(g_hanz_log_fd, head, (size_t) (n < (int) sizeof(head) ? n : (int) sizeof(head) - 1));
        hanzWriteAll(g_hanz_log_fd, "SIGNAL_HANDLERS installed\n", 26);
    }
}

static inline void hanzInitLog() {
    pthread_once(&g_hanz_log_once, hanzLogInit);
}

static inline void hanzRefreshLibs() {
    pthread_once(&g_hanz_log_once, hanzLogInit);
    hanzScanLibs();
    if (g_hanz_log_fd >= 0) {
        char buf[512];
        int n = snprintf(buf, sizeof(buf),
                         "LIBS target=[%p-%p] self=[%p-%p]\n",
                         (void *) g_hanz_target_base, (void *) g_hanz_target_end,
                         (void *) g_hanz_self_base, (void *) g_hanz_self_end);
        if (n > 0) hanzWriteAll(g_hanz_log_fd, buf, (size_t) (n < (int) sizeof(buf) ? n : (int) sizeof(buf) - 1));
    }
    return;
}

static inline void hanzLog(const char *fmt, ...) {
    pthread_once(&g_hanz_log_once, hanzLogInit);
    int fd = g_hanz_log_fd;
    if (fd < 0) return;

    char msg[2048];
    time_t now = time(NULL);
    struct tm tmNow;
    localtime_r(&now, &tmNow);
    char tbuf[32];
    strftime(tbuf, sizeof(tbuf), "%H:%M:%S", &tmNow);

    int off = snprintf(msg, sizeof(msg), "[%s][tid=%ld] ", tbuf, (long) syscall(SYS_gettid));
    if (off < 0) off = 0;
    if ((size_t) off >= sizeof(msg)) off = (int) sizeof(msg) - 1;

    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(msg + off, sizeof(msg) - (size_t) off, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    size_t total = (size_t) off + (size_t) (n < (int) (sizeof(msg) - (size_t) off) ? n : (int) (sizeof(msg) - (size_t) off));
    if (total >= sizeof(msg)) total = sizeof(msg) - 1;
    if (total == 0 || msg[total - 1] != '\n') {
        if (total + 1 < sizeof(msg)) {
            msg[total++] = '\n';
            msg[total] = '\0';
        }
    }

    pthread_mutex_lock(&g_hanz_log_lock);
    hanzWriteAll(fd, msg, total);
    pthread_mutex_unlock(&g_hanz_log_lock);
    __android_log_write(ANDROID_LOG_INFO, "HanzMod", msg);
}

static inline void hanzMark(const char *name) {
    uint32_t seq = __sync_fetch_and_add(&g_hanz_ring_seq, 1);
    g_hanz_ring[seq & (HANZ_RING_SIZE - 1)] = name;
}

#endif
