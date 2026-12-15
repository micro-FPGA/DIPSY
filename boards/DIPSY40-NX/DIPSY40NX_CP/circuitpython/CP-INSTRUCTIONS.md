# CircuitPython on DIPSY-40NX: rebuild instructions

CircuitPython 10.3.2 for the Lattice Certus-NX (LFD2NX-40) Propel SoC in
`DIPSY40NX_CP`. The firmware is not loaded at run time: it is **baked into the
bitstream** as the initial contents of the two on-chip RAMs. Every firmware
change therefore needs a full FPGA rebuild.

```
edit C ──► build (WSL) ──► deploy .mem ──► Generate (Propel) ──► Radiant ──► program
```

Python files (`code.py`, libraries) are different: they live on the CIRCUITPY
filesystem in SPI flash and are uploaded over the UART without any rebuild
(see "Changing code.py" at the end).

---

## 1. Where things are

| What | Location |
|---|---|
| CircuitPython tree (upstream 10.3.2) | WSL Ubuntu: `~/cp/circuitpython` |
| The Propel port | `~/cp/circuitpython/ports/propel` |
| Board definition | `ports/propel/boards/dipsy40nx/` |
| Toolchain (xPack riscv-none-elf-gcc 15.2.0) | `~/cp/xpack/xpack-riscv-none-elf-gcc-15.2.0-1/bin` |
| Build output | `ports/propel/build-dipsy40nx/` |
| Propel project | `B:\SVN\cores\lattice\Propel\26.1\DIPSY40NX_CP` |
| Firmware images used by the SoC | `DIPSY40NX_CP\circuitpython\cp_lram.mem`, `cp_ebr.mem` |
| Bitstream | `DIPSY40NX_CP\impl_1\DIPSY40NX_CP_impl_1.bit` |

From Windows the WSL files are reachable at
`\\wsl.localhost\Ubuntu\home\antti\cp\circuitpython\ports\propel`.

> The port is not committed in the CircuitPython git tree (`git status` shows
> `?? ports/propel/`). A copy is kept here in `circuitpython\port_src\`
> (see 4.1). **After changing the port, refresh that copy** with
> `tools/backup.sh` and commit it to SVN.

---

## 2. Rebuild the firmware

### 2.1 Build

In a WSL shell:

```bash
cd ~/cp/circuitpython/ports/propel
tools/build.sh                 # incremental build
tools/clean_build.sh           # clean build, prints only errors/warnings + size
```

From Git Bash on Windows (note `MSYS_NO_PATHCONV=1`, otherwise Git Bash mangles
the Linux path):

```bash
MSYS_NO_PATHCONV=1 wsl -d Ubuntu -- bash /home/antti/cp/circuitpython/ports/propel/tools/clean_build.sh
```

A good build ends with something like:

```
Memory region         Used Size  Region Size  %age Used
             RAM:      205100 B       256 KB     78.24%
   text    data     bss     dec     hex filename
 198356      32    6680  205068   3210c build-dipsy40nx/firmware.elf
