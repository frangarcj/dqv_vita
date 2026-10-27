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

#include "utils/logger.h"
#include "input.h"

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
