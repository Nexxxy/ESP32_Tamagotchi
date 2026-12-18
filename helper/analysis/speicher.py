#!/usr/bin/env python
"""speicher.py - Speicheraufteilung der Firmware (Flash-Partitionen, App-Image, RAM) aus den Build-Artefakten.

Aufruf (Projekt-Root, aktivierte Umgebung):  uv run --project helper/analysis helper/analysis/speicher.py [Optionen]

Liest NUR vorhandene Artefakte von `bz build //src:image` (bazel-bin/src/firmware.elf, firmware.map, image/{bootloader,partitions,
firmware}.bin) und startet Bazel nicht selbst (ausser mit --build). Werkzeuge (size, nm) kommen aus dem gepinnten PlatformIO-Toolchain-
Ordner (ESP_TOOLCHAIN_BIN aus der Umgebung bzw. .env.local.ps1, sonst ~/.platformio/packages/toolchain-xtensa-esp32@<Pin aus
tools/pio-pins.yaml>/bin), nie ueber PATH. Nur Python-Standardbibliothek.

Optionen:
  --details          zusaetzlich Detailtabellen (Sektionen, Image-Segmente, Herkunft x Klasse, IDF-Bibliotheken, LUXEL-Objekte,
                     Strings, Top-Symbole, Summenpruefung)
  --out <ordner>     Markdown (speicher.md) und CSV-Dateien ablegen (Konsolenausgabe bleibt)
  --build            vorher `bz build //src:image` aufrufen (sonst nur Hinweis, wenn Artefakte fehlen/veraltet sind)
  --stale-ok         auch mit veralteten Artefakten (aelter als Quellen) rechnen
  --ascii            Baum mit ASCII-Zeichen (|-, `-) statt Linienzeichen
  --top-flash N      Zahl der groessten Flash-Symbole (Standard 15)
  --top-ram N        Zahl der groessten RAM-Symbole (Standard 10)
  --artifacts <dir>  Ordner mit firmware.elf/.map und image/ (Standard: bazel-bin/src bzw. _build/*/execroot/.../bin/src)

Zahlen: 1 KiB = 1024 Byte, eine Nachkommastelle, Dezimalkomma. Prozent: Tabellen/Baum nennen die Bezugsgroesse.
"""
import bisect
import os
import re
import struct
import subprocess
import sys
import time

import common as C

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
BUILD_CMD = r'.\bz.ps1 build //src:image'

SRC_EXT = ('.c', '.cc', '.cpp', '.h', '.hpp', '.s', '.S', '.ld', '.bazel', '.bzl', '.csv', '.inc')


# ---------------------------------------------------------------------------------------------------------------------
# Hilfen
# ---------------------------------------------------------------------------------------------------------------------

def kib(b, d=1):
    return C.fmt(b / 1024.0, d)


def pct(b, total):
    return (C.fmt(100.0 * b / total, 1) + ' %') if total else '-'


def die(msg, code=2):
    sys.stderr.write(msg.rstrip('\n') + '\n')
    sys.exit(code)


def hexs(n):
    return '0x%X' % n


# ---------------------------------------------------------------------------------------------------------------------
# Artefakte und Werkzeuge finden
# ---------------------------------------------------------------------------------------------------------------------

def find_artifacts(explicit):
    cands = []
    if explicit:
        cands.append(os.path.abspath(explicit))
    cands.append(os.path.join(ROOT, 'bazel-bin', 'src'))
    import glob
    gl = glob.glob(os.path.join(ROOT, '_build', '*', 'execroot', '_main', 'bazel-out', '*', 'bin', 'src'))
    gl.sort(key=lambda d: os.path.getmtime(os.path.join(d, 'firmware.elf')) if os.path.isfile(os.path.join(d, 'firmware.elf')) else 0,
            reverse=True)
    cands += gl
    for d in cands:
        need = [os.path.join(d, 'firmware.elf'), os.path.join(d, 'firmware.map'), os.path.join(d, 'image', 'bootloader.bin'),
                os.path.join(d, 'image', 'partitions.bin'), os.path.join(d, 'image', 'firmware.bin')]
        if all(os.path.isfile(p) for p in need):
            return d
    return None


def newest_source():
    """(mtime, pfad) der juengsten Quelldatei (src, h, libs ohne pIO-IDF, tools/esp/partitions.csv)."""
    best = (0.0, '')
    roots = [os.path.join(ROOT, 'src'), os.path.join(ROOT, 'h'), os.path.join(ROOT, 'libs')]
    for r in roots:
        for dp, dn, fn in os.walk(r):
            dn[:] = [d for d in dn if d not in ('pIO-IDF', '.git', 'examples')]
            for f in fn:
                if f.endswith(SRC_EXT) or f in ('BUILD.bazel',):
                    p = os.path.join(dp, f)
                    try:
                        t = os.path.getmtime(p)
                    except OSError:
                        continue
                    if t > best[0]:
                        best = (t, p)
    pc = os.path.join(ROOT, 'tools', 'esp', 'partitions.csv')
    if os.path.isfile(pc) and os.path.getmtime(pc) > best[0]:
        best = (os.path.getmtime(pc), pc)
    return best


def read_pin(name):
    p = os.path.join(ROOT, 'tools', 'pio-pins.yaml')
    if not os.path.isfile(p):
        return None
    for l in C.readFile(p).split('\n'):
        m = re.match(r'^\s*' + re.escape(name) + r'\s*:\s*"?([^"#]*)"?', l)
        if m:
            return m.group(1).strip()
    return None


def find_toolchain_bin():
    """Gepinnter Toolchain-bin-Ordner: ESP_TOOLCHAIN_BIN (Umgebung), sonst .env.local.ps1, sonst ~/.platformio nach tools/pio-pins.yaml."""
    cands = []
    if os.environ.get('ESP_TOOLCHAIN_BIN'):
        cands.append(os.environ['ESP_TOOLCHAIN_BIN'])
    envf = os.path.join(ROOT, '.env.local.ps1')
    if os.path.isfile(envf):
        m = re.search(r"\$env:ESP_TOOLCHAIN_BIN\s*=\s*'([^']+)'", C.readFile(envf))
        if m:
            cands.append(m.group(1))
    pin = read_pin('toolchain')  # espressif/toolchain-xtensa-esp32@8.4.0+2021r2-patch5
    if pin and '@' in pin:
        home = os.environ.get('PLATFORMIO_CORE_DIR') or os.path.join(os.path.expanduser('~'), '.platformio')
        cands.append(os.path.join(home, 'packages', 'toolchain-xtensa-esp32@' + pin.split('@', 1)[1], 'bin'))
    for d in cands:
        for ext in ('.exe', ''):
            if os.path.isfile(os.path.join(d, 'xtensa-esp32-elf-size' + ext)):
                return d, ext
    return None, None


