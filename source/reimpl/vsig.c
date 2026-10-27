/*
 * vsig.c -- emulated signals + thread registry for Mono's Boehm GC (stop-the-world over SIGPWR/SIGXCPU),
 * SIGSEGV from kubridge's data-abort handler, interruptible blocking waits.
 * Merged from re/mono_draft.c (see re/REPORT_MONO.md for the design): signals are DELIVERED AT SAFEPOINTS
 * (VSIG_POLL() in frequently called imports and in every blocking wait of a libgc-registered thread) by calling
 * the registered handler on the target thread with the callee-saved registers spilled above the handler's frame,
 * which is exactly what Boehm's pthread_stop_world needs; libgc stays unmodified.
 */

#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <malloc.h>

#include <psp2/kernel/clib.h>
#include <psp2/kernel/error.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <kubridge.h>
#include <so_util/so_util.h>

#include "config.h"
#include "loader.h"
#include "utils/logger.h"
#include "reimpl/vsig.h"

#define l_error_(...) sceClibPrintf(__VA_ARGS__)

#define B_SIGABRT   6
#define B_SIGBUS    7
#define B_SIGFPE    8
#define B_SIGSEGV   11
#define B_SIGXCPU   24       /* Boehm SIG_THR_RESTART */
#define B_SIGPWR    30       /* Boehm SIG_SUSPEND (android build) */
#define B_NSIG      65

#define B_SA_SIGINFO 4
#define B_SIG_DFL    ((void *)0)
#define B_SIG_IGN    ((void *)1)

#define B_SIG_BLOCK   0
#define B_SIG_UNBLOCK 1
#define B_SIG_SETMASK 2

#define PAGE 4096u
#define PAGE_UP(x)   (((x) + PAGE - 1) & ~(PAGE - 1))

/* libmono.so (armeabi-v7a, Unity 4.7.2f1) offsets, see report. */
#define MONO_OFF_GC_NEW_THREAD  0x2d3280u  /* ARM: GC_new_thread(pthread_t); calls gettid(); size 0xd4 */
#define MONO_GC_NEW_THREAD_SIZE 0xd4u

/* ---------------------------------------------------------------------------------------------------------- */
/* 1. vthread registry                                                                                         */
/* ---------------------------------------------------------------------------------------------------------- */

#define VT_MAX 96

typedef struct vt {
    volatile int      used;
    SceUID            tid;          /* sceKernelGetThreadId() == gettid() we hand out */
    pthread_t         pt;
    void             *stack_lo;
    size_t            stack_size;
    volatile uint32_t pending;      /* bit (sig-1) */
    uint32_t          blocked;      /* signal mask, bit (sig-1) */
    volatile int      gc;           /* registered with libgc (called gettid from GC_new_thread) */
    SceUID            wake;         /* semaphore posted by every kill() aimed at this thread */
    int               fault_cnt;
    uint32_t          fault_pc;
} vt_t;

static vt_t g_vt[VT_MAX];
static SceKernelLwMutexWork g_vt_lock;
static volatile int g_vt_lock_ready;
static pthread_key_t g_vt_key;
static volatile int g_vt_key_ready;
volatile int g_vsig_any;     /* number of pending signal bits in the whole process (fast poll test) */

static void vt_lock(void) {
    if (!g_vt_lock_ready) {                       /* first use happens from the boot thread, before others exist */
        sceKernelCreateLwMutex(&g_vt_lock, "vt_lock", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, NULL);
        pthread_key_create(&g_vt_key, NULL);
        g_vt_key_ready = 1;
        g_vt_lock_ready = 1;
    }
    sceKernelLockLwMutex(&g_vt_lock, 1, NULL);
}
static void vt_unlock(void) { sceKernelUnlockLwMutex(&g_vt_lock, 1); }

