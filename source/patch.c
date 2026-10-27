/*
 * Copyright (C) 2023 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

/**
 * @file  patch.c
 * @brief Patching some of the .so internal functions or bridging them to native
 *        for better compatibility.
 */

#include <kubridge.h>
#include <so_util/so_util.h>
#include <stdio.h>
#include <string.h>
#include <vitasdk.h>

#include "config.h"
#include "loader.h"
#include "utils/logger.h"
#include "utils/dialog.h"
#include "reimpl/sys.h"
#include "input.h"

#define SCE_KERNEL_MEMBLOCK_TYPE_USER_RX (0x0C20D050)

void __kuser_memory_barrier(void) {
	__sync_synchronize();
}

/* Old NDK toolchains emit calls to the Linux "kuser helpers" page (0xFFFF0FC0 cmpxchg, 0xFFFF0FA0
 * memory barrier). Redirect every such literal in every module to a small RWX block of ours. */
static void kuser_patch(void) {
	SceKernelAllocMemBlockKernelOpt opt;
	memset(&opt, 0, sizeof(SceKernelAllocMemBlockKernelOpt));
	opt.size = sizeof(SceKernelAllocMemBlockKernelOpt);
	opt.attr = 0x1;
	opt.field_C = (SceUInt32)KUSER_BLOCK_ADDR;
	if (kuKernelAllocMemBlock("atomic", SCE_KERNEL_MEMBLOCK_TYPE_USER_RX, 0x1000, &opt) < 0)
		fatal_error("Error could not allocate atomic block.");
	kuKernelMemProtect((void *)KUSER_BLOCK_ADDR, (SceSize)0x1000, KU_KERNEL_PROT_EXEC | KU_KERNEL_PROT_READ | KU_KERNEL_PROT_WRITE);

	hook_addr(KUSER_BLOCK_ADDR + 0xFA0, (uintptr_t)__kuser_memory_barrier);
	hook_addr(KUSER_BLOCK_ADDR + 0xFC0, (uintptr_t)__atomic_cmpxchg);

	for (int i = 0; i < N_GAME_MODULES; i++) {
		game_module *g = &g_modules[i];
		if (!g->loaded) continue;
		int n_cmpxchg = 0, n_barrier = 0;
		for (uint32_t addr = g->mod.text_base; addr < g->mod.text_base + g->mod.text_size; addr += 4) {
			uint32_t *a = (uint32_t *)addr;
			uint32_t patched_addr;
			if (*a == 0xFFFF0FC0) {
				patched_addr = KUSER_BLOCK_ADDR + 0xFC0;
				kuKernelCpuUnrestrictedMemcpy((void *)addr, &patched_addr, sizeof(uint32_t));
				n_cmpxchg++;
			} else if (*a == 0xFFFF0FA0) {
				patched_addr = KUSER_BLOCK_ADDR + 0xFA0;
				kuKernelCpuUnrestrictedMemcpy((void *)addr, &patched_addr, sizeof(uint32_t));
				n_barrier++;
			}
		}
		l_info("kuser patch %-20s cmpxchg=%d barrier=%d", g->file, n_cmpxchg, n_barrier);
	}
}

void mono_glue_install_hooks(void);   /* mono_glue.c */

/* dq5core NativeCall.GameUpdate(int pad_press, int pad_toggle): C# calls it once per frame with the on-screen
 * TouchPad state; OR the Vita pad into it (re/REPORT_RUNTIME.md E). The original is run through SO_CONTINUE
 * (called from the main game thread only). */
static so_hook g_gameupdate_hook[2];
static void gameupdate_hook0(int press, int toggle) {
	dqv_gameupdate_calls++;
	dqv_input_poll();
	SO_CONTINUE(int, g_gameupdate_hook[0], press | (int)dqv_pad_press, toggle | (int)dqv_pad_toggle);
}
static void gameupdate_hook1(int press, int toggle) {
	dqv_gameupdate_calls++;
	dqv_input_poll();
	SO_CONTINUE(int, g_gameupdate_hook[1], press | (int)dqv_pad_press, toggle | (int)dqv_pad_toggle);
}

static void input_patch(void) {
	static const char *const mods[2] = { "dq5core", "dq5core_n" };
	void (*const hooks[2])(int, int) = { gameupdate_hook0, gameupdate_hook1 };
	for (int i = 0; i < 2; i++) {
		uintptr_t a = loader_symbol(mods[i], "GameUpdate");
		if (!a) { l_warn("patch: %s has no GameUpdate export", mods[i]); continue; }
		g_gameupdate_hook[i] = hook_addr(a, (uintptr_t)hooks[i]);
		l_info("hooked %s GameUpdate @ %p", mods[i], (void *)a);
	}
}

void so_patch(void) {
	kuser_patch();
	mono_glue_install_hooks();
	input_patch();

	/* TODO(mono/unity): per-module code patches go here (hook_addr(so_symbol(...), our_fn)).
	 * e.g. neutralise Unity's Java-only paths, Mono's signal setup, JIT cache flushes. */
}
