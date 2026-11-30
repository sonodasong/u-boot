/* SPDX-License-Identifier: GPL-2.0+ */

#ifndef __ASM_ARCH_CLK_H
#define __ASM_ARCH_CLK_H

unsigned long get_mclk(void);
unsigned long get_uart_clk(int dev_index);

/* The peripherals run on MCLK too (drivers shared with S3C24xx ask for PCLK) */
static inline unsigned long get_pclk(void)
{
	return get_mclk();
}

#endif
