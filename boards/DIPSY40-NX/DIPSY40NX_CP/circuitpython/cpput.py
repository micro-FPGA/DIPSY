"""Upload files to CIRCUITPY on the DIPSY-40NX over the UART REPL.

Usage:
    python cpput.py code.py                 -> /code.py, then soft-reload (runs it)
    python cpput.py lib/foo.py /lib/foo.py  -> explicit target path
    python cpput.py -p COM18 file.py        -> other port (default COM18)
    python cpput.py --ls                    -> list files

Needs pyserial (pip install pyserial). Close any terminal on the port first.
"""
import argparse
import os
import sys
import time

import serial

CHUNK = 48  # bytes per write line (repr'd, stays well under the UART buffer)


def drain(s, t, until=None):
    end = time.time() + t
    out = b""
    while time.time() < end:
        d = s.read(4096)
        if d:
            out += d
            if until and until in out:
                break
    return out


def run(s, code, timeout=30.0):
    """Run code via paste mode; return the output text."""
    s.write(b"\x03\x03\r")          # stop code.py / clear the line
    drain(s, 0.8)
    s.write(b"\r")                  # 'press any key' -> REPL
    drain(s, 0.8)
    s.write(b"\x05")                # paste mode
    time.sleep(0.2)
    for line in code.splitlines():
        s.write(line.encode() + b"\r")
        time.sleep(0.005)
    drain(s, 0.3)
    s.write(b"\x04")
    out = drain(s, timeout, until=b"#END#").decode("utf-8", "replace")
    out = out.split("#END#")[0]
    return "\n".join(l for l in out.splitlines() if not l.startswith("===") and l.strip())


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("src", nargs="?")
    ap.add_argument("dst", nargs="?")
    ap.add_argument("-p", "--port", default="COM18")
    ap.add_argument("--ls", action="store_true", help="list files on CIRCUITPY")
    ap.add_argument("--no-run", action="store_true", help="do not soft-reload after upload")
    a = ap.parse_args()

    s = serial.Serial(a.port, 115200, timeout=0.1)

    if a.ls:
        print(run(s, "import os\n"
                     "def ls(p):\n"
                     "    for n in os.listdir(p):\n"
                     "        f = p.rstrip('/') + '/' + n\n"
                     "        st = os.stat(f)\n"
                     "        print(('%8d ' % st[6]) if not st[0] & 0x4000 else '   <dir> ', f)\n"
                     "        if st[0] & 0x4000: ls(f)\n"
                     "ls('/')\n"
                     "print('#END#')\n"))
        return

    if not a.src:
        ap.error("give a file to upload (or --ls)")
    data = open(a.src, "rb").read()
    dst = a.dst or "/" + os.path.basename(a.src)
    lines = ["import os, storage",
             "try:",
             "    storage.remount('/', readonly=False)",
             "except Exception:",
             "    pass"]
    # create parent directories
    parts = dst.strip("/").split("/")[:-1]
    for i in range(len(parts)):
        d = "/" + "/".join(parts[:i + 1])
        lines += ["try:", "    os.mkdir(%r)" % d, "except OSError:", "    pass"]
    lines.append("f = open(%r, 'wb')" % dst)
    for i in range(0, len(data), CHUNK):
        lines.append("_ = f.write(%r)" % data[i:i + CHUNK])
    lines += ["f.close()", "os.sync()",
              "print('wrote', os.stat(%r)[6], 'bytes to', %r)" % (dst, dst),
              "print('#END#')"]
    out = run(s, "\n".join(lines) + "\n", timeout=60.0)
    print(out)
    if "wrote %d bytes" % len(data) not in out:
        print("UPLOAD FAILED", file=sys.stderr)
        sys.exit(1)
    if not a.no_run:
        s.write(b"\x04")            # soft reload -> runs code.py
        print(drain(s, 3.0).decode("utf-8", "replace"))


if __name__ == "__main__":
    main()
