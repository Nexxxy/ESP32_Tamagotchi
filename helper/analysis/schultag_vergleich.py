"""Vergleichstabelle der Schultag-Laeufe (schultag.py): je Stufe eine Matrix Lebensstufe x Szenario (Zeilen) gegen Konfigurationen (Spalten),
Zelle = HP-Minimum (Median ueber die Laeufe) und Tote/Laeufe.

  uv run --project helper/analysis helper/analysis/schultag_vergleich.py --dir out/2026-12-12-j-schultag --names Standard,K70,K75 [--out datei.md]
"""
import os
import re
import sys
import traceback

import common as C
from common import S, jloads

opt = C.parseArgs(sys.argv[1:], {'dir': {'def': ''}, 'names': {'def': ''}, 'out': {'def': ''}})
dir_ = os.path.abspath(opt.dir)
if opt.names:
    names = opt.names.split(',')
else:
    names = [n[9:-5] for n in sorted(os.listdir(dir_), key=str.upper) if re.match(r'^schultag_.*\.json$', n)]
STAGE = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
f = C.fmt


def main():
    data = {}
    for n in names:
        data[n] = jloads(C.readFile(os.path.join(dir_, 'schultag_' + re.sub(r'\W+', '_', n, flags=re.ASCII) + '.json')))
    md = '# Schultag-Vergleich: HP-Minimum (Median über die Läufe) und Tote/Läufe; "tot" = HP erreicht 0 vor 16:00\n\n'
    for level in ('normal', 'schwer', 'ultra'):
        md += '## Stufe ' + level + '\n\n'
        rows = []
        for s in range(1, 6):
            for sc in ('typisch', 'schwach', 'krank typisch', 'krank schwach'):
                cells = []
                for n in names:
                    l = data[n]['levels'].get(level)
                    lst = l and l['scen'].get(S(s))
                    cell = None
                    if lst:
                        cell = next((c for c in lst if c['scenario']['name'] == sc), None)
                    if not cell:
                        cells.append('-')
                        continue
                    cells.append('TOT ' + S(cell['dead']) + '/' + S(cell['n']) if cell['dead'] else f(cell['hpMin']['med'], 1))
                rows.append([STAGE[s], sc] + cells)
        md += C.mdTable(['Lebensstufe', 'Szenario'] + names, rows) + '\n'
    out = os.path.abspath(opt.out) if opt.out else os.path.join(dir_, 'schultag_vergleich.md')
    C.writeFile(out, md)
    print(md)
    print('-> ' + out)


try:
    main()
except Exception:
    traceback.print_exc()
    sys.exit(1)
