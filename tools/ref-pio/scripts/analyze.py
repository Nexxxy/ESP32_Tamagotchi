"""Copy build artifacts, hash them and extract size/map/symbol facts.

Usage: python -I analyze.py <project_dir> <artifact_out_dir> <label>
PlatformIO home: $PLATFORMIO_CORE_DIR, else ~/.platformio (= ${PIO_HOME} in README.txt).
Output (sha256.txt, elf_facts.txt, map_facts.txt) contains absolute paths;
replace them by the placeholders from README.txt before checking anything in.
"""
import hashlib
import os
import re
import shutil
import subprocess
import sys

PROJ, OUT, LABEL = sys.argv[1], sys.argv[2], sys.argv[3]
BUILD = os.path.join(PROJ, ".pio", "build", "nodemcu-32s")
PIO_HOME = os.environ.get("PLATFORMIO_CORE_DIR") or os.path.join(os.path.expanduser("~"), ".platformio")
FW = os.path.join(PIO_HOME, "packages", "framework-arduinoespressif32")
TC = os.path.join(PIO_HOME, "packages", "toolchain-xtensa-esp32@8.4.0+2021r2-patch5", "bin")
os.makedirs(OUT, exist_ok=True)

files = {
    "firmware.bin": os.path.join(BUILD, "firmware.bin"),
    "firmware.elf": os.path.join(BUILD, "firmware.elf"),
    "firmware.map": os.path.join(BUILD, "firmware.map"),
    "bootloader.bin": os.path.join(BUILD, "bootloader.bin"),
    "partitions.bin": os.path.join(BUILD, "partitions.bin"),
    "boot_app0.bin": os.path.join(FW, "tools", "partitions", "boot_app0.bin"),
}


def sha(p):
    h = hashlib.sha256()
    with open(p, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


lines = ["# SHA-256 and sizes, %s (project %s)" % (LABEL, PROJ), "# sha256  bytes  name  source"]
for name, src in files.items():
    dst = os.path.join(OUT, name)
    shutil.copy2(src, dst)
    lines.append("%s  %d  %s  %s" % (sha(dst), os.path.getsize(dst), name, src))
with open(os.path.join(OUT, "sha256.txt"), "w", encoding="utf-8", newline="\n") as fh:
    fh.write("\n".join(lines) + "\n")


def run(args):
    r = subprocess.run(args, capture_output=True, text=True)
    return "$ %s\n(exit %d)\n%s%s" % (" ".join(args), r.returncode, r.stdout, r.stderr)


elf = os.path.join(OUT, "firmware.elf")
rep = []
rep.append(run([os.path.join(TC, "xtensa-esp32-elf-size.exe"), elf]))
rep.append(run([os.path.join(TC, "xtensa-esp32-elf-size.exe"), "-A", "-d", elf]))
rep.append(run([os.path.join(TC, "xtensa-esp32-elf-readelf.exe"), "-p", ".comment", elf]))
for obj in ("src/main.cpp.o", "FrameworkArduino/HardwareSerial.cpp.o", "FrameworkArduino/esp32-hal-gpio.c.o"):
    rep.append(run([os.path.join(TC, "xtensa-esp32-elf-readelf.exe"), "-p", ".comment", os.path.join(BUILD, obj)]))

nm = subprocess.run([os.path.join(TC, "xtensa-esp32-elf-nm.exe"), "-S", elf], capture_output=True, text=True).stdout
syms = [l for l in nm.splitlines() if re.search(r" (_Z5setupv|_Z4loopv|app_main|loopTask|setup|loop|_Z8loopTaskPv)$", l)]
rep.append("$ xtensa-esp32-elf-nm -S firmware.elf | filter setup/loop/app_main/loopTask\n" + "\n".join(syms) + "\n")
with open(os.path.join(OUT, "elf_facts.txt"), "w", encoding="utf-8", newline="\n") as fh:
    fh.write("\n\n".join(rep))

# map facts
with open(os.path.join(OUT, "firmware.map"), encoding="utf-8", errors="replace") as fh:
    mp = fh.read().splitlines()
mrep = ["# Map facts (%s)" % LABEL, "# total lines: %d" % len(mp), ""]
# Archive member included section: entries are "archive(member)" lines at column 0
try:
    start = mp.index("Archive member included to satisfy reference by file (symbol)")
except ValueError:
    start = None
mrep.append("## 'Archive member included' section starts at map line %s" % (start + 1 if start is not None else "n/a"))
order = []
if start is not None:
    i = start + 1
    end_markers = ("Discarded input sections", "Allocating common symbols", "Memory Configuration")
    while i < len(mp) and not mp[i].startswith(end_markers):
        l = mp[i]
        if l and not l[0].isspace():
            order.append(l.strip())
        i += 1
    mrep.append("## total 'included' entries: %d" % len(order))
    mrep.append("## first 30 entries (archive(member)) in map order:")
    mrep += ["%3d  %s" % (k + 1, v) for k, v in enumerate(order[:30])]
    arch_order = []
    for v in order:
        m = re.match(r"(.*?\.a)\(", v)
        a = os.path.basename(m.group(1)) if m else v
        if a not in arch_order:
            arch_order.append(a)
    mrep.append("")
    mrep.append("## archives in order of first appearance in that section (%d distinct):" % len(arch_order))
    mrep += ["%3d  %s" % (k + 1, v) for k, v in enumerate(arch_order)]
mrep.append("")
mrep.append("## symbol lines for setup/loop/app_main/loopTask (map line: text)")
for n, l in enumerate(mp, 1):
    if re.search(r"\b(_Z5setupv|_Z4loopv|app_main|_Z8loopTaskPv)\b", l) and "Cross Reference" not in l:
        mrep.append("%d: %s" % (n, l.rstrip()))
        if len(mrep) > 400:
            break
mrep.append("")
mrep.append("## occurrences of build path / proj dir string in map: %d" % sum(PROJ.lower() in l.lower() for l in mp))
with open(os.path.join(OUT, "map_facts.txt"), "w", encoding="utf-8", newline="\n") as fh:
    fh.write("\n".join(mrep) + "\n")
print("\n".join(lines))
