// SPDX-License-Identifier: GPL-2.0+
/*
 * Realtek RTL8019AS Ethernet (NE2000 compatible), 16-bit data port, polled
 *
 * The chip's 16 KiB buffer is pages of 256 bytes, 0x40-0x7f: a transmit
 * buffer of 6 pages, then the receive ring. BNRY is the next page to read
 * and CURR the next one the chip writes: the ring is empty when they are
 * equal (the chip stops short of BNRY).
 *
 * The registers are bytes, reg-shift apart; the data port takes halfwords.
 * After the CR write that starts a remote DMA the data port is not ready for
 * about 0.5 us, longer while the chip receives a frame: an earlier access
 * reads a wrong word or loses the one written, and the words after it may
 * follow (measured on a TX-3C, whose IOCHRDY is not connected). The byte
 * count in the receive header is the frame and its FCS (also measured).
 *
 * The chip has one page selector and one remote DMA channel; U-Boot polls
 * and does one thing at a time, nothing else touches the chip in between.
 */

#include <dm.h>
#include <log.h>
#include <net.h>
#include <time.h>
#include <asm/io.h>
#include <linux/bitops.h>
#include <linux/delay.h>
#include <linux/errno.h>

/* Page 0 */
#define NE_CR		0x00
#define NE_PSTART	0x01
#define NE_PSTOP	0x02
#define NE_BNRY		0x03
#define NE_TPSR		0x04
#define NE_TBCR0	0x05
#define NE_TBCR1	0x06
#define NE_ISR		0x07
#define NE_RSAR0	0x08
#define NE_RSAR1	0x09
#define NE_RBCR0	0x0a
#define NE_RBCR1	0x0b
#define NE_ID0		0x0a	/* read: 'P' */
#define NE_ID1		0x0b	/* read: 'p' */
#define NE_RCR		0x0c
#define NE_TCR		0x0d
#define NE_DCR		0x0e
#define NE_IMR		0x0f
#define NE_DATA		0x10
#define NE_RESET	0x18	/* a read then a write resets the chip */
/* Page 1 */
#define NE_PAR0		0x01
#define NE_CURR		0x07
#define NE_MAR0		0x08
/* Page 3 */
#define NE_CONFIG0	0x03

#define CR_STOP		BIT(0)
#define CR_START	BIT(1)
#define CR_TXP		BIT(2)
#define CR_RREAD	BIT(3)
#define CR_RWRITE	BIT(4)
#define CR_NODMA	BIT(5)
#define CR_PAGE(n)	((n) << 6)

#define ISR_PRX		BIT(0)
#define ISR_PTX		BIT(1)
#define ISR_RXE		BIT(2)
#define ISR_TXE		BIT(3)
#define ISR_OVW		BIT(4)
#define ISR_RDC		BIT(6)
#define ISR_RST		BIT(7)

#define RCR_AB		BIT(2)	/* broadcast */
#define TCR_LOOP	BIT(1)	/* internal loopback */
#define DCR_16BIT	0x49	/* word transfers, normal, FIFO threshold 8 */
#define RSR_PRX		BIT(0)	/* receive header status: frame good */
#define CONFIG0_BNC	BIT(2)	/* 10BaseT link test failed */

#define TX_PAGE		0x40
#define RX_START	0x46
#define RX_STOP		0x80

#define FRAME_MIN	60	/* without FCS; shorter ones are padded */
#define FRAME_MAX	1514
#define RX_HEADER	4	/* status, next page, byte count */
#define FCS_SIZE	4

#define DMA_SETUP_US	2	/* at least 1 us with a 1 MHz timer */
#define DMA_TIMEOUT_US	10000
#define TX_TIMEOUT_MS	100
#define RESET_TIMEOUT_MS 20
#define LINK_TIMEOUT_MS	3000

struct rtl8019_priv {
	void __iomem *base;
	uint shift;
};

