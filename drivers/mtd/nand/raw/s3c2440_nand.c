// SPDX-License-Identifier: GPL-2.0+
/*
 * Samsung S3C2440 NAND flash controller
 *
 * The controller drives nCE, CLE, ALE and the strobes; commands, addresses
 * and data go through its registers. Software ECC (Hamming) by default, as
 * Linux uses without hardware ECC; nand-ecc-* in the device tree change it.
 * As in the Linux binding, the chip's subnode (nand@0) holds its properties
 * and its partitions.
 */

#include <dm.h>
#include <nand.h>
#include <asm/io.h>
#include <asm/arch/clk.h>
#include <linux/bitops.h>
#include <linux/kernel.h>
#include <linux/mtd/rawnand.h>

#define NFCONF			0x00
#define NFCONT			0x04
#define NFCMMD			0x08
#define NFADDR			0x0c
#define NFDATA			0x10
#define NFSTAT			0x20

#define NFCONF_TACLS(x)		((x) << 12)
#define NFCONF_TWRPH0(x)	((x) << 8)
#define NFCONF_TWRPH1(x)	((x) << 4)
#define NFCONT_MODE		BIT(0)		/* controller on */
#define NFCONT_NCE		BIT(1)		/* chip select off */
#define NFSTAT_RNB		BIT(0)		/* ready */

/* Minimum strobe timings in ns (K9F2G08U0C: tCLS/tALS 12, tWP 12, tCLH 5) */
#define TACLS_NS		10
#define TWRPH0_NS		40
#define TWRPH1_NS		20

struct s3c2440_nand {
	struct nand_chip chip;
	void __iomem *base;
};

static struct s3c2440_nand *to_nfc(struct mtd_info *mtd)
{
	return nand_get_controller_data(mtd_to_nand(mtd));
}

static void s3c2440_nand_cmd_ctrl(struct mtd_info *mtd, int cmd,
				  unsigned int ctrl)
{
	struct s3c2440_nand *nfc = to_nfc(mtd);

	if (ctrl & NAND_CTRL_CHANGE) {
		if (ctrl & NAND_NCE)
			clrbits_le32(nfc->base + NFCONT, NFCONT_NCE);
		else
			setbits_le32(nfc->base + NFCONT, NFCONT_NCE);
	}

	if (cmd == NAND_CMD_NONE)
		return;
	if (ctrl & NAND_CLE)
		writeb(cmd, nfc->base + NFCMMD);
	else if (ctrl & NAND_ALE)
		writeb(cmd, nfc->base + NFADDR);
}

static int s3c2440_nand_dev_ready(struct mtd_info *mtd)
{
	return readl(to_nfc(mtd)->base + NFSTAT) & NFSTAT_RNB;
}

static u8 s3c2440_nand_read_byte(struct mtd_info *mtd)
{
	return readb(to_nfc(mtd)->base + NFDATA);
}

/* A word access to NFDATA moves four bytes; buffers need not be aligned */
static void s3c2440_nand_read_buf(struct mtd_info *mtd, u8 *buf, int len)
{
	void __iomem *data = to_nfc(mtd)->base + NFDATA;

	if (IS_ALIGNED((ulong)buf, 4)) {
		readsl(data, buf, len / 4);
		buf += len & ~3;
		len &= 3;
	}
	while (len--)
		*buf++ = readb(data);
}

static void s3c2440_nand_write_buf(struct mtd_info *mtd, const u8 *buf,
				   int len)
{
	void __iomem *data = to_nfc(mtd)->base + NFDATA;

	if (IS_ALIGNED((ulong)buf, 4)) {
		writesl(data, buf, len / 4);
		buf += len & ~3;
		len &= 3;
	}
	while (len--)
		writeb(*buf++, data);
}

/* HCLK cycles for ns, rounded up */
static u32 hclk_cycles(unsigned long hclk_mhz, u32 ns)
{
	return DIV_ROUND_UP(ns * hclk_mhz, 1000);
}

static int s3c2440_nand_probe(struct udevice *dev)
{
	struct s3c2440_nand *nfc = dev_get_priv(dev);
	struct nand_chip *chip = &nfc->chip;
	struct mtd_info *mtd = nand_to_mtd(chip);
	unsigned long hclk_mhz = get_hclk() / 1000000;
	ofnode node;
	u32 tacls, twrph0, twrph1;
	int ret;

	nfc->base = dev_read_addr_ptr(dev);
	if (!nfc->base)
		return -EINVAL;

	/* TACLS lasts TACLS cycles, TWRPH0/1 their value plus one */
	tacls = clamp(hclk_cycles(hclk_mhz, TACLS_NS), 0U, 3U);
	twrph0 = clamp(hclk_cycles(hclk_mhz, TWRPH0_NS), 1U, 8U) - 1;
	twrph1 = clamp(hclk_cycles(hclk_mhz, TWRPH1_NS), 1U, 8U) - 1;
	writel(NFCONF_TACLS(tacls) | NFCONF_TWRPH0(twrph0) |
	       NFCONF_TWRPH1(twrph1), nfc->base + NFCONF);
	writel(NFCONT_MODE | NFCONT_NCE, nfc->base + NFCONT);

	nand_set_controller_data(chip, nfc);
	node = dev_read_first_subnode(dev);
	nand_set_flash_node(chip, ofnode_valid(node) ? node : dev_ofnode(dev));
	chip->cmd_ctrl = s3c2440_nand_cmd_ctrl;
	chip->dev_ready = s3c2440_nand_dev_ready;
	chip->read_byte = s3c2440_nand_read_byte;
	chip->read_buf = s3c2440_nand_read_buf;
	chip->write_buf = s3c2440_nand_write_buf;
	chip->ecc.mode = NAND_ECC_SOFT;

	ret = nand_scan(mtd, 1);
	if (ret)
		return ret;

	return nand_register(0, mtd);
}

static const struct udevice_id s3c2440_nand_ids[] = {
	{ .compatible = "samsung,s3c2440-nand" },
	{ }
};

U_BOOT_DRIVER(s3c2440_nand) = {
	.name		= "s3c2440_nand",
	.id		= UCLASS_MTD,
	.of_match	= s3c2440_nand_ids,
	.priv_auto	= sizeof(struct s3c2440_nand),
	.probe		= s3c2440_nand_probe,
};

void board_nand_init(void)
{
	struct udevice *dev;
	int ret;

	ret = uclass_get_device_by_driver(UCLASS_MTD,
					  DM_DRIVER_GET(s3c2440_nand), &dev);
	if (ret && ret != -ENODEV)
		printf("s3c2440 NAND: init failed (%d)\n", ret);
}
