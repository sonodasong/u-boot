/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Bring the U-Boot image to its link address in SDRAM, from wherever the CPU
 * started it: NOR flash at 0, the steppingstone at 0 (NAND boot: the boot ROM
 * copied only the first 4 KB of NAND there, so read the image from NAND), or
 * another address in SDRAM. Nothing to do when it already runs at its link
 * address (JTAG load).
 *
 * The board's lowlevel_init branches here once SDRAM works; no stack. Until
 * the copy is done this runs where the image was started: pc-relative code
 * in .vectors, within the first 4 KB. It returns into the copy: lr and ip
 * (the return address of cpu_init_crit, see start.S) move to the link
 * address.
 *
 * NAND: large pages, read without ECC and without skipping bad blocks, like
 * the boot ROM. The blocks holding U-Boot must be good.
 */

#include <config.h>
#include <linux/linkage.h>
#include <asm/arch/cpu.h>

#define IMAGE_SIZE	CONFIG_SYS_MONITOR_LEN

#define NFCONF		0x4e000000
#define NFCONT		0x04
#define NFCMD		0x08
#define NFADDR		0x0c
#define NFDATA		0x10
#define NFSTAT		0x20

/* TACLS 1, TWRPH0 3, TWRPH1 1: 10/40/20 ns at HCLK 100 MHz */
#define NF_TIMING	((1 << 12) | (3 << 8) | (1 << 4))
#define NF_MODE		0x01		/* NFCONT: controller on */
#define NF_NCE		0x02		/* NFCONT: chip deselected */
#define NF_RNB_EDGE	0x04		/* NFSTAT: busy to ready seen */

#define NAND_PAGE	2048
#define NAND_READ0	0x00
#define NAND_READSTART	0x30

	.section .vectors, "ax"

ENTRY(s3c24xx_load_image)
	adr	r0, s3c24xx_load_image	/* where the image runs ... */
	ldr	r1, =s3c24xx_load_image	/* ... and where it is linked */
	subs	r2, r1, r0
	moveq	pc, lr
	ldr	r1, =_start		/* r1: destination */
	sub	r0, r1, r2		/* r0: start of the running image */
	add	r3, r1, #IMAGE_SIZE	/* r3: end of the destination */

	cmp	r0, #0			/* in the steppingstone? */
	bne	copy
	ldr	r4, =S3C24XX_BWSCON
	ldr	r4, [r4]
	tst	r4, #S3C24XX_BWSCON_OM
	beq	nand

copy:
	ldmia	r0!, {r4-r11}
	stmia	r1!, {r4-r11}
	cmp	r1, r3
	blo	copy
	b	done

nand:
	ldr	r0, =NFCONF
	ldr	r4, =NF_TIMING
	str	r4, [r0]
	mov	r4, #NF_MODE
	str	r4, [r0, #NFCONT]
	mov	r5, #0			/* r5: page */
page:
	mov	r4, #NF_RNB_EDGE
	strb	r4, [r0, #NFSTAT]
	mov	r4, #NAND_READ0
	strb	r4, [r0, #NFCMD]
	mov	r4, #0
	strb	r4, [r0, #NFADDR]	/* column 0 */
	strb	r4, [r0, #NFADDR]
	strb	r5, [r0, #NFADDR]	/* row: the page */
	mov	r4, r5, lsr #8
	strb	r4, [r0, #NFADDR]
	mov	r4, r5, lsr #16
	strb	r4, [r0, #NFADDR]
	mov	r4, #NAND_READSTART
	strb	r4, [r0, #NFCMD]
1:	ldrb	r4, [r0, #NFSTAT]	/* busy for tR, then ready */
	tst	r4, #NF_RNB_EDGE
	beq	1b
	add	r6, r1, #NAND_PAGE
2:	ldr	r4, [r0, #NFDATA]
	str	r4, [r1], #4
	cmp	r1, r6
	blo	2b
	add	r5, r5, #1
	cmp	r1, r3
	blo	page
	mov	r4, #NF_MODE | NF_NCE
	str	r4, [r0, #NFCONT]

done:
	add	lr, lr, r2
	add	ip, ip, r2
	mov	pc, lr
ENDPROC(s3c24xx_load_image)

	.ltorg
