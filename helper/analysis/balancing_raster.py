"""E4 "Auf Ziele stellen": Raster ueber schwierigkeit.<stufe>.hp_verlust (und abbau) ausgehend von Paket G, je Stufe einzeln.

  uv run --project helper/analysis helper/analysis/balancing_raster.py [--levels normal,schwer,ultra] [--mf 25,15,40] [--runs 300] [--seed 1] [--tol 2]
       [--base G|E0|G0] [--ext] [--fine 5] [--coarse 10] [--tag balancing] [--out ordner] [--force] [--exe pfad]
--grid wide   Raster Runde 2: je Stufe hp_verlust 50-220 x abbau 50-140; --base <Varianten-Id> (R1, R1kid, ...); --mf base = Faktor der Basis.
--ext   zusaetzlich hp_verlust 50-(Obergrenze) und abbau 50-90 (Schema-Untergrenze 50); ohne --ext nur der angeforderte Bereich.
--base  G = ALT + Paket G, E0 = Standard (Standardwerte der exe = Paket A; dann gilt --mf nicht), G0 = ALT + Paket G mit
        hp.medizin_modus=0 (Zusatz); oder eine Varianten-Id aus balancing.py (A, U_K0, R1, ALT, ...).
"Standard-Abbau" der Stufe (DEFAB) wird aus der Konfiguration gelesen, die die exe mit den Basis-Sets ausgibt (nicht hart verdrahtet;
steht auch in raster_params.json als defAbbau).

Raster (Standard; --fine = Schritt bei Standard-Abbau, --coarse = Schritt bei den uebrigen Abbau-Werten):
  normal  hp_verlust 70-130; abbau nur der Standard-Abbau (nicht variiert)
  schwer  hp_verlust 100-220; Standard-Abbau (Schritt fine) sowie 100/110/120/130 (Schritt coarse)
  ultra   hp_verlust 120-280; Standard-Abbau (Schritt fine) sowie 100/110/120/130/140 (Schritt coarse)
Ziel = Sterberate des Profils "normal" (Normal 5 %, Schwer 25 %, Ultra 46 %) +- tol Prozentpunkte.
Ausgabe: raster_<stufe>.csv (alle Zeilen, alle Profile), raster_pivot.md, treffer.md (Treffer + aktiv/faul), raw_raster/*.json.gz
"""
import os
import sys

import balancing as B
import common as C
from common import S, jdumps, jsJoin, nowMs

opt = C.parseArgs(sys.argv[1:], {
    'levels': {'def': 'normal,schwer,ultra'}, 'mf': {'def': '25,15,40'}, 'runs': {'def': 300, 'num': True}, 'seed': {'def': 1, 'num': True},
    'tol': {'def': 2, 'num': True}, 'base': {'def': 'G'}, 'fine': {'def': 5, 'num': True}, 'coarse': {'def': 10, 'num': True},
    'out': {'def': ''}, 'tag': {'def': 'balancing'}, 'force': {'flag': True}, 'exe': {'def': ''}, 'ext': {'flag': True}, 'grid': {'def': ''}
})
t0 = nowMs()
exe = C.findExe(opt.exe or None)
hash_ = B.exeHash(exe)
date = C.today()
outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, date + '-' + opt.tag)
rawDir = os.path.join(outDir, 'raw_raster')
C.mkdirp(rawDir)
f = C.fmt
# --base: G = Paket G | E0 = Standardwerte | G0 = Paket G mit hp.medizin_modus=0 (Zusatz)
# --base kann auch eine Varianten-Id aus balancing.py sein (z. B. R1, R1kid); --mf base = hp.mittel_faktor der Basis nicht ueberschreiben
# Paket G / G0 sind Deltas auf ALT (Werte vor dem Balancing); E0 = Standard (Standardwerte der exe = Paket A), dann keine Sets.
if opt.base == 'E0':
    base = []
elif opt.base == 'G0':
    base = B.ALT + B.PAKET_G + ['hp.medizin_modus=0']
elif opt.base in B.VARIANTS:
    base = B.VARIANTS[opt.base]['sets']
else:
    base = B.ALT + B.PAKET_G


def _defab():
    # Standard-Abbau je Stufe = Wert der Konfiguration, die die exe mit den Basis-Sets ausgibt (config.schwierigkeit.<stufe>.abbau); nichts hart verdrahtet.
    j = C.runSim(exe, C.simArgs({'runs': 1, 'seed': 1, 'level': 'alle', 'profile': 'normal', 'sets': base}))['json']
    return {L: j['config']['schwierigkeit'][L]['abbau'] for L in B.LEVELS}


DEFAB = _defab()


def _baseMf():
    m = [s for s in base if s.startswith('hp.mittel_faktor=')]
    return C.jsNumber(m[-1].split('=')[1]) if m else 25


