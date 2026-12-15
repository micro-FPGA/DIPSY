// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2017 Dan Halbert for Adafruit Industries
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT

#include <math.h>
#include <string.h>
#include "py/runtime.h"

#include "common-hal/microcontroller/Processor.h"
#include "shared-bindings/microcontroller/Processor.h"
#include "shared-bindings/microcontroller/ResetReason.h"

#include "irq.h"
#include "propel_soc.h"

float common_hal_mcu_processor_get_temperature(void) {
    return NAN;
}

float common_hal_mcu_processor_get_voltage(void) {
    return NAN;
}

uint32_t common_hal_mcu_processor_get_frequency(void) {
    return PROPEL_CLK_HZ;
}

void common_hal_mcu_processor_get_uid(uint8_t raw_id[]) {
    // No unique ID in the SoC; report misa so it is at least stable.
    // (riscv_mc traps on mimpid/mvendorid/marchid: illegal instruction.)
    memset(raw_id, 0, COMMON_HAL_MCU_PROCESSOR_UID_LENGTH);
    uint32_t misa = csrr(misa);
    memcpy(raw_id, &misa, 4);
}

mcu_reset_reason_t common_hal_mcu_processor_get_reset_reason(void) {
    return MCU_RESET_REASON_UNKNOWN;
}
