/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2022      Rinnegatamante
 * Copyright (C) 2022-2023 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

#include "reimpl/sys.h"

#include <sys/errno.h>
#include <errno.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/clib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/rtc.h>
#include <stdlib.h>
#include <time.h>
#include <stdio.h>
#include <unistd.h>

#include "config.h"
#include "utils/utils.h"
#include "utils/logger.h"

#define BIONIC_CLOCK_REALTIME           0
#define BIONIC_CLOCK_MONOTONIC          1
#define BIONIC_CLOCK_PROCESS_CPUTIME_ID 2
#define BIONIC_CLOCK_THREAD_CPUTIME_ID  3
#define BIONIC_CLOCK_MONOTONIC_RAW      4
#define BIONIC_CLOCK_REALTIME_COARSE    5
#define BIONIC_CLOCK_MONOTONIC_COARSE   6
#define BIONIC_CLOCK_BOOTTIME           7
#define BIONIC_CLOCK_REALTIME_ALARM     8
#define BIONIC_CLOCK_BOOTTIME_ALARM     9
#define BIONIC_CLOCK_SGI_CYCLE         10
#define BIONIC_CLOCK_TAI               11

// 1969 years in microseconds, used to adjust SCE tick to UNIX timestamp
#define __epoch 62135587294000000

int clock_gettime_soloader(clockid_t clock_id, struct timespec * tp) {
    switch (clock_id) {
        case BIONIC_CLOCK_MONOTONIC:
        case BIONIC_CLOCK_MONOTONIC_RAW:
        case BIONIC_CLOCK_MONOTONIC_COARSE:
        case BIONIC_CLOCK_BOOTTIME:
        case BIONIC_CLOCK_BOOTTIME_ALARM:
        case BIONIC_CLOCK_SGI_CYCLE:
        case BIONIC_CLOCK_PROCESS_CPUTIME_ID:
        case BIONIC_CLOCK_THREAD_CPUTIME_ID: {
            uint64_t proctime = sceKernelGetProcessTimeWide();

            tp->tv_sec = (proctime / 1000000);
            tp->tv_nsec = ((proctime - ((uint64_t)tp->tv_sec * 1000000)) * 1000);
            break;
        }
        case BIONIC_CLOCK_REALTIME:
        case BIONIC_CLOCK_REALTIME_COARSE:
        case BIONIC_CLOCK_REALTIME_ALARM:
        case BIONIC_CLOCK_TAI: {
            SceRtcTick tick;
            sceRtcGetCurrentTick(&tick);
            tick.tick -= __epoch;

            tp->tv_sec = (tick.tick / 1000000);
            tp->tv_nsec = ((tick.tick - ((uint64_t)tp->tv_sec * 1000000)) * 1000);
            break;
        }
        default:
            l_error("clock_gettime / unexpected clock id %i", clock_id);
            errno = EINVAL;
            return -1;
    }

    return 0;
}

int clock_getres_soloader(clockid_t clock_id, struct timespec * res) {
    if (res) {
        res->tv_sec = 0;
        res->tv_nsec = 1000;
    }
    return 0;
}

clock_t clock_soloader(void) {
    return sceKernelGetProcessTimeLow();
}

/* ------------------------------------------------------------------------------------------ */
/* time: bionic struct tm is 44 bytes (9 ints + tm_gmtoff + tm_zone); newlib's is 36            */
/* ------------------------------------------------------------------------------------------ */

typedef struct {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
    long tm_gmtoff;
    const char *tm_zone;
} tm_bionic;

static void tm_to_bionic(const struct tm *src, tm_bionic *dst) {
    dst->tm_sec = src->tm_sec;   dst->tm_min = src->tm_min;   dst->tm_hour = src->tm_hour;
    dst->tm_mday = src->tm_mday; dst->tm_mon = src->tm_mon;   dst->tm_year = src->tm_year;
    dst->tm_wday = src->tm_wday; dst->tm_yday = src->tm_yday; dst->tm_isdst = src->tm_isdst;
    dst->tm_gmtoff = 0;
    dst->tm_zone = "UTC";
}

int32_t time_soloader(int32_t *t) {
    SceRtcTick tick;
    sceRtcGetCurrentTick(&tick);
    int32_t v = (int32_t)((tick.tick - __epoch) / 1000000);
    if (t) *t = v;
    return v;
}

void *gmtime_soloader(const int32_t *t) {
    static __thread tm_bionic out;
    time_t tt = *t;
    struct tm tmp;
    gmtime_r(&tt, &tmp);
    tm_to_bionic(&tmp, &out);
    return &out;
}

void *localtime_soloader(const int32_t *t) {
    /* TODO: Vita timezone (sceRtc local tick offset); UTC for now */
    return gmtime_soloader(t);
}

