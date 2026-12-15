/*
 * This file is part of the CircuitPython project: https://circuitpython.org
 *
 * SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
 *
 * SPDX-License-Identifier: MIT
 */

/*
 * DIPSY-40NX Propel SoC: code, data, heap and stack all in one contiguous
 * on-chip RAM starting at 0x0 (the riscv_mc reset vector).
 * SoC map: LRAM 128 KB at 0x00000 + EBR 128 KB at 0x20000 = 256 KB.
 * Everything past .bss up to the stack is the CircuitPython heap.
 */

ENTRY(_start)

MEMORY
{
    RAM (rwx) : ORIGIN = 0x00000000, LENGTH = 0x00040000
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    .text :
    {
        KEEP(*(.text.start))
        *(.text .text.*)
        *(.ramtext .ramtext.*)
        *(.rodata .rodata.* .srodata .srodata.*)
        . = ALIGN(4);
        _etext = .;
    } > RAM

    /* .data runs at its VMA right after .text; its initial values are stored
     * (LMA) directly after it and copied into place by crt0 on every start,
     * so a soft reset (jump to _start) re-initialises it. */
    .data : AT(ADDR(.data) + SIZEOF(.data))
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data .data.*)
        PROVIDE(__global_pointer$ = . + 0x800);
        *(.sdata .sdata.*)
        . = ALIGN(4);
        _edata = .;
    } > RAM

    _sidata = LOADADDR(.data);

    .bss _sidata + SIZEOF(.data) (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.sbss .sbss.* .scommon)
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /DISCARD/ : { *(.eh_frame*) *(.riscv.attributes) }
}
