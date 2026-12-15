# SD card test for DIPSY-40NX: SPI mode, bit-banged on GPIO.
# Pins: SD_CS = GPIO3, SD_SCK = GPIO4, SD_MOSI = GPIO5, SD_MISO = GPIO8.
# The card must be FAT formatted. Run:  python cpput.py sdtest.py /code.py
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
# SPDX-License-Identifier: MIT

import os
import time

import board
import busio
import sdcardio
import storage


def run(baudrate=8000000):
    spi = busio.SPI(board.SD_SCK, MOSI=board.SD_MOSI, MISO=board.SD_MISO)
    sd = sdcardio.SDCard(spi, board.SD_CS, baudrate=baudrate)
    print("card: %d blocks, %d MB" % (sd.count(), sd.count() // 2048))

    vfs = storage.VfsFat(sd)
    storage.mount(vfs, "/sd")
    print("mounted /sd:", os.listdir("/sd"))

    # write, read back and time a 32 KB file
    data = bytes(range(256)) * 128
    t = time.monotonic()
    with open("/sd/dipsy.bin", "wb") as f:
        f.write(data)
    tw = time.monotonic() - t
    t = time.monotonic()
    with open("/sd/dipsy.bin", "rb") as f:
        back = f.read()
    tr = time.monotonic() - t
    ok = back == data
    print("32 KB write %.2f s (%d KB/s), read %.2f s (%d KB/s): %s"
          % (tw, 32 / tw if tw else 0, tr, 32 / tr if tr else 0, "OK" if ok else "FAIL"))
    os.remove("/sd/dipsy.bin")

    storage.umount("/sd")
    sd.deinit()
    spi.deinit()
    print("SD TEST", "PASSED" if ok else "FAILED")


if __name__ == "__main__":
    run()