/* ------------------------------------------------------------------------------------------ */

int syscall_soloader(int c, ...) {
    l_warn("syscall(%i): not implemented (from %p)", c, __builtin_return_address(0));
    errno = ENOSYS;
    return -1;
}

void __assert2_soloader(const char* f, int l, const char* func, const char* msg) {
    l_fatal("[%s:%i][%s] Assertion failed: %s", f, l, func, msg);
    abort();
}

void __stack_chk_fail_soloader() {
    l_fatal("Stack collapsed at address %p", __builtin_return_address(0));
    abort();
}

void abort_soloader() {
    l_fatal("Abort called from address %p", __builtin_return_address(0));
    abort();
}

void exit_soloader(int status) {
    l_fatal("Exit(%i) called from %p", status, __builtin_return_address(0));
    exit(status);
}

void _exit_soloader(int status) {
    l_fatal("_exit(%i) called from %p", status, __builtin_return_address(0));
    _exit(status);
}

int __atomic_dec(volatile int *ptr) {
    return __sync_fetch_and_sub(ptr, 1);
}

int __atomic_inc(volatile int *ptr) {
    return __sync_fetch_and_add(ptr, 1);
}

int __atomic_swap(int new_value, volatile int *ptr) {
    int old_value;
    do {
        old_value = *ptr;
    } while (__sync_val_compare_and_swap(ptr, old_value, new_value) != old_value);
    return old_value;
}

int __atomic_cmpxchg(int old_value, int new_value, volatile int* ptr) {
    /* We must return 0 on success */
    return __sync_val_compare_and_swap(ptr, old_value, new_value) != old_value;
}

/* ------------------------------------------------------------------------------------------ */
/* environment                                                                                 */
/* ------------------------------------------------------------------------------------------ */

#define ENV_MAX 64
static char *env_storage[ENV_MAX + 1] = {
    "HOME=/data/data/" ANDROID_PACKAGE,
    "TMPDIR=/data/data/" ANDROID_PACKAGE "/cache",
    "ANDROID_DATA=/data",
    "ANDROID_ROOT=/system",
    "MONO_DISABLE_SHM=1",          /* Mono: no shared handle memory (no /dev/shm on Android/Vita) */
    "MONO_DEBUG=",
    NULL
};
char **environ_soloader = env_storage;

static int env_find(const char *name, size_t n) {
    for (int i = 0; env_storage[i]; i++)
        if (strncmp(env_storage[i], name, n) == 0 && env_storage[i][n] == '=') return i;
    return -1;
}

char *getenv_soloader(const char * var) {
    int i = env_find(var, strlen(var));
    if (i < 0) { l_debug("getenv(\"%s\"): unset", var); return NULL; }
    return env_storage[i] + strlen(var) + 1;
}

int setenv_soloader(const char * name, const char * value, int overwrite) {
    size_t n = strlen(name);
    int i = env_find(name, n);
    if (i >= 0 && !overwrite) return 0;
    char *e = malloc(n + strlen(value) + 2);
    if (!e) { errno = ENOMEM; return -1; }
    sprintf(e, "%s=%s", name, value);
    if (i < 0) {
        for (i = 0; env_storage[i]; i++) ;
        if (i >= ENV_MAX) { free(e); errno = ENOMEM; return -1; }
        env_storage[i + 1] = NULL;
    }
    env_storage[i] = e;
    l_debug("setenv(%s)", e);
    return 0;
}

int unsetenv_soloader(const char * name) {
    int i = env_find(name, strlen(name));
    if (i < 0) return 0;
    for (; env_storage[i]; i++) env_storage[i] = env_storage[i + 1];
    return 0;
}

int getpagesize(void) {
    return PAGE_SIZE;
}

/* bionic (ARM) _SC_* values */
long sysconf_soloader(int name) {
    switch (name) {
        case 0x0000: return 131072;         /* _SC_ARG_MAX */
        case 0x0002: return 100;            /* _SC_CLK_TCK */
        case 0x0004: return 1024;           /* _SC_OPEN_MAX */
        case 0x0027: return PAGE_SIZE;      /* _SC_PAGESIZE (== _SC_PAGE_SIZE) */
        case 0x0060: return 4;              /* _SC_NPROCESSORS_CONF */
        case 0x0061: return 4;              /* _SC_NPROCESSORS_ONLN */
        case 0x0062: return 512 * 1024 * 1024 / PAGE_SIZE;   /* _SC_PHYS_PAGES */
        case 0x0063: return 200 * 1024 * 1024 / PAGE_SIZE;   /* _SC_AVPHYS_PAGES */
        default:
            l_warn("sysconf(0x%x): unknown, returning -1", name);
            errno = EINVAL;
            return -1;
    }
}