static vt_t *vt_register_hint(size_t hint) {
    SceUID tid = sceKernelGetThreadId();
    char top_marker;
    vt_lock();
    vt_t *t = NULL;
    for (int i = 0; i < VT_MAX; i++) {
        if (g_vt[i].used && g_vt[i].tid == tid) { t = &g_vt[i]; break; }
    }
    if (!t) {
        for (int pass = 0; pass < 2 && !t; pass++) {
            for (int i = 0; i < VT_MAX; i++) {
                if (g_vt[i].used && pass == 1) {          /* reclaim records of threads that died without unregistering */
                    SceKernelThreadInfo ti; ti.size = sizeof(ti);
                    if (sceKernelGetThreadInfo(g_vt[i].tid, &ti) >= 0) continue;
                    sceKernelDeleteSema(g_vt[i].wake);
                    g_vt[i].used = 0;
                }
                if (!g_vt[i].used) { t = &g_vt[i]; break; }
            }
        }
        if (!t) { vt_unlock(); l_error_("vthread table full\n"); return NULL; }
        memset(t, 0, sizeof(*t));
        t->tid = tid;
        t->pt = pthread_self();
        t->wake = sceKernelCreateSema("vt_wake", 0, 0, 0x7fff, NULL);
        SceKernelThreadInfo ti; memset(&ti, 0, sizeof(ti)); ti.size = sizeof(ti);
        if (sceKernelGetThreadInfo(tid, &ti) >= 0 && ti.stack && ti.stackSize) {
            t->stack_lo = ti.stack; t->stack_size = (size_t)ti.stackSize;
        } else {
            /* Vita3K stubs sceKernelGetThreadInfo: estimate from the current sp. Valid when called while the stack is
             * still shallow (thread entry); the page containing sp is part of the stack, so rounding up stays inside. */
            uintptr_t hi = PAGE_UP((uintptr_t)&top_marker);
            size_t sz = hint ? hint : 1024 * 1024;
            t->stack_lo = (void *)(hi - sz); t->stack_size = sz;
            l_debug("vsig: thread 0x%x stack estimated [%p, %p)", (unsigned)tid, t->stack_lo, (void *)hi);
        }
        t->used = 1;
    }
    vt_unlock();
    pthread_setspecific(g_vt_key, t);
    return t;
}

static vt_t *vt_register_self(void) { return vt_register_hint(0); }

static inline vt_t *vt_self(void) {
    if (g_vt_key_ready) {
        vt_t *t = pthread_getspecific(g_vt_key);
        if (t) return t;
    }
    return vt_register_self();
}

static void vt_unregister_self(void) {
    if (!g_vt_key_ready) return;
    vt_t *t = pthread_getspecific(g_vt_key);
    if (!t) return;
    vt_lock();
    pthread_setspecific(g_vt_key, NULL);
    sceKernelDeleteSema(t->wake);
    if (t->pending) { int n = __builtin_popcount(t->pending); __sync_fetch_and_sub(&g_vsig_any, n); }
    t->used = 0;
    vt_unlock();
}

static vt_t *vt_find_tid(int tid) {
    vt_t *r = NULL;
    vt_lock();
    for (int i = 0; i < VT_MAX; i++) if (g_vt[i].used && g_vt[i].tid == tid) { r = &g_vt[i]; break; }
    vt_unlock();
    return r;
}
static vt_t *vt_find_pt(pthread_t pt) {
    vt_t *r = NULL;
    vt_lock();
    for (int i = 0; i < VT_MAX; i++) if (g_vt[i].used && g_vt[i].pt == pt) { r = &g_vt[i]; break; }
    vt_unlock();
    return r;
}

void vsig_register_current(size_t stack_size) { vt_register_hint(stack_size); }

int vsig_is_gc_thread(void) { return g_vt_key_ready && vt_self() && vt_self()->gc; }

/* pthread_create wrapper: registers the thread before running `start` and unregisters when it returns. */
typedef struct { void *(*start)(void *); void *arg; size_t stack; } vt_start_info;
static void *vt_start_thunk(void *p) {
    vt_start_info si = *(vt_start_info *)p;
    free(p);
    vt_register_hint(si.stack);
    void *r = si.start(si.arg);
    vt_unregister_self();
    return r;
}
/* `attr` is the REAL newlib pthread_attr_t (port: attr->real_ptr). */
int pthread_create_vt(pthread_t *th, const pthread_attr_t *attr, size_t stack_size, void *(*start)(void *), void *arg) {
    vt_start_info *si = malloc(sizeof(*si));
    if (!si) return EAGAIN;
    si->start = start; si->arg = arg; si->stack = stack_size;
    int r = pthread_create(th, attr, vt_start_thunk, si);
    if (r != 0) free(si);
    return r;
}

