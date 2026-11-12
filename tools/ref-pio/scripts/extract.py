"""Extract compiler/linker/tool command lines from a PlatformIO verbose build log.

Usage: python -I extract.py <build_verbose.log> <ref_dir> [<project_dir>]
Writes flags/*.txt and lists/*.txt below <ref_dir>.
<project_dir> (default <ref_dir>/proj1) resolves relative -L dirs of the link line.
PlatformIO home: $PLATFORMIO_CORE_DIR, else ~/.platformio (= ${PIO_HOME} in README.txt).
Output contains absolute paths; replace them by the placeholders from README.txt
before checking anything in.
"""
import os
import re
import sys
from collections import Counter, OrderedDict

LOG, REF = sys.argv[1], sys.argv[2]
PROJ = sys.argv[3] if len(sys.argv) > 3 else os.path.join(REF, "proj1")
PIO_HOME = os.environ.get("PLATFORMIO_CORE_DIR") or os.path.join(os.path.expanduser("~"), ".platformio")
FW = os.path.join(PIO_HOME, "packages", "framework-arduinoespressif32")
FLAGS = os.path.join(REF, "flags")
LISTS = os.path.join(REF, "lists")
os.makedirs(FLAGS, exist_ok=True)
os.makedirs(LISTS, exist_ok=True)

with open(LOG, encoding="utf-8", errors="replace") as fh:
    lines = [l.rstrip("\r\n") for l in fh]

SRC_EXT = (".c", ".cpp", ".cc", ".cxx", ".S", ".s", ".ino")


def toks(line):
    t = line.split()
    for x in t:
        if x.count('"') % 2:
            raise SystemExit("unbalanced quote token (space inside arg?): %r" % x)
    return t


def source_of(t):
    srcs = [x for i, x in enumerate(t) if x.endswith(SRC_EXT) and t[i - 1] != "-o"]
    if len(srcs) != 1:
        raise SystemExit("cannot identify source in: %r" % srcs)
    return srcs[0]


def norm(p):
    return p.replace("\\", "/")


def rel_fw(p):
    n = norm(p)
    f = norm(FW)
    return n[len(f) + 1:] if n.lower().startswith(f.lower() + "/") else n


compiles = []  # (lineno, source, tokens, line)
link = None
ar_lines = []
esptool_lines = []
gen_part = []
for no, l in enumerate(lines, 1):
    s = l.strip()
    if re.match(r"^xtensa-esp32-elf-(gcc|g\+\+) -o \S+\.o -c ", s):
        t = toks(s)
        compiles.append((no, source_of(t), t, s))
    elif re.match(r"^xtensa-esp32-elf-g\+\+ -o \S+firmware\.elf ", s):
        link = (no, s)
    elif re.match(r"^xtensa-esp32-elf-gcc-(ar|ranlib) ", s):
        ar_lines.append((no, s))
    elif "esptool.py" in s and "elf2image" in s:
        esptool_lines.append((no, s))
    elif "gen_esp32part.py" in s:
        gen_part.append((no, s))


def write(path, text):
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(text)


def one_per_line(t):
    return "\n".join(t) + "\n"


def emit_cmd(name, title, no, line):
    t = line.split()
    body = [
        "# %s" % title,
        "# Source: logs/build_verbose.log line %d (verbatim, single line below)" % no,
        "# Token count: %d" % len(t),
        "",
        line,
        "",
        "# ---- same command, one argument per line ----",
        one_per_line(t),
    ]
    write(os.path.join(FLAGS, name), "\n".join(body))


def find_compile(suffix):
    for c in compiles:
        if norm(c[1]).endswith(suffix):
            return c
    return None


# ---- 1. compile lines ----
picks = {
    "compile_core_cpp.txt": ("C++ core file cores/esp32/HardwareSerial.cpp", "cores/esp32/HardwareSerial.cpp"),
    "compile_core_cpp_main.txt": ("C++ core file cores/esp32/main.cpp", "cores/esp32/main.cpp"),
    "compile_core_c.txt": ("C core file cores/esp32/esp32-hal-gpio.c", "cores/esp32/esp32-hal-gpio.c"),
    "compile_main.txt": ("Sketch src/main.cpp", "src/main.cpp"),
}
for fname, (title, suffix) in picks.items():
    c = find_compile(suffix)
    if c is None:
        raise SystemExit("missing compile for " + suffix)
    emit_cmd(fname, title, c[0], c[3])

