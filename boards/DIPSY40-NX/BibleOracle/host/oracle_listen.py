"""Bible Oracle companion: prints the full KJV verse for each line the board sends.

usage:  python oracle_listen.py COM5            (115200 8N1)
The board sends e.g. "#31103 Luke 10:37  -> mercy"; the verse text is looked up
in kjv_verses.tsv (index, reference, theme bits, text) next to this script.
"""
import os, re, sys, textwrap
import serial

COLOURS = {0: "dim white", 1: "blue", 2: "red", 3: "magenta", 4: "green",
           5: "cyan", 6: "yellow", 7: "bright white"}

def load(path):
    verses = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            n, ref, th, text = line.rstrip("\n").split("\t", 3)
            verses[int(n)] = (ref, int(th), text)
    return verses

def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    verses = load(os.path.join(os.path.dirname(os.path.abspath(__file__)), "kjv_verses.tsv"))
    with serial.Serial(sys.argv[1], 115200, timeout=1) as port:
        print(f"Listening on {sys.argv[1]} - press the button on the board.")
        while True:
            raw = port.readline().decode("ascii", "replace").strip()
            m = re.match(r"#(\d+)\s+(.*)", raw)
            if not m:
                continue
            ref, th, text = verses.get(int(m.group(1)), ("?", 0, "(unknown index)"))
            print("\n" + raw)
            if not m.group(2).startswith(ref):
                print(f"  !! board says {m.group(2)!r}, table says {ref!r}")
            print(f"  LED: {COLOURS[th]}")
            print(textwrap.fill(text, 78, initial_indent="  ", subsequent_indent="  "))

if __name__ == "__main__":
    main()
