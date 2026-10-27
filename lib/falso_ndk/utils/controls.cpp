/*
 * utils/controls.cpp
 *
 * Copyright (C) 2023 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

#include "controls.h"

#include <falso_jni/FalsoJNI.h>
#include <psp2/kernel/threadmgr.h>
#include <pthread.h>
#include <stdio.h>
#include <cstring>
#include <psp2/kernel/clib.h>
#include "../keycodes.h"
#include "../AInput.h"

extern "C" {
    float L_INNER_DEADZONE __attribute__((weak)) = 0.20f;
    float R_INNER_DEADZONE __attribute__((weak)) = 0.20f;

    int AInput_enableLeftStick __attribute__((weak)) = 1;
    int AInput_enableRightStick __attribute__((weak)) = 1;
}

#define L_OUTER_DEADZONE 0.99f
#define R_OUTER_DEADZONE 0.99f

/* Touch -> game surface mapping. The port may override these (strong definitions): the surface
 * can be smaller than the 960x544 screen and centred in it (DQV: 306x544 portrait). A touch is
 * translated by -x_off/-y_off and clamped to [0,w-1]x[0,h-1]. */
extern "C" {
    int AInput_touch_x_off __attribute__((weak)) = 0;
    int AInput_touch_y_off __attribute__((weak)) = 0;
    int AInput_touch_w __attribute__((weak)) = 960;
    int AInput_touch_h __attribute__((weak)) = 544;
}

static inline float map_touch_x(float x) {
    x -= AInput_touch_x_off;
    return x < 0.f ? 0.f : (x > AInput_touch_w - 1 ? (float)(AInput_touch_w - 1) : x);
}
static inline float map_touch_y(float y) {
    y -= AInput_touch_y_off;
    return y < 0.f ? 0.f : (y > AInput_touch_h - 1 ? (float)(AInput_touch_h - 1) : y);
}

#define TOUCHPAD_X_RADIUS 98
#define TOUCHPAD_Y_RADIUS 98

#define TOUCHPAD_LX_BASE 104
#define TOUCHPAD_LY_BASE 438
#define TOUCHPAD_RX_BASE 852
#define TOUCHPAD_RY_BASE 438

#define LSTICK_PTR_ID 88
#define RSTICK_PTR_ID 89


AInputQueue * inputQueue;

float lerp(float x1, float y1, float x3, float y3, float x2) {
    return ((x2-x1)*(y3-y1) / (x3-x1)) + y1;
}

float coord_normalize(float val, float deadzone_min, float deadzone_max) {
    float sign = (val < 0) ? -1.0f : 1.0f;

    if (fabsf(val) < deadzone_min) return 0.f;
    if (fabsf(val) > deadzone_max) return 1.0f*sign;
    return lerp(0.f, deadzone_min * sign, 1.0f*sign, deadzone_max*sign, val);
}

void controls_init(AInputQueue * queue) {
    // Enable analog sticks and touchscreen
    sceCtrlSetSamplingModeExt(SCE_CTRL_MODE_ANALOG_WIDE);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);

    inputQueue = queue;

    pthread_t t;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 32*1024);
    pthread_create(&t, &attr, controls_poll, nullptr);
    pthread_detach(t);
}

void * controls_poll(void * arg) {
    while (1) {
        pollPad();
        pollTouch();
        sceKernelDelayThread(16666);
    }
}

SceTouchData touch_old;
SceTouchData touch;
inputEvent ev;
int numPointersDown = 0;

int getIdxById(inputEvent * e, int id) {
    for (int i = 0; i < e->motion_ptrcount; ++i) {
        if (e->motion_ptridx[i] == id) {
            return i;
        }
    }
    return -1;
}

void removeById(inputEvent * e, int id) {
    int idx = getIdxById(e, id);

    inputEvent ev_backup = *e;
    memset(e->motion_ptridx, 0, sizeof(e->motion_ptridx));
    memset(e->motion_x, 0, sizeof(e->motion_x));
    memset(e->motion_y, 0, sizeof(e->motion_y));
    e->motion_ptrcount--;

    int u = 0;
    for (int i = 0; i < ev_backup.motion_ptrcount; ++i) {
        if (i == idx) continue;
        e->motion_ptridx[u] = ev_backup.motion_ptridx[i];
        e->motion_x[u] = ev_backup.motion_x[i];
        e->motion_y[u] = ev_backup.motion_y[i];
        u++;
    }
}

static int curr_max_id = 0;
static int id_start = 0;

