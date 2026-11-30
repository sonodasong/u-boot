/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * JZ2440 low-level init: watchdog, interrupts, clocks, memory controller,
 * then the rest of the image (s3c24xx_load_image)
 *
 * Called by cpu_init_crit before relocation, without a stack (ip holds the
 * return address of the caller). Runs from NOR, from the steppingstone (NAND
 * boot) or from SDRAM (JTAG load: writing the memory settings again keeps
 * SDRAM working). In .vectors to stay within the first 4 KB, which is all
 * the steppingstone holds.
 */

#include <linux/linkage.h>

#define WTCON		0x53000000
#define INTMSK		0x4a000008
#define INTSUBMSK	0x4a00001c
#define MPLLCON		0x4c000004
#define UPLLCON		0x4c000008
#define CLKDIVN		0x4c000014
#define BWSCON		0x48000000

/* Fin 12 MHz: FCLK 400 MHz = 2 * (92 + 8) * 12 / ((1 + 2) * 2^1) */
#define MPLL_400MHZ	((0x5c << 12) | (0x01 << 4) | 0x01)
/* UCLK for USB: 48 MHz = (56 + 8) * 12 / ((2 + 2) * 2^2) */
#define UPLL_48MHZ	((0x38 << 12) | (0x02 << 4) | 0x02)
/* HCLK = FCLK / 4 = 100 MHz, PCLK = HCLK / 2 = 50 MHz */
#define CLKDIVN_148	0x05
/* CP15 control iA | nF: asynchronous bus mode, needed when HCLK != FCLK */
#define CR_ASYNC	0xc0000000

	.section .vectors, "ax"

ENTRY(lowlevel_init)
	ldr	r0, =WTCON		/* watchdog off (on after reset) */
	mov	r1, #0
	str	r1, [r0]
	ldr	r0, =INTMSK		/* mask all interrupts and sub-interrupts */
	mvn	r1, #0
	str	r1, [r0]
	ldr	r0, =INTSUBMSK
	ldr	r1, =0x7fff
	str	r1, [r0]

	/*
	 * Clocks. The CPU stalls for the PLL lock time (about 5.5 ms); SDRAM
	 * keeps its data, so this runs from SDRAM too. A refresh count set for
	 * a slower HCLK (openocd reset-init: 12 MHz) refreshes more often until
	 * the memory settings below. The UPLL goes first, about 7 NOPs before
	 * the MPLL (S3C2440A manual, MPLLCON & UPLLCON); Linux expects it set
	 */
	ldr	r0, =CLKDIVN
	mov	r1, #CLKDIVN_148
	str	r1, [r0]
	mrc	p15, 0, r0, c1, c0, 0
	orr	r0, r0, #CR_ASYNC
	mcr	p15, 0, r0, c1, c0, 0
	ldr	r0, =UPLLCON
	ldr	r1, =UPLL_48MHZ
	str	r1, [r0]
	.rept	7
	nop
	.endr
	ldr	r0, =MPLLCON
	ldr	r1, =MPLL_400MHZ
	str	r1, [r0]

	/* Memory controller: the 13 registers from BWSCON */
	adr	r0, smrdata
	ldr	r1, =BWSCON
	add	r2, r0, #13 * 4
1:	ldr	r3, [r0], #4
	str	r3, [r1], #4
	cmp	r0, r2
	bne	1b

	b	s3c24xx_load_image
ENDPROC(lowlevel_init)

	.ltorg

smrdata:
	.word	0x22011110	/* BWSCON: banks 1-4 16 bit, 5 8 bit, 6/7 32 bit */
	.word	0x00000700	/* BANKCON0 NOR: Tacc 14 clk */
	.word	0x00000700	/* BANKCON1 */
	.word	0x00000700	/* BANKCON2 */
	.word	0x00000700	/* BANKCON3 */
	.word	0x00000700	/* BANKCON4 DM9000: Tacc 14 clk */
	.word	0x00000700	/* BANKCON5 */
	.word	0x00018005	/* BANKCON6 SDRAM: Trcd 3 clk, 9-bit column */
	.word	0x00018005	/* BANKCON7 */
	.word	0x008c04f4	/* REFRESH: Trp 2 clk, Tsrc 7 clk, 7.8 us at 100 MHz */
	.word	0x000000b1	/* BANKSIZE: burst, power down, 64 MB */
	.word	0x00000030	/* MRSRB6: CL 3 clk */
	.word	0x00000030	/* MRSRB7 */
