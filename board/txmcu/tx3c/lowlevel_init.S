/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * TX-3C low-level init: watchdog, interrupts, clock, memory controller, then
 * the rest of the image (s3c44b0x_load_image)
 *
 * Called by cpu_init_crit before relocation, without a stack (ip holds the
 * return address of the caller). Runs from NOR, or from SDRAM (JTAG load,
 * go): SDRAM then already works and keeps its setup (the manual: MRSR must
 * not be written while the code runs from SDRAM).
 */

#include <config.h>
#include <linux/linkage.h>

#define WTCON		0x01d30000
#define INTMSK		0x01e0000c
#define PLLCON		0x01d80000
#define CLKCON		0x01d80004
#define LOCKTIME	0x01d8000c
#define BWSCON		0x01c80000

/* The cache is off after reset: its 8 KB are SRAM */
#define SRAM_END	0x10002000

#define INTMSK_ALL	0x07ffffff	/* every source and the global mask */
/* Fin 10 MHz: MCLK 60 MHz = (64 + 8) * 10 / ((4 + 2) * 2^1) */
#define PLL_60MHZ	((0x40 << 12) | (0x04 << 4) | 0x01)
#define LOCK_COUNT	4000		/* 400 us of Fin */
#define CLKCON_ALL	0x7ff8		/* clock to every unit */

ENTRY(lowlevel_init)
	ldr	r0, =WTCON		/* watchdog off (on after reset) */
	mov	r1, #0
	str	r1, [r0]
	ldr	r0, =INTMSK
	ldr	r1, =INTMSK_ALL
	str	r1, [r0]

	/* The CPU stalls for the lock time; SDRAM keeps its data */
	ldr	r0, =LOCKTIME
	ldr	r1, =LOCK_COUNT
	str	r1, [r0]
	ldr	r0, =PLLCON
	ldr	r1, =PLL_60MHZ
	str	r1, [r0]
	ldr	r0, =CLKCON
	ldr	r1, =CLKCON_ALL
	str	r1, [r0]

	cmp	pc, #CFG_SYS_SDRAM_BASE
	bhs	s3c44b0x_load_image

	/*
	 * Memory controller: the 13 registers in one STMIA (the manual). It
	 * takes every register but sp: lr and ip wait on a stack in the SRAM
	 */
	ldr	sp, =SRAM_END
	stmfd	sp!, {ip, lr}
	adr	lr, smrdata
	ldmia	lr, {r0-r12}
	ldr	lr, =BWSCON
	stmia	lr, {r0-r12}
	ldmfd	sp!, {ip, lr}

	b	s3c44b0x_load_image
ENDPROC(lowlevel_init)

	.ltorg

/* As in the RTOS start-up code (crt0.s); the board code sets bank 3 */
smrdata:
	.word	0x11001102	/* BWSCON: banks 2, 3, 6, 7 16 bit, 1, 4, 5 8 bit */
	.word	0x00000600	/* BANKCON0 NOR: Tacc 10 clk */
	.word	0x00007ffc	/* BANKCON1 */
	.word	0x00007ffc	/* BANKCON2 */
	.word	0x00007ffc	/* BANKCON3 RTL8019AS */
	.word	0x000054a8	/* BANKCON4 */
	.word	0x00007ffc	/* BANKCON5 */
	.word	0x00018000	/* BANKCON6 SDRAM: Trcd 2 clk, 8-bit column */
	.word	0x00018000	/* BANKCON7 */
	.word	0x00820591	/* REFRESH: Trp 2, Trc 4, Tchr 3 clk, 10.4 us */
	.word	0x00000016	/* BANKSIZE: SCLK on access only, 8 MB/8 MB */
	.word	0x00000020	/* MRSRB6: CL 2 clk */
	.word	0x00000020	/* MRSRB7 */
