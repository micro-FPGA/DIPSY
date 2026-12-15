// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT

#pragma once

#define MICROPY_HW_BOARD_NAME       "DIPSY-40NX"
#define MICROPY_HW_MCU_NAME         "Lattice Propel riscv_mc"

// SoC built in Propel Builder for the LFD2NX-40
// (B:\SVN\cores\lattice\Propel\26.1\DISPSY40NX_SoC, sge/sys_env.xml).
// Internal osc -> pll0: clkop 90 MHz = CPU, AHB, memories, mtime;
// clkos 18 MHz = APB peripherals (UART, GPIO).
#define PROPEL_CLK_HZ               (90000000)   // PLL clkop
#define PROPEL_UART_CLK_HZ          (18000000)
#define PROPEL_CPU_BASE             (0xFFFF0000)
#define PROPEL_GPIO_BASE            (0x10000000)
#define PROPEL_UART_BASE            (0x10000400)  // keep GPIO/UART/I2C contiguous in one APB window: a split (fragmented) window gave random bus errors (2026-12-14)
#define PROPEL_UART_BAUD            (115200)
#define PROPEL_UART_IRQ             (1)     // cpu0 irq1_i (irq0_i = GPIO)

// Lattice QSPI Flash Controller (AHB-L, 4 KB window), irq2_i.
#define PROPEL_QSPI_BASE            (0x00040000)

// CIRCUITPY lives in the 32 MB SPI flash at 8 MB..10 MB, well clear of the
// bitstream at 0.
#define PROPEL_FS_OFFSET            (0x00800000)
#define PROPEL_FS_SIZE              (0x00200000)
#define FLASH_SIZE                  (PROPEL_FS_SIZE)
#define FLASH_PAGE_SIZE             (0x1000)
#define BOARD_FLASH_SIZE            (FLASH_SIZE)

// 8 MB HyperRAM via OpenMBMC (AHB-L) at 0x10800000. Used as spill-over heap
// after the on-chip RAM; probed at boot and skipped if absent or faulty.
#define PROPEL_HRAM_BASE            (0x10800000)
#define PROPEL_HRAM_SIZE            (0x00800000)

// Lattice I2C Controller (APB, clocked from clkos), fixed SCL/SDA pins.
#define PROPEL_I2C_BASE             (0x10000800)  // APB slave 2, right after the UART
#define PROPEL_I2C_CLK_HZ           (PROPEL_UART_CLK_HZ)
#ifndef PROPEL_MINIMAL
#define DEFAULT_I2C_BUS_SCL         (&pin_I2C_SCL)
#define DEFAULT_I2C_BUS_SDA         (&pin_I2C_SDA)
#endif

// SD card in SPI mode, busio.SPI bit-banged on GPIO (no SPI IP in the SoC).
#ifndef PROPEL_MINIMAL
#define DEFAULT_SPI_BUS_SCK         (&pin_GPIO4)
#define DEFAULT_SPI_BUS_MOSI        (&pin_GPIO5)
#define DEFAULT_SPI_BUS_MISO        (&pin_GPIO8)
#endif

// Boot-time RV32M instruction test (diagnostic, prints on the console).
// Needs an rv32imc build (PROPEL_MARCH) and a CPU with M_EXT.
#define PROPEL_MEXT_SELFTEST        (0)
