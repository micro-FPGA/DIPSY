// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT
//
// _propel: raw 32-bit register access for bring-up from the REPL.
//   _propel.peek(addr) -> int
//   _propel.poke(addr, value)
//   _propel.mtime() -> int (CPU clock cycle counter, PROPEL_CLK_HZ)

#include <stdint.h>

#include "py/obj.h"
#include "py/runtime.h"

#include "propel_soc.h"

static mp_obj_t propel_peek(mp_obj_t addr_in) {
    uint32_t addr = (uint32_t)mp_obj_get_int_truncated(addr_in);
    return mp_obj_new_int_from_uint(*(volatile uint32_t *)addr);
}
static MP_DEFINE_CONST_FUN_OBJ_1(propel_peek_obj, propel_peek);

static mp_obj_t propel_poke(mp_obj_t addr_in, mp_obj_t value_in) {
    uint32_t addr = (uint32_t)mp_obj_get_int_truncated(addr_in);
    *(volatile uint32_t *)addr = (uint32_t)mp_obj_get_int_truncated(value_in);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(propel_poke_obj, propel_poke);

static mp_obj_t propel_mtime_fn(void) {
    return mp_obj_new_int_from_ull(propel_mtime());
}
static MP_DEFINE_CONST_FUN_OBJ_0(propel_mtime_obj, propel_mtime_fn);

static const mp_rom_map_elem_t propel_module_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR__propel) },
    { MP_ROM_QSTR(MP_QSTR_peek), MP_ROM_PTR(&propel_peek_obj) },
    { MP_ROM_QSTR(MP_QSTR_poke), MP_ROM_PTR(&propel_poke_obj) },
    { MP_ROM_QSTR(MP_QSTR_mtime), MP_ROM_PTR(&propel_mtime_obj) },
};
static MP_DEFINE_CONST_DICT(propel_module_globals, propel_module_globals_table);

const mp_obj_module_t propel_module = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&propel_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR__propel, propel_module);
