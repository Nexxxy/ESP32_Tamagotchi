"""Gemeinsame Bausteine fuer die Analysen unter helper/analysis/ (Python, nur Standardbibliothek).

Der Pflege-Simulator ist das C++-Programm pflege_sim.exe (tools/sim). Die Analysen rufen es als Prozess auf
und werten sein JSON aus.

  findExe(explicit)            Pfad zu pflege_sim.exe: --exe > Umgebungsvariable PFLEGE_SIM_EXE > Cache
                               (helper/analysis/out/.exe-path) > "bz cquery" + "bz info execution_root"
  runSim(exe, args)            ruft pflege_sim.exe mit "--json - --quiet" auf und liefert { json, stderr, ms }
  simArgs(opts)                Kommandozeile fuer pflege_sim.exe aus { config, runs, seed, level, profile, sets, agg, noTrace }
  parseArgs(argv, spec)        --name wert / --name=wert / --flag (spec[k]['multi']: mehrfach -> Liste)
  Statistik: mean, quantile, fmt, jsSum; Ausgabe: csvLine, mdTable, mkdirp, readCsv, writeFile, readFile

Die Funktionsnamen entsprechen den frueheren Node-Skripten. Damit Zahlen und Texte byte-genau wie dort herauskommen:
JavaScript kennt nur ein Zahlenformat (Double), Python int und float. Deshalb gilt in allen Skripten:
  * Zahlen in Text immer ueber S(x) (= JavaScript String(x)): ganzzahlige Werte ohne ".0", Exponenten wie in JavaScript.
  * Nachkommastellen ueber toFixed(x, d) (JavaScript toFixed: exakter Dezimalwert, Gleichstand rundet auf).
  * Runden ueber jsRound(x) (= Math.round, floor(x + 0.5)), nie round().
  * Summen ueber jsSum(a) (links nach rechts, wie reduce); nie die eingebaute sum() (sie rechnet seit Python 3.12
    mit Kahan-Korrektur und liefert andere Last-Bit-Ergebnisse) und nie math.fsum / statistics.mean.
  * JSON lesen ueber jloads (ganzzahlige Zahlen werden int), JSON schreiben ueber jdumps (= JSON.stringify).
  * Division durch 0 liefert in JavaScript Infinity/NaN; hier gibt es dafuer div(a, b).
"""
import gzip
import hashlib
import json
import math
import os
import re
import subprocess
import sys
import time
from decimal import ROUND_HALF_UP, Context, Decimal

# Ausgabe wie Node: UTF-8, nur "\n" (Python wuerde unter Windows "\r\n" schreiben, bei cp1252-Konsolen scheitern).
for _s in (sys.stdout, sys.stderr):
    try:
        _s.reconfigure(encoding='utf-8', newline='\n')
    except (AttributeError, ValueError):
        pass

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
SIM_YML = os.path.join(ROOT, 'tools', 'html-helper', 'sim-config.yml')
OUT_DIR = os.path.join(HERE, 'out')
EXE_CACHE = os.path.join(OUT_DIR, '.exe-path')   # out/ ist git-ignoriert
EXE_TARGET = '//tools/sim:pflege_sim'

NAN = float('nan')
INF = float('inf')


# ---------------------------------------------------------------------------------------------------------------------
# JavaScript-Zahlen und -Texte
# ---------------------------------------------------------------------------------------------------------------------

def jsNum(x):
    """Zahl normalisieren wie JavaScript: ganzzahlige Werte werden int (Betrag < 2^53), NaN/Inf bleiben float."""
    if isinstance(x, bool):
        return int(x)
    if isinstance(x, float) and math.isfinite(x) and x == math.floor(x) and abs(x) < 9007199254740992:
        return int(x)
    return x


