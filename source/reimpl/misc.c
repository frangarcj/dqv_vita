/*
 * misc.c -- small bionic ABI helpers that don't fit elsewhere:
 *   __aeabi_* helpers, SHA1 (BSD API) over lib/sha1, __fpclassifyf, bionic data symbols,
 *   sigsetjmp/siglongjmp trampolines, getpw and getgr stubs.
 */

#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>
#include <math.h>
#include <setjmp.h>

#include <sha1/sha1.h>
#include "utils/logger.h"

/* ------------------------------------------------------------------------------------------ */
/* ARM EABI helpers (note: __aeabi_memset has (dst, n, c) order)                               */
/* ------------------------------------------------------------------------------------------ */

void __aeabi_memcpy_soloader(void *dst, const void *src, size_t n) { memcpy(dst, src, n); }
void __aeabi_memmove_soloader(void *dst, const void *src, size_t n) { memmove(dst, src, n); }
void __aeabi_memset_soloader(void *dst, size_t n, int c) { memset(dst, c, n); }

int __aeabi_atexit_soloader(void *obj, void (*dtor)(void *), void *dso) {
    (void)obj; (void)dtor; (void)dso;
    return 0;     /* destructors of the game are never run on exit */
}

/* ------------------------------------------------------------------------------------------ */
/* math / bionic data                                                                          */
/* ------------------------------------------------------------------------------------------ */

/* bionic <math.h> FP_* values (BSD style, differ from newlib) */
int __fpclassifyf_soloader(float x) {
    switch (fpclassify(x)) {
        case FP_NAN:       return 0x02;
        case FP_INFINITE:  return 0x01;
        case FP_ZERO:      return 0x10;
        case FP_SUBNORMAL: return 0x08;
        default:           return 0x04;
    }
}

int isnan_soloader(double x) { return isnan(x); }

int __page_size_soloader = 4096;
int __data_start_dummy[4];      /* __data_start / data_start: TODO(mono) Boehm GC static-roots hint */

static int g_h_errno;
int *__get_h_errno_soloader(void) { return &g_h_errno; }

/* ------------------------------------------------------------------------------------------ */
/* sigsetjmp / siglongjmp: must be tail calls (no frame of their own)                          */
/* ------------------------------------------------------------------------------------------ */

__attribute__((naked)) int sigsetjmp_soloader(void *env, int savemask) {
    __asm__ volatile ("b setjmp\n");
}

__attribute__((naked)) void siglongjmp_soloader(void *env, int val) {
    __asm__ volatile ("b longjmp\n");
}

/* ------------------------------------------------------------------------------------------ */
/* SHA1 (BSD API). bionic's SHA1_CTX is 92 bytes: keep a heap context behind a pointer in word 0 */
/* ------------------------------------------------------------------------------------------ */

typedef struct { SHA1_CTX *real; } sha1_ctx_bionic;

void SHA1Init_soloader(sha1_ctx_bionic *c) {
    c->real = malloc(sizeof(SHA1_CTX));
    sha1_init(c->real);
}

void SHA1Update_soloader(sha1_ctx_bionic *c, const uint8_t *data, unsigned len) {
    if (c->real) sha1_update(c->real, data, len);
}

void SHA1Final_soloader(uint8_t digest[20], sha1_ctx_bionic *c) {
    if (!c->real) { memset(digest, 0, 20); return; }
    sha1_final(c->real, digest);
    free(c->real);
    c->real = NULL;
}

/* ------------------------------------------------------------------------------------------ */
/* sleeping & friends                                                                          */
/* ------------------------------------------------------------------------------------------ */

#include <psp2/kernel/threadmgr.h>
#include <falso_ndk/FalsoNDK.h>
#include <pthread.h>
#include <sys/time.h>
#include "reimpl/vsig.h"
#include <falso_ndk/ANativeWindow.h>

int getdtablesize_soloader(void) { return 1024; }

/* sleeps of libgc-registered threads are sliced so emulated signals (GC suspend) are served (vsig.c).
 * asyncProcessor (libunity +0x3ce8dc) drains its queue with sleep(1): shorten that to 10 ms (runtime report F). */
unsigned sleep_soloader(unsigned sec) {
    unsigned us = sec * 1000000u;
    if (sec == 1) us = 10000;
    vsig_usleep(us);
    return 0;
}
int usleep_soloader(unsigned usec) { vsig_usleep(usec ? usec : 1); return 0; }

int nanosleep_soloader(const void *req, void *rem) {
    const int32_t *ts = req;                 /* bionic timespec {sec, nsec} */
    uint64_t us = (uint64_t)ts[0] * 1000000u + ts[1] / 1000;
    vsig_usleep(us ? (unsigned)us : 1);
    if (rem) memset(rem, 0, 8);
    return 0;
}

int sched_yield_soloader(void) { return vsig_sched_yield(); }
int gettimeofday_soloader(void *tv, void *tz) { VSIG_POLL(); return gettimeofday(tv, tz); }
void *pthread_getspecific_soloader(pthread_key_t key) { VSIG_POLL(); return pthread_getspecific(key); }

/* Surface geometry as seen by the game (portrait 306x544 pillar-boxed into the 960x544 screen).
 * Strong definitions of the weak defaults in lib/falso_ndk (ANativeWindow.cpp, utils/controls.cpp). */
#include "config.h"
int ANativeWindow_fake_width  = DQV_SCREEN_W;
int ANativeWindow_fake_height = DQV_SCREEN_H;
int AInput_touch_x_off = DQV_SCREEN_X0;       /* touches are translated into the centred rectangle */
int AInput_touch_y_off = DQV_SCREEN_Y0;
int AInput_touch_w     = DQV_SCREEN_W;
int AInput_touch_h     = DQV_SCREEN_H;

