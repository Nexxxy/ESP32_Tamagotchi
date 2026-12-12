"""Kompakte Vergleichstabellen der Fragerunde K2 aus echt_<name>_summary.json (schultag_echt.py) und basis_<name>.json (basis.py).

  python helper/analysis/k2_vergleich.py --dir helper/analysis/out/2026-12-12-k2-echt --names K,K_H190,K_H180 [--basis-dir <ordner>] [--level normal] [--out datei.md]
Tabelle 1: Ueberleben % (n) je Lebensstufe, nicht kranke echte Morgen, Ziel >= 75 % / >= 90 %.
Tabelle 2: HP-Minimum 5/25/50 %-Quantil je Lebensstufe.
Tabelle 3 (mit --basis-dir): Tod % je Stufe (Profil normal) mit 95-%-Intervall, Pflege-min/Tag Profil normal je Stufe.
"""
import os
import re
import sys

import common as C
from common import S

opt = C.parseArgs(sys.argv[1:], {'dir': {'def': ''}, 'names': {'def': 'K'}, 'basis-dir': {'def': ''}, 'level': {'def': 'normal'}, 'out': {'def': ''}})
dir_ = os.path.abspath(opt['dir'])
bdir = os.path.abspath(opt['basis-dir']) if opt['basis-dir'] else ''
names = opt['names'].split(',')
f = C.fmt
STAGE = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
# Name "A=B": Schultag-Ergebnis aus echt_A, Basis aus basis_B (z. B. K_H120=K_H120_N80, wenn nur der Abbau Schwer/Ultra abweicht)
basisNames = [n.split('=')[1] if '=' in n else n for n in names]
data = [{'n': n, 'e': C.jloads(C.readFile(os.path.join(dir_, 'echt_' + re.sub(r'\W+', '_', n.split('=')[0], flags=re.ASCII) + '_summary.json')))} for n in names]
lvl = opt['level']
md = '# K2 Vergleich (Stufe ' + lvl + ')\n\n'
md += '## Überleben % der nicht kranken echten Morgen (n) je Lebensstufe\n\n' + C.mdTable(['Konfiguration'] + STAGE + ['Ziel ≥ 75 %', '≥ 90 %'],
    [[d['n']] + [f(d['e']['levels'][lvl]['goal'][S(s)]['rate'], 1) + ' (' + S(d['e']['levels'][lvl]['goal'][S(s)]['n']) + ')' for s in (1, 2, 3, 4, 5)] +
     ['ja' if d['e']['levels'][lvl]['goalOk'] else 'NEIN', 'ja' if d['e']['levels'][lvl]['goal90'] else 'nein'] for d in data]) + '\n'
md += '## HP-Minimum 5 / 25 / 50 %-Quantil\n\n' + C.mdTable(['Konfiguration'] + STAGE,
    [[d['n']] + [f(d['e']['levels'][lvl]['goal'][S(s)]['hp5'], 1) + ' / ' + f(d['e']['levels'][lvl]['goal'][S(s)]['hp25'], 1) + ' / ' + f(d['e']['levels'][lvl]['goal'][S(s)]['hp50'], 1)
                 for s in (1, 2, 3, 4, 5)] for d in data]) + '\n'
if any(d['e']['levels'][lvl].get('alt') for d in data):
    # alte Szenarien: HP-Minimum (Median) und Tote/Laeufe je Lebensstufe x typisch/schwach x Haeufchen
    cols = [['typisch', 0], ['typisch', 1], ['schwach', 0], ['schwach', 1]]
    for s in range(1, 6):
        def cell(d, nm, h, s=s):
            z = next((a for a in d['e']['levels'][lvl]['alt'] if a['stage'] == s and a['sc']['name'] == nm and a['sc']['h'] == h), None)
            if not z:
                return '-'
            hp = sorted(r['hpMin'] for r in z['runs'])
            idx = (len(hp) - 1) // 2
            return f(hp[idx] if 0 <= idx < len(hp) else None, 1) + ' (' + S(len([r for r in z['runs'] if r['death'] is not None])) + '/' + S(len(z['runs'])) + ')'
        md += '## Alte Szenarien ' + STAGE[s - 1] + ': HP-Minimum Median (Tote/Läufe)\n\n' + C.mdTable(['Konfiguration'] + [c[0] + ' H' + S(c[1]) for c in cols],
            [[d['n']] + [cell(d, nm, h) for nm, h in cols] for d in data if d['e']['levels'][lvl].get('alt')]) + '\n'
if bdir:
    bs = []
    for n in basisNames:
        p = os.path.join(bdir, 'basis_' + re.sub(r'\W+', '_', n, flags=re.ASCII) + '.json')
        bs.append(C.jloads(C.readFile(p)) if os.path.exists(p) else None)

    def rowOf(n, i):
        b = bs[i]
        if not b:
            return [n, '-', '-', '-', '-']
        cs = [b['cells'].get(L + '/normal') for L in ('normal', 'schwer', 'ultra')]
        return [n, cs[0]['runs'], ' / '.join(f(c['rate'], 2) for c in cs), ' / '.join(f(c['ci'][0], 1) + '–' + f(c['ci'][1], 1) for c in cs), ' / '.join(f(c['minPerDay'], 1) for c in cs)]
    md += '## Tod % Profil normal (Normal / Schwer / Ultra) und Pflege-min/Tag Profil normal\n\n' + C.mdTable(
        ['Konfiguration', 'Leben je Stufe', 'Tod % N / S / U', '95-%-Intervall N / S / U', 'Pflege-min/Tag N / S / U'], [rowOf(n, i) for i, n in enumerate(names)]) + '\n'
if opt['out']:
    C.writeFile(os.path.abspath(opt['out']), md)
print(md)
