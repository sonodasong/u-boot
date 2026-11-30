// SPDX-License-Identifier: GPL-2.0+
/*
 * S3C44B0X cache: 8 KB, unified (instructions and data), 4-way, 16-byte
 * lines, write-through without write allocate, controlled by SYSCFG (the
 * ARM7TDMI has no CP15). The I- and D-cache functions all act on it.
 *
 * Only SDRAM is cached: the non-cacheable area 0 covers everything below it,
 * flash and the devices on banks 1-5 (the SFRs are never cached). Write-
 * through keeps memory up to date: nothing to flush. The tags and the LRU
 * bits survive a reset and can only be written with the cache off; clearing
 * the LRU bits of every set invalidates the whole cache.
 */

#include <config.h>
#include <cpu_func.h>
#include <asm/io.h>
#include <linux/bitops.h>

#define SYSCFG		0x01c00000
#define NCACHBE0	0x01c00004
#define NCACHBE1	0x01c00008
#define LRU		0x10004000	/* a word for each set, 16 bytes apart */

#define SYSCFG_CM	GENMASK(2, 1)	/* cache mode: 11 is 8 KB of cache */
#define CACHE_SETS	128

/* Non-cacheable area: from 0 to below SDRAM, in 4 KB units (end + 1, start) */
#define NCACHBE_BELOW_SDRAM	((CFG_SYS_SDRAM_BASE >> 12) << 16)

/* The cache must be off */
static void cache_clear_lru(void)
{
	int set;

	for (set = 0; set < CACHE_SETS; set++)
		writel(0, LRU + set * 16);
}

int icache_status(void)
{
	return (readl(SYSCFG) & SYSCFG_CM) == SYSCFG_CM;
}

/* Write buffer and stall options off (SYSCFG 0x06) */
void icache_enable(void)
{
	if (icache_status())
		return;

	cache_clear_lru();
	writel(NCACHBE_BELOW_SDRAM, NCACHBE0);
	writel(0, NCACHBE1);
	writel(SYSCFG_CM, SYSCFG);
}

void icache_disable(void)
{
	clrbits_le32(SYSCFG, SYSCFG_CM);
}

void invalidate_icache_all(void)
{
	invalidate_dcache_all();
}

int dcache_status(void)
{
	return icache_status();
}

void dcache_enable(void)
{
	icache_enable();
}

void dcache_disable(void)
{
	icache_disable();
}

/*
 * Memory written while the cache is off stays right: every line is
 * invalidated before the cache is back on
 */
void invalidate_dcache_all(void)
{
	u32 syscfg = readl(SYSCFG);

	writel(syscfg & ~SYSCFG_CM, SYSCFG);
	cache_clear_lru();
	writel(syscfg, SYSCFG);
}

void invalidate_dcache_range(unsigned long start, unsigned long stop)
{
	invalidate_dcache_all();
}

void enable_caches(void)
{
	icache_enable();
}
