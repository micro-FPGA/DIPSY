// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT
//
// Lattice QSPI Flash Controller, register-level. The controller runs whole
// flash transactions from a 4-word packet header; payload moves through the
// two 32-bit PACKET_DATA registers.
//
// Verified on DIPSY-40NX (controller CONFIG_0 = 0x200: little-endian data):
//  - read data: first flash byte in bits 7:0 (memory order, no swap)
//  - 24-bit address in PKT_HDR_2: sent reg[15:8], reg[23:16], reg[31:24],
//    so flash address A is written as bswap32(A). (The BSP's A << 8 is
//    only right for big-endian mode; with it, A = 0x800000 hits 0x000080.)
//  - status read: command code 0, no address, length 1
//  - page program data: memory order, no swap

#include <string.h>

#include "irq.h"
#include "propel_soc.h"
#include "propel_qspi.h"

#define QSPI_REG(off)           REG32(PROPEL_QSPI_BASE + (off))
#define QSPI_FLASH_CMD_CODE_4   QSPI_REG(0x01C)
#define QSPI_TRANS_STATUS       QSPI_REG(0x100)
#define QSPI_INT_STATUS         QSPI_REG(0x104)
#define QSPI_PKT_HDR_0          QSPI_REG(0x208)
#define QSPI_PKT_HDR_1          QSPI_REG(0x20C)
#define QSPI_PKT_HDR_2          QSPI_REG(0x210)
#define QSPI_PKT_HDR_3          QSPI_REG(0x214)
#define QSPI_PKT_DATA_0         QSPI_REG(0x218)
#define QSPI_PKT_DATA_1         QSPI_REG(0x21C)
#define QSPI_START_TRANS        QSPI_REG(0x220)

#define INT_WR_DATA_0_EMPTY     (1u << 0)
#define INT_WR_DATA_1_EMPTY     (1u << 1)
#define INT_RD_DATA_0_FULL      (1u << 4)
#define INT_ALL                 (0xFFFu)

// Controller command codes (index into its flash command table)
#define CMD_READ_STATUS_1       0x00
#define CMD_READ_ID             0x04
#define CMD_FAST_READ           0x0B
#define CMD_ERASE_4K            0x10
#define CMD_WRITE_ENABLE        0x14
#define CMD_PAGE_PROGRAM        0x17

#define ADDR_NONE               0
#define ADDR_24BIT              2

#define MS_CYCLES(ms)           ((uint64_t)PROPEL_CLK_HZ / 1000 * (ms))
#define TIMEOUT_CYCLES          MS_CYCLES(3000)
#define READ_CHUNK              64      // bytes per read transaction (IRQs off)

static inline uint32_t bswap32(uint32_t v) {
    return __builtin_bswap32(v);
}

static inline uint32_t irq_save(void) {
    uint32_t m = csrr(mstatus);
    csrc(mstatus, CSR_MSTATUS_MIE);
    return m;
}

static inline void irq_restore(uint32_t m) {
    if (m & CSR_MSTATUS_MIE) {
        csrs(mstatus, CSR_MSTATUS_MIE);
    }
}

static void qspi_start(uint32_t cmd, bool payload, uint32_t wait, uint32_t len,
    uint32_t addr_width, uint32_t addr) {
    QSPI_START_TRANS = 0;
    QSPI_PKT_HDR_0 = 1u                       // supported flash command
        | (payload ? 2u : 0u)
        | ((cmd & 0x1F) << 2)
        | ((wait & 0xFF) << 8)
        | ((len & 0xFFFF) << 16);
    QSPI_PKT_HDR_1 = (addr_width & 7) << 13;    // x1 lanes, chip select 0
    QSPI_PKT_HDR_2 = (addr_width == ADDR_24BIT) ? bswap32(addr & 0xFFFFFF) : addr;
    QSPI_PKT_HDR_3 = 0;
    QSPI_INT_STATUS = INT_ALL;
    QSPI_START_TRANS = 1;
}

static void qspi_finish(void) {
    uint64_t end = propel_mtime() + TIMEOUT_CYCLES;
    while ((QSPI_TRANS_STATUS & 1) && propel_mtime() < end) {
    }
    QSPI_INT_STATUS = INT_ALL;
    QSPI_START_TRANS = 0;
}

static bool qspi_wait_int(uint32_t mask, uint64_t cycles) {
    uint64_t end = propel_mtime() + cycles;
    while ((QSPI_INT_STATUS & mask) != mask) {
        if (propel_mtime() > end) {
            return false;
        }
    }
    return true;
}

