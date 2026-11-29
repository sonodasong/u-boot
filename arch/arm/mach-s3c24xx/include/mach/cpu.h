/* SPDX-License-Identifier: GPL-2.0+ */

#ifndef __ASM_ARCH_CPU_H
#define __ASM_ARCH_CPU_H

#define S3C24XX_BWSCON		0x48000000
#define S3C24XX_BWSCON_OM	(3 << 1)	/* boot: 0 NAND, else NOR */

#ifndef __ASSEMBLY__
#include <asm/io.h>

/*
 * At 0: NOR when booting from NOR, the 4 KB steppingstone SRAM when booting
 * from NAND (NOR is not mapped then)
 */
static inline bool s3c24xx_nor_boot(void)
{
	return readl(S3C24XX_BWSCON) & S3C24XX_BWSCON_OM;
}
#endif

#endif
