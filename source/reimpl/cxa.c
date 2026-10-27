/*
 * cxa.c -- C++ ABI glue the game libs import from bionic/libstdc++:
 * static-init guards (recursive lock, ARM EABI 32-bit guard word), atexit/finalize, pure virtual.
 * (Exceptions/unwinding come from the libs' own statically linked libgcc/libsupc++ copies, which
 *  find .ARM.exidx through dl_unwind_find_exidx -> loader.c.)
 */
#include <stdint.h>
#include <stdlib.h>
#include <psp2/kernel/threadmgr.h>
#include "utils/logger.h"

static SceKernelLwMutexWork guard_lock;
static volatile int guard_lock_ready;

static void glock(void) {
    if (!guard_lock_ready) {
        static volatile int creating;
        if (__sync_lock_test_and_set(&creating, 1) == 0) {
            sceKernelCreateLwMutex(&guard_lock, "cxa_guard", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, NULL);
            guard_lock_ready = 1;
        } else {
            while (!guard_lock_ready) sceKernelDelayThread(100);
        }
    }
    sceKernelLockLwMutex(&guard_lock, 1, NULL);
}

int __cxa_guard_acquire_soloader(volatile uint32_t *g) {
    if (*(volatile uint8_t *)g) return 0;     /* already initialised */
    glock();
    if (*(volatile uint8_t *)g) { sceKernelUnlockLwMutex(&guard_lock, 1); return 0; }
    return 1;                                  /* caller initialises, lock stays held until release/abort */
}

void __cxa_guard_release_soloader(volatile uint32_t *g) {
    __sync_synchronize();
    *(volatile uint8_t *)g = 1;
    sceKernelUnlockLwMutex(&guard_lock, 1);
}

void __cxa_guard_abort_soloader(volatile uint32_t *g) {
    (void)g;
    sceKernelUnlockLwMutex(&guard_lock, 1);
}

int __cxa_atexit_soloader(void (*f)(void *), void *arg, void *dso) {
    (void)f; (void)arg; (void)dso;
    return 0;     /* never run game destructors at exit */
}

void __cxa_finalize_soloader(void *dso) { (void)dso; }

void __cxa_pure_virtual_soloader(void) {
    l_fatal("pure virtual method called from %p", __builtin_return_address(0));
    abort();
}
