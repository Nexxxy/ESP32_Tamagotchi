"""Explain differences between two builds' firmware.bin / firmware.elf.

Usage: python -I diff_artifacts.py <dirA> <dirB> <projA_path> <projB_path>
Prints a report to stdout.
"""
import hashlib
import struct
import sys

A, B, PA, PB = sys.argv[1:5]


def rd(p):
    with open(p, "rb") as fh:
        return fh.read()


def ranges(a, b):
    out, start = [], None
    n = min(len(a), len(b))
    for i in range(n):
        if a[i] != b[i]:
            if start is None:
                start = i
        elif start is not None:
            out.append((start, i))
            start = None
    if start is not None:
        out.append((start, n))
    return out


def elf_sections(data):
    # ELF32 little endian
    assert data[:4] == b"\x7fELF" and data[4] == 1 and data[5] == 1
    e_shoff, = struct.unpack_from("<I", data, 0x20)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    secs = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        name, typ, flags, addr, offset, size = struct.unpack_from("<IIIIII", data, off)
        secs.append([name, typ, flags, addr, offset, size])
    stro = secs[e_shstrndx][4]
    res = []
    for s in secs:
        end = data.index(b"\0", stro + s[0])
        nm = data[stro + s[0]:end].decode()
        res.append((nm, s[1], s[2], s[3], s[4], s[5]))
    return res


out = []
for fn in ("firmware.bin", "bootloader.bin", "partitions.bin"):
    a, b = rd(A + "\\" + fn), rd(B + "\\" + fn)
    rg = ranges(a, b)
    out.append("== %s: sizeA=%d sizeB=%d identical=%s differing ranges=%d differing bytes=%d"
               % (fn, len(a), len(b), a == b, len(rg), sum(e - s for s, e in rg)))
    for s, e in rg[:20]:
        out.append("   [0x%06x, 0x%06x) len %d" % (s, e, e - s))

# firmware.bin structure: embedded ELF sha at 0xb0 (= 0x20 header... see esptool) and appended sha256
for tag, d, ef in (("A", A, A + "\\firmware.elf"), ("B", B, B + "\\firmware.elf")):
    bn, el = rd(d + "\\firmware.bin"), rd(ef)
    elf_sha = hashlib.sha256(el).digest()
    pos = bn.find(elf_sha)
    out.append("%s: sha256(firmware.elf) found in firmware.bin at offset %s" % (tag, hex(pos) if pos >= 0 else "NOT FOUND"))
    out.append("%s: last 32 bytes of firmware.bin == sha256(bin[:-32]): %s"
               % (tag, hashlib.sha256(bn[:-32]).digest() == bn[-32:]))

ea, eb = rd(A + "\\firmware.elf"), rd(B + "\\firmware.elf")
sa, sb = elf_sections(ea), elf_sections(eb)
out.append("")
out.append("== firmware.elf: sizeA=%d sizeB=%d, sections A=%d B=%d" % (len(ea), len(eb), len(sa), len(sb)))
db = {s[0]: s for s in sb}
alloc_diff = []
for s in sa:
    t = db.get(s[0])
    if t is None:
        out.append("   section only in A: %s" % s[0])
        continue
    ca = ea[s[4]:s[4] + s[5]] if s[1] != 8 else b""
    cb = eb[t[4]:t[4] + t[5]] if t[1] != 8 else b""
    if s[5] != t[5] or ca != cb or s[3] != t[3]:
        alloc = bool(s[2] & 2)
        out.append("   DIFF %-20s alloc=%s addrA=0x%x addrB=0x%x sizeA=%d sizeB=%d"
                   % (s[0], alloc, s[3], t[3], s[5], t[5]))
        if alloc:
            alloc_diff.append(s[0])
out.append("   allocated (SHF_ALLOC) sections differing: %s" % (alloc_diff or "none"))

for tag, e, p in (("A", ea, PA), ("B", eb, PB)):
    for variant in (p, p.replace("\\", "/")):
        out.append("%s: occurrences of project path %r in firmware.elf: %d"
                   % (tag, variant, e.count(variant.encode())))
print("\n".join(out))
