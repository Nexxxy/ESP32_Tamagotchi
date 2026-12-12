"""Vergleichstabelle der Abend-Luecke-Laeufe (abend.py): je Stufe Zeilen Lebensstufe x Szenario, Spalten Konfigurationen; Zelle =
"HP 21:00 / HP 23:00" (Median) fuer unruhig_nickerchen 1 bzw. 0, bei Tod "tot hh:mm".

  python helper/analysis/abend_vergleich.py --dir out/2026-12-12-j-abend --names Standard,K80,K85 [--out datei.md]
"""
import os
import re
import sys

import common as C
from common import S, jsRound

opt = C.parseArgs(sys.argv[1:], {'dir': {'def': ''}, 'names': {'def': 'Standard'}, 'out': {'def': ''}})
dir_ = os.path.abspath(opt['dir'])
names = opt['names'].split(',')
data = {}
for n in names:
    data[n] = C.jloads(C.readFile(os.path.join(dir_, 'abend_' + re.sub(r'\W+', '_', n, flags=re.ASCII) + '.json')))
STAGE = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
f = C.fmt


def hhmm(mn):
    m = jsRound(18 * 60 + (0 if mn is None else mn))
    return S((m // 60) % 24) + ':' + S(m % 60).rjust(2, '0')


def cellText(c):
    if not c:
        return '-'
    dead = [r for r in c['runs'] if r['death'] is not None]
    if len(dead) == c['n']:
        return 'tot ' + hhmm(C.quantile([r['death'] for r in dead], 0.5))

    def q(k):
        return C.quantile([r['check'][S(k)] if r['check'].get(S(k)) is not None else 0 for r in c['runs']], 0.5)
    return f(q(21 * 60), 0) + ' / ' + f(q(23 * 60), 0) + (' (' + S(len(dead)) + '/' + S(c['n']) + ' tot)' if len(dead) else '')


md = '# Abend-Lücke: HP um 21:00 / 23:00 (Median), "tot hh:mm" = alle Läufe tot (Median-Todeszeit); je Zelle zwei Werte: unruhig_nickerchen 1 ¦ 0\n\n'
for level in ['normal', 'schwer', 'ultra']:
    md += '## Stufe ' + level + '\n\n'
    rows = []
    for s in range(1, 6):
        scn = []
        for n in names:
            for c in [c for c in data[n]['levels'][level]['cells'] if c['stage'] == s]:
                if c['scenario']['name'] not in scn:
                    scn.append(c['scenario']['name'])
        for sc in scn:
            line = [STAGE[s], sc]
            for n in names:
                cell = next((c for c in data[n]['levels'][level]['cells'] if c['stage'] == s and c['scenario']['name'] == sc), None)
                line.append(cellText(cell['cellRes'].get('1')) + '  ¦  ' + cellText(cell['cellRes'].get('0')) if cell else '-')
            rows.append(line)
    md += C.mdTable(['Lebensstufe', 'Szenario'] + names, rows) + '\n'
out = os.path.abspath(opt['out']) if opt['out'] else os.path.join(dir_, 'abend_vergleich.md')
C.writeFile(out, md)
print(md)
print('-> ' + out)
