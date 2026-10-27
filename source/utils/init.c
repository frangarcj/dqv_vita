/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2021-2022 Rinnegatamante
 * Copyright (C) 2022-2024 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

#include "utils/init.h"

#include "utils/dialog.h"
#include "utils/glutil.h"
#include "utils/logger.h"
#include "utils/utils.h"
#include "utils/settings.h"

#include "config.h"
#include "loader.h"
#include "java.h"

#include <string.h>

#include <psp2/appmgr.h>
#include <psp2/apputil.h>
#include <psp2/kernel/clib.h>
#include <psp2/power.h>
#include <psp2/io/stat.h>

#include <falso_jni/FalsoJNI.h>

/* Phase 1: environment checks, directories, clocks. */
void soloader_init_all() {
    log_file_reset();
    l_success("Dragon Quest V so-loader starting (data: %s)", DATA_PATH);

    sceAppUtilInit(&(SceAppUtilInitParam){}, &(SceAppUtilBootParam){});

    // Set default overclock values
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);

    if (!module_loaded("kubridge")) {
        l_fatal("kubridge is not loaded.");
        fatal_error("Error: kubridge.skprx is not installed.");
    }
    l_success("kubridge check passed.");

    // Writable sandbox dirs (cheap, idempotent)
    sceIoMkdir(DATA_PATH, 0777);
    sceIoMkdir(LIB_PATH, 0777);
    sceIoMkdir(ROOT_PATH, 0777);
    file_mkpath(ROOT_PATH "/data/data", 0777);     // parents of /data/data/<pkg> that Unity stat()s
    sceIoMkdir(FILES_PATH, 0777);
    sceIoMkdir(CACHE_PATH, 0777);

    settings_load();
    l_success("Settings loaded.");

    // Phase 2: load all .so files, link, patch (loader.c)
    if (loader_load_all() < 0) {
        l_fatal("loading the game libraries failed.");
        fatal_error("Error: could not load the game libraries from %s", LIB_PATH);
    }

    jni_init();
    dqv_java_init();
    l_success("FalsoJNI initialized.");

    // Phase 3: static constructors (module order, see loader.c)
    loader_run_ctors();
}