/* ---------------------------------------------------------------------------------------------------------- */
/* 2. emulated signals                                                                                         */
/* ---------------------------------------------------------------------------------------------------------- */

/* bionic ARM struct sigaction (16 bytes; Mono/libgc memcpy 0x10 of it) and 4-byte sigset_t */
typedef struct { void *handler; uint32_t mask; int flags; void *restorer; } b_sigaction;
static b_sigaction g_act[B_NSIG];

/* siginfo_t (bionic): si_signo, si_errno, si_code, then the union (si_addr at +12) */
typedef struct { int si_signo, si_errno, si_code; void *si_addr; int pad[28]; } b_siginfo;

/* Mono's own ucontext (mini/exceptions-arm.c `my_ucontext`) == bionic's layout */
struct b_sigcontext {
    unsigned long trap_no, error_code, oldmask;
    unsigned long arm_r0, arm_r1, arm_r2, arm_r3, arm_r4, arm_r5, arm_r6, arm_r7, arm_r8, arm_r9, arm_r10;
    unsigned long arm_fp, arm_ip, arm_sp, arm_lr, arm_pc, arm_cpsr, fault_address;
};
typedef struct b_ucontext {
    unsigned long uc_flags;
    struct b_ucontext *uc_link;
    struct { void *p; int flags; size_t size; } uc_stack;
    struct b_sigcontext sc;
    unsigned long pad[40];       /* fp regs / sigmask etc., unused by Mono */
} b_ucontext;
_Static_assert(__builtin_offsetof(b_ucontext, sc) == 20, "bionic mcontext offset");

#define SIGBIT(s) (1u << ((s) - 1))

static void run_handler(vt_t *t, int sig, b_siginfo *si, b_ucontext *uc) {
    b_sigaction a = g_act[sig];
    if (a.handler == B_SIG_DFL || a.handler == B_SIG_IGN) return;
    uint32_t saved = t->blocked;
    t->blocked |= a.mask | SIGBIT(sig);
    if (a.flags & B_SA_SIGINFO)
        ((void (*)(int, void *, void *))a.handler)(sig, si, uc);
    else
        ((void (*)(int))a.handler)(sig);
    t->blocked = saved;
}

/* Deliver every pending, unblocked signal to the CALLING thread. noinline + __builtin_unwind_init: all
 * callee-saved registers (r4-r11) of the interrupted code are spilled in THIS frame, which lies above the
 * `dummy` Boehm's suspend handler records as the thread's stack pointer => the conservative stack scan sees them
 * (this is what the sigcontext does with a real signal). Returns the number of handlers run. */
static int __attribute__((noinline)) vsig_deliver(vt_t *t) {
    __builtin_unwind_init();
    int n = 0;
    uint32_t pend;
    while ((pend = t->pending & ~t->blocked) != 0) {
        int sig = __builtin_ctz(pend) + 1;
        __atomic_fetch_and(&t->pending, ~SIGBIT(sig), __ATOMIC_SEQ_CST);
        __sync_fetch_and_sub(&g_vsig_any, 1);
        b_siginfo si; memset(&si, 0, sizeof(si));
        si.si_signo = sig; si.si_code = -6 /* SI_TKILL */;
        b_ucontext uc; memset(&uc, 0, sizeof(uc));
        uc.sc.arm_sp = (unsigned long)__builtin_frame_address(0);
        run_handler(t, sig, &si, &uc);
        n++;
    }
    return n;
}

static void __attribute__((noinline)) vsig_poll_slow(void) {
    vt_t *t = vt_self();
    if (t && (t->pending & ~t->blocked)) vsig_deliver(t);
}
/* Cheap safepoint: put it at the top of frequently called imports. */
static inline void vsig_poll(void) { if (__builtin_expect(g_vsig_any != 0, 0)) vsig_poll_slow(); }
void vsig_poll_export(void) { vsig_poll(); }

static int vsig_post(vt_t *t, int sig) {
    uint32_t old = __atomic_fetch_or(&t->pending, SIGBIT(sig), __ATOMIC_SEQ_CST);
    if (!(old & SIGBIT(sig))) __sync_fetch_and_add(&g_vsig_any, 1);
    if (t->wake > 0) sceKernelSignalSema(t->wake, 1);
    return 0;
}

