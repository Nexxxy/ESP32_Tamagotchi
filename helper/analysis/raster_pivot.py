"""Nachbearbeitung der Raster-Ordner von raster_ziel.py: Pivot (Zeilen hp_verlust, Spalten abbau, Zelle = Tod % Profil normal) und Treffer-Listen
je Ziel (5 / 25 / 46 %) mit Tod aktiv/faul und Pflege-min.

  uv run --project helper/analysis helper/analysis/raster_pivot.py --dir out/2026-12-12-j-raster-b [--tol 2] [--targets 5,25,46] [--out datei.md]
  Liest alle raster_*.csv des Ordners (je Zeile level, hp_verlust, abbau; gleiche Zellen mehrerer Dateien werden zusammengefuehrt).
"""
import os
import re
import sys

import common as C
from common import S, jsJoin

opt = C.parseArgs(sys.argv[1:], {'dir': {'def': ''}, 'tol': {'def': 2, 'num': True}, 'targets': {'def': '5,25,46'}, 'out': {'def': ''}})
dir_ = os.path.abspath(opt.dir)
files = [n for n in os.listdir(dir_) if re.search(r'^raster_.*\.csv$', n)]


def num(s):
    return C.jsNumber(S(s).replace(',', '.', 1))


cells = {}
for n in files:
    for r in C.readCsv(os.path.join(dir_, n)):
        key = S(r['hp_verlust']) + '/' + S(r['abbau'])
        cells[key] = {'hv': C.jsNumber(r['hp_verlust']), 'ab': C.jsNumber(r['abbau']), 'n': C.jsNumber(r['leben']), 'level': r['level'],
                      'a': num(r['aktiv_tod_pct']), 'p': num(r['normal_tod_pct']), 'pLo': num(r['normal_ci_lo']), 'pHi': num(r['normal_ci_hi']), 'f': num(r['faul_tod_pct']),
                      'minA': num(r['aktiv_pflege_min']), 'minN': num(r['normal_pflege_min']), 'minF': num(r['faul_pflege_min']), 'life': num(r['normal_leben_mittel_d'])}
all_ = list(cells.values())
hvs = sorted(dict.fromkeys(c['hv'] for c in all_))
abs_ = sorted(dict.fromkeys(c['ab'] for c in all_))
targets = [C.jsNumber(x) for x in opt.targets.split(',')]
f = C.fmt
md = '# Pivot Tod % Profil normal (' + S(len(all_)) + ' Zellen, je ' + S(all_[0]['n']) + ' Leben; Ordner ' + os.path.basename(dir_) + ')\n\nFett = innerhalb ' + S(opt.tol) + ' Pkt. eines Ziels (' + jsJoin(targets, '/') + ' %).\n\n'


def pivotCell(h, a):
    c = cells.get(S(h) + '/' + S(a))
    if not c:
        return ''
    hit = any(abs(c['p'] - t) <= opt.tol for t in targets)
    return '**' + f(c['p'], 1) + '**' if hit else f(c['p'], 1)


md += C.mdTable(['hp_verlust \\ abbau'] + [S(a) for a in abs_], [[h] + [pivotCell(h, a) for a in abs_] for h in hvs]) + '\n'
for t in targets:
    hits = sorted([c for c in all_ if abs(c['p'] - t) <= opt.tol], key=lambda c: (c['hv'], c['ab']))
    md += '## Treffer Ziel ' + S(t) + ' % (+- ' + S(opt.tol) + '): ' + S(len(hits)) + ' Zellen\n\n'
    md += C.mdTable(['hp_verlust', 'abbau', 'Leben', 'Tod % normal (95-%-Intervall)', 'Abstand Pkt.', 'Tod % aktiv', 'Tod % faul', 'Pflege-min aktiv/normal/faul', 'Leben Mittel d normal'],
                    [[c['hv'], c['ab'], c['n'], f(c['p'], 2) + ' (' + f(c['pLo'], 1) + '–' + f(c['pHi'], 1) + ')', f(c['p'] - t, 2), f(c['a'], 2), f(c['f'], 1),
                      jsJoin([f(v, 1) for v in [c['minA'], c['minN'], c['minF']]], '/'), f(c['life'], 2)] for c in hits]) + '\n'
outFile = os.path.abspath(opt.out) if opt.out else os.path.join(dir_, 'pivot.md')
C.writeFile(outFile, md)
print(md)
print('-> ' + outFile)
