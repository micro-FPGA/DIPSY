# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2019 Scott Shawcroft for Adafruit Industries
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
#
# SPDX-License-Identifier: MIT
#
# Lattice Propel riscv_mc (VexRiscv based) port. Console on the Propel UART.

include ../../py/circuitpy_mkenv.mk

CROSS_COMPILE ?= riscv-none-elf-

INC += -I.
INC += -I../..
INC += -I$(BUILD)
INC += -I$(BUILD)/genhdr
INC += -I./boards
INC += -I./boards/$(BOARD)
INC += -I../../lib/mp-readline

ifeq ($(DEBUG), 1)
  CFLAGS += -ggdb -fno-inline -fno-ipa-sra
  OPTIMIZATION_FLAGS ?= -Og
else
  CFLAGS += -DNDEBUG -ggdb3
  OPTIMIZATION_FLAGS ?= -Os
endif
CFLAGS += $(OPTIMIZATION_FLAGS)

# rv32ic by default. riscv_mc with M_EXT=True was tried on 2026-12-14: an
# rv32imc build trapped at boot and hung in the trap handler (unresolved; see
# PROPEL_MEXT_SELFTEST in mpconfigboard.h). An rv32ic build runs on either core.
# To try M again: PROPEL_MARCH=rv32imc_zicsr_zifencei.
PROPEL_MARCH ?= rv32ic_zicsr_zifencei
ARCH_FLAGS = -march=$(PROPEL_MARCH) -mabi=ilp32

CFLAGS += $(INC) $(ARCH_FLAGS) -Werror -Wall -std=gnu11 -nostdlib -fshort-enums $(BASE_CFLAGS) $(C_DEFS) $(CFLAGS_MOD) $(COPT) -Werror=missing-prototypes -Werror=old-style-definition
CFLAGS += -ffunction-sections -fdata-sections

LD_FILE := boards/$(BOARD)/$(BOARD).ld

LDFLAGS = $(CFLAGS) -Wl,-nostdlib -Wl,-T,$(LD_FILE) -Wl,-Map=$@.map -Wl,-cref -Wl,-gc-sections -specs=nano.specs
LDFLAGS += -ffreestanding -nostartfiles -Wl,-Bstatic -Wl,--no-warn-mismatch -Wl,--build-id=none -Wl,--no-warn-rwx-segments
LIBS := -lgcc -lc

ifndef INTERNAL_LIBM
LIBS += -lm
endif

SRC_C += \
	background.c \
	mphalport.c \
	propel_soc.c \
	propel_qspi.c \
	modpropel.c \
	boards/$(BOARD)/board.c \
	boards/$(BOARD)/pins.c

SRC_S_UPPER = crt0.S
SRC_S = shared/runtime/gchelper_rv32i.s
SRC_C += shared/runtime/gchelper_native.c

$(BUILD)/lib/tlsf/tlsf.o: CFLAGS += -Wno-cast-align

OBJ += $(PY_O) $(SUPERVISOR_O) $(addprefix $(BUILD)/, $(SRC_C:.c=.o))
OBJ += $(addprefix $(BUILD)/, $(SRC_COMMON_HAL_SHARED_MODULE_EXPANDED:.c=.o))
ifeq ($(INTERNAL_LIBM),1)
OBJ += $(addprefix $(BUILD)/, $(SRC_LIBM:.c=.o))
endif
OBJ += $(addprefix $(BUILD)/, $(SRC_CIRCUITPY_COMMON:.c=.o))
OBJ += $(addprefix $(BUILD)/, $(SRC_S:.s=.o))
OBJ += $(addprefix $(BUILD)/, $(SRC_S_UPPER:.S=.o))
OBJ += $(addprefix $(BUILD)/, $(SRC_MOD:.c=.o))

SRC_QSTR += $(SRC_C) $(SRC_SUPERVISOR) $(SRC_MOD) $(SRC_COMMON_HAL_SHARED_MODULE_EXPANDED) $(SRC_CIRCUITPY_COMMON)
SRC_QSTR_PREPROCESSOR +=

all: $(BUILD)/firmware.bin $(BUILD)/firmware.mem

ifeq ($(VALID_BOARD),)
$(BUILD)/firmware.elf: invalid-board
else
$(BUILD)/firmware.elf: $(OBJ) $(LD_FILE)
	$(STEPECHO) "LINK $@"
	$(Q)$(CC) -o $@ $(LDFLAGS) $(OBJ) -Wl,--print-memory-usage -Wl,--start-group $(LIBS) -Wl,--end-group
	$(Q)$(SIZE) $@
endif

$(BUILD)/firmware.bin: $(BUILD)/firmware.elf
	$(STEPECHO) "Create $@"
	$(Q)$(OBJCOPY) -O binary $^ $@

# One 32-bit little-endian word per line, hex: Propel system memory init format.
# PROPEL_MEM_SPLIT (from mpconfigboard.mk) also writes firmware_0.mem and
# firmware_1.mem for an SoC whose RAM is built from two memory instances.
$(BUILD)/firmware.mem: $(BUILD)/firmware.bin
	$(STEPECHO) "Create $@"
	$(Q)$(PYTHON) tools/bin2mem.py $^ $@ $(PROPEL_MEM_SPLIT)

include $(TOP)/py/mkrules.mk