int sigaction_soloader(int sig, const void *act, void *oldact) {
    if (sig < 1 || sig >= B_NSIG || sig == 9 || sig == 19) { errno = EINVAL; return -1; }
    if (oldact) memcpy(oldact, &g_act[sig], sizeof(b_sigaction));
    if (act) {
        memcpy(&g_act[sig], act, sizeof(b_sigaction));
        l_info("sigaction(%d, handler=%p flags=0x%x mask=0x%x)", sig, g_act[sig].handler, g_act[sig].flags, g_act[sig].mask);
    }
    return 0;
}

void *bsd_signal_soloader(int sig, void *handler) {
    if (sig < 1 || sig >= B_NSIG) return (void *)-1;
    void *old = g_act[sig].handler;
    g_act[sig].handler = handler; g_act[sig].mask = 0; g_act[sig].flags = 0;
    return old;
}

static int set_mask(int how, const uint32_t *set, uint32_t *old) {
    vt_t *t = vt_self();
    if (!t) { if (old) *old = 0; return 0; }
    if (old) *old = t->blocked;
    if (set) {
        uint32_t s = *set & ~(SIGBIT(9) | SIGBIT(19));
        switch (how) {
        case B_SIG_BLOCK:   t->blocked |= s; break;
        case B_SIG_UNBLOCK: t->blocked &= ~s; break;
        case B_SIG_SETMASK: t->blocked = s; break;
        default: errno = EINVAL; return -1;
        }
        vsig_poll();            /* unblocking may release a pending signal */
    }
    return 0;
}
int sigprocmask_soloader(int how, const void *set, void *old)     { return set_mask(how, set, old); }
int pthread_sigmask_soloader(int how, const void *set, void *old)  { return set_mask(how, set, old) ? errno : 0; }

/* sigsuspend: replace the mask, sleep until a signal that is NOT blocked by it has been delivered. */
int sigsuspend_soloader(const void *mask) {
    vt_t *t = vt_self();
    uint32_t saved = t->blocked;
    t->blocked = mask ? (*(const uint32_t *)mask) : 0;
    while (sceKernelPollSema(t->wake, 1) >= 0) {}      /* drop stale wake-ups */
    for (;;) {
        if (vsig_deliver(t) > 0) break;
        sceKernelWaitSema(t->wake, 1, NULL);            /* every kill() posts t->wake */
    }
    t->blocked = saved;
    errno = EINTR;
    return -1;
}

int tkill_soloader(int tid, int sig) {
    if (sig < 0 || sig >= B_NSIG) { errno = EINVAL; return -1; }
    vt_t *t = vt_find_tid(tid);
    if (!t) { errno = ESRCH; return -1; }
    if (sig == 0) return 0;
    vsig_post(t, sig);
    if (t == vt_self()) vsig_poll();
    return 0;
}
int pthread_kill_soloader(pthread_t pt, int sig) {
    if (sig < 0 || sig >= B_NSIG) return EINVAL;
    vt_t *t = vt_find_pt(pt);
    if (!t) return ESRCH;
    if (sig == 0) return 0;
    vsig_post(t, sig);
    if (t == vt_self()) vsig_poll();
    return 0;
}
int raise_soloader(int sig) {
    vt_t *t = vt_self();
    if (sig == 0) return 0;
    if (g_act[sig].handler == B_SIG_DFL && (sig == B_SIGABRT || sig == B_SIGSEGV || sig == B_SIGBUS || sig == B_SIGFPE)) abort();
    vsig_post(t, sig);
    t->blocked &= ~0u;          /* (no-op, documents that a blocked self-signal stays pending) */
    vsig_poll();
    return 0;
}
int kill_soloader(int pid, int sig) {
    (void)pid;                  /* we only ever have one process */
    return raise_soloader(sig);
}
int gettid_soloader_raw(void) { return (int)sceKernelGetThreadId(); }

/* gettid(): libgc's GC_new_thread() is the ONLY libmono caller; seeing it means this thread is being registered
 * with Boehm, i.e. it can be sent SIG_SUSPEND. From then on its blocking waits are sliced (see vsig_wait_*). */
