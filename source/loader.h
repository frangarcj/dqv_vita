/*
 * loader.h -- multi-module so-loader: owns the table of Android .so files that make up the game
 * (Unity 4.7 + Mono + the game's own native libs), loads/relocates/links them in dependency order,
 * and implements dlopen/dlsym/dl_unwind_find_exidx on top of them.
 */
#ifndef DQV_LOADER_H
#define DQV_LOADER_H

#include <stdint.h>
#include <so_util/so_util.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct game_module {
    const char *name;     /* short name used by DllImport: "mono", "unity", "dq5core", "sdlib_android" ... */
    const char *file;     /* file name under LIB_PATH */
    const char *alias;    /* extra name accepted by dlopen (SONAME differs from file for sdlib), or NULL */
    int         required; /* 1: failing to load is fatal */
    int         has_jni_onload;
    so_module   mod;
    int         loaded;
} game_module;

#define N_GAME_MODULES 7
extern game_module g_modules[N_GAME_MODULES];

/* Load every module (fixed addresses), relocate, link imports, patch, flush. Returns 0 or <0. */
int loader_load_all(void);
/* Run every module's DT_INIT_ARRAY in load order. */
void loader_run_ctors(void);
/* Call JNI_OnLoad(vm, NULL) of every module that has one; returns number called. */
int loader_call_jni_onload(void *vm);

game_module *loader_by_name(const char *name);       /* "unity", "libunity.so", ... */
game_module *loader_by_addr(uintptr_t addr);          /* module whose text/data contains addr */
uintptr_t    loader_symbol(const char *module_name, const char *sym);   /* 0 if absent (Thumb bit kept) */

/* bionic dl* semantics on top of the game modules + our dynlib table. */
void *dlopen_soloader(const char *filename, int flags);
void *dlsym_soloader(void *handle, const char *symbol);
int   dlclose_soloader(void *handle);
char *dlerror_soloader(void);
/* ARM EHABI: find the .ARM.exidx covering pc in any game module. */
void *dl_unwind_find_exidx_soloader(uintptr_t pc, int *pcount);

/* dynlib.cpp (C++ because of the softfp wrappers) */
uintptr_t dynlib_lookup(const char *symbol);   /* 0 if not in the table */
size_t    dynlib_count(void);

#ifdef __cplusplus
}
#endif
#endif
