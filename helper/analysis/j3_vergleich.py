"""Kompakte Tabellen aus den j3_<name>.json (j3_spass.py): (1) je Konfiguration/Stufe/Profil/Spieltrieb Tod %, Pflege-min und die Jugend-Kennzahlen,
(2) je Lebensstufe Langeweile-Mangel/starke Zone/Nickerchen/Spaß 7:00 bei Spieltrieb 200 (Standard).

  python helper/analysis/j3_vergleich.py --dir out/2026-12-12-j3 --names Standard,K80,K85 [--out datei.md]
"""
import os
import re
import sys

import common as C
from common import NAN, S

opt = C.parseArgs(sys.argv[1:], {'dir': {'def': ''}, 'names': {'def': 'Standard'}, 'out': {'def': ''}})
dir_ = os.path.abspath(opt['dir'])
names = opt['names'].split(',')
data = {}
for n in names:
    data[n] = C.jloads(C.readFile(os.path.join(dir_, 'j3_' + re.sub(r'\W+', '_', n, flags=re.ASCII) + '.json')))
f = C.fmt


def pct(a, b):
    return 100 * a / b if b > 0 else NAN


ST = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
md = '# J3 Vergleich\n\n'
md += '## 1. Tod und Pflegezeit je Spieltrieb Jugend (Jugend = Stufe 3: Anteil Lebenszeit)\n\n'
rows = []
for n in names:
    for k in data[n]['res']:
        L, t, p = k.split('/')
        c = data[n]['res'][k]['pool']
        sp = data[n]['res'][k]['spass7'].get('3')
        rows.append([n, L, p, t, c['runs'], f(c['rate'], 2), f(c['ci'][0], 1) + '–' + f(c['ci'][1], 1), f(c['minPerDay'], 1), f(c['minPerDayStage'][2], 1),
                     S(c['deathStage'][3]) + '/' + S(c['deaths']),
                     f(pct(c['def'][2][3], c['aliveStage'][3]), 1), f(pct(c['defStrong'][2][3], c['aliveStage'][3]), 1), f(pct(c['mode'][2][3], c['aliveStage'][3]), 1),
                     f(sp['med'], 1) + ' (' + f(sp['q25'], 1) + ')' if sp else '-'])
md += C.mdTable(['Konfig', 'Stufe', 'Profil', 'Spieltrieb Jugend %', 'Leben', 'Tod %', '95-%-Intervall', 'Pflege-min/Tag gesamt', 'Pflege-min/Tag in Jugend', 'Tode in Jugend / alle Tode',
                 'Jugend: Langeweile-Mangel %', 'davon stark %', 'Nickerchen %', 'Spaß 7:00 Median (25 %)'], rows) + '\n'
md += '## 2. Alle Lebensstufen (Spieltrieb Jugend 200 %): Anteil Lebenszeit\n\n'
rows2 = []
for n in names:
    for k in [k for k in data[n]['res'] if k.split('/')[1] == '200']:
        L, t, p = k.split('/')
        c = data[n]['res'][k]['pool']
        for s in (1, 2, 3, 4, 5):
            sp = data[n]['res'][k]['spass7'].get(S(s))
            rows2.append([n, L, p, ST[s - 1], f(c['aliveStage'][s], 0), f(pct(c['def'][2][s], c['aliveStage'][s]), 1), f(pct(c['defStrong'][2][s], c['aliveStage'][s]), 1),
                          f(pct(c['mode'][2][s], c['aliveStage'][s]), 1), f(pct(c['mode'][1][s], c['aliveStage'][s]), 1),
                          f(sp['med'], 1) + ' (' + f(sp['q25'], 1) + ') n=' + S(sp['n']) if sp else '-'])
md += C.mdTable(['Konfig', 'Stufe', 'Profil', 'Lebensstufe', 'Lebenszeit min', 'Langeweile-Mangel %', 'davon stark %', 'Nickerchen %', 'Nachtschlaf %', 'Spaß 7:00 Median (25 %)'], rows2) + '\n'
out = os.path.abspath(opt['out']) if opt['out'] else os.path.join(dir_, 'j3_vergleich.md')
C.writeFile(out, md)
print(md)
print('-> ' + out)