int gettid_soloader(void) {
    static uintptr_t lo, hi;
    if (!lo) {
        game_module *m = loader_by_name("mono");
        if (m) { lo = m->mod.text_base + MONO_OFF_GC_NEW_THREAD; hi = lo + MONO_GC_NEW_THREAD_SIZE; }
    }
    uintptr_t ra = (uintptr_t)__builtin_return_address(0) & ~(uintptr_t)1;
    if (lo && ra >= lo && ra < hi) {
        vt_t *t = vt_self();
        if (t) { t->gc = 1; l_info("libgc thread registered: tid=0x%x", (unsigned)t->tid); }
    }
    return (int)sceKernelGetThreadId();
}

/* ---- interruptible blocking (only slices when the thread is registered with libgc) ---- */

#define VT_SLICE_US 4000u

static uint64_t now_us(void) { struct timeval tv; gettimeofday(&tv, NULL); return (uint64_t)tv.tv_sec * 1000000u + tv.tv_usec; }

/* Wait on a Sce semaphore; timeout_us < 0 => forever. Returns 0 acquired, -1 timeout. */
static int vsig_wait_sema(SceUID sema, int64_t timeout_us) {
    vt_t *t = vt_self();
    if (!t || !t->gc) {
        SceUInt32 to = (SceUInt32)timeout_us;
        int r = sceKernelWaitSema(sema, 1, timeout_us < 0 ? NULL : &to);
        if (r >= 0) return 0;
        return r == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT ? -1 : -2;
    }
    uint64_t deadline = timeout_us < 0 ? 0 : now_us() + (uint64_t)timeout_us;
    uint64_t any_since = 0;     /* when this wait first saw a signal pending somewhere (stop-the-world in progress) */
    int dumped = 0;
    for (;;) {
        /* watchdog: a libgc thread blocked > 2 s is most likely the stop-the-world initiator waiting for the ack of
         * a thread that never reaches a safepoint -> dump the thread table once */
        if (g_vsig_any == 0) any_since = 0;
        else if (!any_since) any_since = now_us();
        else if (!dumped && now_us() - any_since > 2000000u) { dumped = 1; vsig_dump_threads("signal pending > 2 s while a libgc thread waits (stop-the-world stall?)"); }
        SceUInt32 slice = VT_SLICE_US;
        if (timeout_us >= 0) {
            uint64_t n = now_us();
            if (n >= deadline) return sceKernelPollSema(sema, 1) >= 0 ? 0 : -1;
            if (deadline - n < slice) slice = (SceUInt32)(deadline - n);
        }
        int r = sceKernelWaitSema(sema, 1, &slice);
        if (r >= 0) return 0;
        if (r != (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT) {      /* invalid/deleted semaphore: do not spin on the error */
            l_warn("sem wait on 0x%x failed: 0x%08x (caller %p)", (unsigned)sema, (unsigned)r, __builtin_return_address(0));
            return -2;
        }
        vsig_poll();                      /* timeout slice: run handlers (this is where SIG_SUSPEND gets served) */
    }
}

/* sem_t on bionic is 4 bytes: we store the Sce semaphore uid in it (same as port/reimpl/pthr.c) */
int sem_init_soloader(int *s, int pshared, unsigned value) {
    (void)pshared;
    *s = sceKernelCreateSema("sem", 0, (int)value, 0x7fffffff, NULL);
    return *s < 0 ? -1 : 0;
}
int sem_destroy_soloader(int *s) { return sceKernelDeleteSema(*s) < 0 ? -1 : 0; }
int sem_post_soloader(int *s)    { return sceKernelSignalSema(*s, 1) < 0 ? -1 : 0; }
int sem_getvalue_soloader(int *s, int *val) {
    SceKernelSemaInfo info; info.size = sizeof(info);
    if (sceKernelGetSemaInfo(*s, &info) < 0) return -1;
    if (val) *val = info.currentCount;
    return 0;
}
int sem_trywait_soloader(int *s) {
    if (sceKernelPollSema(*s, 1) >= 0) return 0;
    errno = EAGAIN; return -1;
}
int sem_wait_soloader(int *s) {
    vsig_poll();
    int r = vsig_wait_sema(*s, -1);
    if (r == 0) return 0;
    errno = EINVAL;
    return -1;
}
int sem_timedwait_soloader(int *s, const struct timespec *abs) {
    vsig_poll();
    if (!abs) { errno = EINVAL; return -1; }
    int64_t target = (int64_t)abs->tv_sec * 1000000 + abs->tv_nsec / 1000;   /* CLOCK_REALTIME */
    int64_t rem = target - (int64_t)now_us();
    if (rem < 0) rem = 0;
    int r = vsig_wait_sema(*s, rem);
    if (r == 0) return 0;
    errno = r == -2 ? EINVAL : ETIMEDOUT; return -1;
}

/* mutex / cond helpers for libgc threads. `m`/`c` are the REAL newlib objects (port: x->real_ptr). */
int vsig_mutex_lock(pthread_mutex_t *m) {
    vsig_poll();
    if (!vsig_is_gc_thread()) return pthread_mutex_lock(m);
    uint64_t t0 = now_us();
    int warned = 0;
    for (int spin = 0;; spin++) {
        int r = pthread_mutex_trylock(m);
        if (r != EBUSY) return r;
        if (spin < 64) sched_yield();
        else { sceKernelDelayThread(300); vsig_poll(); }
        if (!warned && (spin & 0x3ff) == 0x3ff && now_us() - t0 > 3000000u) {
            warned = 1;
            l_warn("vsig_mutex_lock: libgc thread 0x%x waits > 3 s for mutex %p (caller %p)", (unsigned)sceKernelGetThreadId(), (void *)m, __builtin_return_address(0));
            vsig_dump_threads("mutex wait > 3 s");
        }
    }
}
/* abs == NULL: wait forever. Returns 0 / ETIMEDOUT / error. Spurious wake-ups are allowed by POSIX. */
int vsig_cond_wait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *abs) {
    vsig_poll();
    if (!vsig_is_gc_thread()) return abs ? pthread_cond_timedwait(c, m, abs) : pthread_cond_wait(c, m);
    for (;;) {
        uint64_t n = now_us() + VT_SLICE_US;
        struct timespec sl = { (time_t)(n / 1000000u), (long)(n % 1000000u) * 1000 };
        int user_expired = 0;
        if (abs && (abs->tv_sec < sl.tv_sec || (abs->tv_sec == sl.tv_sec && abs->tv_nsec < sl.tv_nsec))) { sl = *abs; user_expired = 1; }
        int r = pthread_cond_timedwait(c, m, &sl);
        if (r != ETIMEDOUT) return r;
        vsig_poll();
        if (user_expired) return ETIMEDOUT;
    }
}
int vsig_usleep(unsigned us) {
    if (!vsig_is_gc_thread()) return sceKernelDelayThread(us), 0;
    uint64_t end = now_us() + us;
    for (;;) {
        vsig_poll();
        uint64_t n = now_us();
        if (n >= end) return 0;
        sceKernelDelayThread((SceUInt32)((end - n) < VT_SLICE_US ? (end - n) : VT_SLICE_US));
    }
}
int vsig_sched_yield(void) { vsig_poll(); return sched_yield(); }   /* GC_lock() spins on this one */
int vsig_nanosleep(const struct timespec *req, struct timespec *rem) {
    (void)rem;
    return vsig_usleep((unsigned)(req->tv_sec * 1000000u + req->tv_nsec / 1000));   /* GC_lock() backs off with this */
}

