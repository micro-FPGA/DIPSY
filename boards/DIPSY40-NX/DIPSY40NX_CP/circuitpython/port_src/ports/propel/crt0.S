// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT

// Propel riscv_mc startup. Everything runs from on-chip RAM (preloaded from
// .mem files). .data is copied from its load image on every start so that a
// soft reset (jump to _start) gets fresh initialised variables; .bss is cleared.

.global main
.global isr

.section .text.start
.global _start
_start:
  j crt_init

.text
.global trap_entry
.align 4
trap_entry:
  addi sp, sp, -16*4
  sw x1,  15*4(sp)
  sw x5,  14*4(sp)
  sw x6,  13*4(sp)
  sw x7,  12*4(sp)
  sw x10, 11*4(sp)
  sw x11, 10*4(sp)
  sw x12,  9*4(sp)
  sw x13,  8*4(sp)
  sw x14,  7*4(sp)
  sw x15,  6*4(sp)
  sw x16,  5*4(sp)
  sw x17,  4*4(sp)
  sw x28,  3*4(sp)
  sw x29,  2*4(sp)
  sw x30,  1*4(sp)
  sw x31,  0*4(sp)
  call isr
  lw x1,  15*4(sp)
  lw x5,  14*4(sp)
  lw x6,  13*4(sp)
  lw x7,  12*4(sp)
  lw x10, 11*4(sp)
  lw x11, 10*4(sp)
  lw x12,  9*4(sp)
  lw x13,  8*4(sp)
  lw x14,  7*4(sp)
  lw x15,  6*4(sp)
  lw x16,  5*4(sp)
  lw x17,  4*4(sp)
  lw x28,  3*4(sp)
  lw x29,  2*4(sp)
  lw x30,  1*4(sp)
  lw x31,  0*4(sp)
  addi sp, sp, 16*4
  mret

crt_init:
  csrw mstatus, zero
  csrw mie, zero
.option push
.option norelax
  la gp, __global_pointer$
.option pop
  la sp, _estack
  la a0, trap_entry
  csrw mtvec, a0

  // Re-initialise .data from its load copy (placed right after it). Needed
  // because reset_cpu() jumps back here without reloading the RAM image.
  la a0, _sdata
  la a1, _edata
  la a2, _sidata
4:
  bgeu a0, a1, 5f
  lw a3, 0(a2)
  sw a3, 0(a0)
  addi a0, a0, 4
  addi a2, a2, 4
  j 4b
5:

  la a0, _sbss
  la a1, _ebss
1:
  bgeu a0, a1, 2f
  sw zero, 0(a0)
  addi a0, a0, 4
  j 1b
2:
  li a0, 0x880         // MTIE + MEIE (PIC); nothing fires until mstatus.MIE is set
  csrw mie, a0

  call main
3:
  j 3b