void pollTouch() {
    int finger_id = 0;

    memcpy(&touch_old, &touch, sizeof(touch_old));

    int numPointersMoved = 0;

    sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1);
    if (touch.reportNum > 0) {
        for (int i = 0; i < touch.reportNum; i++) {
            int finger_down = 0;

            if (touch_old.reportNum > 0) {
                for (int j = 0; j < touch_old.reportNum; j++) {
                    if (touch.report[i].id == touch_old.report[j].id) {
                        finger_down = 1;
                    }
                }
            }

            float x = map_touch_x((float)touch.report[i].x * 960.f / 1920.0f);
            float y = map_touch_y((float)touch.report[i].y * 544.f / 1088.0f);

            if (touch.report[i].id > curr_max_id)
                curr_max_id = touch.report[i].id;
            finger_id = touch.report[i].id - id_start;

            // Send touch down event only if finger wasn't already down before
            if (!finger_down) {
                ev.source = AINPUT_SOURCE_TOUCHSCREEN;
                ev.motion_ptrcount = numPointersDown + 1;
                ev.motion_x[numPointersDown] = x;
                ev.motion_y[numPointersDown] = y;
                ev.motion_ptridx[numPointersDown] = finger_id;
                ev.type = AINPUT_EVENT_TYPE_MOTION;

                // Get global event state to have up-to-date indices and coordinates,
                // but send a copy to not send MOVE too early / too often
                inputEvent ev_ptrdown = ev;
                if (numPointersDown == 0) {
                    ev_ptrdown.motion_action = AMOTION_EVENT_ACTION_DOWN;
                } else {
                    // For Pointer* actions, we have to set pointer index in respective bits
                    ev_ptrdown.motion_action = AMOTION_EVENT_ACTION_POINTER_DOWN | (numPointersDown << AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
                }

                numPointersDown++;
                AInputEvent* aie = AInputEvent_create(&ev_ptrdown);
                AInputQueue_enqueueEvent(inputQueue, aie);
            }
            // Otherwise, send touch move
            else {
                int idx = getIdxById(&ev, finger_id);
                if (idx != -1) {
                    ev.motion_x[idx] = x;
                    ev.motion_y[idx] = y;
                    numPointersMoved++;
                }
            }
        }
    }

    if (numPointersMoved > 0) {
        ev.motion_action = AMOTION_EVENT_ACTION_MOVE;
        ev.type = AINPUT_EVENT_TYPE_MOTION;

        AInputEvent* aie = AInputEvent_create(&ev);
        AInputQueue_enqueueEvent(inputQueue, aie);
    }

    // some fingers might have been let go
    if (touch_old.reportNum > 0) {
        for (int i = 0; i < touch_old.reportNum; i++) {
            int finger_up = 1;
            if (touch.reportNum > 0) {
                for (int j = 0; j < touch.reportNum; j++) {
                    if (touch.report[j].id == touch_old.report[i].id) {
                        finger_up = 0;
                    }
                }
            }

            if (finger_up == 1) {
                float x = map_touch_x((float)touch_old.report[i].x * 960.f / 1920.0f);
                float y = map_touch_y((float)touch_old.report[i].y * 544.f / 1088.0f);
                finger_id = touch_old.report[i].id - id_start;

                int idx = getIdxById(&ev, finger_id);
                if (idx != -1) {
                    ev.motion_x[idx] = x;
                    ev.motion_y[idx] = y;

                    if (numPointersDown == 1) {
                        ev.motion_action = AMOTION_EVENT_ACTION_UP;
                    } else {
                        // For Pointer* actions, we have to set pointer index in respective bits
                        ev.motion_action = AMOTION_EVENT_ACTION_POINTER_UP | (idx << AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
                    }

                    numPointersDown--;

                    AInputEvent* aie = AInputEvent_create(&ev);
                    AInputQueue_enqueueEvent(inputQueue, aie);

                    removeById(&ev, finger_id);
                }
            }
        }
    }

    if (touch.reportNum == 0) {
        id_start = curr_max_id + 1;
        if (id_start < 0 || id_start > 127) {
            curr_max_id = 0;
            id_start = 0;
        }
    }
}

/*
 * He-Man: TMPGITU has no gamepad support and treats EVERY motion event as a touch (handleEvent
 * ignores the source), so the stock stick/trigger JOYSTICK motion events would become phantom
 * touches near (0,0) = the pause button, and key events other than BACK/MENU are ignored anyway.
 * All pad handling lives in the loader (source/heman_input.c: GameInputData injection + menu
 * navigation with synthetic taps). Keep touchscreen polling only.
 */
void pollPad() {}
