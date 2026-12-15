# code.py example for the DIPSY-40NX (Lattice Certus-NX, Propel riscv_mc)
#
# Upload:  python cpput.py code.py
# Stop:    Ctrl-C in the terminal (then Ctrl-D to run it again)

import os
import time

import board
import digitalio
import microcontroller

# --- RGB LED (active low: value False = on) -------------------------------
red = digitalio.DigitalInOut(board.LED_RED)
green = digitalio.DigitalInOut(board.LED_GREEN)
blue = digitalio.DigitalInOut(board.LED_BLUE)
for led in (red, green, blue):
    led.switch_to_output(value=True)        # all off


def color(r, g, b):
    """Set the RGB LED; each argument is True (on) or False (off)."""
    red.value = not r
    green.value = not g
    blue.value = not b


COLORS = (
    ("red",     (1, 0, 0)),
    ("green",   (0, 1, 0)),
    ("blue",    (0, 0, 1)),
    ("yellow",  (1, 1, 0)),
    ("cyan",    (0, 1, 1)),
    ("magenta", (1, 0, 1)),
    ("white",   (1, 1, 1)),
)

# --- Board info -----------------------------------------------------------
cpu = microcontroller.cpu
print("CPU %d MHz" % (cpu.frequency // 1000000))
fs = os.statvfs("/")
print("CIRCUITPY: %d KB free of %d KB" % (fs[0] * fs[3] // 1024, fs[0] * fs[2] // 1024))

# --- Boot counter kept in the SPI flash -----------------------------------
try:
    with open("/boots.txt") as f:
        boots = int(f.read()) + 1
except (OSError, ValueError):
    boots = 1
try:
    with open("/boots.txt", "w") as f:
        f.write(str(boots))
    print("This is run number", boots)
except OSError as e:
    print("Could not write boots.txt:", e)

# --- Show off the colours, then a heartbeat --------------------------------
for name, rgb in COLORS:
    print("LED:", name)
    color(*rgb)
    time.sleep(0.4)
color(0, 0, 0)

print("Heartbeat on green. Press Ctrl-C to stop.")
t0 = time.monotonic()
beats = 0
while True:
    for _ in range(2):                      # double blink
        color(0, 1, 0)
        time.sleep(0.08)
        color(0, 0, 0)
        time.sleep(0.12)
    time.sleep(0.7)
    beats += 1
    if beats % 10 == 0:
        print("%d beats, up %.0f s" % (beats, time.monotonic() - t0))
