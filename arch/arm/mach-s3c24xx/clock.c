// SPDX-License-Identifier: GPL-2.0+
/*
 * S3C2440 clocks, read back from the clock controller (set up by the board's
 * lowlevel_init); the input clock is CONFIG_SYS_CLK_FREQ
 */

#include <div64.h>
#include <asm/io.h>
#include <asm/arch/clk.h>
#include <linux/bitops.h>

#define MPLLCON			0x4c000004
#define CLKDIVN			0x4c000014
#define CAMDIVN			0x4c000018

#define CLKDIVN_PDIVN		BIT(0)
#define CAMDIVN_HCLK3_HALF	BIT(8)
#define CAMDIVN_HCLK4_HALF	BIT(9)

/* FCLK = Mpll = 2 * m * Fin / (p * 2^s), m = MDIV + 8, p = PDIV + 2, s = SDIV */
unsigned long get_fclk(void)
{
	u32 con = readl(MPLLCON);
	u64 m = ((con >> 12) & 0xff) + 8;
	u32 p = ((con >> 4) & 0x3f) + 2;
	u32 s = con & 0x3;

	return lldiv(2 * m * CONFIG_SYS_CLK_FREQ, p << s);
}

/* HCLK = FCLK / 1, 2, 4 or 3 (HDIVN); CAMDIVN doubles the 4 and 3 */
unsigned long get_hclk(void)
{
	u32 hdivn = (readl(CLKDIVN) >> 1) & 0x3;
	u32 camdivn = readl(CAMDIVN);
	unsigned long div;

	switch (hdivn) {
	case 0:
		div = 1;
		break;
	case 1:
		div = 2;
		break;
	case 2:
		div = camdivn & CAMDIVN_HCLK4_HALF ? 8 : 4;
		break;
	default:
		div = camdivn & CAMDIVN_HCLK3_HALF ? 6 : 3;
		break;
	}

	return get_fclk() / div;
}

/* PCLK = HCLK / 1 or 2 (PDIVN) */
unsigned long get_pclk(void)
{
	return readl(CLKDIVN) & CLKDIVN_PDIVN ? get_hclk() / 2 : get_hclk();
}

/* serial_s5p: the UARTs run on PCLK (UCON clock select 0) */
unsigned long get_uart_clk(int dev_index)
{
	return get_pclk();
}