# ---------------------------------------------------------------------------------------------------------------------
# Partitionstabelle, Images
# ---------------------------------------------------------------------------------------------------------------------

APP_SUB = {0x00: 'factory', 0x20: 'test'}
DATA_SUB = {0x00: 'ota', 0x01: 'phy', 0x02: 'nvs', 0x03: 'coredump', 0x04: 'nvs_keys', 0x05: 'efuse', 0x81: 'fat', 0x82: 'spiffs'}


def decode_partitions(path):
    b = open(path, 'rb').read()
    out = []
    md5 = None
    for i in range(0, len(b) - 31, 32):
        e = b[i:i + 32]
        if e[:2] == b'\xaa\x50':
            typ, sub, off, size = struct.unpack('<BBII', e[2:12])
            name = e[12:28].split(b'\0')[0].decode('ascii', 'replace')
            flags = struct.unpack('<I', e[28:32])[0]
            if typ == 0:
                tn = 'app'
                sn = 'factory' if sub == 0 else ('ota_%d' % (sub - 0x10) if 0x10 <= sub < 0x20 else APP_SUB.get(sub, hexs(sub)))
            else:
                tn = 'data' if typ == 1 else hexs(typ)
                sn = DATA_SUB.get(sub, hexs(sub) + ' (custom)')
            out.append({'name': name, 'type': tn, 'subtype': sn, 'sub': sub, 'offset': off, 'size': size, 'flags': flags})
        elif e[:2] == b'\xeb\xeb':
            md5 = e[16:32].hex()
            break
        elif e == b'\xff' * 32:
            break
    return out, md5, len(b)


def csv_partitions(path):
    out = []
    if not os.path.isfile(path):
        return out
    for l in C.readFile(path).split('\n'):
        l = l.split('#', 1)[0].strip()
        if not l:
            continue
        f = [x.strip() for x in l.split(',')]
        if len(f) >= 5:
            out.append({'name': f[0], 'offset': int(f[3], 0), 'size': int(f[4], 0)})
    return out


SEG_REGION = [
    (0x3F400000, 0x3F800000, 'DROM (Flash-Cache, rodata)'),
    (0x400D0000, 0x40400000, 'IROM (Flash-Cache, Code)'),
    (0x40080000, 0x400A0000, 'IRAM (Code im RAM)'),
    (0x3FFB0000, 0x40000000, 'DRAM (initialisierte Daten)'),
    (0x400C0000, 0x400C2000, 'RTC fast'),
    (0x50000000, 0x50002000, 'RTC slow'),
    (0x3FF80000, 0x3FF82000, 'RTC data'),
]


def seg_region(addr):
    for lo, hi, n in SEG_REGION:
        if lo <= addr < hi:
            return n
    return 'sonstige'


def parse_app_image(path):
    b = open(path, 'rb').read()
    if b[0] != 0xE9:
        die('firmware.bin: keine ESP-Image-Kennung (0xE9)')
    nseg = b[1]
    mode = {0: 'qio', 1: 'qout', 2: 'dio', 3: 'dout'}.get(b[2], str(b[2]))
    sz = {0: '1 MB', 1: '2 MB', 2: '4 MB', 3: '8 MB', 4: '16 MB'}.get(b[3] >> 4, str(b[3] >> 4))
    fr = {0: '40m', 1: '26m', 2: '20m', 0xF: '80m'}.get(b[3] & 0xF, str(b[3] & 0xF))
    hash_app = b[23]
    pos = 24
    segs = []
    for _ in range(nseg):
        addr, size = struct.unpack('<II', b[pos:pos + 8])
        segs.append({'addr': addr, 'size': size, 'region': seg_region(addr)})
        pos += 8 + size
    rest = len(b) - pos  # Padding + Pruefsumme (+ SHA-256)
    return {'size': len(b), 'segs': segs, 'mode': mode, 'flash_size': sz, 'freq': fr, 'hash': bool(hash_app), 'seg_count': nseg,
            'header': 24, 'seg_headers': 8 * nseg, 'tail': rest, 'payload': sum(s['size'] for s in segs)}


# ---------------------------------------------------------------------------------------------------------------------
# Linker-Map
# ---------------------------------------------------------------------------------------------------------------------

RE_OUT_ONE = re.compile(r'^(\.\S+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s*$')
RE_OUT_NAME = re.compile(r'^(\.\S+)\s*$')
RE_OUT_ADDR = re.compile(r'^\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s*$')
RE_IN_ONE = re.compile(r'^ (\.\S+|COMMON)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S.*?)\s*$')
RE_IN_NAME = re.compile(r'^ (\.\S+|COMMON)\s*$')
RE_IN_CONT = re.compile(r'^\s{16,}0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S.*?)\s*$')
RE_FILL = re.compile(r'^ \*fill\*\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)')
RE_REGION = re.compile(r'^(\S+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)(?:\s+(\S+))?\s*$')


def out_class(name):
    if name == '.flash.text':
        return 'flash_text'
    if name in ('.flash.rodata', '.flash.appdesc'):
        return 'rodata'
    if name.startswith('.iram0.') or name.startswith('.phyiram'):
        return 'iram'
    if name in ('.dram0.data', '.rtc.data', '.rtc.force_fast', '.rtc.force_slow') or name.startswith('.rtc.data'):
        return 'data'
    if name in ('.dram0.bss', '.noinit', '.rtc.bss', '.rtc_noinit', '.ext_ram.bss', '.ext_ram_noinit', '.iram0.bss') or name.startswith('.rtc.bss'):
        return 'bss'
    return 'other'


def in_kind(name, cls):
    """Art einer Eingabesektion: text, literal, rodata, str, data, bss, other."""
    n = name
    if re.search(r'\.str\d+\.\d+$', n) or n.startswith('.rodata.str'):
        return 'str'
    if n.startswith('.text'):
        return 'text'
    if n.startswith('.literal'):
        return 'literal'
    if n.startswith(('.rodata', '.srodata', '.sdata2')):
        return 'rodata'
    if n.startswith(('.data', '.sdata', '.dram')):
        return 'data'
    if n.startswith(('.bss', '.sbss', 'COMMON', '.dram1.bss')):
        return 'bss'
    if cls == 'flash_text' or cls == 'iram':
        return 'text'
    return 'other'


