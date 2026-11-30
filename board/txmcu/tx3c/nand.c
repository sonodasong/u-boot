// SPDX-License-Identifier: GPL-2.0+
/*
 * TX-3C NAND flash: K9F2808U0C (16 MiB, 512-byte pages) on bank 4, 8 bit.
 *
 * The S3C44B0X has no NAND controller. The chip's WE and RE are the bus
 * strobes ORed with the bank's chip select, CLE is A1 and ALE is A2: a byte
 * written at +2 is a command, at +4 an address, at +0 data. CE is port C
 * pin 9 (active low), R/B port C pin 8. The NAND layer does the rest, with
 * software ECC (the small page layout Linux uses).
 */

#include <dm.h>
#include <nand.h>
#include <asm/io.h>
#include <linux/bitops.h>
#include <linux/mtd/rawnand.h>

#define PCONC		0x01d20010
#define PDATC		0x01d20014
#define PC_RB		8
#define PC_CE		9
#define PCON_MASK(pin)	(3 << (2 * (pin)))
#define PCON_OUT(pin)	(1 << (2 * (pin)))	/* 00 is input */

#define NAND_DATA	0x0
#define NAND_CMD	0x2	/* A1: CLE */
#define NAND_ADDR	0x4	/* A2: ALE */

struct tx3c_nand {
	struct nand_chip chip;
	void __iomem *base;
};

static void __iomem *tx3c_nand_base(struct mtd_info *mtd)
{
	struct tx3c_nand *nfc = nand_get_controller_data(mtd_to_nand(mtd));

	return nfc->base;
}

static void tx3c_nand_cmd_ctrl(struct mtd_info *mtd, int cmd,
			       unsigned int ctrl)
{
	void __iomem *base = tx3c_nand_base(mtd);

	if (ctrl & NAND_CTRL_CHANGE) {
		if (ctrl & NAND_NCE)
			clrbits_le32(PDATC, BIT(PC_CE));
		else
			setbits_le32(PDATC, BIT(PC_CE));
	}

	if (cmd == NAND_CMD_NONE)
		return;
	if (ctrl & NAND_CLE)
		writeb(cmd, base + NAND_CMD);
	else if (ctrl & NAND_ALE)
		writeb(cmd, base + NAND_ADDR);
}

static int tx3c_nand_dev_ready(struct mtd_info *mtd)
{
	return readl(PDATC) & BIT(PC_RB);
}

static u8 tx3c_nand_read_byte(struct mtd_info *mtd)
{
	return readb(tx3c_nand_base(mtd) + NAND_DATA);
}

static void tx3c_nand_read_buf(struct mtd_info *mtd, u8 *buf, int len)
{
	void __iomem *data = tx3c_nand_base(mtd) + NAND_DATA;

	while (len--)
		*buf++ = readb(data);
}

static void tx3c_nand_write_buf(struct mtd_info *mtd, const u8 *buf, int len)
{
	void __iomem *data = tx3c_nand_base(mtd) + NAND_DATA;

	while (len--)
		writeb(*buf++, data);
}

static int tx3c_nand_probe(struct udevice *dev)
{
	struct tx3c_nand *nfc = dev_get_priv(dev);
	struct nand_chip *chip = &nfc->chip;
	struct mtd_info *mtd = nand_to_mtd(chip);
	int ret;

	nfc->base = dev_read_addr_ptr(dev);
	if (!nfc->base)
		return -EINVAL;

	/* CE an output, deselected; R/B an input */
	setbits_le32(PDATC, BIT(PC_CE));
	clrsetbits_le32(PCONC, PCON_MASK(PC_CE) | PCON_MASK(PC_RB),
			PCON_OUT(PC_CE));

	nand_set_controller_data(chip, nfc);
	nand_set_flash_node(chip, dev_ofnode(dev));
	chip->cmd_ctrl = tx3c_nand_cmd_ctrl;
	chip->dev_ready = tx3c_nand_dev_ready;
	chip->read_byte = tx3c_nand_read_byte;
	chip->read_buf = tx3c_nand_read_buf;
	chip->write_buf = tx3c_nand_write_buf;
	chip->ecc.mode = NAND_ECC_SOFT;

	ret = nand_scan(mtd, 1);
	if (ret)
		return ret;

	return nand_register(0, mtd);
}

static const struct udevice_id tx3c_nand_ids[] = {
	{ .compatible = "txmcu,tx3c-nand" },
	{ }
};

U_BOOT_DRIVER(tx3c_nand) = {
	.name		= "tx3c_nand",
	.id		= UCLASS_MTD,
	.of_match	= tx3c_nand_ids,
	.priv_auto	= sizeof(struct tx3c_nand),
	.probe		= tx3c_nand_probe,
};

void board_nand_init(void)
{
	struct udevice *dev;
	int ret;

	ret = uclass_get_device_by_driver(UCLASS_MTD,
					  DM_DRIVER_GET(tx3c_nand), &dev);
	if (ret && ret != -ENODEV)
		printf("TX-3C NAND: init failed (%d)\n", ret);
}
