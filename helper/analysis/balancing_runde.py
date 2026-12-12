"""Balancing-Runde: Varianten (balancing.py) je Stufe x Profil. E0 = Standard (Standardwerte der exe = Paket A); die historischen
Varianten E1 ... L_* sind Deltas auf ALT (Werte vor dem Balancing) und bleiben reproduzierbar.

  uv run --project helper/analysis helper/analysis/balancing_runde.py [--exp alle|E0,E1,E2,E2x,E3,E5|<Varianten-Ids>] [--runs 300] [--seed 1]
       [--out ordner] [--tag balancing] [--force] [--exe pfad]

Je Variante ein Aufruf  pflege_sim.exe --runs N --seed S --level alle --agg --no-trace --set ...  (Register: balancing.py).
Ausgabe unter helper/analysis/out/<Datum>-<tag>/ : raw/<id>.json.gz (Rohdaten), metrics.csv (alle Kennzahlen je Variante x
Stufe x Profil), tables.md (Matrizen je Experiment), detail.md (lange Tabelle), params.json.
"""
import os
import sys

import balancing as B
import common as C
from common import S, jdumps, jsJoin, nowMs

opt = C.parseArgs(sys.argv[1:], {
    'exp': {'def': 'alle'}, 'runs': {'def': 300, 'num': True}, 'seed': {'def': 1, 'num': True}, 'out': {'def': ''}, 'tag': {'def': 'balancing'},
    'force': {'flag': True}, 'exe': {'def': ''}
})
t0 = nowMs()
exe = C.findExe(opt.exe or None)
hash_ = B.exeHash(exe)
date = C.today()
outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, date + '-' + opt.tag)
rawDir = os.path.join(outDir, 'raw')
C.mkdirp(rawDir)
variants = B.variantsOf(opt.exp)
print('exe ' + exe + ' (sha256 ' + hash_ + '), ' + S(len(variants)) + ' Varianten, Läufe ' + S(opt.runs) + ', Seed ' + S(opt.seed) + ' -> ' + outDir)

results = {}   # id -> { rows, ms, cached }
for v in variants:
    r = B.runVariant({'exe': exe, 'id': v['id'], 'sets': v['sets'], 'level': 'alle', 'runs': opt.runs, 'seed': opt.seed, 'rawDir': rawDir, 'force': opt.force, 'hash': hash_})
    results[v['id']] = {'rows': B.allMetrics(r['json']), 'ms': r['ms'], 'cached': r['cached'], 'hashes': r['json'].get('hashes'), 'msSim': r['json'].get('ms')}
    print('  ' + v['id'].ljust(16) + ('Cache ' if r['cached'] else S(r['ms']) + ' ms ') + ' ' + v['label'])


def row(id, lvl, prof):
    for r in results[id]['rows']:
        if r['level'] == lvl and r['profile'] == prof:
            return r
    return None


f = C.fmt
COLS = [(l, p) for l in B.LEVELS for p in B.PROFILES]
HEAD = ['Variante'] + [l[:1].upper() + l[1:] + ' ' + p for l, p in COLS]


def matrix(vs, cell):
    return C.mdTable(HEAD, [[v['id'] + ' – ' + v['label']] + [cell(row(v['id'], l, p)) for l, p in COLS] for v in vs])


def causes(r):
    return jsJoin([r['cause_' + c] for c in B.CAUSES], '/')


def morning(r):
    return jsJoin([f(r['morning_' + n + '_med'], 0) for n in ['hp', 'satt', 'fit', 'spass', 'hyg']], '/')


def poop(r):
    return jsJoin([f(r['poop_' + n + '_perDay'], 2) for n in ['appeared', 'waits', 'expired', 'skipped']], '/')