static u8 ne_read(struct rtl8019_priv *priv, uint reg)
{
	return readb(priv->base + (reg << priv->shift));
}

static void ne_write(struct rtl8019_priv *priv, uint reg, u8 val)
{
	writeb(val, priv->base + (reg << priv->shift));
}

static u16 ne_data_read(struct rtl8019_priv *priv)
{
	return readw(priv->base + (NE_DATA << priv->shift));
}

static void ne_data_write(struct rtl8019_priv *priv, u16 val)
{
	writew(val, priv->base + (NE_DATA << priv->shift));
}

/* Remote DMA of count bytes at addr; the data port is ready on return */
static void rtl8019_dma_start(struct rtl8019_priv *priv, u16 addr, u16 count,
			      u8 cmd)
{
	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_START);
	ne_write(priv, NE_ISR, ISR_RDC);
	ne_write(priv, NE_RBCR0, count & 0xff);
	ne_write(priv, NE_RBCR1, count >> 8);
	ne_write(priv, NE_RSAR0, addr & 0xff);
	ne_write(priv, NE_RSAR1, addr >> 8);
	ne_write(priv, NE_CR, CR_PAGE(0) | cmd | CR_START);
	udelay(DMA_SETUP_US);
}

static int rtl8019_dma_end(struct rtl8019_priv *priv)
{
	ulong start = timer_get_us();

	while (!(ne_read(priv, NE_ISR) & ISR_RDC)) {
		if (timer_get_us() - start > DMA_TIMEOUT_US)
			return -ETIMEDOUT;
	}
	ne_write(priv, NE_ISR, ISR_RDC);

	return 0;
}

/* len rounded up to even bytes into buf (halfword aligned) */
static int rtl8019_read(struct rtl8019_priv *priv, u16 addr, void *buf,
			uint len)
{
	u16 *p = buf;
	uint n;

	rtl8019_dma_start(priv, addr, ALIGN(len, 2), CR_RREAD);
	for (n = ALIGN(len, 2) / 2; n > 0; n--)
		*p++ = ne_data_read(priv);

	return rtl8019_dma_end(priv);
}

/* From the receive ring, which wraps at RX_STOP; the part to its end is even */
static int rtl8019_ring_read(struct rtl8019_priv *priv, u16 addr, u8 *buf,
			     uint len)
{
	uint first = (RX_STOP << 8) - addr;
	int ret;

	if (len <= first)
		return rtl8019_read(priv, addr, buf, len);
	ret = rtl8019_read(priv, addr, buf, first);
	if (ret)
		return ret;

	return rtl8019_read(priv, RX_START << 8, buf + first, len - first);
}

/* Any alignment of buf */
static int rtl8019_write(struct rtl8019_priv *priv, u16 addr, const u8 *buf,
			 uint len)
{
	uint n;

	rtl8019_dma_start(priv, addr, ALIGN(len, 2), CR_RWRITE);
	for (n = 0; n + 1 < len; n += 2)
		ne_data_write(priv, buf[n] | buf[n + 1] << 8);
	if (len & 1)
		ne_data_write(priv, buf[n]);

	return rtl8019_dma_end(priv);
}

/* Empty the receive ring after an overflow or a bad header (DP8390) */
static void rtl8019_ring_reset(struct rtl8019_priv *priv)
{
	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_STOP);
	mdelay(2);
	ne_write(priv, NE_RBCR0, 0);
	ne_write(priv, NE_RBCR1, 0);
	ne_write(priv, NE_TCR, TCR_LOOP);
	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_START);
	ne_write(priv, NE_BNRY, RX_START);
	ne_write(priv, NE_CR, CR_PAGE(1) | CR_NODMA | CR_START);
	ne_write(priv, NE_CURR, RX_START);
	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_START);
	ne_write(priv, NE_ISR, ISR_OVW | ISR_PRX | ISR_RXE);
	ne_write(priv, NE_TCR, 0);
}

