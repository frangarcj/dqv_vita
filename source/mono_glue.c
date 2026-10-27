/*
 * mono_glue.c -- Mono 2.6.5 (libmono.so) runtime glue.            *** STUB, owned by the Mono agent ***
 *
 * TODO(mono): everything that Mono needs from the host beyond plain libc:
 *   - executable memory for the JIT: mmap(PROT_EXEC)/mprotect (reimpl/mem.c has a kubridge-RWX path
 *     for anonymous PROT_EXEC mappings; verify it is enough, also cache flushing for JIT code:
 *     __clear_cache / cacheflush syscall -> kuKernelFlushCaches)
 *   - signals: sigaction/bsd_signal/sigprocmask/pthread_kill/tkill are logged no-ops (reimpl/sys.c).
 *     Mono uses SIGSEGV (null checks -> NullReferenceException), SIGFPE, SIGPWR/SIGXCPU (Boehm GC
 *     stop-the-world), SIGABRT. Needs a Vita exception handler (sceExcpmgr) + ucontext emulation.
 *   - GC: pthread_getattr_np / pthread_attr_getstack (implemented, approximate), thread suspension.
 *   - assembly search path / Application data: see config.h (ASSETS_PATH, ROOT_PATH).
 *   - mono_set_dirs / mono_jit_init: called from Unity's libunity.so itself (mono_jit_init_version).
 */
#include "utils/logger.h"
#include "loader.h"

int mono_glue_init(void) {
    uintptr_t a = loader_symbol("mono", "mono_jit_init_version");
    l_info("mono_glue_init: stub. mono_jit_init_version=%p mono_get_root_domain=%p",
           (void *)a, (void *)loader_symbol("mono", "mono_get_root_domain"));
    return 0;
}
