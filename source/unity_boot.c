/*
 * unity_boot.c -- Unity 4.7.2 (libunity.so) boot: the Java-side UnityPlayer life cycle.
 *
 * The call sequence (nativeFile(apk), nativeFile(obb), initJni, ..., nativeResume) lives in java.c
 * (dqv_unity_player_boot, see re/REPORT_JNI_DATA.md 1.3). Here it runs on a dedicated big-stack
 * thread that plays the role of Java's "UnityMain" thread: the EGL context is created inside the
 * first nativeRender() and Mono's main domain is bound to the thread that boots it, so everything
 * (boot natives + render loop) stays on this one thread.
 *
 * The first nativeRender() calls start Mono (mono_jit_init, mscorlib from base.apk's Managed/),
 * load level 0 and take many seconds; later calls render one frame each.
 */
#include <stdio.h>

#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>

#include "utils/logger.h"
#include "config.h"
#include "loader.h"
#include "java.h"
#include "reimpl/vsig.h"

#define UNITY_THREAD_STACK (16 * 1024 * 1024)

static volatile int g_unity_exit;

static int unity_main_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    vsig_register_current(UNITY_THREAD_STACK);     /* real stack bounds for Mono/libgc (pthread_getattr_np) */

    l_info("UnityMain: UnityPlayer boot ...");
    if (dqv_unity_player_boot() != 0) {
        l_error("UnityMain: dqv_unity_player_boot failed");
        g_unity_exit = -1;
        return -1;
    }
    l_success("UnityMain: UnityPlayer boot sequence done, entering the nativeRender loop");

    unsigned frame = 0;
    for (;;) {
        uint64_t t0 = sceKernelGetProcessTimeWide();
        l_info("UnityMain: nativeRender #%u ...", frame);
        int cont = dqv_unity_player_frame();
        uint64_t dt = sceKernelGetProcessTimeWide() - t0;
        if (frame < 20 || (frame % 60) == 0)
            l_success("UnityMain: nativeRender #%u returned %d after %u ms", frame, cont, (unsigned)(dt / 1000));
        if (!cont) break;
        if (frame == 0 || frame == 1 || frame == 3) { l_info("UnityMain: nativeResize(%dx%d) after frame %u", DQV_SCREEN_W, DQV_SCREEN_H, frame); dqv_unity_player_resize(); }
        frame++;
    }
    l_warn("UnityMain: nativeRender returned false (Application.Quit), calling nativeDone");
    dqv_unity_player_quit();
    g_unity_exit = 1;
    return 0;
}

int unity_boot(void) {
    SceUID thid = sceKernelCreateThread("UnityMain", unity_main_thread, 0x40, UNITY_THREAD_STACK, 0, 0, NULL);
    if (thid < 0) {
        l_error("cannot create UnityMain thread: 0x%08x", thid);
        return -1;
    }
    sceKernelStartThread(thid, 0, NULL);
    sceKernelWaitThreadEnd(thid, NULL, NULL);
    return g_unity_exit;
}
