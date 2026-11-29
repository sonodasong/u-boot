// SPDX-License-Identifier: GPL-2.0+
/*
 * ARM920T caches: 16 KB instruction and data caches, 32 byte lines, the data
 * cache in 8 segments of 64 lines. As on ARM926EJ-S but without the "test
 * and clean" operation: the whole data cache is cleaned by index.
 */
#include <cpu_func.h>
#include <asm/cache.h>
#include <linux/types.h>

#define DCACHE_SEGMENTS		8
#define DCACHE_INDEXES		64

void invalidate_dcache_all(void)
{
	if (CONFIG_IS_ENABLED(SYS_DCACHE_OFF))
		return;

	asm volatile("mcr p15, 0, %0, c7, c6, 0\n" : : "r"(0) : "memory");
}

/* Clean and invalidate each line by index (bits 31:26) and segment (7:5) */
void flush_dcache_all(void)
{
	u32 seg, idx;

	if (CONFIG_IS_ENABLED(SYS_DCACHE_OFF))
		return;

	for (seg = 0; seg < DCACHE_SEGMENTS; seg++)
		for (idx = 0; idx < DCACHE_INDEXES; idx++)
			asm volatile("mcr p15, 0, %0, c7, c14, 2\n"
				     : : "r"(idx << 26 | seg << 5));

	asm volatile("mcr p15, 0, %0, c7, c10, 4\n" : : "r"(0) : "memory");
}

void invalidate_dcache_range(unsigned long start, unsigned long stop)
{
	if (CONFIG_IS_ENABLED(SYS_DCACHE_OFF) ||
	    !check_cache_range(start, stop))
		return;

	while (start < stop) {
		asm volatile("mcr p15, 0, %0, c7, c6, 1\n" : : "r"(start));
		start += CONFIG_SYS_CACHELINE_SIZE;
	}
}

void flush_dcache_range(unsigned long start, unsigned long stop)
{
	if (CONFIG_IS_ENABLED(SYS_DCACHE_OFF) ||
	    !check_cache_range(start, stop))
		return;

	while (start < stop) {
		asm volatile("mcr p15, 0, %0, c7, c14, 1\n" : : "r"(start));
		start += CONFIG_SYS_CACHELINE_SIZE;
	}

	asm volatile("mcr p15, 0, %0, c7, c10, 4\n" : : "r"(0) : "memory");
}

void invalidate_icache_all(void)
{
	if (CONFIG_IS_ENABLED(SYS_ICACHE_OFF))
		return;

	asm volatile("mcr p15, 0, %0, c7, c5, 0\n" : : "r"(0) : "memory");
}

void enable_caches(void)
{
	if (!CONFIG_IS_ENABLED(SYS_ICACHE_OFF))
		icache_enable();
	if (!CONFIG_IS_ENABLED(SYS_DCACHE_OFF))
		dcache_enable();
}