GROUPS = [['E0', 'E0 Standard (Paket A) und ALT (Werte vor dem Balancing)'], ['E1', 'E1 Spiel-Sperre allein'], ['E2', 'E2 Einzelwirkung der Regeln (Ketten a-b-c, d-e-f, g)'], ['E2x', 'E2x Zusatz: Regeln einzeln auf Standard'],
          ['E3', 'E3 Paket G'], ['E3x', 'E3x Zusatz: Paket G mit medizin_modus=0'], ['E5', 'E5 Krankheit'],
          ['R2', 'R2 Runde 2: Basis R1 und Varianten'], ['R3', 'R3 Runde 3: Nutzer-Paket U (K0/K1) und Varianten'], ['R4', 'R4 Runde 4: Paket A']]
md = '# Balancing-Runde E0-E3, E5\n\n'
md += 'Läufe je Profil und Stufe: ' + S(opt.runs) + ', Seed ' + S(opt.seed) + ', exe sha256 ' + hash_ + '. Zellen: Stufe + Profil (a = aktiv, n = normal, f = faul). Quelle: pflege_sim.exe --agg (exakt, alle Läufe).\n\n'
for g, title in GROUPS:
    vs = [v for v in variants if v['exp'] == g]
    if not vs:
        continue
    md += '## ' + title + '\n\n'
    md += '### Sterberate %\n\n' + matrix(vs, lambda r: f(r['deathRate'], 1)) + '\n'
    md += '### Engel (Anzahl von ' + S(opt.runs) + ')\n\n' + matrix(vs, lambda r: r['angels']) + '\n'
    md += '### Lebensdauer Tage: Mittel / Median\n\n' + matrix(vs, lambda r: f(r['lifeMean'], 1) + ' / ' + f(r['lifeMedian'], 1)) + '\n'
    md += '### Pflege-Minuten je Tag (Summe der Blicke)\n\n' + matrix(vs, lambda r: f(r['minPerDay'], 1)) + '\n'
    md += '### Blicke je Tag\n\n' + matrix(vs, lambda r: f(r['looksPerDay'], 1)) + '\n'
    md += '### Aktionen je Tag (alle außer Blick ohne Aktion; Füttern/Kuchen, Spielrunden, Häufchen einzeln)\n\n' + matrix(vs, lambda r: f(r['actionsPerDay'], 1)) + '\n'
    md += '### Todesursachen (Anzahl Tode: Verhungern/Müdigkeit/Langeweile/Häufchen/Schmutz)\n\n' + matrix(vs, causes) + '\n'
    md += ('### Mangel-Minuten je Lebenstag, gesamt (davon starke Zone): Verhungern/Müdigkeit/Langeweile/Häufchen/Schmutz\n\n' +
           matrix(vs, lambda r: jsJoin([f(r['def_' + c], 0) + ('' if c == 'Müdigkeit' or c == 'Häufchen' else '(' + f(r['strong_' + c], 0) + ')') for c in B.CAUSES], '/')) + '\n')
    md += '### Häufchen je Lebenstag: erschienen/wartet/verfallen/übersprungen\n\n' + matrix(vs, poop) + '\n'
    md += '### Zufallskrankheiten je Leben\n\n' + matrix(vs, lambda r: f(r['illnessPerLife'], 2)) + '\n'
    md += ('### Morgen-Zustand beim ersten Blick nach unruhiger Nacht (Median HP/Satt/Fit/Spaß/Hyg; n Nächte)\n\n' +
           matrix(vs, lambda r: morning(r) + ' (n=' + S(r['morningNights']) + ')' if r['morningNights'] else 'n=0') + '\n')
C.writeFile(os.path.join(outDir, 'tables.md'), md)

