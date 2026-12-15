# Lattice Propel riscv_mc

CircuitPython port for SoCs built in Lattice Propel Builder around the
`riscv_mc` CPU (VexRiscv based, RV32IC). First board: DIPSY-40NX
(LFD2NX-40, Certus-NX).

## Status

- REPL on the Propel UART (no USB), interrupt-driven RX, paste mode and Ctrl-C.
- Modules: `board`, `digitalio`, `busio` (I2C only), `adafruit_bus_device`,
  `time`, `os`, `storage`, `microcontroller`, `gc`, and `_propel` (`peek`,
  `poke`, `mtime`) for low-level access.
- I2C on the Lattice I2C Controller, polled: `board.SCL` / `board.SDA` /
  `board.I2C()`, up to 255 bytes per transfer.
- CIRCUITPY: 2 MB FAT filesystem in the SPI flash (Lattice QSPI Flash
  Controller), at flash offset 8 MB.
- Firmware runs from 256 KB on-chip RAM, preloaded from `.mem` files baked into
  the bitstream. The heap spills over into 8 MB HyperRAM (OpenMBMC) when it is
  present; a boot-time probe falls back to on-chip RAM if it is not.
- No SPI, PWM, analog or USB yet.

## SoC requirements (DIPSY-40NX)

| Block | Base | Notes |
|---|---|---|
| LRAM memory | `0x00000000` | 128 KB, reset vector, instr + data ports |
| EBR memory | `0x00020000` | 128 KB, contiguous with LRAM, instr + data |
| QSPI flash controller | `0x00040000` | 4 KB window, AHB-L, IRQ 2 |
| GPIO | `0x10000000` | 3 bits: red, blue, green (low = on) |
| UART | `0x10000400` | 115200 8N1, IRQ 1 |
| HyperRAM (OpenMBMC) | `0x10800000` | 8 MB, AHB-L |
| I2C controller (i2cm) | `0x10000800` | APB slave 2 (keep GPIO/UART/I2C one contiguous window), 18 MHz; SCL pin E10, SDA pin B10 |
| riscv_mc PIC / timer | `0xFFFF0000` | mtime at +0x400 |

Clocks: pll0 clkop 90 MHz (CPU, AHB, mtime) and clkos 18 MHz (APB: UART,
GPIO). All addresses and clocks are set in `boards/dipsy40nx/mpconfigboard.h`.

## Building

In WSL, with the xPack `riscv-none-elf` GCC:

```bash
tools/build.sh            # make BOARD=dipsy40nx
tools/clean_build.sh      # clean build, errors + size only
tools/inspect.sh          # size, symbols, mul/div count
tools/deploy.sh           # copy the .mem files into the Propel project
tools/backup.sh           # copy the port source into the Propel project (SVN)
```

Outputs in `build-dipsy40nx`: `firmware.elf`, and `firmware_0.mem` /
`firmware_1.mem` (init files for the LRAM and EBR instances). After deploying,
run **Generate** in Propel Builder, then Radiant, then program the board.
The full procedure is in `CP-INSTRUCTIONS.md` in the Propel project.

The firmware is built for RV32IC, which runs on riscv_mc with or without the
M extension. An RV32IMC build (`PROPEL_MARCH=rv32imc_zicsr_zifencei`) on the
M-enabled core trapped at boot and is not supported yet.

## License

MIT License. Files written for this port are Copyright (c) 2026 MicroFPGA UG
(haftungsbeschränkt); files adapted from CircuitPython also carry the
copyright of their original authors (see the SPDX lines in each file).
