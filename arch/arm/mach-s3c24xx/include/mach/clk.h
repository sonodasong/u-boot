/* SPDX-License-Identifier: GPL-2.0+ */

#ifndef __ASM_ARCH_CLK_H
#define __ASM_ARCH_CLK_H

unsigned long get_fclk(void);
unsigned long get_hclk(void);
unsigned long get_pclk(void);
unsigned long get_uart_clk(int dev_index);

#endif
