// SPDX-License-Identifier: GPL-2.0+
/*
 * Reset through the watchdog
 */

#include <cpu_func.h>
#include <asm/io.h>
#include <linux/bitops.h>

#define WTCON		0x01d30000
#define WTDAT		0x01d30004
#define WTCNT		0x01d30008

#define WTCON_RESET_EN	BIT(0)
#define WTCON_EN	BIT(5)

void reset_cpu(void)
{
	/* Prescaler 0, MCLK / 16: times out after one count */
	writel(0, WTCON);
	writel(1, WTDAT);
	writel(1, WTCNT);
	writel(WTCON_EN | WTCON_RESET_EN, WTCON);

	while (1)
		;
}
