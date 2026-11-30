// SPDX-License-Identifier: GPL-2.0+
/*
 * ARM7TDMI: no MMU and no CP15. A cache, if any, is the SoC's: it provides
 * the cache functions.
 */

#include <cpu_func.h>
#include <irq_func.h>
#include <asm/cache.h>

/* No MMU: no page table to reserve */
int arm_reserve_mmu(void)
{
	return 0;
}

int cleanup_before_linux(void)
{
	disable_interrupts();
	icache_disable();
	dcache_disable();

	return 0;
}