# kompakt.md: je Kennzahl eine Matrix ueber ALLE Varianten (Zeile = Variante-Id)
compact = [
    ['Sterberate %', lambda r: f(r['deathRate'], 1)], ['Lebensdauer Tage Mittel / Median', lambda r: f(r['lifeMean'], 1) + ' / ' + f(r['lifeMedian'], 1)],
    ['Pflege-Minuten je Tag', lambda r: f(r['minPerDay'], 1)], ['Blicke je Tag', lambda r: f(r['looksPerDay'], 1)], ['Aktionen je Tag', lambda r: f(r['actionsPerDay'], 1)],
    ['Todesursachen V/M/L/H/S', causes], ['Zufallskrankheiten je Leben', lambda r: f(r['illnessPerLife'], 2)],
    ['Mangel-Minuten je Lebenstag gesamt V/M/L/H/S', lambda r: jsJoin([f(r['def_' + c], 0) for c in B.CAUSES], '/')],
    ['davon starke Zone V/L/S', lambda r: jsJoin([f(r['strong_' + c], 0) for c in ['Verhungern', 'Langeweile', 'Schmutz']], '/')],
    ['Häufchen je Lebenstag erschienen/wartet/verfallen/übersprungen', poop],
    ['Morgen (unruhige Nacht): n Nächte; Median HP/Satt/Fit/Spaß/Hyg', lambda r: S(r['morningNights']) + '; ' + morning(r) if r['morningNights'] else '0']
]
HEAD2 = ['Variante'] + [l[:1].upper() + l[1:] + ' ' + p for l, p in COLS]
C.writeFile(os.path.join(outDir, 'kompakt.md'), '# Kompakt: je Kennzahl alle Varianten\n\nLäufe ' + S(opt.runs) + ', Seed ' + S(opt.seed) + '\n\n' + '\n'.join(
    '## ' + t + '\n\n' + C.mdTable(HEAD2, [[v['id']] + [fn(row(v['id'], l, p)) for l, p in COLS] for v in variants]) for t, fn in compact))

# lange Tabelle + CSV
flat = []
for v in variants:
    for r in results[v['id']]['rows']:
        d = {'variante': v['id'], 'exp': v['exp'], 'sets': ' '.join(v['sets'])}
        d.update(r)
        flat.append(d)
keys = list(flat[0].keys())


def isnum(x):
    return isinstance(x, (int, float)) and not isinstance(x, bool)


def csvCell(x):
    return S(x).replace('.', ',', 1) if isnum(x) else x


C.writeFile(os.path.join(outDir, 'metrics.csv'), '\n'.join([C.csvLine(keys)] + [C.csvLine([csvCell(r.get(k)) for k in keys]) for r in flat]) + '\n')
LONG = ['variante', 'level', 'profile', 'deathRate', 'angels', 'lifeMean', 'lifeMedian', 'minPerDay', 'looksPerDay', 'actionsPerDay', 'illnessPerLife']


def digits(k):
    if k == 'angels':
        return 0
    if k == 'deathRate' or k.endswith('Day') or k == 'lifeMean' or k == 'lifeMedian':
        return 1
    return 2


dl = '# Detail je Variante x Stufe x Profil\n\n'
dl += C.mdTable(LONG + ['Todesursachen V/M/L/H/S', 'Mangel min/Tag gesamt V/M/L/H/S', 'davon stark V/L/S', 'Häufchen erschienen/wartet/verfallen/übersprungen je Tag', 'Morgen n', 'Morgen Median HP/Satt/Fit/Spaß/Hyg'],
                [[(f(r[k], digits(k)) if isnum(r[k]) else r[k]) for k in LONG] + [
                    causes(r),
                    jsJoin([f(r['def_' + c], 0) for c in B.CAUSES], '/'),
                    jsJoin([f(r['strong_' + c], 0) for c in ['Verhungern', 'Langeweile', 'Schmutz']], '/'),
                    poop(r),
                    r['morningNights'],
                    morning(r) if r['morningNights'] else '-'] for r in flat])
C.writeFile(os.path.join(outDir, 'detail.md'), dl)

C.writeFile(os.path.join(outDir, 'params.json'), jdumps({
    'script': 'helper/analysis/balancing_runde.py', 'date': date, 'exe': exe, 'exeSha256': hash_, 'runs': opt.runs, 'seed': opt.seed, 'level': 'alle',
    'variants': [{'id': v['id'], 'exp': v['exp'], 'label': v['label'], 'sets': v['sets'], 'ms': results[v['id']]['ms'], 'cached': results[v['id']]['cached'], 'hashes': results[v['id']]['hashes']} for v in variants],
    'totalMs': nowMs() - t0
}, 1))
print('fertig in ' + S(nowMs() - t0) + ' ms -> ' + outDir)