rc=0
```

`rc=0` and no `error` lines = OK. Warnings are treated as errors (`-Werror`).

Outputs in `build-dipsy40nx/`:

| File | Meaning |
|---|---|
| `firmware.elf` | for debugging / disassembly |
| `firmware.bin`, `firmware.mem` | whole 256 KB image |
| `firmware_0.mem` | first 128 KB → LRAM (`system0`, 0x00000) |
| `firmware_1.mem` | second 128 KB → EBR (`system0_0`, 0x20000) |

### 2.2 Deploy into the Propel project

```bash
tools/deploy.sh
```

This copies `firmware_0.mem` → `cp_lram.mem`, `firmware_1.mem` → `cp_ebr.mem`
and `firmware.elf` into `DIPSY40NX_CP/circuitpython`. Use
`PROPEL_PROJECT=/mnt/b/...` to deploy into a different project.

### 2.3 FPGA rebuild — do not skip Generate

1. **Propel Builder**: open `DIPSY40NX_CP.sbx` and click **Generate**.
   Generate copies the `.mem` contents into the memory IP RTL (`system0.v` gets
   thousands of `INIT_VALUE` parameters). Rerunning Radiant without Generate
   **keeps the old firmware**.
2. **Radiant**: rerun from synthesis through bitstream.
   Check timing: `impl_1\DIPSY40NX_CP_impl_1.twr` must show
   `Timing Errors: 0 endpoints` for setup and hold.
3. **Programmer**:
   - quick test: program SRAM over JTAG;
   - permanent: write the `.bit` to SPI flash at offset 0. This only touches the
     start of the flash, CIRCUITPY at 8 MB is not affected.

Quick check that Generate picked up the new firmware: the files under
`DIPSY40NX_CP\DIPSY40NX_CP\.lib\latticesemi.com\ip\system0*\2.6.0\rtl\` must be
newer than `cp_lram.mem`.

### 2.4 Verify on the board

Open COM18 at 115200 8N1. Press Ctrl-C, then Ctrl-D (soft reboot). Expected:

```
code.py output:
CPU 90 MHz
CIRCUITPY: 2001 KB free of 2028 KB
...
```

`/boot_out.txt` should contain `HyperRAM: 8192 KB at 0x10800000`.
`HyperRAM: not found` means the controller is missing from the bitstream or the
memory failed its boot self-test; CircuitPython then runs with on-chip RAM only.

---

## 3. When the SoC changes

The firmware hard-codes the SoC addresses and clocks in
`boards/dipsy40nx/mpconfigboard.h`. If you change anything in Propel Builder,
update this file, rebuild and redeploy.

| Define | Current value | Comes from |
|---|---|---|
| `PROPEL_CLK_HZ` | 90000000 | pll0 clkop (CPU, AHB, mtime) |
| `PROPEL_UART_CLK_HZ` | 18000000 | pll0 clkos (APB: UART, GPIO) |
| `PROPEL_CPU_BASE` | 0xFFFF0000 | cpu0 (PIC, mtime) |
| `PROPEL_GPIO_BASE` | 0x10000000 | gpio0, **9 lines** (`PROPEL_GPIO_COUNT` in `common-hal/microcontroller/Pin.h`): 0-7 out, 8 in |
| `PROPEL_UART_BASE` | 0x10000400 | uart0 |
| `PROPEL_UART_IRQ` | 1 | cpu0 irq1 |
| `PROPEL_QSPI_BASE` | 0x00040000 | Lattice QSPI Flash Controller |
| `PROPEL_FS_OFFSET` / `_SIZE` | 0x00800000 / 0x00200000 | CIRCUITPY area in SPI flash |
| `PROPEL_HRAM_BASE` / `_SIZE` | 0x10800000 / 0x00800000 | OpenMBMC HyperRAM |
| `PROPEL_I2C_BASE` | 0x10000800 | Lattice I2C Controller (`i2cm`), APB slave 2. Keep GPIO, UART and I2C contiguous in one APB window: a fragmented window caused random bus errors |
| `PROPEL_I2C_CLK_HZ` | = `PROPEL_UART_CLK_HZ` (18 MHz) | the clock on the I2C controller's `clk_i` |

I2C pins in `top.pdc`: SCL `i2cm_scl` on **E10**, SDA `i2cm_sda` on **B10**. They need pull-up resistors (external, or
`PULLMODE=UP` for slow, short buses). In Python they are `board.SCL` /
`board.SDA`; the firmware maps them to the controller, not to GPIO. Test with
`i2cdetect.py` in this folder.

I2C loopback test: add `rtl/i2c_eeprom_slave.v` (Verilog) or
`rtl/i2c_eeprom_slave.vhd` (VHDL, same function) as a module in Propel Builder
(24C02-like EEPROM at 0x50, `clk_i` = clkos, `rst_n_i` = system reset) with
its own pins, SCL `i2c_eeprom_scl` on **F10** and SDA `i2c_eeprom_sda` on **E9**
(`PULLMODE=UP`), and connect two jumpers: **E10 to F10** (SCL) and **B10 to E9**
(SDA). Then run `i2cdetect.py` (shows `50`) and
`eeprom_test.py` (ends with `EEPROM TEST PASSED`). The slave's xsim testbench
is in `rtl/sim/`.

Actual base addresses after Generate are listed in the generated
`sys_platform.h` (search the project for `*_INST_BASE_ADDR`). Propel may place
a new peripheral somewhere other than where you asked (HyperRAM ended up at
0x10800000, not 0x00800000).

Clock notes:
- 90 MHz meets timing with about 1.2 ns margin. 108 MHz fails by ~0.6 ns with
  HyperRAM in the design and gave an unbootable board.
- Keep clkos at 18 MHz, or change `PROPEL_UART_CLK_HZ` to match.

Memory layout (`boards/dipsy40nx/dipsy40nx.ld`): 256 KB RAM from 0x0, code,
data and on-chip heap all in it. `.data` has a load copy that `crt0.S` copies
on every start (needed because `microcontroller.reset()` jumps to `_start`).
If the image grows past 256 KB, the link fails with a `RAM overflowed` error.

---

## 4. Setting up the build machine from scratch

Only needed on a new PC or if WSL was reset.

```bash
# WSL Ubuntu
sudo apt install git make python3 python3-pip gettext uncrustify
mkdir -p ~/cp && cd ~/cp