/* ---------------------------------------------------------------------------------------------------------- */
/* 3. SIGSEGV from kubridge's data-abort handler                                                               */
/* ---------------------------------------------------------------------------------------------------------- */

static KuKernelAbortHandler g_old_dabt;

static void vsig_dabt(KuKernelAbortContext *c) {
    b_sigaction a = g_act[B_SIGSEGV];
    vt_t *t = g_vt_key_ready ? vt_self() : NULL;
    if (a.handler == B_SIG_DFL || a.handler == B_SIG_IGN || !t) goto chain;

    /* a handler that returns without changing pc would re-fault forever */
    if (t->fault_pc == c->pc && ++t->fault_cnt > 3) { l_error_("SIGSEGV loop at pc=%08x addr=%08x\n", (unsigned)c->pc, (unsigned)c->FAR); goto chain; }
    if (t->fault_pc != c->pc) { t->fault_pc = c->pc; t->fault_cnt = 0; }

    b_ucontext uc; memset(&uc, 0, sizeof(uc));
    b_siginfo si; memset(&si, 0, sizeof(si));
    si.si_signo = B_SIGSEGV; si.si_code = 1 /* SEGV_MAPERR */; si.si_addr = (void *)c->FAR;
    uc.sc.trap_no = 14; uc.sc.error_code = c->FSR; uc.sc.fault_address = c->FAR;
    unsigned long *r = &uc.sc.arm_r0;
    for (int i = 0; i < 11; i++) r[i] = (&c->r0)[i];          /* r0..r10 */
    uc.sc.arm_fp = c->r11; uc.sc.arm_ip = c->r12; uc.sc.arm_sp = c->sp; uc.sc.arm_lr = c->lr;
    uc.sc.arm_pc = c->pc; uc.sc.arm_cpsr = c->SPSR;

    run_handler(t, B_SIGSEGV, &si, &uc);

    for (int i = 0; i < 11; i++) (&c->r0)[i] = r[i];
    c->r11 = uc.sc.arm_fp; c->r12 = uc.sc.arm_ip; c->sp = uc.sc.arm_sp; c->lr = uc.sc.arm_lr;
    c->SPSR = uc.sc.arm_cpsr;
    c->pc = uc.sc.arm_pc;
    if (c->pc & 1) { c->SPSR |= 0x20; c->pc &= ~1u; } else { c->SPSR &= ~0x20u; }   /* ARM/Thumb state from the new pc */
    return;

chain:
    if (g_old_dabt) g_old_dabt(c);
}