asm = [c for c in compiles if c[1].endswith((".S", ".s"))]
if asm:
    emit_cmd("compile_asm.txt", "Assembler file " + rel_fw(asm[0][1]), asm[0][0], asm[0][3])
else:
    write(os.path.join(FLAGS, "compile_asm.txt"),
          "# No assembler (.S/.s) compile in logs/build_verbose.log.\n"
          "# cores/esp32 and variants/nodemcu-32s of framework-arduinoespressif32 3.20017.241212 contain no .S/.s file.\n")

libs_compiles = [c for c in compiles
                 if "/cores/esp32/" not in norm(c[1]) and "/variants/" not in norm(c[1])
                 and not norm(c[1]).startswith("src/")]
if libs_compiles:
    emit_cmd("compile_library.txt", "Library file " + rel_fw(libs_compiles[0][1]), libs_compiles[0][0], libs_compiles[0][3])
else:
    write(os.path.join(FLAGS, "compile_library.txt"),
          "# No Arduino library compile in logs/build_verbose.log (LDF: 'No dependencies').\n"
          "# All compiled files are cores/esp32/* or src/main.cpp (see lists/compiled_sources_all.txt).\n")


# ---- flag uniformity checks ----
def strip_io(t):
    out, skip = [], False
    src = source_of(t)
    for x in t:
        if skip:
            skip = False
            continue
        if x == "-o":
            skip = True
            continue
        if x == src:
            continue
        out.append(x)
    return out


report = []
core = [c for c in compiles if "/cores/esp32/" in norm(c[1])]
by_lang = OrderedDict()
for c in core:
    key = c[2][0]
    by_lang.setdefault(key, []).append(c)
for compiler, group in by_lang.items():
    sets = Counter(tuple(strip_io(c[2])) for c in group)
    report.append("core files compiled with %s: %d, distinct flag vectors (ignoring -o and source): %d"
                  % (compiler, len(group), len(sets)))

hs = find_compile("cores/esp32/HardwareSerial.cpp")
cmain = find_compile("cores/esp32/main.cpp")
gpio = find_compile("cores/esp32/esp32-hal-gpio.c")
smain = find_compile("src/main.cpp")
a, b = strip_io(hs[2]), strip_io(smain[2])
report.append("")
report.append("Diff core C++ (HardwareSerial.cpp) vs src/main.cpp (ignoring -o/source):")
report.append("  only in core: %s" % [x for x in a if x not in b])
report.append("  only in main: %s" % [x for x in b if x not in a])
common_a = [x for x in a if x in b]
common_b = [x for x in b if x in a]
report.append("  common args in same order: %s" % (common_a == common_b))
cc, cpp = strip_io(gpio[2]), strip_io(hs[2])
report.append("")
report.append("Diff core C (esp32-hal-gpio.c) vs core C++ (HardwareSerial.cpp):")
report.append("  only in C:   %s" % [x for x in cc if x not in cpp])
report.append("  only in C++: %s" % [x for x in cpp if x not in cc])
report.append("")
report.append("-DARDUINO_CORE_BUILD present per compile:")
for c in compiles:
    report.append("  %-5s %s" % ("-DARDUINO_CORE_BUILD" in c[2], rel_fw(c[1])))
report.append("")
for flag in ("-MMD", "-MD", "-MF", "-MP", "-g", "-ggdb", "-g3", "-flto", "-fno-lto", "-Werror", "-Wall", "-Wextra"):
    report.append("%-8s in core cpp: %s, core c: %s, main: %s, link: %s"
                  % (flag, flag in hs[2], flag in gpio[2], flag in smain[2], flag in link[1].split()))
write(os.path.join(FLAGS, "compile_flag_checks.txt"), "\n".join(report) + "\n")


# ---- 3. includes / defines ----
def includes(t):
    out = []
    for i, x in enumerate(t):
        if x.startswith("-I"):
            out.append(x[2:] if len(x) > 2 else t[i + 1])
        elif x in ("-iprefix", "-iwithprefix", "-iwithprefixbefore", "-isystem", "-idirafter", "-include"):
            out.append("%s %s" % (x, t[i + 1]))
    return out


def defines(t):
    return [x[2:] for x in t if x.startswith("-D")]


