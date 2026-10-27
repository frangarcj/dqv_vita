/*
 * input.c -- physical controls (re/input_draft.c, design in re/controls_draft.md).
 *
 *   pad    -> dqv_pad_press / dqv_pad_toggle -> OR-ed into dq5core's NativeCall.GameUpdate(press, toggle),
 *             which C# calls once per frame with TouchPad.m_press / m_toggle (hook in patch.c)
 *   touch  -> FalsoNDK AInputQueue (lib/falso_ndk/utils/controls.cpp), mapped into the centred game rectangle
 *             there (AInput_touch_* in reimpl/misc.c)
 */
#include <stdint.h>
#include <psp2/ctrl.h>

#include <psp2/kernel/threadmgr.h>
#include <string.h>
#include <falso_ndk/AInput.h>

#include "config.h"
#include "utils/logger.h"
#include "input.h"

#ifndef AUTOTAP_PERIOD_S
#define AUTOTAP_PERIOD_S 6
#endif

/* TouchPad.PAD_* (C# TouchPad.cs) == bits expected by dq5core GameUpdate */
enum {
    PAD_U = 1, PAD_D = 2, PAD_L = 4, PAD_R = 8,
    PAD_BL = 16, PAD_BR = 32,            /* camera rotate left/right */
    PAD_A = 512, PAD_B = 1024, PAD_X = 2048, PAD_Y = 4096, PAD_START = 8192, PAD_SELECT = 16384,
};

volatile uint32_t dqv_pad_press, dqv_pad_toggle;
volatile int dqv_gameupdate_calls;

uint32_t dqv_input_poll(void) {
    static uint32_t prev;
    static int init;
    if (!init) { sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG); init = 1; }
    SceCtrlData pad;
    if (sceCtrlPeekBufferPositive(0, &pad, 1) <= 0) return 0;

    uint32_t b = pad.buttons, p = 0;
    int lx = (int)pad.lx - 128, ly = (int)pad.ly - 128;
    if (lx * lx + ly * ly > 56 * 56) {          /* left stick -> 8 directions */
        if (ly < -40) p |= PAD_U;
        if (ly > 40)  p |= PAD_D;
        if (lx < -40) p |= PAD_L;
        if (lx > 40)  p |= PAD_R;
    }
    if (b & SCE_CTRL_UP)       p |= PAD_U;
    if (b & SCE_CTRL_DOWN)     p |= PAD_D;
    if (b & SCE_CTRL_LEFT)     p |= PAD_L;
    if (b & SCE_CTRL_RIGHT)    p |= PAD_R;
    if (b & SCE_CTRL_CROSS)    p |= PAD_A;      /* confirm / talk / examine */
    if (b & SCE_CTRL_CIRCLE)   p |= PAD_B;      /* cancel */
    if (b & SCE_CTRL_TRIANGLE) p |= PAD_X;      /* command menu */
    if (b & SCE_CTRL_SQUARE)   p |= PAD_Y;      /* map */
    if (b & SCE_CTRL_LTRIGGER) p |= PAD_BL;
    if (b & SCE_CTRL_RTRIGGER) p |= PAD_BR;
    if (b & SCE_CTRL_START)    p |= PAD_START;
    if (b & SCE_CTRL_SELECT)   p |= PAD_SELECT;

    dqv_pad_press  = p;
    dqv_pad_toggle = p & ~prev;
    prev = p;
    return p;
}

/* ------------------------------------------------------------------------------------------ */
/* Scripted taps (debug, -DDQV_AUTOTAP=ON): inject DOWN/UP at the centre of the game surface every few seconds
 * so title / tap-to-start / message screens can be driven without a touch screen (Vita3K cannot inject touch). */
static void send_touch(AInputQueue *q, int action, float x, float y) {
    inputEvent e;
    memset(&e, 0, sizeof(e));
    e.source = AINPUT_SOURCE_TOUCHSCREEN;
    e.type = AINPUT_EVENT_TYPE_MOTION;
    e.motion_action = action;
    e.motion_ptrcount = 1;
    e.motion_ptridx[0] = 0;
    e.motion_x[0] = x;
    e.motion_y[0] = y;
    AInputQueue_enqueueEvent(q, AInputEvent_create(&e));
}

static int autotap_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    AInputQueue *q = AInputQueue_create();
    for (;;) {
        sceKernelDelayThread(AUTOTAP_PERIOD_S * 1000000u);
        float x = DQV_SCREEN_W * 0.5f, y = DQV_SCREEN_H * 0.5f;
        send_touch(q, AMOTION_EVENT_ACTION_DOWN, x, y);
        sceKernelDelayThread(150000);
        send_touch(q, AMOTION_EVENT_ACTION_UP, x, y);
        l_info("autotap: tap at %.0f,%.0f", x, y);
    }
    return 0;
}

void dqv_autotap_start(void) {
    SceUID t = sceKernelCreateThread("dqv_autotap", autotap_thread, 0x60, 0x10000, 0, 0, NULL);
    if (t >= 0) sceKernelStartThread(t, 0, NULL);
}