def parse_map(path):
    lines = open(path, encoding='utf-8', errors='replace').read().split('\n')
    i_mem = next(k for k, l in enumerate(lines) if l.startswith('Memory Configuration'))
    i_map = next(k for k, l in enumerate(lines) if l.startswith('Linker script and memory map'))
    regions = []
    for l in lines[i_mem + 3:i_map]:
        m = RE_REGION.match(l)
        if m and m.group(1) != '*default*':
            regions.append({'name': m.group(1), 'origin': int(m.group(2), 16), 'length': int(m.group(3), 16), 'attr': m.group(4) or ''})
    outsecs = []
    recs = []
    cur = None
    pend_out = None
    pend_in = None
    for l in lines[i_map + 1:]:
        if not l:
            pend_in = None
            continue
        if l[0] != ' ':
            pend_in = None
            pend_out = None
            m = RE_OUT_ONE.match(l)
            if m:
                cur = {'name': m.group(1), 'addr': int(m.group(2), 16), 'size': int(m.group(3), 16)}
                outsecs.append(cur)
                continue
            m = RE_OUT_NAME.match(l)
            if m:
                pend_out = m.group(1)
                cur = None
                continue
            cur = None if not l.startswith('.') else cur
            continue
        if pend_out:
            m = RE_OUT_ADDR.match(l)
            if m:
                cur = {'name': pend_out, 'addr': int(m.group(1), 16), 'size': int(m.group(2), 16)}
                outsecs.append(cur)
                pend_out = None
                continue
        if cur is None or cur['addr'] == 0:
            continue
        m = RE_FILL.match(l)
        if m:
            sz = int(m.group(2), 16)
            if sz:
                recs.append({'out': cur['name'], 'name': '*fill*', 'addr': int(m.group(1), 16), 'size': sz, 'obj': ''})
            continue
        m = RE_IN_ONE.match(l)
        if m:
            sz = int(m.group(3), 16)
            if sz:
                recs.append({'out': cur['name'], 'name': m.group(1), 'addr': int(m.group(2), 16), 'size': sz, 'obj': m.group(4)})
            pend_in = None
            continue
        m = RE_IN_NAME.match(l)
        if m:
            pend_in = m.group(1)
            continue
        if pend_in:
            m = RE_IN_CONT.match(l)
            if m:
                sz = int(m.group(2), 16)
                if sz:
                    recs.append({'out': cur['name'], 'name': pend_in, 'addr': int(m.group(1), 16), 'size': sz, 'obj': m.group(3)})
                pend_in = None
    return regions, outsecs, recs


# ---------------------------------------------------------------------------------------------------------------------
# Herkunft
# ---------------------------------------------------------------------------------------------------------------------

CAT_OWN = 'Eigener Code (src/)'
CAT_LUXEL = 'LUXEL (libs/LUXEL)'
CAT_LIBS = 'Eigene Libs (NexLogMonitor, WorldTime, ...)'
CAT_ARD = 'Arduino-Core (libs/arduino_esp32)'
CAT_IDF = 'ESP-IDF (SDK-Archive)'
CAT_TC = 'Toolchain (newlib, libstdc++, libgcc)'
CAT_NONE = 'Linker/Fuellbytes (ohne Objekt)'

IDF_GROUPS = [
    ('WLAN/Funk', ['esp_wifi', 'net80211', 'pp', 'core', 'coexist', 'mesh', 'wpa_supplicant', 'phy', 'rtc', 'esp_phy']),
    ('TCP/IP', ['lwip', 'esp_netif', 'tcpip_adapter', 'esp_eth']),
    ('Krypto (mbedTLS)', ['mbedtls_2', 'mbedtls', 'mbedcrypto', 'mbedx509']),
    ('Bluetooth', ['bt', 'btdm_app']),
    ('FreeRTOS', ['freertos']),
    ('libc/C++ (IDF-Anteil)', ['newlib', 'cxx', 'pthread']),
    ('Flash/NVS/Partition/Update', ['spi_flash', 'nvs_flash', 'app_update', 'bootloader_support', 'efuse']),
    ('System/Hardware/Treiber', ['esp_system', 'esp_hw_support', 'esp_common', 'esp_timer', 'esp_rom', 'soc', 'hal', 'xt_hal', 'heap', 'log',
                                 'driver', 'xtensa', 'esp_ipc', 'esp_pm', 'esp_event', 'vfs', 'espcoredump', 'esp_ringbuf', 'esp_diagnostics',
                                 'esp_lcd', 'esp_gdbstub']),
]
IDF_GROUP_OF = {lib: g for g, libs in IDF_GROUPS for lib in libs}


def classify(obj):
    """(Kategorie, Unterkategorie, Archiv/Objekt, Mitglied) aus dem Objektpfad der Map."""
    if not obj:
        return (CAT_NONE, '-', '-', '-')
    s = obj.replace('\\', '/')
    m = re.match(r'^(.*?)(?:\(([^()]*)\))?$', s)
    path, member = m.group(1), (m.group(2) or '')
    base = path.rsplit('/', 1)[-1]
    if 'pIO-IDF' in path:
        lib = re.sub(r'^lib|\.a$', '', base)
        return (CAT_IDF, IDF_GROUP_OF.get(lib, 'IDF sonstige'), base, member)
    if 'esp_toolchain' in path or 'xtensa-esp32-elf/lib' in path:
        if base.startswith('crt'):
            return (CAT_TC, 'crt (Startcode)', base, member)
        names = {'libc.a': 'newlib libc', 'libm.a': 'newlib libm', 'libstdc++.a': 'libstdc++', 'libgcc.a': 'libgcc'}
        return (CAT_TC, names.get(base, base), base, member)
    mm = re.search(r'/bin/(.+)$', path)
    rel = mm.group(1) if mm else path
    if rel.startswith('libs/LUXEL/'):
        return (CAT_LUXEL, 'LUXEL', base, member)
    if rel.startswith('libs/arduino_esp32/'):
        return (CAT_ARD, 'Arduino-Core', base, member)
    if rel.startswith('libs/'):
        lib = rel.split('/')[1]
        return (CAT_LIBS, 'libs/' + lib + (' (Adapter)' if base == 'libesp32.a' else ''), base, member)
    if rel.startswith('src/_objs/app/'):
        return (CAT_OWN, 'src/ (app, main, commands, gameplay, timekeeping)', base, member)
    if rel.startswith('src/'):
        parts = rel.split('/')
        if parts[1] == 'core' and len(parts) > 2:
            return (CAT_OWN, 'src/core/' + parts[2], base, member)
        return (CAT_OWN, 'src/' + parts[1], base, member)
    return (CAT_NONE, rel, base, member)


# ---------------------------------------------------------------------------------------------------------------------
# Werkzeugaufrufe
# ---------------------------------------------------------------------------------------------------------------------

def run_tool(tcbin, ext, tool, args):
    exe = os.path.join(tcbin, 'xtensa-esp32-elf-' + tool + ext)
    r = subprocess.run([exe] + args, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding='utf-8', errors='replace')
    if r.returncode != 0:
        die('%s fehlgeschlagen: %s' % (tool, r.stderr.strip()))
    return r.stdout


def size_sections(tcbin, ext, elf):
    out = run_tool(tcbin, ext, 'size', ['-A', elf])
    res = []
    for l in out.split('\n'):
        m = re.match(r'^(\S+)\s+(\d+)\s+(\d+)\s*$', l)
        if m and m.group(1) != 'Total':
            res.append({'name': m.group(1), 'size': int(m.group(2)), 'addr': int(m.group(3))})
    return res


