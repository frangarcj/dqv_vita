/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2022      Rinnegatamante
 * Copyright (C) 2022-2024 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

#include "reimpl/log.h"
#include "reimpl/io.h"
#include "utils/logger.h"
#include <psp2/kernel/clib.h>
#include <stdlib.h>
#include <stdio.h>
#include "loader.h"

/* Poor man's backtrace for ALOG errors: scan the current stack for words that point into a game
 * module's text and look like a return address (the instruction before is a BL/BLX, ARM or Thumb).
 * Prints "module+offset" so that the caller chain can be mapped with objdump/Ghidra. */
void log_stack_scan(void) {
    uintptr_t *sp = (uintptr_t *)__builtin_frame_address(0);
    int shown = 0;
    for (int i = 0; i < 4096 && shown < 24; i++) {
        uintptr_t w = sp[i];
        game_module *g = loader_by_addr(w & ~1u);
        if (!g || (w & ~1u) < g->mod.text_base || (w & ~1u) >= g->mod.text_base + g->mod.text_size) continue;
        int ok = 0;
        if (w & 1) { uint16_t h = *(uint16_t *)((w & ~1u) - 4); ok = (h & 0xf800) == 0xf000; }   /* thumb BL/BLX pair */
        else       { uint32_t in = *(uint32_t *)(w - 4); ok = (in & 0x0f000000) == 0x0b000000 || (in & 0xfe000000) == 0xfa000000 || (in & 0x0ffffff0) == 0x012fff30; }
        if (!ok) continue;
        l_error("    stack+%d: %s+0x%x", i * 4, g->file, (unsigned)((w & ~1u) - g->mod.load_addr));
        shown++;
    }
}

#define print_common \
    switch (prio) { \
        case ANDROID_LOG_INFO: \
            l_info("[ALOG][%s] %s", tag, text); \
            break; \
        case ANDROID_LOG_WARN: \
            l_warn("[ALOG][%s] %s", tag, text); \
            break; \
        case ANDROID_LOG_ERROR: \
        case ANDROID_LOG_FATAL: \
            l_error("[ALOG][%s] %s", tag, text); \
            log_stack_scan(); \
            break; \
        case ANDROID_LOG_UNKNOWN: \
        case ANDROID_LOG_DEFAULT: \
        case ANDROID_LOG_VERBOSE: \
        case ANDROID_LOG_DEBUG: \
        case ANDROID_LOG_SILENT: \
        default: \
            l_debug("[ALOG][%s] %s", tag, text); \
            break; \
    }

int __android_log_write(int prio, const char* tag, const char* text) {
    print_common
    return 0;
}

int __android_log_print(int prio, const char* tag, const char* fmt, ...) {
    va_list list;
    char text[1024];

    va_start(list, fmt);
    vsnprintf_soloader(text, sizeof(text), fmt, list);
    va_end(list);

    print_common

    return 0;
}

int __android_log_vprint(int prio, const char* tag, const char* fmt, va_list ap) {
    char text[1024];

    vsnprintf_soloader(text, sizeof(text), fmt, ap);

    print_common

    return 0;
}

void __android_log_assert(const char* cond, const char* tag, const char* fmt, ...) {
    if (fmt) {
        va_list list;
        char text[1024];

        va_start(list, fmt);
        vsnprintf_soloader(text, sizeof(text), fmt, list);
        va_end(list);

        l_fatal("[ALOG][ASSERT] %s", text);
    } else {
        if (cond) {
            l_fatal("[ALOG][ASSERT] Assertion failed: %s", cond);
        } else {
            l_fatal("[ALOG][ASSERT] Unspecified assertion failed");
        }
    }

    abort();
}
