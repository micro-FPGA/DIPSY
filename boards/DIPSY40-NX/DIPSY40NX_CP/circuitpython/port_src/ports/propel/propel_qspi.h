// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT
//
// Minimal driver for the Lattice QSPI Flash Controller IP (qspi_flash_controller
// 1.5.x, AHB-L, FIFOs disabled, little-endian data). Single-lane SPI, 24-bit
// addresses.

#pragma once

#include <stdbool.h>
#include <stdint.h>

void propel_qspi_init(void);
uint32_t propel_qspi_read_id(void);                 // 0x00MMTTCC (manufacturer, type, capacity)
// Returns SR1, or -1 if the controller returned no data.
int propel_qspi_read_status(void);
// addr and len must be multiples of 4; dest need not be aligned.
void propel_qspi_read(uint32_t addr, uint8_t *dest, uint32_t len);
bool propel_qspi_erase_4k(uint32_t addr);           // waits for completion
bool propel_qspi_program_page(uint32_t addr, const uint8_t *src);   // 256 bytes, page aligned