def jsNumber(v):
    """JavaScript Number(text): '' -> 0, ungueltig -> NaN."""
    if isinstance(v, (int, float)):
        return jsNum(v)
    if v is None:
        return 0
    s = str(v).strip()
    if s == '':
        return 0
    try:
        if re.fullmatch(r'[+-]?\d+', s):
            return jsNum(int(s))
        if s in ('Infinity', '+Infinity'):
            return INF
        if s == '-Infinity':
            return -INF
        if re.fullmatch(r'0[xX][0-9a-fA-F]+', s):
            return jsNum(int(s, 16))
        if re.fullmatch(r'[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?', s):
            return jsNum(float(s))
    except (ValueError, OverflowError):
        pass
    return NAN


def S(x):
    """JavaScript String(x) fuer Zahlen (und Wahrheitswerte, None, Text)."""
    if x is None:
        return 'null'   # nur fuer Verkettungen mit null; undefined gibt es in Python nicht
    if isinstance(x, bool):
        return 'true' if x else 'false'
    if isinstance(x, int):
        return str(x)
    if isinstance(x, float):
        if x != x:
            return 'NaN'
        if x == INF:
            return 'Infinity'
        if x == -INF:
            return '-Infinity'
        if x == 0:
            return '0'
        sign = '-' if x < 0 else ''
        # kuerzeste Ziffernfolge (wie JavaScript): aus repr, dann ECMAScript-Number::toString
        t = Decimal(repr(abs(x))).as_tuple()
        digits = ''.join(str(d) for d in t.digits).rstrip('0') or '0'
        k = len(digits)
        n = len(t.digits) + t.exponent   # Position des Dezimalpunkts relativ zum Ziffernanfang (vor rstrip)
        # n ist so, dass Wert = 0.digits * 10^n
        if k <= n <= 21:
            return sign + digits + '0' * (n - k)
        if 0 < n <= 21:
            return sign + digits[:n] + '.' + digits[n:]
        if -6 < n <= 0:
            return sign + '0.' + '0' * (-n) + digits
        e = n - 1
        es = ('+' if e >= 0 else '-') + str(abs(e))
        if k == 1:
            return sign + digits + 'e' + es
        return sign + digits[0] + '.' + digits[1:] + 'e' + es
    return str(x)


def toFixed(x, d=0):
    """JavaScript Number.prototype.toFixed: exakter Dezimalwert, bei Gleichstand wird (betragsmaessig) aufgerundet."""
    if isinstance(x, float):
        if x != x:
            return 'NaN'
        if x in (INF, -INF):
            return S(x)
        if x == 0:
            x = 0.0   # -0 -> 0
    if abs(x) >= 1e21:
        return S(x)
    q = Decimal(x).quantize(Decimal(1).scaleb(-d), rounding=ROUND_HALF_UP, context=Context(prec=80))
    s = format(q, 'f')
    if x == 0 and s.startswith('-'):
        s = s[1:]
    return s


def jsRound(x):
    """JavaScript Math.round (Gleichstand rundet auf): floor(x + 0.5)."""
    return math.floor(x + 0.5)


def isFinite(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool) and math.isfinite(v)


def div(a, b):
    """a / b wie in JavaScript (Division durch 0 -> Infinity / -Infinity / NaN)."""
    try:
        return a / b
    except ZeroDivisionError:
        if a != a or a == 0:
            return NAN
        neg = (a < 0) != (math.copysign(1.0, b) < 0)
        return -INF if neg else INF


def jsMod(a, b):
    """JavaScript a % b (Vorzeichen des Dividenden)."""
    return jsNum(math.fmod(a, b))


def jsSum(a, start=0):
    """Summe links nach rechts (wie reduce((s, x) => s + x, 0)); nie die eingebaute sum() verwenden."""
    s = start
    for x in a:
        s = s + x
    return s


def jsJoin(xs, sep=','):
    """Array.prototype.join: Zahlen ueber S(), None (null/undefined) -> leerer Text."""
    return sep.join('' if x is None else S(x) for x in xs)


