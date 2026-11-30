// SPDX-License-Identifier: GPL-2.0+
/*
 * TXMCU TX-3C: S3C44B0X, 8 MB SDRAM, 2 MB NOR (SST39VF1601), 16 MB NAND,
 * RTL8019AS
 */

#include <fdtdec.h>
#include <init.h>
#include <asm/io.h>
#include <linux/bitops.h>

#define BANKCON3	0x01c80010
#define PCONE		0x01d20028

/*
 * RTL8019AS on bank 3. The chip's IOCHRDY is not connected: the access time
 * alone has to cover it. Measured: Tacc 3 clocks fails, 4 and up work; this
 * is Tacs, Tcos, Toch, Tcah 2 and Tacc 8 clocks
 */
#define BANKCON3_RTL8019	0x55ac

int board_early_init_f(void)
{
	/* UART0 pins: PE1 TxD0, PE2 RxD0 (function 2) */
	clrsetbits_le32(PCONE, GENMASK(5, 2), (2 << 2) | (2 << 4));
	writel(BANKCON3_RTL8019, BANKCON3);

	return 0;
}

int board_init(void)
{
	return 0;
}

int dram_init(void)
{
	return fdtdec_setup_mem_size_base();
}

int dram_init_banksize(void)
{
	return fdtdec_setup_memory_banksize();
}
