// SPDX-License-Identifier: GPL-2.0+
/*
 * Samsung S3C24xx / S3C44B0X PWM timer as the U-Boot timer: the timer without
 * an output pin, timer 4 on S3C24xx and timer 5 on S3C44B0X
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

#define TCON_START		BIT(0)	/* of the timer's TCON field */
#define TCON_UPDATE		BIT(1)
#define TCON_RELOAD		BIT(2)
#define TCON_ALL		(TCON_START | TCON_UPDATE | TCON_RELOAD)

#define TIMER_RATE		1000000

/* The timer: register offsets and field positions */
struct samsung_pwm_timer_data {
	u8 tcntb;		/* count buffer */
	u8 tcnto;		/* count observation */
	u8 tcon_shift;		/* start, manual update, auto reload */
	u8 prescaler_shift;	/* TCFG0: 8-bit prescaler */
	u8 mux_shift;		/* TCFG1: 4-bit divider, 0 is 1/2 */
};

static const struct samsung_pwm_timer_data s3c2410_timer4 = {
	.tcntb = 0x3c, .tcnto = 0x40, .tcon_shift = 20,
	.prescaler_shift = 8, .mux_shift = 16,
};

static const struct samsung_pwm_timer_data s3c44b0x_timer5 = {
	.tcntb = 0x48, .tcnto = 0x4c, .tcon_shift = 24,
	.prescaler_shift = 16, .mux_shift = 20,
};

struct samsung_pwm_timer_priv {
	void __iomem *base;
	const struct samsung_pwm_timer_data *data;
	u64 count;
	u16 last;
};

static u64 samsung_pwm_timer_get_count(struct udevice *dev)
{
	struct samsung_pwm_timer_priv *priv = dev_get_priv(dev);
	u16 now = readl(priv->base + priv->data->tcnto);

	priv->count += (u16)(priv->last - now);
	priv->last = now;

	return priv->count;
}

static int samsung_pwm_timer_probe(struct udevice *dev)
{
	struct timer_dev_priv *uc_priv = dev_get_uclass_priv(dev);
	struct samsung_pwm_timer_priv *priv = dev_get_priv(dev);
	const struct samsung_pwm_timer_data *data;
	unsigned long in = get_pclk() / 2;	/* divider 1/2 */
	unsigned long div = clamp(in / TIMER_RATE, 1UL, 256UL);

	data = (const struct samsung_pwm_timer_data *)dev_get_driver_data(dev);
	priv->data = data;
	priv->base = dev_read_addr_ptr(dev);
	if (!priv->base)
		return -EINVAL;

	clrsetbits_le32(priv->base + TCFG0, 0xff << data->prescaler_shift,
			(div - 1) << data->prescaler_shift);
	clrbits_le32(priv->base + TCFG1, 0xf << data->mux_shift);
	writel(0xffff, priv->base + data->tcntb);
	clrsetbits_le32(priv->base + TCON, TCON_ALL << data->tcon_shift,
			TCON_UPDATE << data->tcon_shift);
	clrsetbits_le32(priv->base + TCON, TCON_ALL << data->tcon_shift,
			(TCON_RELOAD | TCON_START) << data->tcon_shift);

	uc_priv->clock_rate = in / div;
	priv->last = readl(priv->base + data->tcnto);

	return 0;
}

static const struct timer_ops samsung_pwm_timer_ops = {
	.get_count = samsung_pwm_timer_get_count,
};

static const struct udevice_id samsung_pwm_timer_ids[] = {
	{ .compatible = "samsung,s3c2410-pwm", .data = (ulong)&s3c2410_timer4 },
	{ .compatible = "samsung,s3c44b0x-pwm", .data = (ulong)&s3c44b0x_timer5 },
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
