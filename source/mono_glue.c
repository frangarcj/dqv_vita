/*
 * mono_glue.c -- host side of Mono 2.6.5 (libmono.so, Unity fork + Boehm GC) -- see re/REPORT_MONO.md.
 *
 *   - environment defaults (explicit null checks, no AIO, GC settings)
 *   - mono_arch_flush_icache hook (the raw `svc 0` cacheflush of Mono is a Sony syscall on the Vita)
 *   - SIGSEGV emulation (data-abort handler) for the remaining implicit null checks
 * Signals/threads/waits live in reimpl/vsig.c, mmap in reimpl/mem.c (heap is RWX, main.c).
 */
#include <string.h>
#include <kubridge.h>
#include <so_util/so_util.h>

#include "config.h"
#include "loader.h"
#include "utils/logger.h"
#include "reimpl/sys.h"
#include "reimpl/vsig.h"

#define MONO_OFF_FLUSH_ICACHE 0x113104u   /* ARM: mono_arch_flush_icache(code, size): raw `svc 0`, r7=0xf0002 */

static void mono_flush_icache_hook(void *code, int size) {
    kuKernelFlushCaches(code, (SceSize)size);
}

/* Called from so_patch() (modules loaded + relocated, patch arenas available). */
void mono_glue_install_hooks(void) {
    game_module *m = loader_by_name("mono");
    if (!m || !m->loaded) return;
    hook_arm(m->mod.text_base + MONO_OFF_FLUSH_ICACHE, (uintptr_t)mono_flush_icache_hook);
    l_info("hooked mono_arch_flush_icache @ %p", (void *)(m->mod.text_base + MONO_OFF_FLUSH_ICACHE));
}

int mono_glue_init(void) {
    vsig_register_current(BOOT_THREAD_STACK);
    setenv_soloader("MONO_DEBUG", "explicit-null-checks", 1);   /* most NRE checks become compare+throw; the rest use vsig_dabt */
    setenv_soloader("MONO_DISABLE_AIO", "1", 0);
    setenv_soloader("GC_NPROCS", "1", 0);                       /* skip /proc/stat parsing */
    setenv_soloader("GC_INITIAL_HEAP_SIZE", "33554432", 0);     /* 32 MiB up front: few big mmaps (decimal, atoi) */
    setenv_soloader("MONO_NO_UNLOAD", "1", 0);
    setenv_soloader("HOME", DATA_PATH "root", 0);
    setenv_soloader("TMPDIR", CACHE_PATH, 0);
    vsig_install_fault_handlers();
    return 0;
}