/* libmain's ANativeActivity_getInputQueue() returns NULL because we never run ANativeActivity_onCreate
 * (libmain is only a symbol provider). libunity polls it each frame: hand out FalsoNDK's singleton
 * AInputQueue (AInputQueue_create() also starts the touch polling thread). The loader binds libunity's
 * import to this function (prefer_table in loader.c). */
#include <falso_ndk/AInput.h>
void *ANativeActivity_getInputQueue_soloader(void) {
    static int logged;
    void *q = AInputQueue_create();
    if (!logged) { logged = 1; l_info("ANativeActivity_getInputQueue -> fake AInputQueue %p", q); }
    return q;
}

/* epoll trace (libmono's socket/async io thread uses epoll_*; FalsoNDK emulates them) */
#include <falso_ndk/PseudoEpoll.h>
int epoll_create_soloader(int size) {
    int r = pseudo_epoll_create(size);
    l_info("epoll_create(%d) -> %d (thread 0x%x caller %p)", size, r, (unsigned)sceKernelGetThreadId(), __builtin_return_address(0));
    return r;
}
int epoll_ctl_soloader(int epfd, int op, int fd, void *ev_) {
    struct pseudo_epoll_event *ev = ev_;
    int r = pseudo_epoll_ctl(epfd, op, fd, ev);
    l_info("epoll_ctl(%d, op=%d, fd=%d, ev=0x%x) -> %d (thread 0x%x caller %p)", epfd, op, fd, ev ? ev->events : 0, r, (unsigned)sceKernelGetThreadId(), __builtin_return_address(0));
    return r;
}
int epoll_wait_soloader(int epfd, void *evs, int maxevents, int timeout) {
    l_info("epoll_wait(%d, max=%d, timeout=%d) (thread 0x%x caller %p)", epfd, maxevents, timeout, (unsigned)sceKernelGetThreadId(), __builtin_return_address(0));
    int r = pseudo_epoll_wait(epfd, evs, maxevents, timeout);
    l_info("epoll_wait(%d) -> %d (thread 0x%x)", epfd, r, (unsigned)sceKernelGetThreadId());
    return r;
}

/* AInputQueue_getEvent trace: libunity's input pump */
int32_t AInputQueue_getEvent_soloader(AInputQueue *q, AInputEvent **ev) {
    static volatile unsigned n;
    int32_t r = AInputQueue_getEvent(q, ev);
    if (n < 6 || n % 5000 == 0) l_debug("AInputQueue_getEvent(%p) -> %d ev=%p [call #%u, caller %p]", q, r, ev ? *ev : NULL, n, __builtin_return_address(0));
    n++;
    return r;
}

/* Minimal ALooper for libunity's input pump (FUN_003f32bc): the only fd ever attached is the AInputQueue.
 * FalsoNDK's epoll based looper never returned from pollAll(0) in the first nativeRender (spins in
 * pseudo_epoll_wait), so emulate it: pollAll returns the attached ident when the queue has events, else
 * ALOOPER_POLL_TIMEOUT (after sleeping `timeout` ms). */
static int   g_in_ident = -1;
static void *g_in_data;
static AInputQueue *g_in_queue;

void AInputQueue_attachLooper_soloader(AInputQueue *queue, void *looper, int ident, void *cb, void *data) {
    (void)looper; (void)cb;
    g_in_queue = queue; g_in_ident = ident; g_in_data = data;
    l_info("AInputQueue_attachLooper(queue=%p, ident=%d, cb=%p, data=%p)", queue, ident, cb, data);
}
void AInputQueue_detachLooper_soloader(AInputQueue *queue) { (void)queue; g_in_queue = NULL; }

int ALooper_pollAll_soloader(int timeout, int *outFd, int *outEvents, void **outData) {
    static unsigned n;
    if (g_in_queue && AInputQueue_hasEvents(g_in_queue)) {
        if (outFd) *outFd = 0;
        if (outEvents) *outEvents = 1;
        if (outData) *outData = g_in_data;
        return g_in_ident;
    }
    if (n++ < 3) l_debug("ALooper_pollAll(timeout=%d) -> timeout (queue %p)", timeout, (void *)g_in_queue);
    if (timeout > 0) vsig_usleep((unsigned)timeout * 1000u);
    else if (timeout < 0) vsig_usleep(10000);
    if (outFd) *outFd = 0;
    if (outEvents) *outEvents = 0;
    if (outData) *outData = NULL;
    return -3;   /* ALOOPER_POLL_TIMEOUT */
}

/* ANativeWindow: one global fake window (the surface is the Vita screen). */
void *ANativeWindow_fromSurface_soloader(void *env, void *surface) {
    static ANativeWindow *win;
    (void)env; (void)surface;
    if (!win) win = ANativeWindow_create();
    return win;
}
void ANativeWindow_acquire_soloader(void *window) { (void)window; }
void ANativeWindow_release_soloader(void *window) { (void)window; }

/* getauxval: libunity probes it through dlsym for CPU features (falls back to /proc/self/auxv). */
unsigned long getauxval_soloader(unsigned long type) {
    switch (type) {
        case 6:  return 4096;                    /* AT_PAGESZ */
        case 16: return 0x1 | 0x2 | 0x4 | 0x8 | 0x40 | 0x80 | 0x1000 | 0x2000 | 0x4000;  /* AT_HWCAP: swp half thumb fastmult vfp edsp neon vfpv3 vfpv3d16... */
        case 26: return 0;                       /* AT_HWCAP2 */
        default: return 0;
    }
}
