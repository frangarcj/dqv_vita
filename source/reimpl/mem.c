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
#include "reimpl/vsig.h"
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
#define MAX_MAPS 8192
#define B_MAP_FIXED 0x10

/* The whole newlib heap is RWX (main.c: heap_make_executable()), so every anonymous mapping, with or without
 * PROT_EXEC, is simply memalign() from it: JIT code chunks, dlmalloc dynamic-method spaces, Boehm's heap,
 * PROT_NONE reservations. Only the instruction cache has to be flushed by the code that writes code
 * (mono_arch_flush_icache hook -> kuKernelFlushCaches, patch.c). */
typedef struct { uintptr_t addr; size_t len; } map_entry;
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

static int map_contains(uintptr_t a, size_t len) {
    int found = 0;
    maps_lock();
    for (int i = 0; i < MAX_MAPS && !found; i++)
        if (g_maps[i].addr && a >= g_maps[i].addr && a + len <= g_maps[i].addr + g_maps[i].len) found = 1;
    maps_unlock();
    return found;
}

void *mmap_soloader(void *addr, size_t length, int prot, int flags, int fd, off_t offs) {
    if (length == 0) { errno = EINVAL; return BIONIC_MAP_FAILED; }
    size_t len = (length + MMAP_PAGE - 1) & ~(size_t)(MMAP_PAGE - 1);
    VSIG_POLL();

    /* Boehm's GC_unmap() = mmap(addr, n, PROT_NONE, MAP_FIXED|PRIVATE|ANON) over its own heap (aborts if the result
     * != addr), GC_remap() = mprotect(RW): keep the memory, zero it like a fresh anonymous mapping. */
    if (flags & B_MAP_FIXED) {
        if (!map_contains((uintptr_t)addr, len)) {
            l_warn("mmap(MAP_FIXED %p+%x) outside any tracked mapping", addr, (unsigned)len);
            errno = ENOMEM; return BIONIC_MAP_FAILED;
        }
        if (flags & BIONIC_MAP_ANONYMOUS) memset(addr, 0, len);
        return addr;
    }

    void *ret = memalign(MMAP_PAGE, len);
    if (!ret) { l_error("mmap %u bytes: out of memory", (unsigned)len); errno = ENOMEM; return BIONIC_MAP_FAILED; }
    memset(ret, 0, len);
    if (!(flags & BIONIC_MAP_ANONYMOUS)) {          /* file mapping (assemblies): copy */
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
    } else if (prot & BIONIC_PROT_EXEC) {
        l_debug("mmap(RWX, %u) -> %p", (unsigned)len, ret);
    }

    maps_lock();
    for (int i = 0; i < MAX_MAPS; i++) {
        if (!g_maps[i].addr) { g_maps[i].addr = (uintptr_t)ret; g_maps[i].len = len; maps_unlock(); return ret; }
    }
    maps_unlock();
    l_error("mmap: tracking table full (leaking %p)", ret);
    return ret;
}

int munmap_soloader(void *addr, size_t length) {
    maps_lock();
    for (int i = 0; i < MAX_MAPS; i++) {
        if (g_maps[i].addr == (uintptr_t)addr && ((length + MMAP_PAGE - 1) & ~(size_t)(MMAP_PAGE - 1)) >= g_maps[i].len) {
            g_maps[i].addr = 0;
            maps_unlock();
            free(addr);
            return 0;
        }
    }
    maps_unlock();
    /* partial unmap (dlmalloc trim, GC) / unknown: leak the tail, pretend success */
    l_debug("munmap(%p, %u): not a whole tracked mapping, ignored", addr, (unsigned)length);
    return 0;
}

int mprotect_soloader(void *addr, size_t len, int prot) {
    (void)addr; (void)len; (void)prot;      /* heap is RWX; permissions are not enforced */
    return 0;
}

void *mremap_soloader(void *old, size_t old_size, size_t new_size, int flags, ...) {
    (void)flags;
    l_debug("mremap(%p, %u, %u): ENOMEM (dlmalloc falls back to munmap)", old, (unsigned)old_size, (unsigned)new_size);
    errno = ENOMEM;
    return BIONIC_MAP_FAILED;
}

int madvise_soloader(void *addr, size_t len, int advice) {
    if (advice == 4 /* MADV_DONTNEED: anonymous private semantics => contents become zero */ && map_contains((uintptr_t)addr, len))
        memset(addr, 0, len);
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

void free_soloader(void *p) { VSIG_POLL(); free(p); }

void *malloc_soloader(size_t size) {
    VSIG_POLL();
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