int __system_property_get_soloader(const char *name, char *value) {
    const char *v = "";
    if (!strcmp(name, "ro.build.version.sdk")) v = "19";
    else if (!strcmp(name, "ro.build.version.release")) v = "4.4.2";
    else if (!strcmp(name, "ro.product.cpu.abi")) v = "armeabi-v7a";
    else if (!strcmp(name, "ro.product.model")) v = "PS Vita";
    else if (!strcmp(name, "ro.product.manufacturer")) v = "Sony";
    else if (!strcmp(name, "ro.product.board")) v = "psvita";
    else l_debug("__system_property_get(%s): unknown", name);
    strcpy(value, v);
    return (int)strlen(v);
}

/* ------------------------------------------------------------------------------------------ */
/* signals: all no-ops that remember the registered handler.   TODO(mono): real implementation */
/* ------------------------------------------------------------------------------------------ */

/* bionic ARM struct sigaction: { union { handler / sigaction } ; sigset_t sa_mask; int sa_flags; restorer } */
typedef struct { void *handler; uint32_t mask; int flags; void *restorer; } sigaction_bionic;
static sigaction_bionic g_sigactions[65];

int sigaction_soloader(int signum, const void *act, void *oldact) {
    if (signum < 1 || signum > 64) { errno = EINVAL; return -1; }
    if (oldact) memcpy(oldact, &g_sigactions[signum], sizeof(sigaction_bionic));
    if (act) {
        memcpy(&g_sigactions[signum], act, sizeof(sigaction_bionic));
        l_info("sigaction(%d, handler=%p flags=0x%x): recorded, NOT delivered (from %p)", signum,
               g_sigactions[signum].handler, g_sigactions[signum].flags, __builtin_return_address(0));
    }
    return 0;
}

void *bsd_signal_soloader(int signum, void *handler) {
    if (signum < 1 || signum > 64) return (void *)-1;
    void *old = g_sigactions[signum].handler;
    g_sigactions[signum].handler = handler;
    l_info("bsd_signal(%d, %p): recorded, NOT delivered", signum, handler);
    return old;
}

int sigprocmask_soloader(int how, const void *set, void *oldset) {
    (void)how; (void)set;
    if (oldset) memset(oldset, 0, 4);
    return 0;
}

int sigsuspend_soloader(const void *mask) {
    (void)mask;
    l_warn("sigsuspend: not implemented");
    errno = EINTR;
    return -1;
}

int kill_soloader(int pid, int sig) {
    l_warn("kill(%d, %d) from %p", pid, sig, __builtin_return_address(0));
    if (sig == 6 /* SIGABRT */) abort();
    return 0;
}

int tkill_soloader(int tid, int sig) {
    l_warn("tkill(%d, %d) from %p", tid, sig, __builtin_return_address(0));
    if (sig == 6) abort();
    return 0;
}

int raise_soloader(int sig) {
    l_warn("raise(%d) from %p", sig, __builtin_return_address(0));
    if (sig == 6) abort();
    return 0;
}

int setitimer_soloader(int which, const void *newv, void *oldv) {
    (void)which; (void)newv;
    l_warn("setitimer: not implemented");
    if (oldv) memset(oldv, 0, 16);
    return 0;
}

/* ------------------------------------------------------------------------------------------ */
/* process identity                                                                            */
/* ------------------------------------------------------------------------------------------ */

int getpid_soloader(void) { return 4242; }
int gettid_soloader(void) { return sceKernelGetThreadId(); }
unsigned getuid_soloader(void) { return 10100; }

int getresuid_soloader(unsigned *r, unsigned *e, unsigned *s) {
    if (r) *r = 10100;
    if (e) *e = 10100;
    if (s) *s = 10100;
    return 0;
}

int uname_soloader(void *buf) {
    /* bionic struct utsname: 6 x char[65] */
    char (*u)[65] = buf;
    memset(buf, 0, 6 * 65);
    strcpy(u[0], "Linux");
    strcpy(u[1], "localhost");
    strcpy(u[2], "3.4.0");
    strcpy(u[3], "#1 SMP PREEMPT");
    strcpy(u[4], "armv7l");
    return 0;
}

int gethostname_soloader(char *name, size_t len) {
    strncpy(name, "psvita", len);
    return 0;
}

int getrusage_soloader(int who, void *usage) {
    (void)who;
    if (usage) memset(usage, 0, 72);   /* bionic struct rusage: 2 timeval + 14 long */
    return 0;
}

int prctl_soloader(int option, ...) {
    l_debug("prctl(%d): ignored", option);
    return 0;
}

char *getcwd_soloader(char *buf, size_t size) {
    if (!buf) { buf = malloc(2); size = 2; }
    if (size < 2) { errno = ERANGE; return NULL; }
    strcpy(buf, "/");
    return buf;
}
