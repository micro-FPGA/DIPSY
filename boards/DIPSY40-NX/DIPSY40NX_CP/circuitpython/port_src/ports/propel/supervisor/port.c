// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2017 Scott Shawcroft for Adafruit Industries
// SPDX-FileCopyrightText: Copyright (c) 2019 Lucian Copeland for Adafruit Industries
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT
//
// Ticks come from the riscv_mc machine timer (mtime counts CPU clocks).
// CircuitPython ticks are 1/1024 s.

#include <stdint.h>
#include "supervisor/board.h"
#include "supervisor/port.h"
#include "supervisor/shared/tick.h"
#include "irq.h"
#include "propel_soc.h"

#include "shared-bindings/microcontroller/__init__.h"
#include "common-hal/microcontroller/Pin.h"

#define CLKS_PER_TICK ((uint64_t)PROPEL_CLK_HZ / 1024)

static volatile bool tick_enabled = false;
static volatile uint64_t next_tick_time;    // mtime of the next 1/1024 s tick
static volatile uint64_t wakeup_time;       // 0 = none pending

static void schedule_timer(void) {
    uint64_t t = UINT64_MAX;
    if (tick_enabled) {
        t = next_tick_time;
    }
    if (wakeup_time != 0 && wakeup_time < t) {
        t = wakeup_time;
    }
    propel_set_mtimecmp(t);
}

void SysTick_Handler(void);
void SysTick_Handler(void) {
    uint64_t now = propel_mtime();
    if (wakeup_time != 0 && now >= wakeup_time) {
        wakeup_time = 0;
    }
    bool do_tick = false;
    if (tick_enabled && now >= next_tick_time) {
        next_tick_time += CLKS_PER_TICK;
        if (next_tick_time <= now) {      // fell behind; don't try to catch up
            next_tick_time = now + CLKS_PER_TICK;
        }
        do_tick = true;
    }
    schedule_timer();
    if (do_tick) {
        supervisor_tick();
    }
}

safe_mode_t port_init(void) {
    wakeup_time = 0;
    tick_enabled = false;
    propel_set_mtimecmp(UINT64_MAX);
    // The Lattice BSP writes mtime before using the timer; do the same.
    PROPEL_MTIME_LO = 1;
    PROPEL_MTIME_HI = 0;
    irq_setie(1);
    return SAFE_MODE_NONE;
}

extern uint32_t _ebss;
extern uint32_t _estack;
extern void _start(void);

void reset_port(void) {
    reset_all_pins();
}

void reset_to_bootloader(void) {
    reset_cpu();
}

void reset_cpu(void) {
    // No reset controller in the SoC: restart the firmware from _start.
    irq_setie(0);
    _start();
    for (;;) {
    }
}

uint32_t *port_heap_get_bottom(void) {
    return &_ebss + 1;     // _ebss itself holds the saved word
}

uint32_t *port_heap_get_top(void) {
    return port_stack_get_limit();
}

uint32_t *port_stack_get_limit(void) {
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Warray-bounds"
    return port_stack_get_top() - (CIRCUITPY_DEFAULT_STACK_SIZE + CIRCUITPY_EXCEPTION_STACK_SIZE) / sizeof(uint32_t);
    #pragma GCC diagnostic pop
}

uint32_t *port_stack_get_top(void) {
    return &_estack;
}

// The word just after .bss survives a soft reset (crt0 only clears .bss).
void port_set_saved_word(uint32_t value) {
    _ebss = value;
}

uint32_t port_get_saved_word(void) {
    return _ebss;
}

uint64_t port_get_raw_ticks(uint8_t *subticks) {
    uint64_t now = propel_mtime();
    uint64_t ticks32k = now * 32 / CLKS_PER_TICK;   // 1/32768 s units
    if (subticks != NULL) {
        *subticks = ticks32k % 32;
    }
    return ticks32k / 32;
}

void port_enable_tick(void) {
    common_hal_mcu_disable_interrupts();
    next_tick_time = propel_mtime() + CLKS_PER_TICK;
    tick_enabled = true;
    schedule_timer();
    common_hal_mcu_enable_interrupts();
}

void port_disable_tick(void) {
    common_hal_mcu_disable_interrupts();
    tick_enabled = false;
    schedule_timer();
    common_hal_mcu_enable_interrupts();
}

void port_interrupt_after_ticks(uint32_t ticks) {
    common_hal_mcu_disable_interrupts();
    wakeup_time = propel_mtime() + (uint64_t)ticks * CLKS_PER_TICK;
    if (wakeup_time == 0) {
        wakeup_time = 1;
    }
    schedule_timer();
    common_hal_mcu_enable_interrupts();
}

void port_idle_until_interrupt(void) {
    // TODO: wfi once verified on riscv_mc; busy-wait is always safe.
}