# Toolchain: xPack RISC-V GCC 15.2.0-1, linux-x64
#   https://github.com/xpack-dev-tools/riscv-none-elf-gcc-xpack/releases
mkdir xpack && tar -C xpack -xf xpack-riscv-none-elf-gcc-15.2.0-1-linux-x64.tar.gz

# CircuitPython 10.3.2
git clone https://github.com/adafruit/circuitpython.git
cd circuitpython
git checkout 10.3.2
pip3 install --user -r requirements-dev.txt
make fetch-all-submodules         # or fetch-port-submodules from a port dir

# Restore the port from the SVN copy (section 4.1)
P=/mnt/b/SVN/cores/lattice/Propel/26.1/DIPSY40NX_CP/circuitpython/port_src
cp -r $P/ports/propel ports/
git apply $P/upstream-changes.patch
cd ports/propel && make -C ../../mpy-cross && tools/clean_build.sh
```

### 4.1 The source copy in `port_src\`

| File | Content |
|---|---|
| `BASE_VERSION.txt` | upstream tag and commit the port builds against |
| `ports/propel/` | the whole port (build output excluded) |
| `upstream-changes.patch` | changes to upstream files (`git apply` it) |
| `supervisor/stub/filesystem.c` | the same change as a full file |

To refresh it after editing the port (WSL):

```bash
~/cp/circuitpython/ports/propel/tools/backup.sh
```

---

## 5. Changing code.py (no rebuild)

Close any terminal on COM18, then from this folder:

```
python cpput.py code.py                  # upload as /code.py and run it
python cpput.py mylib.py /lib/mylib.py   # upload to a path
python cpput.py --ls                     # list files on CIRCUITPY
python cpput.py -p COM5 code.py          # other port
```

Needs `pip install pyserial`.

---

## 6. Troubleshooting

| Symptom | Cause / fix |
|---|---|
| Board runs the old firmware | Generate was skipped; Generate, then rerun Radiant. |
| Every character typed comes back as a single `0x00` | Bad configuration or failed timing. Power-cycle and program again; check the `.twr` for setup errors. |
| `[propel] exception mcause=00000007 ... mtval=<addr>` | Store to an address with no slave (wrong base address in `mpconfigboard.h`). `00000005` is the same for loads, `00000002` an illegal instruction. |
| Board in safe mode, "Hard fault" | See the `[propel] exception` line printed just before it. |
| `time.sleep` wrong by a constant factor | `PROPEL_CLK_HZ` doesn't match the PLL. |
| Garbled UART text | `PROPEL_UART_CLK_HZ` doesn't match clkos. |
| `SPI flash not responding` at boot | QSPI controller missing or moved; check `PROPEL_QSPI_BASE`. |
| `Zugriff verweigert` / access denied on COM18 | Another terminal holds the port. |
| `wsl` path errors from Git Bash | Prefix the command with `MSYS_NO_PATHCONV=1`. |
| Copied or checked-out Propel project can't find the `.cfg` files of `cpu0`, `system0`, `system0_0` | The project's top folder was renamed. Keep it named `DIPSY40NX_CP` when copying; the parent path can change. |

**Do not change the QSPI address handling** in `propel_qspi.c` without
verifying by reads first: the controller needs the 24-bit flash address as
`bswap32(addr)`. A wrong framing once erased the start of the bitstream in
flash.

## SD card (bit-banged SPI)

There is no SPI IP: `common-hal/busio/SPI.c` bit-bangs `busio.SPI` on gpio0
through its SET/CLEAR registers, and `sdcardio` is enabled on top of it.
Default SD wiring (names in `boards/dipsy40nx/pins.c`):

| SD (SPI mode) | gpio0 bit | board name |
|---|---|---|
| CS | 3 | `SD_CS` |
| SCK | 4 | `SD_SCK`, `SCK` |
| MOSI | 5 | `SD_MOSI`, `MOSI` |
| MISO | 8 (input) | `SD_MISO`, `MISO` |

Assign `gpio_00_io[3]`, `[4]`, `[5]`, `[8]` to FPGA pins in `top.pdc`
(`PULLMODE=UP` on 3 and 8). `board.c` sets CS high and the directions at
boot. If the gpio0 line count changes, update `PROPEL_GPIO_COUNT`. The
internal pin numbers of the I2C pins (14, 15) are only placeholders above the
GPIO range. Test: `sdtest.py` (ends with `SD TEST PASSED`).