static bool rtl8019_link(struct rtl8019_priv *priv)
{
	u8 config0;

	ne_write(priv, NE_CR, CR_PAGE(3) | CR_NODMA | CR_START);
	config0 = ne_read(priv, NE_CONFIG0);
	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_START);

	return !(config0 & CONFIG0_BNC);
}

static void rtl8019_set_hwaddr(struct rtl8019_priv *priv, const u8 *addr)
{
	u8 run = ne_read(priv, NE_CR) & (CR_START | CR_STOP);
	int i;

	ne_write(priv, NE_CR, CR_PAGE(1) | CR_NODMA | run);
	for (i = 0; i < ARP_HLEN; i++)
		ne_write(priv, NE_PAR0 + i, addr[i]);
	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | run);
}

static int rtl8019_start(struct udevice *dev)
{
	struct rtl8019_priv *priv = dev_get_priv(dev);
	struct eth_pdata *pdata = dev_get_plat(dev);
	ulong start;
	int i;

	ne_write(priv, NE_RESET, ne_read(priv, NE_RESET));
	start = get_timer(0);
	while (!(ne_read(priv, NE_ISR) & ISR_RST)) {
		if (get_timer(start) > RESET_TIMEOUT_MS) {
			printf("%s: no reset\n", dev->name);
			return -ETIMEDOUT;
		}
	}

	/* Stopped and in loopback while the buffer is set up */
	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_STOP);
	ne_write(priv, NE_DCR, DCR_16BIT);
	ne_write(priv, NE_RBCR0, 0);
	ne_write(priv, NE_RBCR1, 0);
	ne_write(priv, NE_RCR, RCR_AB);
	ne_write(priv, NE_TCR, TCR_LOOP);
	ne_write(priv, NE_TPSR, TX_PAGE);
	ne_write(priv, NE_PSTART, RX_START);
	ne_write(priv, NE_PSTOP, RX_STOP);
	ne_write(priv, NE_BNRY, RX_START);
	ne_write(priv, NE_ISR, 0xff);
	ne_write(priv, NE_IMR, 0);
	rtl8019_set_hwaddr(priv, pdata->enetaddr);
	ne_write(priv, NE_CR, CR_PAGE(1) | CR_NODMA | CR_STOP);
	ne_write(priv, NE_CURR, RX_START);
	for (i = 0; i < 8; i++)
		ne_write(priv, NE_MAR0 + i, 0);
	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_START);
	ne_write(priv, NE_TCR, 0);

	if (ne_read(priv, NE_ID0) != 'P' || ne_read(priv, NE_ID1) != 'p') {
		printf("%s: not an RTL8019\n", dev->name);
		return -ENODEV;
	}

	start = get_timer(0);
	while (!rtl8019_link(priv)) {
		if (get_timer(start) > LINK_TIMEOUT_MS) {
			printf("%s: no link\n", dev->name);
			ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_STOP);
			return -ENOLINK;
		}
	}

	return 0;
}

static void rtl8019_stop(struct udevice *dev)
{
	struct rtl8019_priv *priv = dev_get_priv(dev);

	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_STOP);
	ne_write(priv, NE_IMR, 0);
	ne_write(priv, NE_ISR, 0xff);
}