static void qspi_command(uint32_t cmd) {
    qspi_start(cmd, false, 0, 0, ADDR_NONE, 0);
    qspi_finish();
}

static bool qspi_wait_ready(void) {
    uint64_t end = propel_mtime() + TIMEOUT_CYCLES;
    for (;;) {
        int sr = propel_qspi_read_status();
        if (sr >= 0 && !(sr & 0x01)) {             // WIP clear
            return true;
        }
        if (propel_mtime() > end) {
            return false;
        }
    }
}

void propel_qspi_init(void) {
    QSPI_START_TRANS = 0;
    QSPI_INT_STATUS = INT_ALL;
    // Erase opcodes for 3-byte addressing: 4K, 32K, 64K, chip (reset default)
    QSPI_FLASH_CMD_CODE_4 = (0x20u << 24) | (0x52u << 16) | (0xD8u << 8) | 0x60u;
}

uint32_t propel_qspi_read_id(void) {
    // Same framing as the Lattice BSP (address phase ignored for 0x9F).
    qspi_start(CMD_READ_ID, false, 0, 4, ADDR_24BIT, 0);
    uint32_t w = 0xFFFFFFFF;
    if (qspi_wait_int(INT_RD_DATA_0_FULL, MS_CYCLES(20))) {
        w = QSPI_PKT_DATA_0;
    }
    qspi_finish();
    return ((w & 0xFF) << 16) | (w & 0xFF00) | ((w >> 16) & 0xFF);
}

int propel_qspi_read_status(void) {
    qspi_start(CMD_READ_STATUS_1, false, 0, 1, ADDR_NONE, 0);
    int sr = -1;
    if (qspi_wait_int(INT_RD_DATA_0_FULL, MS_CYCLES(20))) {
        sr = QSPI_PKT_DATA_0 & 0xFF;
    }
    qspi_finish();
    return sr;
}

void propel_qspi_read(uint32_t addr, uint8_t *dest, uint32_t len) {
    while (len) {
        uint32_t chunk = len > READ_CHUNK ? READ_CHUNK : len;
        // The controller may not stall SCK for an unread PKT_DATA_0, so keep
        // the word loop free of interrupts.
        uint32_t m = irq_save();
        qspi_start(CMD_FAST_READ, false, 8, chunk, ADDR_24BIT, addr);
        for (uint32_t i = 0; i < chunk; i += 4) {
            if (!qspi_wait_int(INT_RD_DATA_0_FULL, MS_CYCLES(20))) {
                memset(dest + i, 0xFF, chunk - i);
                break;
            }
            QSPI_INT_STATUS = INT_RD_DATA_0_FULL;      // BSP order: clear, then read
            uint32_t w = QSPI_PKT_DATA_0;
            memcpy(dest + i, &w, 4);
        }
        qspi_finish();
        irq_restore(m);
        addr += chunk;
        dest += chunk;
        len -= chunk;
    }
}

bool propel_qspi_erase_4k(uint32_t addr) {
    if (!qspi_wait_ready()) {
        return false;
    }
    qspi_command(CMD_WRITE_ENABLE);
    qspi_start(CMD_ERASE_4K, false, 0, 0, ADDR_24BIT, addr);
    qspi_finish();
    return qspi_wait_ready();
}

bool propel_qspi_program_page(uint32_t addr, const uint8_t *src) {
    if (!qspi_wait_ready()) {
        return false;
    }
    qspi_command(CMD_WRITE_ENABLE);
    bool ok = true;
    uint32_t m = irq_save();
    qspi_start(CMD_PAGE_PROGRAM, true, 0, 256, ADDR_24BIT, addr);
    for (uint32_t i = 0; i < 256; i += 8) {
        uint32_t w0, w1;
        memcpy(&w0, src + i, 4);
        memcpy(&w1, src + i + 4, 4);
        QSPI_PKT_DATA_0 = w0;
        QSPI_PKT_DATA_1 = w1;
        if (!qspi_wait_int(INT_WR_DATA_0_EMPTY | INT_WR_DATA_1_EMPTY, MS_CYCLES(20))) {
            ok = false;
            break;
        }
        QSPI_INT_STATUS = INT_WR_DATA_0_EMPTY | INT_WR_DATA_1_EMPTY;
    }
    qspi_finish();
    irq_restore(m);
    return qspi_wait_ready() && ok;
}