baseMf = _baseMf()
# req = angeforderter Bereich (hp_verlust und abbau); alles darunter bis zur Schema-Untergrenze 50 ist Erweiterung (--ext), Spalte "req" im CSV
EXT_ABBAU = [50, 60, 70, 80, 90]
OTHER = {'normal': [], 'schwer': [100, 110, 120, 130], 'ultra': [100, 110, 120, 130, 140]}   # weitere Abbau-Werte des Standard-Rasters (ausser dem Standard-Abbau)
HPREQ = {'normal': [70, 130], 'schwer': [100, 220], 'ultra': [120, 280]}
HPMAX = {'normal': 130, 'schwer': 220, 'ultra': 280}
SPEC = {}
for L in B.LEVELS:
    oth = [a for a in OTHER[L] if a != DEFAB[L]]
    SPEC[L] = {'req': {'hp': HPREQ[L], 'abbau': [DEFAB[L]] + oth}, 'hp': [50, HPMAX[L]],
               'abbau': [[DEFAB[L], 'fine']] + [[a, 'coarse'] for a in oth] + [[a, 'coarse'] for a in EXT_ABBAU if a != DEFAB[L] and a not in oth]}
# --grid wide: je Stufe hp_verlust 50-220 und abbau 50-140 (Schritt coarse, beim Standard-Abbau der Stufe Schritt fine); "req" = ganzes Raster
if opt.grid == 'wide':
    for L in list(SPEC.keys()):
        abs_ = [a for a in [50, 60, 70, 80, 90, 100, 110, 120, 130, 140] if a != DEFAB[L]]
        SPEC[L] = {'req': {'hp': [50, 220], 'abbau': abs_ + [DEFAB[L]]}, 'hp': [50, 220], 'abbau': [[DEFAB[L], 'fine']] + [[a, 'coarse'] for a in abs_]}
elif not opt.ext:
    for s in SPEC.values():
        s['hp'] = list(s['req']['hp'])
        s['abbau'] = [x for x in s['abbau'] if x[0] in s['req']['abbau']]
levels = opt.levels.split(',')
mfs = [baseMf] if opt.mf == 'base' else [C.jsNumber(x) for x in opt.mf.split(',')]   # mf = Wert fuer die Anzeige; bei "base" wird nichts ueberschrieben
print('exe ' + hash_ + ', Basis ' + opt.base + ', Stufen ' + jsJoin(levels) + ', mittel_faktor ' + jsJoin(mfs) + ', Läufe ' + S(opt.runs) + ', Seed ' + S(opt.seed))

all_ = {}   # level -> rows
nRuns = 0
nCached = 0
simMs = 0
for L in levels:
    spec = SPEC[L]
    lvl = B.LEVELS.index(L)
    rows = all_[L] = []
    for mf in mfs:
        for ab, grain in spec['abbau']:
            step = opt.fine if grain == 'fine' else opt.coarse
            hv = spec['hp'][0]
            while hv <= spec['hp'][1]:
                sets = base + ([] if opt.base == 'E0' or opt.mf == 'base' else ['hp.mittel_faktor=' + S(mf)]) + ['schwierigkeit.' + L + '.hp_verlust=' + S(hv), 'schwierigkeit.' + L + '.abbau=' + S(ab)]
                id_ = L + '_mf' + S(mf) + '_a' + S(ab) + '_h' + S(hv)
                r = B.runVariant({'exe': exe, 'id': id_, 'sets': sets, 'level': L, 'runs': opt.runs, 'seed': opt.seed, 'rawDir': rawDir, 'force': opt.force, 'hash': hash_})
                nRuns += 1
                if r['cached']:
                    nCached += 1
                else:
                    simMs += r['ms']
                q = spec['req']
                row = {'level': L, 'mf': mf, 'abbau': ab, 'hp_verlust': hv, 'req': 1 if (hv >= q['hp'][0] and hv <= q['hp'][1] and ab in q['abbau']) else 0}
                for p in B.PROFILES:
                    row[p] = B.metrics(r['json'], lvl, p)
                rows.append(row)
                hv += step
    print('  ' + L + ': ' + S(len(rows)) + ' Kombinationen (bisher ' + S(nowMs() - t0) + ' ms)')

# CSV je Stufe
COLS = ['deathRate', 'angels', 'lifeMean', 'lifeMedian', 'minPerDay', 'looksPerDay', 'actionsPerDay', 'illnessPerLife']
for L in levels:
    head = ['level', 'mittel_faktor', 'abbau', 'hp_verlust', 'req']
    for p in B.PROFILES:
        for c in COLS:
            head.append(p + '_' + c)
    for p in B.PROFILES:
        for c in B.CAUSES:
            head.append(p + '_tod_' + c)
    lines = [C.csvLine(head)]
    for r in all_[L]:
        cells = [r['level'], r['mf'], r['abbau'], r['hp_verlust'], r['req']]
        for p in B.PROFILES:
            for c in COLS:
                cells.append(S(r[p][c]).replace('.', ',', 1))
        for p in B.PROFILES:
            for c in B.CAUSES:
                cells.append(r[p]['cause_' + c])
        lines.append(C.csvLine(cells))
    C.writeFile(os.path.join(outDir, 'raster_' + L + '.csv'), '\n'.join(lines) + '\n')

