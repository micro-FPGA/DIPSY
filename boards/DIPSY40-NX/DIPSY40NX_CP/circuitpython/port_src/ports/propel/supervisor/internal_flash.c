// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2013, 2014 Damien P. George
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT
//
// CIRCUITPY filesystem in the board's SPI flash, through the Lattice QSPI
// Flash Controller. The filesystem occupies PROPEL_FS_SIZE bytes from
// PROPEL_FS_OFFSET; the FPGA bitstream at the start of the flash is never
// touched. Writes go through a one-sector (4 KB) RAM cache.

#include "supervisor/internal_flash.h"

#include <stdint.h>
#include <string.h>
#include <stdbool.h>

#include "py/mphal.h"
#include "py/runtime.h"
#include "supervisor/flash.h"

#include "propel_soc.h"
#include "propel_qspi.h"

#define SECTOR_SIZE     (4096)
#define PAGE_SIZE       (256)
#define NO_CACHE        (0xFFFFFFFF)

static uint8_t _flash_cache[SECTOR_SIZE] __attribute__((aligned(4)));
static uint32_t _flash_sector_addr = NO_CACHE;
static bool _flash_cache_dirty;
static bool _flash_ok;

static bool in_fs(uint32_t addr, uint32_t len) {
    return addr >= PROPEL_FS_OFFSET && addr + len <= PROPEL_FS_OFFSET + PROPEL_FS_SIZE;
}

void supervisor_flash_init(void) {
    // Never trust a cache tag across a soft reset.
    _flash_sector_addr = NO_CACHE;
    _flash_cache_dirty = false;
    propel_qspi_init();
    // Only enable CIRCUITPY if the flash answers sensibly; otherwise the
    // board still boots to the REPL (safe mode, no drive).
    uint32_t id = propel_qspi_read_id();
    int sr = propel_qspi_read_status();
    _flash_ok = id != 0 && id != 0xFFFFFF && sr >= 0;
    if (!_flash_ok) {
        propel_uart_puts("[propel] SPI flash not responding, id=");
        propel_uart_puthex(id);
        propel_uart_puts("\r\n");
    }
}

uint32_t supervisor_flash_get_block_size(void) {
    return FILESYSTEM_BLOCK_SIZE;
}

uint32_t supervisor_flash_get_block_count(void) {
    return _flash_ok ? PROPEL_FS_SIZE / FILESYSTEM_BLOCK_SIZE : 0;
}

static inline uint32_t lba2addr(uint32_t block) {
    return PROPEL_FS_OFFSET + block * FILESYSTEM_BLOCK_SIZE;
}

void port_internal_flash_flush(void) {
    if (_flash_sector_addr == NO_CACHE || !_flash_cache_dirty) {
        return;
    }
    uint32_t addr = _flash_sector_addr;
    if (in_fs(addr, SECTOR_SIZE)) {
        propel_qspi_erase_4k(addr);
        for (uint32_t off = 0; off < SECTOR_SIZE; off += PAGE_SIZE) {
            // skip pages that are all 0xFF: the erase already left them so
            bool blank = true;
            for (uint32_t i = 0; i < PAGE_SIZE; i++) {
                if (_flash_cache[off + i] != 0xFF) {
                    blank = false;
                    break;
                }
            }
            if (!blank) {
                propel_qspi_program_page(addr + off, _flash_cache + off);
            }
        }
    }
    _flash_cache_dirty = false;
}

mp_uint_t supervisor_flash_read_blocks(uint8_t *dest, uint32_t block, uint32_t num_blocks) {
    uint32_t addr = lba2addr(block);
    uint32_t len = num_blocks * FILESYSTEM_BLOCK_SIZE;
    if (!in_fs(addr, len)) {
        return 1;
    }
    // Serve from the cache where it covers the request (it may be dirty).
    while (len) {
        uint32_t sector = addr & ~(SECTOR_SIZE - 1);
        uint32_t n = MIN(len, sector + SECTOR_SIZE - addr);
        if (sector == _flash_sector_addr) {
            memcpy(dest, _flash_cache + (addr - sector), n);
        } else {
            propel_qspi_read(addr, dest, n);
        }
        addr += n;
        dest += n;
        len -= n;
    }
    return 0;
}

mp_uint_t supervisor_flash_write_blocks(const uint8_t *src, uint32_t lba, uint32_t num_blocks) {
    while (num_blocks) {
        uint32_t const addr = lba2addr(lba);
        uint32_t const sector = addr & ~(SECTOR_SIZE - 1);
        uint32_t count = (SECTOR_SIZE / FILESYSTEM_BLOCK_SIZE) - (lba % (SECTOR_SIZE / FILESYSTEM_BLOCK_SIZE));
        count = MIN(num_blocks, count);
        if (!in_fs(addr, count * FILESYSTEM_BLOCK_SIZE)) {
            return 1;
        }
        if (sector != _flash_sector_addr) {
            supervisor_flash_flush();
            _flash_sector_addr = sector;
            _flash_cache_dirty = false;
            propel_qspi_read(sector, _flash_cache, SECTOR_SIZE);
        }
        uint32_t off = addr - sector;
        if (memcmp(_flash_cache + off, src, count * FILESYSTEM_BLOCK_SIZE) != 0) {
            memcpy(_flash_cache + off, src, count * FILESYSTEM_BLOCK_SIZE);
            _flash_cache_dirty = true;
        }
        lba += count;
        src += count * FILESYSTEM_BLOCK_SIZE;
        num_blocks -= count;
    }
    return 0;
}

void supervisor_flash_release_cache(void) {
}
