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

void so_patch(void) {
	kuser_patch();

	/* TODO(mono/unity): per-module code patches go here (hook_addr(so_symbol(...), our_fn)).
	 * e.g. neutralise Unity's Java-only paths, Mono's signal setup, JIT cache flushes. */
}