def emit_includes(name, title, c):
    inc = includes(c[2])
    body = ["# Include paths (-I and friends) in original order: %s" % title,
            "# Source: logs/build_verbose.log line %d" % c[0],
            "# Count: %d" % len(inc),
            "# Column 3: path relative to framework-arduinoespressif32 (if inside), else as in log",
            ""]
    for i, p in enumerate(inc, 1):
        body.append("%3d\t%s\t%s" % (i, p, rel_fw(p)))
    write(os.path.join(LISTS, name), "\n".join(body) + "\n")
    return inc


inc_core = emit_includes("includes_core.txt", "core C++ HardwareSerial.cpp", hs)
inc_core_c = includes(gpio[2])
inc_main = emit_includes("includes_main.txt", "sketch src/main.cpp", smain)
with open(os.path.join(LISTS, "includes_main.txt"), "a", encoding="utf-8", newline="\n") as fh:
    fh.write("\n# Comparison with includes_core.txt (HardwareSerial.cpp):\n")
    fh.write("# only in main: %s\n" % [x for x in inc_main if x not in inc_core])
    fh.write("# only in core: %s\n" % [x for x in inc_core if x not in inc_main])
    fh.write("# identical order of common entries: %s\n"
             % ([x for x in inc_main if x in inc_core] == [x for x in inc_core if x in inc_main]))
    fh.write("# core C (esp32-hal-gpio.c) include list identical to core C++: %s\n" % (inc_core_c == inc_core))

d_core, d_c, d_main = defines(hs[2]), defines(gpio[2]), defines(smain[2])
body = ["# Defines (-D) - core C++ (HardwareSerial.cpp), original order, count %d" % len(d_core)]
body += d_core
body += ["", "# Defines - core C++ alphabetical"] + sorted(d_core)
body += ["", "# Defines - core C (esp32-hal-gpio.c) identical to core C++: %s" % (d_c == d_core)]
body += ["", "# Defines - src/main.cpp, original order, count %d" % len(d_main)] + d_main
body += ["", "# Defines - src/main.cpp alphabetical"] + sorted(d_main)
body += ["", "# only in core: %s" % [x for x in d_core if x not in d_main],
         "# only in main: %s" % [x for x in d_main if x not in d_core]]
write(os.path.join(LISTS, "defines.txt"), "\n".join(body) + "\n")

# ---- 4. sources ----
body = ["# Compiled source files in log order (count %d)" % len(compiles),
        "# columns: log line, compiler, source relative to framework (or as in log)", ""]
for c in compiles:
    body.append("%d\t%s\t%s" % (c[0], c[2][0], rel_fw(c[1])))
write(os.path.join(LISTS, "compiled_sources_all.txt"), "\n".join(body) + "\n")

fw_core = os.path.join(FW, "cores", "esp32")
fw_var = os.path.join(FW, "variants", "nodemcu-32s")
compiled_rel = set(rel_fw(c[1]) for c in compiles)
body = ["# Inventory of cores/esp32 (recursive) and variants/nodemcu-32s",
        "# framework: %s" % FW, "# status: COMPILED / not-compiled", ""]
n_comp = n_not = 0
for root in (fw_core, fw_var):
    for dp, dn, fn in os.walk(root):
        dn.sort()
        for f in sorted(fn, key=str.lower):
            r = rel_fw(os.path.join(dp, f))
            st = "COMPILED" if r in compiled_rel else "not-compiled"
            if st == "COMPILED":
                n_comp += 1
            else:
                n_not += 1
            body.append("%s\t%s" % (st, r))
body.insert(3, "# compiled: %d, not compiled: %d" % (n_comp, n_not))
outside = [rel_fw(c[1]) for c in compiles
           if not rel_fw(c[1]).startswith(("cores/", "variants/"))]
body.append("")
body.append("# compiled files outside cores/ and variants/: %s" % outside)
write(os.path.join(LISTS, "core_sources.txt"), "\n".join(body) + "\n")

# ---- 2. link / ar / esptool / partitions ----
emit_cmd("link.txt", "Linker call firmware.elf", link[0], link[1])
write(os.path.join(FLAGS, "ar.txt"),
      "# Archiver / ranlib calls (verbatim)\n\n" +
      "\n\n".join("# log line %d\n%s" % (n, s) for n, s in ar_lines) + "\n")