def nm_symbols(tcbin, ext, elf):
    out = run_tool(tcbin, ext, 'nm', ['-S', '-C', '--defined-only', elf])
    syms = []
    for l in out.split('\n'):
        p = l.split(None, 3)
        if len(p) < 4 or len(p[0]) != 8 or len(p[1]) != 8:
            continue
        try:
            addr = int(p[0], 16)
            size = int(p[1], 16)
        except ValueError:
            continue
        if size and p[2] in 'TtWwDdBbRrVvSsGgNn':
            syms.append({'addr': addr, 'size': size, 'type': p[2], 'name': p[3]})
    return syms


# ---------------------------------------------------------------------------------------------------------------------
# Baum-Darstellung
# ---------------------------------------------------------------------------------------------------------------------

class Node:
    def __init__(self, label, value=None, extra='', children=None):
        self.label = label
        self.value = value  # Byte oder None
        self.extra = extra
        self.children = children if children is not None else []


def render_tree(root, ascii_only):
    T, L, V, S = ('|- ', '`- ', '|  ', '   ') if ascii_only else ('├─ ', '└─ ', '│  ', '   ')
    rows = []

    def walk(n, prefix, is_last, is_root):
        if is_root:
            rows.append((n.label, n))
            child_prefix = ''
        else:
            rows.append((prefix + (L if is_last else T) + n.label, n))
            child_prefix = prefix + (S if is_last else V)
        for i, c in enumerate(n.children):
            walk(c, child_prefix, i == len(n.children) - 1, False)
    walk(root, '', True, True)
    w = min(max(len(r[0]) for r in rows), 78)
    out = []
    for text, n in rows:
        v = (kib(n.value) + ' KiB').rjust(13) if n.value is not None else ' ' * 13
        out.append('%s  %s  %s' % (text.ljust(w), v, n.extra))
    return out


# ---------------------------------------------------------------------------------------------------------------------
# Hauptprogramm
# ---------------------------------------------------------------------------------------------------------------------