// ---------------------------------------------------------------------------
// Heap: on-chip RAM first, HyperRAM (if present and working) as spill-over.
// The GC heap grows in split chunks (MICROPY_GC_SPLIT_HEAP_AUTO), so the hot,
// early allocations stay in fast on-chip RAM and only growth lands in
// HyperRAM (~1 us per random access vs ~1 cycle on-chip).
// ---------------------------------------------------------------------------
#include <string.h>
#include "py/mpprint.h"
#include "py/mphal.h"
#include "lib/tlsf/tlsf.h"

extern volatile uint32_t propel_probe_active;
extern volatile uint32_t propel_probe_fault;

static tlsf_t _heap;
static tlsf_t _hram_heap;
static size_t _hram_size;

#ifdef PROPEL_HRAM_BASE
// Returns the usable size: 0 if the controller is missing (bus fault) or the
// memory fails a data/address-line test.
static size_t hram_probe(void) {
    volatile uint32_t *m = (volatile uint32_t *)PROPEL_HRAM_BASE;
    size_t ok = PROPEL_HRAM_SIZE;
    propel_probe_fault = 0;
    propel_probe_active = 1;
    // Data lines.
    for (int b = 0; b < 32 && !propel_probe_fault; b++) {
        m[1] = 1u << b;
        if (m[1] != (1u << b)) {
            ok = 0;
        }
    }
    // Address lines: tag every power-of-two word offset, then read back.
    m[0] = 0xA5000000;
    for (size_t o = 4; o < PROPEL_HRAM_SIZE && !propel_probe_fault; o <<= 1) {
        m[o / 4] = 0xA5000000 | o;
    }
    if (m[0] != 0xA5000000) {
        ok = 0;
    }
    for (size_t o = 4; o < PROPEL_HRAM_SIZE && !propel_probe_fault; o <<= 1) {
        if (m[o / 4] != (0xA5000000 | o)) {
            ok = 0;
        }
    }
    propel_probe_active = 0;
    return propel_probe_fault ? 0 : ok;
}
#endif

static bool in_hram(void *ptr) {
    #ifdef PROPEL_HRAM_BASE
    return _hram_size && (uintptr_t)ptr >= PROPEL_HRAM_BASE &&
           (uintptr_t)ptr < PROPEL_HRAM_BASE + _hram_size;
    #else
    (void)ptr;
    return false;
    #endif
}

void port_heap_init(void) {
    uint32_t *heap_bottom = port_heap_get_bottom();
    uint32_t *heap_top = port_heap_get_top();
    size_t size = (heap_top - heap_bottom) * sizeof(uint32_t);
    _heap = tlsf_create_with_pool(heap_bottom, size, size);
    _hram_heap = NULL;
    _hram_size = 0;
    #ifdef PROPEL_HRAM_BASE
    _hram_size = hram_probe();
    if (_hram_size) {
        _hram_heap = tlsf_create_with_pool((void *)PROPEL_HRAM_BASE, _hram_size, _hram_size);
    }
    #endif
}

void *port_malloc(size_t size, bool dma_capable) {
    (void)dma_capable;
    void *block = tlsf_malloc(_heap, size);
    if (block == NULL && _hram_heap) {
        block = tlsf_malloc(_hram_heap, size);
    }
    return block;
}

void port_free(void *ptr) {
    if (ptr == NULL) {
        return;
    }
    tlsf_free(in_hram(ptr) ? _hram_heap : _heap, ptr);
}

void *port_realloc(void *ptr, size_t size, bool dma_capable) {
    if (ptr == NULL) {
        return port_malloc(size, dma_capable);
    }
    void *n = tlsf_realloc(in_hram(ptr) ? _hram_heap : _heap, ptr, size);
    if (n == NULL && size > 0) {
        // Its own pool is full: move it to whichever pool has room.
        n = port_malloc(size, dma_capable);
        if (n) {
            size_t old = tlsf_block_size(ptr);
            memcpy(n, ptr, old < size ? old : size);
            port_free(ptr);
        }
    }
    return n;
}

static bool max_size_walker(void *ptr, size_t size, int used, void *user) {
    (void)ptr;
    size_t *max_size = (size_t *)user;
    if (!used && *max_size < size) {
        *max_size = size;
    }
    return true;
}

size_t port_heap_get_largest_free_size(void) {
    size_t max_size = 0;
    tlsf_walk_pool(tlsf_get_pool(_heap), max_size_walker, &max_size);
    size_t best = tlsf_fit_size(_heap, max_size);
    if (_hram_heap) {
        max_size = 0;
        tlsf_walk_pool(tlsf_get_pool(_hram_heap), max_size_walker, &max_size);
        size_t h = tlsf_fit_size(_hram_heap, max_size);
        if (h > best) {
            best = h;
        }
    }
    return best;
}

void port_boot_info(void) {
    #ifdef PROPEL_HRAM_BASE
    if (_hram_size) {
        mp_printf(&mp_plat_print, "HyperRAM: %u KB at 0x%08X\n",
            (unsigned)(_hram_size / 1024), (unsigned)PROPEL_HRAM_BASE);
    } else {
        mp_printf(&mp_plat_print, "HyperRAM: not found\n");
    }
    #endif
}
