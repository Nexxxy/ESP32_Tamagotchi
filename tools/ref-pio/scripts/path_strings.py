"""Find path-like / build-time strings embedded in firmware.bin (= loadable content).

Usage: python -I path_strings.py <firmware.bin> <firmware.elf>
"""
import re
import sys

bn = open(sys.argv[1], "rb").read()
el = open(sys.argv[2], "rb").read()
pats = [rb"framework-arduinoespressif32", rb"\.platformio", rb"cores[\\/]esp32", rb"\.pio[\\/]",
        rb"src[\\/]main\.cpp", rb"scratchpad", rb"[A-Za-z]:[\\/][^\x00]{3,}", rb"/home/[^\x00]{3,}",
        rb"/builds/[^\x00]{3,}", rb"/Users/[^\x00]{3,}",
        rb"(Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [ 0-3]\d 20\d\d", rb"\d\d:\d\d:\d\d"]
for name, data in (("firmware.bin", bn), ("firmware.elf", el)):
    print("== %s (%d bytes)" % (name, len(data)))
    for p in pats:
        hits = [(m.start(), m.group(0)[:120]) for m in re.finditer(p, data)]
        print("  pattern %-45s hits=%d" % (p.decode(), len(hits)))
        for off, s in hits[:6]:
            # print the enclosing NUL-terminated string
            st = data.rfind(b"\0", 0, off) + 1
            en = data.find(b"\0", off)
            print("     @0x%06x  %r" % (st, data[st:min(en, st + 160)]))
