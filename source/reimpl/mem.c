/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2022      Rinnegatamante
 * Copyright (C) 2022-2023 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

/*
 * mmap emulation.
 *   anonymous, no PROT_EXEC  -> memalign(4K) + memset (tracked so munmap can free it)
 *   anonymous, PROT_EXEC     -> kubridge RW block made RWX (what the Mono JIT / trampolines need)
 *   file backed              -> read the file range into a fresh memalign'd buffer (copy, not shared)
 * TODO(mono): verify the JIT's use (code manager: mmap RWX, mprotect, cache flush), maybe pool the
 * kubridge blocks (each one is a separate 4K-aligned system memblock). mprotect is a no-op.
 */

#include "reimpl/mem.h"
#include "reimpl/log.h"
#include "utils/logger.h"

#include <string.h>
#include <malloc.h>
#include <errno.h>
#include <unistd.h>
#include <stdarg.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <kubridge.h>

#define MMAP_PAGE 4096
#define MAX_MAPS 4096

typedef struct { void *addr; size_t len; SceUID blk; } map_entry;
static map_entry g_maps[MAX_MAPS];
static SceKernelLwMutexWork g_maps_lock;
static volatile int g_maps_lock_ready;

static void maps_lock(void) {
    if (!g_maps_lock_ready) {
        sceKernelCreateLwMutex(&g_maps_lock, "mmap_lock", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, NULL);
        g_maps_lock_ready = 1;
    }
    sceKernelLockLwMutex(&g_maps_lock, 1, NULL);
}
static void maps_unlock(void) { sceKernelUnlockLwMutex(&g_maps_lock, 1); }

void *sceClibMemclr(void *dst, size_t len) {
    return sceClibMemset(dst, 0, len);
}

static void remember(void *addr, size_t len, SceUID blk) {
    maps_lock();
    for (int i = 0; i < MAX_MAPS; i++) {
        if (!g_maps[i].addr) { g_maps[i].addr = addr; g_maps[i].len = len; g_maps[i].blk = blk; maps_unlock(); return; }
    }
    maps_unlock();
    l_error("mmap: tracking table full (leaking %p)", addr);
}

void *mmap_soloader(void *addr, size_t length, int prot, int flags, int fd, off_t offs) {
    (void)addr;
    if (length == 0) { errno = EINVAL; return BIONIC_MAP_FAILED; }
    size_t len = (length + MMAP_PAGE - 1) & ~(size_t)(MMAP_PAGE - 1);
    void *ret = NULL;
    SceUID blk = -1;

    if ((flags & BIONIC_MAP_ANONYMOUS) && (prot & BIONIC_PROT_EXEC)) {
        blk = sceKernelAllocMemBlock("mmap_rwx", 0x0C20D060 /* USER_RW */, len, NULL);
        if (blk < 0) { l_error("mmap RWX %u bytes: sceKernelAllocMemBlock 0x%08x", (unsigned)len, blk); errno = ENOMEM; return BIONIC_MAP_FAILED; }
        sceKernelGetMemBlockBase(blk, &ret);
        kuKernelMemProtect(ret, len, KU_KERNEL_PROT_READ | KU_KERNEL_PROT_WRITE | KU_KERNEL_PROT_EXEC);
        memset(ret, 0, len);
        l_debug("mmap(RWX, %u) -> %p [kubridge block]", (unsigned)len, ret);
    } else {
        ret = memalign(MMAP_PAGE, len);
        if (!ret) { l_error("mmap %u bytes: out of memory", (unsigned)len); errno = ENOMEM; return BIONIC_MAP_FAILED; }
        if (flags & BIONIC_MAP_ANONYMOUS) {
            memset(ret, 0, len);
        } else {
            memset(ret, 0, len);
            off_t cur = lseek(fd, 0, SEEK_CUR);
            if (lseek(fd, offs, SEEK_SET) >= 0) {
                size_t got = 0;
                while (got < length) {
                    ssize_t r = read(fd, (char *)ret + got, length - got);
                    if (r <= 0) break;
                    got += r;
                }
            }
            lseek(fd, cur, SEEK_SET);
            l_debug("mmap(file fd=%d off=%ld len=%u) -> %p [copy]", fd, (long)offs, (unsigned)length, ret);
        }
    }

    remember(ret, len, blk);
    return ret;
}

int munmap_soloader(void *addr, size_t length) {
    (void)length;
    maps_lock();
    for (int i = 0; i < MAX_MAPS; i++) {
        if (g_maps[i].addr == addr) {
            if (g_maps[i].blk >= 0) sceKernelFreeMemBlock(g_maps[i].blk);
            else free(addr);
            g_maps[i].addr = NULL;
            maps_unlock();
            return 0;
        }
    }
    maps_unlock();
    /* partial unmap / unknown: ignore (memory is only leaked) */
    l_debug("munmap(%p, %u): not a tracked mapping base, ignored", addr, (unsigned)length);
    return 0;
}

int mprotect_soloader(void *addr, size_t len, int prot) {
    l_debug("mprotect(%p, %u, %d): no-op", addr, (unsigned)len, prot);
    return 0;
}

void *mremap_soloader(void *old, size_t old_size, size_t new_size, int flags, ...) {
    (void)flags;
    l_warn("mremap(%p, %u, %u): not implemented", old, (unsigned)old_size, (unsigned)new_size);
    errno = ENOMEM;
    return BIONIC_MAP_FAILED;
}

int madvise_soloader(void *addr, size_t len, int advice) {
    (void)addr; (void)len; (void)advice;
    return 0;
}

/* ------------------------------------------------------------------------------------------ */
/* allocator wrappers: refuse (and report) absurd sizes                                         */
/*                                                                                             */
/* The 240 MiB newlib heap is all we have; a request above HUGE_ALLOC can only be a corrupted */
/* size (seen: Unity's Shader deserialisation asking for 3.5 GB). Report who asked, fail it.   */
/* ------------------------------------------------------------------------------------------ */
#define HUGE_ALLOC (200u * 1024 * 1024)

static int huge(size_t size, void *caller, const char *what) {
    if (size <= HUGE_ALLOC) return 0;
    l_error("%s(%u): refused, caller %p", what, (unsigned)size, caller);
    log_stack_scan();
    return 1;
}

void *malloc_soloader(size_t size) {
    if (huge(size, __builtin_return_address(0), "malloc")) { errno = ENOMEM; return NULL; }
    return malloc(size);
}
void *memalign_soloader(size_t align, size_t size) {
    if (huge(size, __builtin_return_address(0), "memalign")) { errno = ENOMEM; return NULL; }
    return memalign(align, size);
}
void *calloc_soloader(size_t n, size_t size) {
    if (huge(n * size, __builtin_return_address(0), "calloc")) { errno = ENOMEM; return NULL; }
    return calloc(n, size);
}
void *realloc_soloader(void *p, size_t size) {
    if (huge(size, __builtin_return_address(0), "realloc")) { errno = ENOMEM; return NULL; }
    return realloc(p, size);
}
