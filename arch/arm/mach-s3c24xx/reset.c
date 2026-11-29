// SPDX-License-Identifier: GPL-2.0+
/*
 * Reset through the watchdog
 */

#include <cpu_func.h>
#include <asm/io.h>
#include <linux/bitops.h>

#define WTCON		0x53000000
#define WTDAT		0x53000004
#define WTCNT		0x53000008

#define WTCON_RESET_EN	BIT(0)
#define WTCON_EN	BIT(5)

void reset_cpu(void)
{
	/* Prescaler 0, PCLK / 16: times out after one count */
	writel(0, WTCON);
	writel(1, WTDAT);
	writel(1, WTCNT);
	writel(WTCON_EN | WTCON_RESET_EN, WTCON);

	while (1)
		;
}
