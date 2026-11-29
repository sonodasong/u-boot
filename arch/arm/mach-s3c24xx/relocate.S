/* SPDX-License-Identifier: GPL-2.0+ */

#include <asm-offsets.h>
#include <linux/linkage.h>
#include <asm/arch/cpu.h>

/*
 * The CPU takes exceptions at 0 (no VBAR): copy the relocated vectors to the
 * steppingstone when booting from NAND. NOR at 0 keeps the vectors U-Boot
 * started from.
 */
ENTRY(relocate_vectors)
	ldr	r0, =S3C24XX_BWSCON
	ldr	r0, [r0]
	tst	r0, #S3C24XX_BWSCON_OM
	movne	pc, lr
	ldr	r0, [r9, #GD_RELOCADDR]
	mov	r1, #0
	ldmia	r0!, {r2-r8, r10}
	stmia	r1!, {r2-r8, r10}
	ldmia	r0!, {r2-r8, r10}
	stmia	r1!, {r2-r8, r10}
	mov	pc, lr
ENDPROC(relocate_vectors)