def jloads(text):
    """JSON.parse: ganzzahlige Zahlen werden int (auch '5.0' und '1e3'), damit S() wie in JavaScript ausgibt."""
    return json.loads(text, parse_float=lambda t: jsNum(float(t)))


def _jstr(s):
    return json.dumps(s, ensure_ascii=False)


def jdumps(o, indent=None):
    """JSON.stringify(o) bzw. JSON.stringify(o, null, indent): Zahlen wie JavaScript, NaN/Infinity -> null."""
    pad = ' ' * indent if indent else None

    def enc(v, lvl):
        if v is None:
            return 'null'
        if isinstance(v, bool):
            return 'true' if v else 'false'
        if isinstance(v, (int, float)):
            return S(v) if isFinite(v) else 'null'
        if isinstance(v, str):
            return _jstr(v)
        if isinstance(v, (list, tuple)):
            if not v:
                return '[]'
            if pad is None:
                return '[' + ','.join('null' if x is None else enc(x, lvl + 1) for x in v) + ']'
            inner = pad * (lvl + 1)
            return '[\n' + ',\n'.join(inner + enc(x, lvl + 1) for x in v) + '\n' + pad * lvl + ']'
        if isinstance(v, dict):
            items = [(k, x) for k, x in v.items()]
            if not items:
                return '{}'
            if pad is None:
                return '{' + ','.join(_jstr(str(k)) + ':' + enc(x, lvl + 1) for k, x in items) + '}'
            inner = pad * (lvl + 1)
            return '{\n' + ',\n'.join(inner + _jstr(str(k)) + ': ' + enc(x, lvl + 1) for k, x in items) + '\n' + pad * lvl + '}'
        raise TypeError('jdumps: nicht serialisierbar: ' + repr(type(v)))

    return enc(o, 0)


def today():
    """Datum JJJJ-MM-TT in UTC (wie new Date().toISOString().slice(0, 10) in den frueheren Node-Skripten)."""
    return time.strftime('%Y-%m-%d', time.gmtime())


def nowMs():
    return int(time.time() * 1000)


def readFile(p):
    with open(p, 'r', encoding='utf-8', newline='') as f:
        return f.read()


def writeFile(p, text):
    with open(p, 'w', encoding='utf-8', newline='') as f:
        f.write(text)


def gunzipJson(p):
    with gzip.open(p, 'rb') as f:
        return jloads(f.read().decode('utf-8'))


def gzipJson(p, obj):
    with open(p, 'wb') as raw:
        with gzip.GzipFile(fileobj=raw, mode='wb', compresslevel=9, mtime=0) as g:
            g.write(jdumps(obj).encode('utf-8'))


