// SPDX-License-Identifier: GPL-2.0+
/*
 * S3C44B0X clock: one clock, MCLK, for the core and the peripherals, read
 * back from PLLCON (set up by the board's lowlevel_init); the input clock is
 * CONFIG_SYS_CLK_FREQ
 */

#include <div64.h>
#include <asm/io.h>
#include <asm/arch/clk.h>

#define PLLCON		0x01d80000

/* MCLK = Fpllo = m * Fin / (p * 2^s), m = MDIV + 8, p = PDIV + 2, s = SDIV */
unsigned long get_mclk(void)
{
	u32 con = readl(PLLCON);
	u64 m = ((con >> 12) & 0xff) + 8;
	u32 p = ((con >> 4) & 0x3f) + 2;
	u32 s = con & 0x3;

	return lldiv(m * CONFIG_SYS_CLK_FREQ, p << s);
}

/* serial_s5p */
unsigned long get_uart_clk(int dev_index)
{
	return get_mclk();
}