def main(argv):
    opt = C.parseArgs(argv, {
        'details': {'flag': True}, 'out': {}, 'build': {'flag': True}, 'stale-ok': {'flag': True}, 'ascii': {'flag': True},
        'top-flash': {'def': 15, 'num': True}, 'top-ram': {'def': 10, 'num': True},
        'artifacts': {}, 'help': {'flag': True},
    })
    if opt['help']:
        print(__doc__)
        return
    try:
        sys.stdout.reconfigure(encoding='utf-8')
    except Exception:
        pass
    t0 = time.time()

    if opt['build']:
        print('Baue //src:image (bz build) ...')
        pw = 'pwsh' if subprocess.run(['where', 'pwsh'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0 else 'powershell'
        r = subprocess.run([pw, '-NoProfile', '-Command', '. .\\start_env.ps1; ' + BUILD_CMD], cwd=ROOT)
        if r.returncode != 0:
            die('Build fehlgeschlagen (Exit %d).' % r.returncode, 3)

    art = find_artifacts(opt['artifacts'])
    if not art:
        die('Build-Artefakte fehlen (firmware.elf, firmware.map, image/*.bin unter bazel-bin/src bzw. _build).\n'
            'Zuerst bauen:  ' + BUILD_CMD + '   (oder dieses Skript mit --build).')
    elf = os.path.join(art, 'firmware.elf')
    mapf = os.path.join(art, 'firmware.map')
    img = os.path.join(art, 'image')
    fw_bin = os.path.join(img, 'firmware.bin')
    t_bin = os.path.getmtime(fw_bin)
    t_src, p_src = newest_source()
    stale = t_src > t_bin
    if stale and not opt['stale-ok']:
        die('Build-Artefakte sind aelter als die Quellen (firmware.bin %s, juengste Quelle %s: %s).\n'
            'Neu bauen:  %s   (oder dieses Skript mit --build; mit --stale-ok trotzdem rechnen).'
            % (time.strftime('%Y-%m-%d %H:%M:%S', time.localtime(t_bin)), time.strftime('%Y-%m-%d %H:%M:%S', time.localtime(t_src)),
               os.path.relpath(p_src, ROOT), BUILD_CMD))
    tcbin, ext = find_toolchain_bin()
    if not tcbin:
        die('Xtensa-Toolchain (size/nm) nicht gefunden: ESP_TOOLCHAIN_BIN (start_env.ps1 / .env.local.ps1) oder ~/.platformio/packages/'
            'toolchain-xtensa-esp32@<Pin aus tools/pio-pins.yaml>. Einrichtung: .\\setup.ps1')

    # --- Daten laden
    parts, md5, ptsz = decode_partitions(os.path.join(img, 'partitions.bin'))
    csvp = csv_partitions(os.path.join(ROOT, 'tools', 'esp', 'partitions.csv'))
    csv_ok = [(p['name'], p['offset'], p['size']) for p in parts] == [(p['name'], p['offset'], p['size']) for p in csvp] if csvp else None
    boot_sz = os.path.getsize(os.path.join(img, 'bootloader.bin'))
    pt_file = os.path.getsize(os.path.join(img, 'partitions.bin'))
    ai = parse_app_image(fw_bin)
    flash_total = {'1 MB': 1, '2 MB': 2, '4 MB': 4, '8 MB': 8, '16 MB': 16}.get(ai['flash_size'], 4) * 1024 * 1024
    regions, outsecs, recs = parse_map(mapf)
    secs = size_sections(tcbin, ext, elf)
    syms = nm_symbols(tcbin, ext, elf)

    for r in recs:
        r['cls'] = out_class(r['out'])
        r['kind'] = 'fill' if r['name'] == '*fill*' else in_kind(r['name'], r['cls'])
        r['cat'], r['sub'], r['arch'], r['member'] = classify(r['obj'])
        if r['kind'] == 'fill':
            r['cat'], r['sub'] = CAT_NONE, 'Fuellbytes (Alignment)'
    outd = {o['name']: o for o in outsecs}
    assigned = {}
    for r in recs:
        assigned[r['out']] = assigned.get(r['out'], 0) + r['size']

    # --- Summen je Klasse
    cls_size = {}
    for o in outsecs:
        if o['addr'] and o['size']:
            cls_size[out_class(o['name'])] = cls_size.get(out_class(o['name']), 0) + o['size']
    in_image = sum(cls_size.get(k, 0) for k in ('flash_text', 'rodata', 'iram', 'data'))
    dram_static = cls_size.get('data', 0) + cls_size.get('bss', 0)

    def csum(pred):
        return sum(r['size'] for r in recs if pred(r))

    # Aggregation je Kategorie/Unterkategorie
    def agg(keyf, pred=lambda r: True):
        d = {}
        for r in recs:
            if not pred(r):
                continue
            k = keyf(r)
            e = d.setdefault(k, {'flash_text': 0, 'iram': 0, 'rodata': 0, 'data': 0, 'bss': 0, 'other': 0, 'str': 0, 'text': 0, 'literal': 0})
            e[r['cls']] += r['size']
            if r['kind'] == 'str':
                e['str'] += r['size']
            if r['cls'] in ('flash_text', 'iram'):
                if r['kind'] == 'literal':
                    e['literal'] += r['size']
                else:
                    e['text'] += r['size']
        return d

    by_cat = agg(lambda r: r['cat'])
    by_sub = agg(lambda r: (r['cat'], r['sub']))
    by_arch = agg(lambda r: (r['cat'], r['sub'], r['arch']))
    luxel_obj = agg(lambda r: r['member'], lambda r: r['cat'] == CAT_LUXEL)
    ard_obj = agg(lambda r: r['member'], lambda r: r['cat'] == CAT_ARD)

    def img_of(e):
        return e['flash_text'] + e['iram'] + e['rodata'] + e['data']

    # --- Ausgabe sammeln
    L = []
    P = L.append
    now = time.strftime('%Y-%m-%d %H:%M:%S')
    P('# Speicheraufteilung der Firmware')
    P('')
    P('Stand: %s | Artefakte: %s (firmware.bin vom %s)%s' % (now, os.path.relpath(art, ROOT) if art.startswith(ROOT) else art,
                                                              time.strftime('%Y-%m-%d %H:%M:%S', time.localtime(t_bin)),
                                                              ' | VERALTET (--stale-ok)' if stale else ''))
    P('Zahlen in KiB (1 KiB = 1024 Byte), Dezimalkomma. Quelle: firmware.map, firmware.elf (size/nm), *.bin. Details: --details, Ablage: --out <ordner>.')
    P('')

    # === Flash-Baum
    P('## Flash-Aufteilung (%s, %s %s)' % (ai['flash_size'], ai['mode'], ai['freq']))
    P('')
    P('```')
    root = Node('Flash %s' % ai['flash_size'], flash_total, '100,0 % Flash')

    def fp(b):
        return pct(b, flash_total) + ' Flash'

    # Layout: Bereiche in Adressordnung
    boot_off = 0x1000
    pt_off = 0x8000  # partition table offset (image rule, tools/esp/image.bzl)
    layout = [(0, boot_off, 'reserviert (vor Bootloader)', None)]
    layout.append((boot_off, pt_off - boot_off, 'Bootloader', ('bootloader.bin', boot_sz)))
    layout.append((pt_off, 0x1000, 'Partitionstabelle', ('partitions.bin', pt_file)))
    app_node = None
    cursor = pt_off + 0x1000
    pl = sorted(parts, key=lambda p: p['offset'])
    items = []
    for p in pl:
        if p['offset'] > cursor:
            items.append((cursor, p['offset'] - cursor, 'frei (nicht in der Tabelle)', None))
        items.append((p['offset'], p['size'], p, None))
        cursor = p['offset'] + p['size']
    if cursor < flash_total:
        items.append((cursor, flash_total - cursor, 'frei (nicht in der Tabelle)', None))
    for off, size, what, extra in layout + items:
        if isinstance(what, dict):
            p = what
            label = '%s  %s  %s (%s/%s)' % (hexs(off).ljust(8), p['name'].ljust(9), 'Partition', p['type'], p['subtype'])
            n = Node(label, size, fp(size))
            if p['type'] == 'app':
                app_node = n
                n.app = p
            root.children.append(n)
        else:
            label = '%s  %s' % (hexs(off).ljust(8), what)
            ex = fp(size)
            if extra:
                ex += '   | %s belegt %s KiB = %s' % (extra[0], kib(extra[1]), pct(extra[1], size))
            root.children.append(Node(label, size, ex))
    # App-Partition ausfuellen
    if app_node is not None:
        part = app_node.app
        psz = part['size']
        used = ai['size']
        app_node.extra += '   | firmware.bin belegt %s KiB = %s der Partition, frei %s KiB' % (kib(used), pct(used, psz), kib(psz - used))

        def ap(b):
            return '%s Part. | %s Image' % (pct(b, psz), pct(b, used))

        # Art
        art_node = Node('Image nach Art (firmware.bin)', used, ap(used))
        art_node.children.append(Node('Code im Flash-Cache (.flash.text)', cls_size.get('flash_text', 0), ap(cls_size.get('flash_text', 0))))
        art_node.children.append(Node('Code fuer IRAM (.iram0.*, .phyiram, im Flash abgelegt)', cls_size.get('iram', 0), ap(cls_size.get('iram', 0))))
        ro = cls_size.get('rodata', 0)
        rn = Node('Konstanten (.flash.rodata + .flash.appdesc)', ro, ap(ro))
        str_tot = csum(lambda r: r['kind'] == 'str' and r['cls'] == 'rodata')
        rn.children.append(Node('davon String-Literale (*.str1.*)', str_tot, ap(str_tot)))
        art_node.children.append(rn)
        art_node.children.append(Node('Initialisierte Daten (.dram0.data, .rtc.*, im Flash abgelegt)', cls_size.get('data', 0), ap(cls_size.get('data', 0))))
        ovh = used - ai['payload']
        art_node.children.append(Node('Image-Kopf, Segment-Koepfe, Padding, Pruefsumme, SHA-256', ovh, ap(ovh)))
        diff = ai['payload'] - in_image
        art_node.children.append(Node('Differenz Map-Sektionen zu Image-Segmenten', diff, ap(diff)))
        app_node.children.append(art_node)

        # Herkunft
        h = Node('Herkunft (Anteile am Image, aus der Linker-Map)', in_image, ap(in_image))
        order = [CAT_OWN, CAT_LUXEL, CAT_LIBS, CAT_ARD, CAT_IDF, CAT_TC, CAT_NONE]
        cats = sorted([c for c in by_cat if img_of(by_cat[c]) > 0], key=lambda c: -img_of(by_cat[c]))
        for c in cats:
            e = by_cat[c]
            cn = Node(c, img_of(e), ap(img_of(e)) + '   | Code %s | rodata %s (Strings %s) | Daten %s' % (
                kib(e['flash_text'] + e['iram']), kib(e['rodata']), kib(e['str']), kib(e['data'])))
            subs = sorted([k for k in by_sub if k[0] == c and img_of(by_sub[k]) > 0], key=lambda k: -img_of(by_sub[k]))
            if c in (CAT_LUXEL, CAT_ARD):
                members = luxel_obj if c == CAT_LUXEL else ard_obj
                shown = sorted([m for m in members if img_of(members[m]) > 0], key=lambda k: -img_of(members[k]))
                top = shown if c == CAT_LUXEL else shown[:8]
                for m in top:
                    e2 = members[m]
                    cn.children.append(Node(m or '(?)', img_of(e2), ap(img_of(e2)) + '   | Code %s | rodata %s (Strings %s) | Daten %s' % (
                        kib(e2['flash_text'] + e2['iram']), kib(e2['rodata']), kib(e2['str']), kib(e2['data']))))
                rest = sum(img_of(members[m]) for m in shown[len(top):])
                if rest:
                    cn.children.append(Node('weitere %d Objekte' % (len(shown) - len(top)), rest, ap(rest)))
            elif c == CAT_NONE:
                pass
            else:
                for k in subs:
                    e2 = by_sub[k]
                    sn = Node(k[1], img_of(e2), ap(img_of(e2)) + '   | Code %s | rodata %s (Strings %s) | Daten %s' % (
                        kib(e2['flash_text'] + e2['iram']), kib(e2['rodata']), kib(e2['str']), kib(e2['data'])))
                    if c == CAT_IDF:
                        libs = sorted([a for a in by_arch if a[0] == c and a[1] == k[1] and img_of(by_arch[a]) > 0],
                                      key=lambda a: -img_of(by_arch[a]))
                        for a in libs:
                            e3 = by_arch[a]
                            sn.children.append(Node(a[2], img_of(e3), ap(img_of(e3))))
                    cn.children.append(sn)
            h.children.append(cn)
        merge_diff = in_image - sum(img_of(by_cat[c]) for c in by_cat)
        if merge_diff:
            h.children.append(Node('Korrektur Linker-Merge (String-Literale, Map zaehlt vor dem Zusammenfuehren)',
                                   merge_diff, ap(merge_diff)))
        app_node.children.append(h)
    P('\n'.join(render_tree(root, opt['ascii'])))
    P('```')
    P('')

    # === RAM-Baum
    P('## RAM (statisch, aus der Linker-Map; Heap zur Laufzeit nicht enthalten)')
    P('')
    P('```')
    reg = {r['name']: r for r in regions}
    dseg = reg.get('dram0_0_seg')
    iseg = reg.get('iram0_0_seg')
    dlen = dseg['length'] if dseg else dram_static
    ilen = iseg['length'] if iseg else cls_size.get('iram', 0)
    rtc_total = sum(o['size'] for o in outsecs if o['addr'] and o['size'] and o['name'].startswith('.rtc'))
    ram_root = Node('Statisches RAM (DRAM + IRAM-Code + RTC)', dram_static + cls_size.get('iram', 0) + rtc_total, '')

    def rp(b, base):
        return pct(b, base)

    dn = Node('DRAM (.dram0.data + .dram0.bss)  Segment dram0_0_seg %s KiB' % kib(dlen), dram_static,
              '%s des Segments, frei fuer Heap/Stack bis Segmentende: %s KiB' % (pct(dram_static, dlen), kib(dlen - dram_static)))
    for cl, title in (('data', 'initialisierte Daten (.dram0.data)'), ('bss', 'nullinitialisiert (.dram0.bss)')):
        tot = csum(lambda r: r['cls'] == cl and r['out'].startswith('.dram0'))
        if not tot:
            continue
        n = Node(title, tot, rp(tot, dlen) + ' Segment')
        d = agg(lambda r: (r['cat'], r['sub']), lambda r: r['cls'] == cl and r['out'].startswith('.dram0'))
        for k in sorted(d, key=lambda k: -d[k][cl]):
            if d[k][cl]:
                n.children.append(Node('%s: %s' % (k[0].split(' (')[0], k[1]) if k[0] != CAT_IDF else 'ESP-IDF: ' + k[1], d[k][cl],
                                       rp(d[k][cl], dlen) + ' Segment'))
        dn.children.append(n)
    ram_root.children.append(dn)
    iram_used = cls_size.get('iram', 0)
    inn = Node('IRAM (Code .iram0.text/.vectors/.phyiram)  Segment iram0_0_seg %s KiB' % kib(ilen), iram_used,
               '%s des Segments, frei: %s KiB (Code stammt aus dem Flash-Image)' % (pct(iram_used, ilen), kib(ilen - iram_used)))
    d = agg(lambda r: (r['cat'], r['sub']), lambda r: r['cls'] == 'iram')
    for k in sorted(d, key=lambda k: -d[k]['iram']):
        inn.children.append(Node('%s: %s' % (k[0].split(' (')[0], k[1]) if k[0] != CAT_IDF else 'ESP-IDF: ' + k[1], d[k]['iram'], rp(d[k]['iram'], ilen) + ' Segment'))
    ram_root.children.append(inn)
    if rtc_total:
        ram_root.children.append(Node('RTC (.rtc.*, .rtc_noinit)', rtc_total, ''))
    P('\n'.join(render_tree(ram_root, opt['ascii'])))
    P('```')
    P('Bezug der Prozentwerte: Segmentlaenge laut Linker (Memory Configuration). Nicht enthalten: Heap-Belegung, Stacks der Tasks, WLAN-/BT-Puffer zur Laufzeit.')
    P('')

    # === Details
    csv_out = {}
    if opt['details'] or opt['out']:
        D = []
        Q = D.append
        Q('## Details')
        Q('')
        Q('### Partitionstabelle (aus partitions.bin; %s)' % ('stimmt mit tools/esp/partitions.csv ueberein' if csv_ok else
                                                              ('WEICHT von tools/esp/partitions.csv AB' if csv_ok is False else 'CSV nicht gefunden')))
        Q('')
        rows = []
        csvrows = [['name', 'type', 'subtype', 'offset', 'size_bytes', 'size_kib']]
        rows.append(['(Bootloader)', 'bootloader', '-', hexs(boot_off), str(boot_sz) + ' (Datei)', kib(boot_sz)])
        csvrows.append(['bootloader', 'bootloader', '-', hexs(boot_off), boot_sz, kib(boot_sz)])
        rows.append(['(Partitionstabelle)', 'ptable', '-', hexs(pt_off), str(pt_file) + ' (Datei)', kib(pt_file)])
        csvrows.append(['partitiontable', 'ptable', '-', hexs(pt_off), pt_file, kib(pt_file)])
        for p in pl:
            rows.append([p['name'], p['type'], p['subtype'], hexs(p['offset']), str(p['size']), kib(p['size'])])
            csvrows.append([p['name'], p['type'], p['subtype'], hexs(p['offset']), p['size'], kib(p['size'])])
        Q(C.mdTable(['Name', 'Typ', 'Subtyp', 'Offset', 'Groesse (Byte)', 'Groesse (KiB)'], rows))
        csv_out['partitionen.csv'] = csvrows
        app = [p for p in pl if p['type'] == 'app']
        if app:
            Q('App-Partition `%s` %s Byte (%s KiB); firmware.bin %d Byte (%s KiB) = %s; frei %s KiB. MD5-Eintrag der Tabelle: %s.' % (
                app[0]['name'], app[0]['size'], kib(app[0]['size']), ai['size'], kib(ai['size']), pct(ai['size'], app[0]['size']),
                kib(app[0]['size'] - ai['size']), md5 or '-'))
        Q('')
        Q('### firmware.bin: Image-Segmente (Header: %d Segmente, %s, %s, %s, SHA-256 %s)' % (ai['seg_count'], ai['flash_size'], ai['mode'], ai['freq'],
                                                                                            'angehaengt' if ai['hash'] else 'nein'))
        Q('')
        rows = [[hexs(s['addr']), s['region'], str(s['size']), kib(s['size']), pct(s['size'], ai['size'])] for s in ai['segs']]
        rows.append(['-', 'Header (24) + Segment-Koepfe (8 je Segment)', str(ai['header'] + ai['seg_headers']), kib(ai['header'] + ai['seg_headers']), '-'])
        rows.append(['-', 'Padding + Pruefsumme + SHA-256', str(ai['tail']), kib(ai['tail']), '-'])
        rows.append(['-', 'Summe firmware.bin', str(ai['size']), kib(ai['size']), '100,0 %'])
        Q(C.mdTable(['Ladeadresse', 'Region', 'Byte', 'KiB', '% Image'], rows))
        csv_out['image_segmente.csv'] = [['addr', 'region', 'bytes', 'kib']] + [[hexs(s['addr']), s['region'], s['size'], kib(s['size'])] for s in ai['segs']]

        Q('### Memory Configuration (Linker)')
        Q('')
        Q(C.mdTable(['Region', 'Start', 'Laenge (Byte)', 'Laenge (KiB)', 'Attribute'],
                    [[r['name'], hexs(r['origin']), str(r['length']), kib(r['length']), r['attr']] for r in regions]))
        Q('### ELF-Sektionen (size -A, nur geladene mit Adresse; Debug/.xt.* weggelassen)')
        Q('')
        rows = []
        for s in secs:
            if s['addr'] == 0 or s['size'] == 0 and False:
                continue
            rows.append([s['name'], hexs(s['addr']), str(s['size']), kib(s['size']), out_class(s['name'])])
        Q(C.mdTable(['Sektion', 'Adresse', 'Byte', 'KiB', 'Klasse'], rows))
        csv_out['sektionen.csv'] = [['section', 'addr', 'bytes', 'kib', 'class']] + [[r[0], r[1], r[2], r[3], r[4]] for r in rows]
        Q('Flash-Image gesamt (Code + IRAM-Code + rodata + init. Daten): %d Byte = %s KiB; statisches DRAM (data + bss): %d Byte = %s KiB; IRAM-Code: %d Byte = %s KiB.' % (
            in_image, kib(in_image), dram_static, kib(dram_static), cls_size.get('iram', 0), kib(cls_size.get('iram', 0))))
        Q('')
        Q('### Summenpruefung Map gegen ELF')
        Q('')
        rows = []
        for o in outsecs:
            if o['addr'] and o['size']:
                a = assigned.get(o['name'], 0)
                rows.append([o['name'], out_class(o['name']), str(o['size']), str(a), str(o['size'] - a)])
        Q(C.mdTable(['Ausgabesektion', 'Klasse', 'Groesse', 'Eingabesektionen+Fill', 'Differenz (negativ = Mehrfachzaehlung beim String-Merge)'], rows))
        csv_out['summenpruefung.csv'] = [['output_section', 'class', 'size', 'assigned', 'unassigned']] + rows

        def tab_head(first):
            return [first, 'Flash-Image KiB', 'Code (Flash+IRAM) KiB', 'davon Literal-Pools KiB', 'rodata KiB', 'davon Strings KiB', 'Init-Daten KiB', 'bss KiB',
                    'DRAM stat. KiB', '% Image']

        def tab_row(label, e):
            return [label, kib(img_of(e)), kib(e['flash_text'] + e['iram']), kib(e['literal']), kib(e['rodata']), kib(e['str']), kib(e['data']), kib(e['bss']),
                    kib(e['data'] + e['bss']), pct(img_of(e), in_image)]

        def csv_row(label, e):
            return [label, img_of(e), e['flash_text'] + e['iram'], e['literal'], e['rodata'], e['str'], e['data'], e['bss'], e['data'] + e['bss']]

        Q('### Herkunft (Eingabesektionen aus der Linker-Map)')
        Q('')
        rows = [tab_row(c, by_cat[c]) for c in sorted(by_cat, key=lambda c: -(img_of(by_cat[c]) + by_cat[c]['bss']))]
        tot = {k: sum(by_cat[c][k] for c in by_cat) for k in ('flash_text', 'iram', 'rodata', 'data', 'bss', 'str', 'literal')}
        rows.append(tab_row('Summe', tot))
        Q(C.mdTable(tab_head('Kategorie'), rows))
        Q('')
        subs = sorted(by_sub, key=lambda k: -(img_of(by_sub[k]) + by_sub[k]['bss']))
        Q(C.mdTable(tab_head('Kategorie: Unterkategorie'), [tab_row(k[0].split(' (')[0] + ': ' + k[1], by_sub[k]) for k in subs]))
        csv_out['herkunft.csv'] = [['kategorie', 'unterkategorie', 'flash_image', 'code', 'literal', 'rodata', 'strings', 'init_daten', 'bss', 'dram_statisch']] + \
            [[k[0], k[1]] + csv_row('', by_sub[k])[1:] for k in subs]
        Q('')
        Q('### ESP-IDF je Archiv')
        Q('')
        ia = sorted([a for a in by_arch if a[0] == CAT_IDF], key=lambda a: -(img_of(by_arch[a]) + by_arch[a]['bss']))
        Q(C.mdTable(tab_head('Archiv (Gruppe)'), [tab_row('%s (%s)' % (a[2], a[1]), by_arch[a]) for a in ia]))
        csv_out['idf_archive.csv'] = [['gruppe', 'archiv', 'flash_image', 'code', 'literal', 'rodata', 'strings', 'init_daten', 'bss', 'dram_statisch']] + \
            [[a[1], a[2]] + csv_row('', by_arch[a])[1:] for a in ia]
        Q('')
        Q('### Eigene Archive/Objekte (src, libs, Arduino-Core je Archiv)')
        Q('')
        oa = sorted([a for a in by_arch if a[0] in (CAT_OWN, CAT_LIBS, CAT_ARD, CAT_TC)], key=lambda a: -(img_of(by_arch[a]) + by_arch[a]['bss']))
        Q(C.mdTable(tab_head('Archiv (Unterkategorie)'), [tab_row('%s (%s)' % (a[2], a[1]), by_arch[a]) for a in oa]))
        Q('')
        Q('### LUXEL je Objekt (Mitglied von libLUXEL.a)')
        Q('')
        lo = sorted(luxel_obj, key=lambda m: -(img_of(luxel_obj[m]) + luxel_obj[m]['bss']))
        Q(C.mdTable(tab_head('Objekt'), [tab_row(m, luxel_obj[m]) for m in lo]))
        csv_out['luxel_objekte.csv'] = [['objekt', 'flash_image', 'code', 'literal', 'rodata', 'strings', 'init_daten', 'bss', 'dram_statisch']] + \
            [csv_row(m, luxel_obj[m]) for m in lo]
        Q('')
        Q('### Strings (Eingabesektionen `*.str1.*` / `.rodata.str*`, in .flash.rodata)')
        Q('')
        sd = agg(lambda r: (r['cat'], r['sub']), lambda r: r['kind'] == 'str')
        srows = [[k[0].split(' (')[0] + ': ' + k[1], str(sd[k]['str']), kib(sd[k]['str']), kib(sd[k]['rodata']), kib(sd[k]['data'] + sd[k]['bss'] + sd[k]['iram']),
                  pct(sd[k]['str'], cls_size.get('rodata', 1))] for k in sorted(sd, key=lambda k: -sd[k]['str'])]
        stot = sum(v['str'] for v in sd.values())
        srows.append(['Summe', str(stot), kib(stot), kib(sum(v['rodata'] for v in sd.values())),
                      kib(sum(v['data'] + v['bss'] + v['iram'] for v in sd.values())), pct(stot, cls_size.get('rodata', 1))])
        Q(C.mdTable(['Herkunft', 'Byte', 'KiB', 'davon in .flash.rodata KiB', 'davon im RAM-Data KiB', '% von .flash.rodata (Summe)'], srows))
        csv_out['strings.csv'] = [['herkunft', 'bytes', 'kib', 'flash_rodata_kib', 'ram_data_kib']] + [[r[0], r[1], r[2], r[3], r[4]] for r in srows]
        Q('Methode: Summe der Eingabesektionen, die der Compiler fuer Zeichenketten-Literale anlegt (`.rodata.<Funktion>.str1.1/.4`, `.rodata.str1.*`). Der Linker fuehrt gleiche '
          'Literale zusammen (Mehrfachzaehlung in der Map moeglich, siehe Summenpruefung: .flash.rodata -580 Byte); die Map rechnet sie je Eingabesektion dem Objekt zu, das sie '
          'mitbringt. Benannte const-char-Arrays (`.rodata.<name>`) und Literale in IRAM-Dateien (landen in .dram0.data) sind nur dort enthalten, wo angegeben.')
        Q('')

        # Top-Symbole
        starts = sorted([(r['addr'], r['addr'] + r['size'], r) for r in recs if r['kind'] != 'fill'], key=lambda t: t[0])
        keys = [t[0] for t in starts]

        def origin_of(addr):
            i = bisect.bisect_right(keys, addr) - 1
            while i >= 0 and i >= bisect.bisect_right(keys, addr) - 4:
                if starts[i][0] <= addr < starts[i][1]:
                    r = starts[i][2]
                    return r
                i -= 1
            return None

        outs_sorted = sorted([o for o in outsecs if o['addr'] and o['size']], key=lambda o: o['addr'])
        okeys = [o['addr'] for o in outs_sorted]

        def out_of(addr):
            i = bisect.bisect_right(okeys, addr) - 1
            if i >= 0 and outs_sorted[i]['addr'] <= addr < outs_sorted[i]['addr'] + outs_sorted[i]['size']:
                return outs_sorted[i]['name']
            return None

        flash_syms, ram_syms = [], []
        for s in syms:
            on = out_of(s['addr'])
            if on is None:
                continue
            cl = out_class(on)
            s['out'] = on
            r = origin_of(s['addr'])
            s['origin'] = ('%s / %s%s' % (r['cat'].split(' (')[0], r['sub'], (' / ' + r['member']) if r['member'] and r['cat'] in (CAT_LUXEL, CAT_IDF) else '')) if r else '?'
            if cl in ('flash_text', 'rodata', 'iram', 'data'):
                flash_syms.append(s)
            if cl in ('data', 'bss') and on.startswith(('.dram0', '.rtc', '.noinit')):
                ram_syms.append(s)
        flash_syms.sort(key=lambda s: -s['size'])
        ram_syms.sort(key=lambda s: -s['size'])

        def symrows(lst, n):
            return [[str(i + 1), s['name'][:90], str(s['size']), kib(s['size']), s['out'], s['origin']] for i, s in enumerate(lst[:n])]

        Q('### Groesste %d Symbole im Flash-Image (nm -S -C; .flash.text, .flash.rodata, .iram0.*, .dram0.data)' % opt['top-flash'])
        Q('')
        Q(C.mdTable(['#', 'Symbol', 'Byte', 'KiB', 'Sektion', 'Herkunft'], symrows(flash_syms, opt['top-flash'])))
        Q('### Groesste %d Symbole im RAM (.dram0.data, .dram0.bss)' % opt['top-ram'])
        Q('')
        Q(C.mdTable(['#', 'Symbol', 'Byte', 'KiB', 'Sektion', 'Herkunft'], symrows(ram_syms, opt['top-ram'])))
        csv_out['top_symbole_flash.csv'] = [['rang', 'symbol', 'bytes', 'kib', 'sektion', 'herkunft']] + [r for r in symrows(flash_syms, 100)]
        csv_out['top_symbole_ram.csv'] = [['rang', 'symbol', 'bytes', 'kib', 'sektion', 'herkunft']] + [r for r in symrows(ram_syms, 100)]
        Q('Hinweis: nm kennt nur benannte Symbole; Zeichenketten-Literale, Alignment-Fuellbytes und Literal-Pools erscheinen nicht als Symbole. '
          'Initialisierte Daten (.dram0.data) stehen in beiden Listen (im Image und im RAM).')
        Q('')
        csv_out['map_eingabesektionen.csv'] = [['ausgabesektion', 'klasse', 'eingabesektion', 'art', 'adresse', 'bytes', 'kategorie', 'unterkategorie', 'archiv', 'mitglied']] + \
            [[r['out'], r['cls'], r['name'], r['kind'], hexs(r['addr']), r['size'], r['cat'], r['sub'], r['arch'], r['member']] for r in recs]
        if opt['details']:
            L.extend(D)
        else:
            D_only = D
        detail_lines = D

    P('Laufzeit: %s s | Werkzeuge: %s' % (C.fmt(time.time() - t0, 1), tcbin))

    text = '\n'.join(L) + '\n'
    sys.stdout.write(text)

    if opt['out']:
        outdir = opt['out']
        C.mkdirp(outdir)
        full = text if opt['details'] else text.replace('\nLaufzeit:', '\n' + '\n'.join(detail_lines) + '\nLaufzeit:')
        C.writeFile(os.path.join(outdir, 'speicher.md'), full)
        for name, rows in csv_out.items():
            C.writeFile(os.path.join(outdir, name), '\n'.join(C.csvLine(r) for r in rows) + '\n')
        print('Ergebnisse: %s' % os.path.abspath(outdir))


if __name__ == '__main__':
    main(sys.argv[1:])