def sha256File(p):
    with open(p, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


# ---------------------------------------------------------------------------------------------------------------------
# pflege_sim.exe finden und aufrufen
# ---------------------------------------------------------------------------------------------------------------------

def _viaBazel():
    bz = os.path.join(ROOT, 'bz.ps1')
    lastErr = ''
    for shell in ('pwsh', 'powershell'):
        def run(args, shell=shell):
            return subprocess.run([shell, '-NoProfile', '-File', bz] + args, cwd=ROOT, capture_output=True,
                                  text=True, encoding='utf-8', errors='replace', stdin=subprocess.DEVNULL)
        try:
            q = run(['cquery', '--output=files', EXE_TARGET])
        except OSError as e:
            lastErr = str(e)
            continue
        rels = [s.strip() for s in re.split(r'\r?\n', q.stdout or '')]
        rels = [s for s in rels if re.search(r'pflege_sim\.exe$', s)]
        rel = rels[0] if rels else None
        i = run(['info', 'execution_root'])
        lines = [s.strip() for s in re.split(r'\r?\n', i.stdout or '') if s.strip()]
        root = lines[-1] if lines else None
        if rel and root:
            return os.path.abspath(os.path.join(root, rel))
        lastErr = (q.stderr or '') + (i.stderr or '')
    raise RuntimeError('pflege_sim.exe nicht gefunden. Erst bauen: .\\bz.ps1 build ' + EXE_TARGET + ' (' + lastErr.strip()[:300] + ')')


def findExe(explicit=None):
    cand = explicit or os.environ.get('PFLEGE_SIM_EXE')
    if cand:
        if not os.path.exists(cand):
            raise RuntimeError('pflege_sim.exe nicht gefunden: ' + cand)
        return os.path.abspath(cand)
    try:
        c = readFile(EXE_CACHE).strip()
        if c and os.path.exists(c):
            return c
    except OSError:
        pass   # kein Cache
    p = _viaBazel()
    if not os.path.exists(p):
        raise RuntimeError('pflege_sim.exe fehlt: ' + p + ' - erst bauen: .\\bz.ps1 build ' + EXE_TARGET)
    os.makedirs(os.path.dirname(EXE_CACHE), exist_ok=True)
    writeFile(EXE_CACHE, p)
    return p


def simArgs(opts):
    """opts: { config, runs, seed, level, profile (Komma-Liste), sets (Liste "pfad=wert"), agg (bool), noTrace (bool) }"""
    g = opts.get
    a = []
    if g('config'):
        a += ['--config', g('config')]
    if g('runs') is not None:
        a += ['--runs', S(g('runs'))]
    if g('seed') is not None:
        a += ['--seed', S(g('seed'))]
    if g('level') is not None:
        a += ['--level', S(g('level'))]
    if g('profile'):
        a += ['--profile', g('profile')]
    for s in (g('sets') or []):
        a += ['--set', s]
    if g('agg'):
        a.append('--agg')
    if g('noTrace'):
        a.append('--no-trace')
    return a


def runSim(exe, args):
    t = nowMs()
    try:
        r = subprocess.run([exe] + list(args) + ['--json', '-', '--quiet'], cwd=ROOT, capture_output=True, stdin=subprocess.DEVNULL)
    except OSError as e:
        raise RuntimeError('pflege_sim.exe nicht startbar: ' + str(e))
    stderr = r.stderr.decode('utf-8', errors='replace')
    if r.returncode != 0:
        raise RuntimeError('pflege_sim.exe Exit-Code ' + str(r.returncode) + (' (Konfigurationsfehler)' if r.returncode == 2 else '') +
                           ': ' + stderr.strip()[:500])
    try:
        j = jloads(r.stdout.decode('utf-8'))
    except ValueError as e:
        raise RuntimeError('JSON der exe nicht lesbar: ' + str(e))
    return {'json': j, 'stderr': stderr, 'ms': nowMs() - t}


# ---------------------------------------------------------------------------------------------------------------------
# Argumente
# ---------------------------------------------------------------------------------------------------------------------

class Args(dict):
    """Ergebnis von parseArgs: Zugriff als a.name oder a['name'] (fehlende Option -> None)."""
    def __getattr__(self, k):
        return self.get(k)

    def __setattr__(self, k, v):
        self[k] = v

    def __missing__(self, k):
        # wie JavaScript: fehlendes Feld -> undefined (hier None), auch bei a['name']
        return None


def parseArgs(argv, spec):
    """spec: { name: { 'def': Standard, 'num': True, 'flag': True, 'multi': True } }; Syntax --name wert, --name=wert, --flag."""
    out = Args()
    for k, s in spec.items():
        out[k] = [] if s.get('multi') else s.get('def')
    i = 0
    while i < len(argv):
        a = argv[i]
        if not a.startswith('--'):
            raise RuntimeError('Unerwartetes Argument: ' + a)
        k = a[2:]
        v = None
        eq = k.find('=')
        if eq >= 0:
            v = k[eq + 1:]
            k = k[:eq]
        if k not in spec:
            raise RuntimeError('Unbekannte Option: --' + k)
        if spec[k].get('flag'):
            out[k] = True
        else:
            if v is None:
                i += 1
                v = argv[i] if i < len(argv) else None
            if spec[k].get('multi'):
                out[k].append(v)
            else:
                out[k] = jsNumber(v) if spec[k].get('num') else v
        i += 1
    return out


# ---------------------------------------------------------------------------------------------------------------------
# Statistik, Ausgabe
# ---------------------------------------------------------------------------------------------------------------------

def mean(a):
    return div(jsSum(a), len(a)) if len(a) else None


def jsSortNum(a):
    """JavaScript a.slice().sort((x, y) => x - y) auch bei NaN in der Liste (Vergleich NaN gilt als gleich): V8-TimSort fuer
    Listen unter 64 Elementen (Lauferkennung + binaere Einfuegesortierung) nachgebildet; bei laengeren Listen mit NaN wie sorted()."""
    b = list(a)
    if not any(x != x for x in b):
        return sorted(b)
    n = len(b)
    if n < 2 or n >= 64:
        return sorted(b, key=lambda x: (x != x, x if x == x else 0))

    def cmp(x, y):
        v = x - y
        return 0 if v != v else v
    # CountAndMakeRun
    run = 1
    if n > 1:
        run = 2
        desc = cmp(b[1], b[0]) < 0
        prev = b[1]
        for i in range(2, n):
            order = cmp(b[i], prev)
            if desc:
                if order >= 0:
                    break
            elif order < 0:
                break
            prev = b[i]
            run += 1
        if desc:
            b[0:run] = b[0:run][::-1]
    # BinaryInsertionSort
    for start in range(run, n):
        left, right = 0, start
        pivot = b[start]
        while left < right:
            mid = left + ((right - left) >> 1)
            if cmp(pivot, b[mid]) < 0:
                right = mid
            else:
                left = mid + 1
        b[left + 1:start + 1] = b[left:start]
        b[left] = pivot
    return b


def quantile(a, q):
    if not len(a):
        return None
    b = jsSortNum(a)
    p = (len(b) - 1) * q
    lo = math.floor(p)
    hi = math.ceil(p)
    return b[lo] + (b[hi] - b[lo]) * (p - lo)


def fmt(v, d=None):
    """Zahl mit d Nachkommastellen (Standard 1), deutsches Komma; None/NaN/Infinity -> "-"."""
    if v is None or not isFinite(v):
        return '-'
    return toFixed(v, 1 if d is None else d).replace('.', ',', 1)


def csvLine(cells):
    def one(c):
        if c is None:
            return ''
        s = S(c)
        return '"' + s.replace('"', '""') + '"' if re.search(r'[;"\n]', s) else s
    return ';'.join(one(c) for c in cells)


def mdTable(head, rows):
    def esc(s):
        return S(s).replace('|', '/')
    lines = ['| ' + ' | '.join(esc(h) for h in head) + ' |', '|' + '|'.join('---' for _ in head) + '|']
    lines += ['| ' + ' | '.join(esc(c) for c in r) + ' |' for r in rows]
    return '\n'.join(lines) + '\n'


def mkdirp(p):
    os.makedirs(p, exist_ok=True)


def readCsv(file):
    """CSV mit Trenner ";" (Anfuehrungszeichen "..." erlaubt), liefert Liste von Dicts (alle Werte Text)."""
    lines = [l for l in re.split(r'\r?\n', readFile(file)) if l]

    def split(l):
        out = []
        cur = ''
        q = False
        i = 0
        n = len(l)
        while i < n:
            c = l[i]
            if q:
                if c == '"':
                    if i + 1 < n and l[i + 1] == '"':
                        cur += '"'
                        i += 1
                    else:
                        q = False
                else:
                    cur += c
            elif c == '"':
                q = True
            elif c == ';':
                out.append(cur)
                cur = ''
            else:
                cur += c
            i += 1
        out.append(cur)
        return out

    head = split(lines[0])
    rows = []
    for l in lines[1:]:
        c = split(l)
        rows.append({h: (c[i] if i < len(c) else None) for i, h in enumerate(head)})
    return rows
