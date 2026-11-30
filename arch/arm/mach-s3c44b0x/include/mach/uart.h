/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * S3C44B0X UART registers (as on S3C24xx), in the layout serial_s5p uses.
 * Unlike S5P there is no fractional baud rate divider after UBRDIV
 */

#ifndef __ASM_ARCH_UART_H
#define __ASM_ARCH_UART_H

#ifndef __ASSEMBLY__
struct s5p_uart {
	unsigned int	ulcon;
	unsigned int	ucon;
	unsigned int	ufcon;
	unsigned int	umcon;
	unsigned int	utrstat;
	unsigned int	uerstat;
	unsigned int	ufstat;
	unsigned int	umstat;
	unsigned char	utxh;
	unsigned char	res1[3];
	unsigned char	urxh;
	unsigned char	res2[3];
	unsigned int	ubrdiv;
};

static inline int s5p_uart_divslot(void)
{
	return 0;
}
#endif

#endif
