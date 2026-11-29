// SPDX-License-Identifier: GPL-2.0+
/*
 * Caches on after relocation. Keep the data cache write-through
 * (CONFIG_SYS_ARM_CACHE_WRITETHROUGH): ARM920T has no data cache clean in
 * U-Boot, and cleanup_before_linux only invalidates it.
 */

#include <cpu_func.h>

void enable_caches(void)
{
	icache_enable();
	dcache_enable();
}

void invalidate_icache_all(void)
{
	asm volatile("mcr p15, 0, %0, c7, c5, 0" : : "r" (0) : "memory");
}