for n, s in esptool_lines:
    if "bootloader" in s:
        emit_cmd("bootloader_cmd.txt", "bootloader.bin via esptool elf2image", n, s)
    else:
        emit_cmd("esptool_elf2image.txt", "firmware.bin via esptool elf2image", n, s)
for n, s in gen_part:
    emit_cmd("partitions_cmd.txt", "partitions.bin via gen_esp32part.py", n, s)

# structured link breakdown
lt = link[1].split()
cat = OrderedDict((k, []) for k in ("-T", "-L", "--wrap", "-u", "-l", "objects/archives (paths)", "other"))
for i, x in enumerate(lt):
    if i < 3:
        continue
    if x == "-T":
        continue
    if lt[i - 1] == "-T":
        cat["-T"].append(x)
    elif x.startswith("-T"):
        cat["-T"].append(x[2:])
    elif x.startswith("-L"):
        cat["-L"].append(x)
    elif x.startswith("-Wl,--wrap="):
        cat["--wrap"].append(x)
    elif x == "-u" or (i > 0 and lt[i - 1] == "-u"):
        if x != "-u":
            cat["-u"].append(x)
    elif x.startswith("-u") and len(x) > 2:
        cat["-u"].append(x[2:])
    elif x.startswith("-l"):
        cat["-l"].append(x)
    elif x.endswith((".o", ".a")) and not x.startswith("-"):
        cat["objects/archives (paths)"].append(x)
    else:
        cat["other"].append(x)
body = ["# Link command broken down by category (order preserved within category)",
        "# Source: logs/build_verbose.log line %d, compiler driver: %s, output: %s" % (link[0], lt[0], lt[2]), ""]
for k, v in cat.items():
    body.append("## %s (%d)" % (k, len(v)))
    body += v
    body.append("")
body += ["## Positional sequence (runs of -l collapsed)"]
run = []
for i, x in enumerate(lt):
    if x.startswith("-l"):
        run.append(x[2:])
        continue
    if run:
        body.append("  [%d x -l: %s ... %s]" % (len(run), run[0], run[-1]))
        run = []
    body.append("%4d  %s" % (i, x))
if run:
    body.append("  [%d x -l: %s ... %s]" % (len(run), run[0], run[-1]))
write(os.path.join(FLAGS, "link_breakdown.txt"), "\n".join(body) + "\n")

# ---- 9. libs in link order ----
lpaths = [x[2:] for x in lt if x.startswith("-L")]
sdk_lib = os.path.join(FW, "tools", "sdk", "esp32", "lib")
seen = Counter()
body = ["# -l libraries in link order (from link command, logs/build_verbose.log line %d)" % link[0],
        "# columns: position, -l name, occurrence#, resolved file (first -L dir containing lib<name>.a) or TOOLCHAIN/not found",
        ""]
plain = []
for pos, x in enumerate([y for y in lt if y.startswith("-l")], 1):
    name = x[2:]
    seen[name] += 1
    res = "TOOLCHAIN-or-not-in-L (no lib%s.a in -L dirs)" % name
    for d in lpaths:
        cand = os.path.join(d, "lib%s.a" % name)
        if not os.path.isabs(d):
            cand = os.path.join(PROJ, d, "lib%s.a" % name)
        if os.path.isfile(cand):
            res = rel_fw(cand)
            break
    mark = "" if seen[name] == 1 else "  DUPLICATE(#%d)" % seen[name]
    body.append("%d\t%s\t%d\t%s%s" % (pos, name, seen[name], res, mark))
    plain.append(name)
body.append("")
body.append("# total -l entries: %d, distinct: %d, names occurring more than once: %d"
            % (len(plain), len(seen), sum(1 for v in seen.values() if v > 1)))
body.append("# duplicates: " + ", ".join("%s x%d" % (k, v) for k, v in seen.items() if v > 1))
write(os.path.join(LISTS, "sdk_libs_link_order_annotated.txt"), "\n".join(body) + "\n")
write(os.path.join(LISTS, "sdk_libs_link_order.txt"), "\n".join(plain) + "\n")

print("compiles:", len(compiles), "link line:", link[0], "ar:", len(ar_lines),
      "esptool:", len(esptool_lines), "gen_part:", len(gen_part))
print("\n".join(report[:12]))
