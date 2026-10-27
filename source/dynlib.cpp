/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2021      Rinnegatamante
 * Copyright (C) 2022-2024 Volodymyr Atamanenko
 * Copyright (C) 2026      Ellie J Turner
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

/**
 * @file  dynlib.cpp
 * @brief Our "libc/libm/libEGL/libGLES/libOpenSLES/libandroid" for the game's .so files.
 *
 * This file is C++ on purpose: we build with the standard VitaSDK (hardfp) while the Android .so
 * files use the softfp calling convention (floats/doubles in r0-r3). Every import whose signature
 * contains float/double is registered through WRAP(), which emits a `pcs("aapcs")` trampoline (see
 * softfp_wrappers.hpp). Variadic functions (printf family, ...) already use the base AAPCS in both
 * ABIs and are registered directly.
 *
 * The table (dynlib_table.inc) contains every symbol of refs/imports_external.txt, i.e. all imports
 * of the 7 libs that are not provided by one of the libs themselves. Run tools/check_imports.py to
 * verify nothing is missing. Lookup is by name: loader.c resolves imports against the other game
 * modules first and then calls dynlib_lookup().
 */

#include <psp2/kernel/clib.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <ctype.h>
#include <inttypes.h>
#include <malloc.h>
#include <math.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <zlib.h>
#include <locale.h>
#include <setjmp.h>
#include <sched.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

#include <sys/stat.h>
#include <sys/unistd.h>
#include <sys/time.h>

#include <so_util/so_util.h>

#include "utils/glutil.h"
#include "utils/utils.h"
#include "utils/logger.h"

#include <libc_bridge/libc_bridge.h>

#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>

#include "reimpl/errno.h"
#include "reimpl/io.h"
#include "reimpl/log.h"
#include "reimpl/mem.h"
#include "reimpl/misc.h"
#include "reimpl/pthr.h"
#include "reimpl/stubs.h"
#include "reimpl/sys.h"
#include "reimpl/egl.h"

#include <falso_ndk/FalsoNDK.h>
#include <falso_ndk/PseudoEpoll.h>
#include <falso_ndk/ASensor.h>
#include <falso_ndk/AAssetManager.h>

#include "loader.h"
#include "softfp_wrappers.hpp"

/* Symbols we only need the address of / that do not clash with newlib prototypes. */
extern "C" {
extern void *__stack_chk_guard;
extern const char *BIONIC_ctype_;
extern const short *BIONIC_tolower_tab_;
extern const short *BIONIC_toupper_tab_;
AAssetManager *AAssetManager_fromJava(void *env, void *assetManager);
int inflate_soloader(z_streamp strm, int flush);
int64_t AAsset_seek64(AAsset *asset, int64_t offset, int whence);
int64_t AAsset_getLength64(AAsset *asset);
int64_t AAsset_getRemainingLength64(AAsset *asset);
void glCompressedTexSubImage2D_stub(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLsizei, const void *);
}

/* std::nothrow (empty struct): any address will do */
static char nothrow_obj[8];

extern "C" {
/* hardfp -> aapcs trampolines for `float f(...)` NDK getters live in WRAP() below */
}

#define PW(f) (uintptr_t)&f

static so_default_dynlib default_dynlib[] = {
#include "dynlib_table.inc"
};

extern "C" uintptr_t dynlib_lookup(const char *symbol) {
    for (size_t i = 0; i < sizeof(default_dynlib) / sizeof(default_dynlib[0]); i++) {
        if (strcmp(symbol, default_dynlib[i].symbol) == 0)
            return default_dynlib[i].func;
    }
    return 0;
}

extern "C" size_t dynlib_count(void) {
    return sizeof(default_dynlib) / sizeof(default_dynlib[0]);
}