static int rtl8019_send(struct udevice *dev, void *packet, int length)
{
	struct rtl8019_priv *priv = dev_get_priv(dev);
	static const u8 pad[FRAME_MIN];
	ulong start;
	u8 isr;
	int ret;

	if (length > FRAME_MAX)
		return -EINVAL;

	ret = rtl8019_write(priv, TX_PAGE << 8, packet, length);
	if (!ret && length < FRAME_MIN)
		ret = rtl8019_write(priv, (TX_PAGE << 8) + ALIGN(length, 2),
				    pad, FRAME_MIN - ALIGN(length, 2));
	if (ret)
		return ret;

	ne_write(priv, NE_TPSR, TX_PAGE);
	ne_write(priv, NE_TBCR0, max(length, FRAME_MIN) & 0xff);
	ne_write(priv, NE_TBCR1, max(length, FRAME_MIN) >> 8);
	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_START | CR_TXP);

	start = get_timer(0);
	do {
		isr = ne_read(priv, NE_ISR) & (ISR_PTX | ISR_TXE);
		if (get_timer(start) > TX_TIMEOUT_MS)
			return -ETIMEDOUT;
	} while (!isr);
	ne_write(priv, NE_ISR, isr);

	return isr & ISR_TXE ? -EIO : 0;
}

static int rtl8019_recv(struct udevice *dev, int flags, uchar **packetp)
{
	struct rtl8019_priv *priv = dev_get_priv(dev);
	uchar *data = net_rx_packets[0];
	u16 header[RX_HEADER / 2];
	u8 curr, bnry, status, next;
	uint count, len;
	int ret;

	if (ne_read(priv, NE_ISR) & ISR_OVW) {
		rtl8019_ring_reset(priv);
		return -EAGAIN;
	}

	ne_write(priv, NE_CR, CR_PAGE(1) | CR_NODMA | CR_START);
	curr = ne_read(priv, NE_CURR);
	ne_write(priv, NE_CR, CR_PAGE(0) | CR_NODMA | CR_START);
	bnry = ne_read(priv, NE_BNRY);
	if (bnry == curr)
		return -EAGAIN;

	ret = rtl8019_read(priv, bnry << 8, header, RX_HEADER);
	status = header[0] & 0xff;
	next = header[0] >> 8;
	count = header[1];
	if (ret || next < RX_START || next >= RX_STOP || count < FCS_SIZE ||
	    count > FRAME_MAX + FCS_SIZE) {
		rtl8019_ring_reset(priv);
		return -EAGAIN;
	}

	len = count - FCS_SIZE;
	ret = rtl8019_ring_read(priv, (bnry << 8) + RX_HEADER, data, len);
	ne_write(priv, NE_BNRY, next);
	ne_write(priv, NE_ISR, ISR_PRX | ISR_RXE);
	if (ret || !(status & RSR_PRX))
		return -EAGAIN;

	*packetp = data;

	return len;
}

static int rtl8019_write_hwaddr(struct udevice *dev)
{
	struct eth_pdata *pdata = dev_get_plat(dev);

	rtl8019_set_hwaddr(dev_get_priv(dev), pdata->enetaddr);

	return 0;
}

static int rtl8019_of_to_plat(struct udevice *dev)
{
	struct rtl8019_priv *priv = dev_get_priv(dev);
	struct eth_pdata *pdata = dev_get_plat(dev);

	pdata->iobase = dev_read_addr(dev);
	if (pdata->iobase == FDT_ADDR_T_NONE)
		return -EINVAL;
	priv->base = (void __iomem *)pdata->iobase;
	priv->shift = dev_read_u32_default(dev, "reg-shift", 0);

	return 0;
}

static const struct eth_ops rtl8019_ops = {
	.start		= rtl8019_start,
	.stop		= rtl8019_stop,
	.send		= rtl8019_send,
	.recv		= rtl8019_recv,
	.write_hwaddr	= rtl8019_write_hwaddr,
};

static const struct udevice_id rtl8019_ids[] = {
	{ .compatible = "realtek,rtl8019as" },
	{ }
};

U_BOOT_DRIVER(rtl8019) = {
	.name		= "eth_rtl8019",
	.id		= UCLASS_ETH,
	.of_match	= rtl8019_ids,
	.of_to_plat	= rtl8019_of_to_plat,
	.ops		= &rtl8019_ops,
	.priv_auto	= sizeof(struct rtl8019_priv),
	.plat_auto	= sizeof(struct eth_pdata),
};