int vsig_install_fault_handlers(void) {
    int r = kuKernelRegisterAbortHandler(vsig_dabt, &g_old_dabt, NULL);
    if (r < 0) l_error_("kuKernelRegisterAbortHandler failed: 0x%08x -> NullReferenceException will crash; set MONO_DEBUG=explicit-null-checks\n", r);
    else l_info("data-abort handler registered (SIGSEGV emulation)");
    return r;
}


/* ---------------------------------------------------------------------------------------------------------- */
/* misc                                                                                                        */
/* ---------------------------------------------------------------------------------------------------------- */

void vsig_dump_threads(const char *why) {
    l_warn("=== vsig thread table (%s) g_vsig_any=%d ===", why, g_vsig_any);
    for (int i = 0; i < VT_MAX; i++) {
        vt_t *t = &g_vt[i];
        if (!t->used) continue;
        SceKernelThreadInfo ti; memset(&ti, 0, sizeof(ti)); ti.size = sizeof(ti);
        int r = sceKernelGetThreadInfo(t->tid, &ti);
        l_warn("  [%d] tid=0x%x pt=%p gc=%d pending=0x%08x blocked=0x%08x stack=[%p+0x%x] info=%d status=0x%x name=%s", i,
               (unsigned)t->tid, (void *)t->pt, t->gc, (unsigned)t->pending, (unsigned)t->blocked, t->stack_lo,
               (unsigned)t->stack_size, r, (unsigned)ti.status, r >= 0 ? ti.name : "?");
    }
}

/* Mono asserts that &local is inside [stack_base, stack_base+size) (mono_thread_get_stack_bounds) and libgc uses
 * stack_base+size as GC_stackbottom of the init thread => must be the REAL bounds, also for other threads. */
int vsig_get_stack_bounds(pthread_t th, void **base, size_t *size) {
    vt_t *t = (th == pthread_self()) ? vt_self() : vt_find_pt(th);
    if (!t || !t->stack_lo) return -1;
    *base = t->stack_lo; *size = t->stack_size;
    return 0;
}

#define B_NR_cacheflush 0x0f0002
#define B_NR_gettid     224
#define B_NR_tkill      238
#define B_NR_tgkill     268
int syscall_soloader(int n, ...) {
    __builtin_va_list ap; __builtin_va_start(ap, n);
    long a0 = __builtin_va_arg(ap, long), a1 = __builtin_va_arg(ap, long), a2 = __builtin_va_arg(ap, long);
    __builtin_va_end(ap);
    switch (n) {
    case B_NR_cacheflush: kuKernelFlushCaches((void *)a0, (SceSize)(a1 - a0)); return 0;
    case B_NR_gettid:     return gettid_soloader_raw();
    case B_NR_tkill:      return tkill_soloader((int)a0, (int)a1);
    case B_NR_tgkill:     return tkill_soloader((int)a1, (int)a2);
    default:
        l_warn("syscall(%d): ENOSYS (from %p)", n, __builtin_return_address(0)); errno = ENOSYS; return -1;
    }
}
