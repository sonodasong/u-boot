// SPDX-License-Identifier: GPL-2.0+
/*
 * 100ask JZ2440: S3C2440A, 64 MB SDRAM, 2 MB NOR, 256 MB NAND, DM9000C
 */

#include <fdtdec.h>
#include <init.h>
#include <flash.h>
#include <asm/global_data.h>
#include <asm/io.h>
#include <asm/arch/cpu.h>
#include <linux/bitops.h>

DECLARE_GLOBAL_DATA_PTR;

#define GPHCON		0x56000070

/* UART0 pins: GPH2 TXD0, GPH3 RXD0 (function 2); pull-ups stay on */
int board_early_init_f(void)
{
	clrsetbits_le32(GPHCON, GENMASK(7, 4), (2 << 4) | (2 << 6));

	return 0;
}

int board_init(void)
{
	/* ATAGs for Linux (6.1 has board files, no device tree, for the S3C2440) */
	gd->bd->bi_arch_number = CONFIG_MACH_TYPE;
	gd->bd->bi_boot_params = CFG_SYS_SDRAM_BASE + 0x100;

	return 0;
}

/* NOR is mapped (at 0) only when booting from it */
int is_flash_available(void)
{
	return s3c24xx_nor_boot();
}

int dram_init(void)
{
	return fdtdec_setup_mem_size_base();
}

int dram_init_banksize(void)
{
	return fdtdec_setup_memory_banksize();
}
