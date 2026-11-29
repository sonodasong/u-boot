// SPDX-License-Identifier: GPL-2.0+
/*
 * Samsung S3C24xx PWM timer 4 (no output pin) as the U-Boot timer
 *
 * The 16-bit counter counts down from 0xffff and reloads; get_count() adds the
 * ticks since its last call, so it must be called at least once per wrap
 * (65 ms at 1 MHz). Delays and timeouts poll it far more often.
 */

#include <dm.h>
#include <timer.h>
#include <asm/io.h>
#include <asm/arch/clk.h>
#include <linux/bitops.h>
#include <linux/kernel.h>

#define TCFG0			0x00
#define TCFG1			0x04
#define TCON			0x08
#define TCNTB4			0x3c
#define TCNTO4			0x40

#define TCFG0_PRESCALER1	GENMASK(15, 8)	/* timers 2, 3 and 4 */
#define TCFG1_MUX4		GENMASK(19, 16)	/* 0: 1/2 */
#define TCON_T4_START		BIT(20)
#define TCON_T4_UPDATE		BIT(21)
#define TCON_T4_RELOAD		BIT(22)
#define TCON_T4			(TCON_T4_START | TCON_T4_UPDATE | TCON_T4_RELOAD)

#define TIMER_RATE		1000000

struct samsung_pwm_timer_priv {
	void __iomem *base;
	u64 count;
	u16 last;
};

static u64 samsung_pwm_timer_get_count(struct udevice *dev)
{
	struct samsung_pwm_timer_priv *priv = dev_get_priv(dev);
	u16 now = readl(priv->base + TCNTO4);

	priv->count += (u16)(priv->last - now);
	priv->last = now;

	return priv->count;
}

static int samsung_pwm_timer_probe(struct udevice *dev)
{
	struct timer_dev_priv *uc_priv = dev_get_uclass_priv(dev);
	struct samsung_pwm_timer_priv *priv = dev_get_priv(dev);
	unsigned long in = get_pclk() / 2;	/* MUX4 1/2 */
	unsigned long div = clamp(in / TIMER_RATE, 1UL, 256UL);

	priv->base = dev_read_addr_ptr(dev);
	if (!priv->base)
		return -EINVAL;

	clrsetbits_le32(priv->base + TCFG0, TCFG0_PRESCALER1, (div - 1) << 8);
	clrbits_le32(priv->base + TCFG1, TCFG1_MUX4);
	writel(0xffff, priv->base + TCNTB4);
	clrsetbits_le32(priv->base + TCON, TCON_T4, TCON_T4_UPDATE);
	clrsetbits_le32(priv->base + TCON, TCON_T4,
			TCON_T4_RELOAD | TCON_T4_START);

	uc_priv->clock_rate = in / div;
	priv->last = readl(priv->base + TCNTO4);

	return 0;
}

static const struct timer_ops samsung_pwm_timer_ops = {
	.get_count = samsung_pwm_timer_get_count,
};

static const struct udevice_id samsung_pwm_timer_ids[] = {
	{ .compatible = "samsung,s3c2410-pwm" },
	{ }
};

U_BOOT_DRIVER(samsung_pwm_timer) = {
	.name		= "samsung_pwm_timer",
	.id		= UCLASS_TIMER,
	.of_match	= samsung_pwm_timer_ids,
	.priv_auto	= sizeof(struct samsung_pwm_timer_priv),
	.probe		= samsung_pwm_timer_probe,
	.ops		= &samsung_pwm_timer_ops,
};
