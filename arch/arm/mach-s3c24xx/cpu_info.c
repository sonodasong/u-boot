// SPDX-License-Identifier: GPL-2.0+

#include <init.h>
#include <stdio.h>
#include <asm/io.h>
#include <asm/arch/clk.h>

#define GSTATUS1	0x560000b0	/* chip ID */

int print_cpuinfo(void)
{
	printf("CPU:   S3C2440 (ID %08x) @ %lu MHz, HCLK %lu MHz, PCLK %lu MHz\n",
	       readl(GSTATUS1), get_fclk() / 1000000, get_hclk() / 1000000,
	       get_pclk() / 1000000);

	return 0;
}
