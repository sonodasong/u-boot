// SPDX-License-Identifier: GPL-2.0+

#include <init.h>
#include <stdio.h>
#include <asm/arch/clk.h>

int print_cpuinfo(void)
{
	printf("CPU:   S3C44B0X @ %lu MHz\n", get_mclk() / 1000000);

	return 0;
}
