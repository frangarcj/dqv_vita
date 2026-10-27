#include "utils/init.h"
#include "utils/glutil.h"
#include "utils/logger.h"
#include "config.h"
#include "loader.h"

#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/sysmem.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

#include <kubridge.h>
#include <falso_jni/FalsoJNI.h>
#include <so_util/so_util.h>

/* 240 MiB. NOT 256: Vita3K aligns a memblock to the lowest set bit of its size, so a 256 MiB heap
 * is pinned to 0x90000000-0xA0000000 and swallows the .so images at MODULES_BASE_ADDR (0x98010000).
 * 240 MiB (16 MiB alignment) lands right after the eboot (~0x82000000-0x91000000), below the modules
 * + patch arenas. On hardware blocks are 4 KiB aligned, same result.
 * TODO(runtime): Unity + Mono want a large heap; tune together with vitaGL's pools once the game
 * boots (the 35 MiB of .so images and vitaGL live outside of this heap). */
int _newlib_heap_size_user = DQV_HEAP_MB * 1024 * 1024;

/* libsdlib_android's OpenSL ES output is 32 kHz stereo: the SDK's libOpenSLES only repeats samples by integer
 * cycles, so the output rate must match the stream (audio option A, re/audio_draft.c). */
int _opensles_user_freq = 32000;

#ifdef USE_SCELIBC_IO
int sceLibcHeapSize = 4 * 1024 * 1024;
#endif

/* Unity / Mono boot, see unity_boot.c and mono_glue.c (stubs for now). */
int unity_boot(void);
int mono_glue_init(void);

static int boot_thread(SceSize args, void *argp) {
    (void)args; (void)argp;

#ifdef DEBUG_SOLOADER
    {
        void *hp = malloc(16);
        SceKernelMemBlockInfo bi;
        memset(&bi, 0, sizeof(bi));
        bi.size = sizeof(bi);
        int r = sceKernelGetMemBlockInfoByAddr(hp, &bi);
        l_info("[MEM] malloc(16)=%p blockinfo r=%x base=%p size=0x%x", hp, r, bi.mappedBase, (unsigned)bi.mappedSize);
        free(hp);
    }
#endif

    soloader_init_all();           /* load + link + patch + constructors */
    l_success("so-loader init done");

    mono_glue_init();              /* TODO(mono): runtime glue (signals, JIT memory, GC) */

    /* JNI_OnLoad of every module that has one (main, unity, dq5core, dq5core_n, sdlib, sqmkex) */
    int n = loader_call_jni_onload(&jvm);
    l_success("JNI_OnLoad called on %d modules", n);

    int r = unity_boot();          /* UnityMain thread: UnityPlayer boot + nativeRender loop (unity_boot.c) */

    l_warn("unity_boot returned %d, exiting", r);
    sceClibPrintf("DQV: unity_boot returned %d\n", r);
    return 0;
}

/* Make the whole newlib heap RWX: every malloc/memalign is then executable, so Mono's mmap(PROT_EXEC) (JIT code
 * chunks, dynamic-method spaces) is just memalign() from it (reimpl/mem.c) and no per-mapping kubridge blocks are
 * needed. Instruction caches are flushed by the code that writes code (mono_arch_flush_icache hook). */
static void heap_make_executable(void) {
    void *hp = malloc(16);                       /* any malloc'd pointer lives in the newlib heap block */
    SceKernelMemBlockInfo bi;
    memset(&bi, 0, sizeof(bi));
    bi.size = sizeof(bi);
    int ri = sceKernelGetMemBlockInfoByAddr(hp, &bi);
    int r = kuKernelMemProtect(bi.mappedBase, bi.mappedSize, KU_KERNEL_PROT_READ | KU_KERNEL_PROT_WRITE | KU_KERNEL_PROT_EXEC);
    sceClibPrintf("DQV: newlib heap block %p+0x%x (%u MiB) type=0x%x info=0x%x, kuKernelMemProtect(RWX) -> 0x%08x (malloc=%p)\n",
                  bi.mappedBase, (unsigned)bi.mappedSize, (unsigned)bi.mappedSize >> 20, (unsigned)bi.type, ri, r, hp);
    free(hp);
}

int main() {
    heap_make_executable();

    /* Everything runs on a big-stack thread: Mono/Unity init is stack hungry and the default main
     * thread stack is small. */
    SceUID thid = sceKernelCreateThread("dqv_boot", boot_thread, 0x40, BOOT_THREAD_STACK, 0, 0, NULL);
    if (thid < 0) {
        sceClibPrintf("cannot create boot thread: 0x%08x\n", thid);
        return 1;
    }
    sceKernelStartThread(thid, 0, NULL);
    sceKernelWaitThreadEnd(thid, NULL, NULL);
    sceKernelExitProcess(0);
    return 0;
}
