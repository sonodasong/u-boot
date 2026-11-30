.. SPDX-License-Identifier: GPL-2.0+

TXMCU TX-3C
===========

The TX-3C is a Samsung S3C44B0X development board made by TXMCU
(www.txmcu.com): a CPU board on the TX-3A base board.

Hardware
--------

* Samsung S3C44B0X (ARM7TDMI, no MMU, 8 KB unified write-through cache),
  10 MHz crystal. U-Boot sets MCLK to 60 MHz (the part is rated up to
  66 MHz)
* 8 MB SDRAM, Hynix HY57V651620, on bank 6 (16 bit)
* 2 MB NOR flash, SST39VF1601 (16 bit), on bank 0, the boot device
* 16 MB NAND flash, Samsung K9F2808U0C (512 byte pages); the S3C44B0X has
  no NAND controller
* Realtek RTL8019AS 10 Mbit/s Ethernet (NE2000) on bank 3, without EEPROM
* UART0 at RS-232 levels
* 20-pin ARM JTAG header
* Not used by U-Boot: LCD (R61505), SD card (on SPI), USB device
  (PDIUSBD12), audio, IDE

U-Boot supports UART0 (``serial_s5p``, the S3C2410 UART), PWM timer 5
(``samsung_pwm_timer``), the RTL8019AS (``rtl8019``), the NOR flash
(``cfi_flash``, probed by its JEDEC ID), the NAND flash (board code, see
below) and the cache. The console is UART0
at 115200 8N1 (UBRDIV 32: 113636 baud, -1.4%).

Start-up
--------

The S3C44B0X starts from bank 0, the NOR flash. One ``u-boot.bin`` boots
from NOR, loads by JTAG and starts through ``go``. It is linked at
0x0c400000 in SDRAM; ``lowlevel_init`` sets the clock (and, from NOR only,
the memory controller) and ``s3c44b0x_load_image`` copies the 512 KB image
to 0x0c400000, unless it already runs there (JTAG load).

The exception vectors at 0 forward to a vector table at 0x0c000000
(``ARM_FORWARD_VECTORS``): reset starts U-Boot, the other exceptions jump to
0x0c000004 + 4 * n. U-Boot copies its own table there after relocation; a
program linked at 0x0c000000 (e.g. an RTOS loaded by JTAG or ``tftp``)
brings its own and takes its interrupts.

The SST39VF1601 answers the CFI query only after an unlock sequence, with
a vendor command set: the board code has the CFI driver probe its JEDEC ID
instead (``FLASH_CFI_LEGACY``). Its 4 KB sectors erase with command 0x30.

Memory map
----------

=========== =========== ====================================================
Address     Size        Use
=========== =========== ====================================================
0x00000000  2 MB        NOR flash
0x01c00000  4 MB        Peripheral registers
0x06000000              RTL8019AS (registers 2 bytes apart, data at 0x20)
0x08000000              NAND flash: data, command at +2 (CLE on A1),
                        address at +4 (ALE on A2)
0x0c000000  8 MB        SDRAM: exception vectors (64 bytes)
0x0c100000              Initial stack (grows down)
0x0c200000              ``loadaddr``
0x0c400000  512 KB      U-Boot link address (JTAG load address)
=========== =========== ====================================================

U-Boot relocates itself to the end of SDRAM, with 1 MB of malloc() space
below: from 0x0c000000 about 6.5 MB are free for images.

NOR flash layout:

=========== =========== ====================================================
Offset      Size        Contents
=========== =========== ====================================================
0x000000    512 KB      U-Boot
0x080000    64 KB       U-Boot environment
0x090000    1.4 MB      Free
=========== =========== ====================================================

NAND flash layout (``mtd`` partitions in the device tree):

=========== =========== ====================================================
Offset      Size        Contents
=========== =========== ====================================================
0x000000    6 MB        ``kernel``: Linux kernels
0x600000    10 MB       ``ubi``
=========== =========== ====================================================

The S3C44B0X has no NAND controller: the chip sits on bank 4 with its WE
and RE gated by the chip select, CE on GPC9 and R/B on GPC8 (shared with
the LCD data lines). The NAND layer uses software ECC, Hamming over 256
bytes, in the small page layout of Linux.

Build
-----

.. code-block:: bash

    $ make CROSS_COMPILE=arm-none-eabi- tx3c_defconfig
    $ make CROSS_COMPILE=arm-none-eabi-

The build fails if ``u-boot-nodtb.bin`` exceeds 504 KB, which leaves 8 KB of
the 512 KB for the device tree. Any ARM toolchain for ARMv4T works.

JTAG load
---------

The reset-init handler of OpenOCD has to turn the watchdog off and set up
the memory controller, the 13 registers from BWSCON (see ``lowlevel_init.S``
of the board). U-Boot then sets the clock again and leaves SDRAM as it is:

.. code-block:: bash

    $ openocd -f interface/ftdi/100ask-openjtag.cfg -f s3c44b0x.cfg \
        -c "init; reset init; load_image u-boot.bin 0x0c400000 bin" \
        -c "resume 0x0c400000; shutdown"

OpenOCD has a single hardware breakpoint on the ARM7TDMI; a failed software
breakpoint leaves its 0xdeeedeee in memory.

Trying a new U-Boot, running programs
-------------------------------------

``go`` starts a new ``u-boot.bin`` from SDRAM; it copies itself to
0x0c400000 and boots::

    => tftp 0x0c200000 u-boot.bin
    => go 0x0c200000

A program linked at the start of SDRAM loads there::

    => tftp 0x0c000000 program.bin
    => go 0x0c000000

Flashing NOR
------------

::

    => tftp 0x0c200000 u-boot.bin
    => protect off 0 +0x80000
    => erase 0 +0x80000
    => cp.b 0x0c200000 0 ${filesize}
    => cmp.b 0x0c200000 0 ${filesize}

If the NOR flash holds a broken U-Boot, load U-Boot by JTAG and flash NOR
from there.

Booting Linux
-------------

Linux 6.1 with the S3C44B0X brought back (no MMU) describes the board with a
board file: U-Boot passes ATAGs at 0x0c000100 and machine ID 17584 (0x44b0,
a local entry of ``arch/arm/tools/mach-types``). The kernel is an
uncompressed uImage loaded to 0x0c008000; keep the uImage itself at
0x0c300000 or below, under the relocated U-Boot::

    => setenv bootargs console=ttySAC0,115200
    => tftp 0x0c300000 uImage
    => bootm 0x0c300000

With the kernel in the NAND ``kernel`` partition and the root file system in
the UBI volume ``rootfs``::

    => setenv bootargs console=ttySAC0,115200 ubi.mtd=ubi root=ubi0:rootfs rootfstype=ubifs
    => nboot 0x0c300000 0 0; bootm 0x0c300000

The board configuration sets no ``bootcmd``: U-Boot stops at its prompt.