# Pivot je Stufe und mittel_faktor: Zeilen hp_verlust, Spalten abbau, Zelle = Sterberate Profil normal (a/n/f dahinter in Datei raster_*.csv)
piv = '# Raster E4: Sterberate % je Profil (aktiv / normal / faul)\n\nBasis ' + opt.base + ', Läufe ' + S(opt.runs) + ', Seed ' + S(opt.seed) + '. Treffer = Profil normal innerhalb Ziel +- ' + S(opt.tol) + ' Pkt. (fett).\n\n'
for L in levels:
    for mf in mfs:
        rows = [r for r in all_[L] if r['mf'] == mf]
        abs_ = list(dict.fromkeys(r['abbau'] for r in rows))
        hvs = sorted(dict.fromkeys(r['hp_verlust'] for r in rows))
        piv += '## ' + L + ', mittel_faktor ' + S(mf) + ' (Ziel normal ' + S(B.TARGET[L]) + ' %)\n\n'

        def pcell(h, a, rows=rows, L=L):
            r = next((x for x in rows if x['abbau'] == a and x['hp_verlust'] == h), None)
            if r is None:
                return ''
            s = jsJoin([f(m['deathRate'], 1) for m in [r['aktiv'], r['normal'], r['faul']]], ' / ')
            return '**' + s + '**' if abs(r['normal']['deathRate'] - B.TARGET[L]) <= opt.tol else s
        piv += C.mdTable(['hp_verlust'] + ['abbau ' + S(a) for a in abs_], [[h] + [pcell(h, a) for a in abs_] for h in hvs]) + '\n'
C.writeFile(os.path.join(outDir, 'raster_pivot.md'), piv)

# Treffer
hit = '# E4 Treffer: Profil normal innerhalb Ziel +- ' + S(opt.tol) + ' Pkt.\n\nBasis ' + opt.base + ', Läufe ' + S(opt.runs) + ', Seed ' + S(opt.seed) + '. Zellen je Profil aktiv / normal / faul.\n\n'
nHit = 0
HH = ['mittel_faktor', 'abbau', 'hp_verlust', 'angefordert', 'Sterberate % a/n/f', 'Engel a/n/f', 'Leben Mittel d a/n/f', 'Leben Median d a/n/f', 'Pflege-min/Tag a/n/f', 'Aktionen/Tag a/n/f', 'Todesursachen normal V/M/L/H/S', 'Todesursachen faul V/M/L/H/S', 'Krankheiten/Leben a/n/f']


def tri(r, fn):
    return jsJoin([fn(m) for m in [r['aktiv'], r['normal'], r['faul']]], ' / ')


for L in levels:
    rows = [r for r in all_[L] if abs(r['normal']['deathRate'] - B.TARGET[L]) <= opt.tol]
    nHit += len(rows)
    hit += '## ' + L + ' (Ziel ' + S(B.TARGET[L]) + ' %): ' + S(len(rows)) + ' Treffer von ' + S(len(all_[L])) + ' Kombinationen\n\n'
    hit += C.mdTable(HH, [[r['mf'], r['abbau'], r['hp_verlust'], 'ja' if r['req'] else 'Erweiterung', tri(r, lambda m: f(m['deathRate'], 1)), tri(r, lambda m: m['angels']),
                           tri(r, lambda m: f(m['lifeMean'], 1)), tri(r, lambda m: f(m['lifeMedian'], 1)),
                           tri(r, lambda m: f(m['minPerDay'], 1)), tri(r, lambda m: f(m['actionsPerDay'], 1)),
                           jsJoin([r['normal']['cause_' + c] for c in B.CAUSES], '/'), jsJoin([r['faul']['cause_' + c] for c in B.CAUSES], '/'),
                           tri(r, lambda m: f(m['illnessPerLife'], 2))] for r in rows]) + '\n'
C.writeFile(os.path.join(outDir, 'treffer.md'), hit)
# JSON.stringify laesst undefined (nicht gesetzte Flags) weg
optJson = {k: v for k, v in opt.items() if v is not None}
C.writeFile(os.path.join(outDir, 'raster_params.json'), jdumps({'script': 'helper/analysis/balancing_raster.py', 'date': date, 'exe': exe, 'exeSha256': hash_, 'options': optJson, 'baseSets': base, 'defAbbau': DEFAB,
                                                                'nRuns': nRuns, 'nCached': nCached, 'simMs': simMs, 'totalMs': nowMs() - t0, 'spec': SPEC}, 1))
print('Treffer gesamt ' + S(nHit) + ', ' + S(nRuns) + ' Läufe (' + S(nCached) + ' aus Cache), Rechenzeit der exe ' + S(simMs) + ' ms, gesamt ' + S(nowMs() - t0) + ' ms -> ' + outDir)
