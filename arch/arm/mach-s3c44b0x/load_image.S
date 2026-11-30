/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Bring the U-Boot image to its link address in SDRAM, from wherever the CPU
 * started it: NOR flash at 0, or another address in SDRAM (go) below the
 * link address by at least the image size. Nothing to do when it already
 * runs at its link address (JTAG load).
 *
 * The board's lowlevel_init branches here once SDRAM works; no stack. Until
 * the copy is done this runs where the image was started (pc-relative). It
 * returns into the copy: lr and ip (the return address of cpu_init_crit,
 * see start.S) move to the link address.
 */

#include <config.h>
#include <linux/linkage.h>

#define IMAGE_SIZE	CONFIG_SYS_MONITOR_LEN

ENTRY(s3c44b0x_load_image)
	adr	r0, s3c44b0x_load_image	/* where the image runs ... */
	ldr	r1, =s3c44b0x_load_image	/* ... and where it is linked */
	subs	r2, r1, r0
	moveq	pc, lr
	ldr	r1, =_start		/* r1: destination */
	sub	r0, r1, r2		/* r0: start of the running image */
	add	r3, r1, #IMAGE_SIZE	/* r3: end of the destination */
1:	ldmia	r0!, {r4-r11}
	stmia	r1!, {r4-r11}
	cmp	r1, r3
	blo	1b

	add	lr, lr, r2
	add	ip, ip, r2
	mov	pc, lr
ENDPROC(s3c44b0x_load_image)

	.ltorg
