/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Startup code for the ARM7TDMI core (from arm720t)
 *
 * The core has no CP15: no MMU and no cache control here; a SoC with a cache
 * enables it from C (enable_caches).
 */

#include <asm-offsets.h>
#include <config.h>

	.globl	reset

reset:
	/* SVC mode, IRQ and FIQ disabled */
	mrs	r0, cpsr
	bic	r0, r0, #0x1f
	orr	r0, r0, #0xd3
	msr	cpsr, r0

#if !CONFIG_IS_ENABLED(SKIP_LOWLEVEL_INIT) && \
		!CONFIG_IS_ENABLED(SKIP_LOWLEVEL_INIT_ONLY)
	bl	cpu_init_crit
#endif

	bl	_main

	.globl	c_runtime_cpu_setup
c_runtime_cpu_setup:
	mov	pc, lr

#if !CONFIG_IS_ENABLED(SKIP_LOWLEVEL_INIT) && \
		!CONFIG_IS_ENABLED(SKIP_LOWLEVEL_INIT_ONLY)
/*
 * The board's lowlevel_init sets up the clocks and the memory controller.
 * There is no stack yet: ip holds the return address.
 */
cpu_init_crit:
	mov	ip, lr
	bl	lowlevel_init
	mov	lr, ip
	mov	pc, lr
#endif
