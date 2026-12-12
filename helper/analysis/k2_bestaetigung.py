"""Bestaetigungs-Tabellen der Fragerunde K2 fuer eine Konfiguration aus basis_<name>.json (basis.py) und j3_<name>.json (j3_spass.py).

  python helper/analysis/k2_bestaetigung.py --basis-dir out/2026-12-12-k2-bestaetigung --name K_H140_N85 [--j3-dir out/2026-12-12-k2-j3] [--trieb 150] [--out datei.md]
Inhalt: Tod % (Wilson-95-%-Intervall) je Stufe x Profil, Pflege-min/Tag gesamt und je Lebensstufe, Todesursachen, Lebensstufe beim Tod, Tode 21-7 Uhr
(Stunden 21-23 und 0-6 des Stundenhistogramms, Anteil an den Toden), Jugend-Langeweile (Anteil Lebenszeit im Mangel / in der starken Zone) aus j3_spass.py.
"""
import os
import re
import sys

import balancing as B
import common as C
from common import NAN, S

opt = C.parseArgs(sys.argv[1:], {'basis-dir': {'def': ''}, 'name': {'def': 'K'}, 'j3-dir': {'def': ''}, 'trieb': {'def': '150'}, 'out': {'def': ''}})
f = C.fmt
safe = re.sub(r'\W+', '_', opt['name'], flags=re.ASCII)
b = C.jloads(C.readFile(os.path.join(os.path.abspath(opt['basis-dir']), 'basis_' + safe + '.json')))
ST = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
md = ('# Bestätigung ' + opt['name'] + '\n\nSeeds ' + ','.join(S(x) for x in b['seeds']) + ' x ' + S(b['runsPerSeed']) + ' = ' + S(len(b['seeds']) * b['runsPerSeed']) +
      ' Leben je Stufe und Profil; exe ' + S(b['exe']) + '\n\n`--set`: ' + ' '.join(b['sets']) + '\n\n')
cells = list(b['cells'].items())


def lp(k):
    return k.split('/')


md += '## Tod und Pflege\n\n' + C.mdTable(['Stufe', 'Profil', 'Leben', 'Tode', 'Tod %', '95-%-Intervall', 'Seed-Raten % (Min–Max)', 'Engel', 'Pflege-min/Tag', 'Krankheiten/Leben'],
                                          [[lp(k)[0], lp(k)[1], c['runs'], c['deaths'], f(c['rate'], 2), f(c['ci'][0], 1) + '–' + f(c['ci'][1], 1),
                                            f(min(c['rates']), 1) + '–' + f(max(c['rates']), 1), c['angels'], f(c['minPerDay'], 1), f(c['illnessPerLife'], 2)] for k, c in cells]) + '\n'
md += '## Pflege-min/Tag je Lebensstufe\n\n' + C.mdTable(['Stufe', 'Profil'] + ST, [lp(k) + [f(v, 1) for v in c['minPerDayStage']] for k, c in cells]) + '\n'
md += '## Todesursachen (Anzahl Tode)\n\n' + C.mdTable(['Stufe', 'Profil', 'Tode'] + B.CAUSES, [lp(k) + [c['deaths']] + list(c['causes']) for k, c in cells]) + '\n'
md += '## Lebensstufe beim Tod (Anzahl Tode)\n\n' + C.mdTable(['Stufe', 'Profil', 'Tode'] + ST, [lp(k) + [c['deaths']] + list(c['deathStage'][1:]) for k, c in cells]) + '\n'


def night(c):
    n = 0
    for h in range(24):
        if h >= 21 or h < 7:
            n += c['deathHour'][h]
    return n


md += '## Tode zwischen 21 und 7 Uhr (Uhrzeit = Startuhrzeit + Todesminute)\n\n' + C.mdTable(['Stufe', 'Profil', 'Tode', 'davon 21-7 Uhr', 'Anteil %'],
    [lp(k) + [c['deaths'], night(c), f(100 * night(c) / c['deaths'], 1) if c['deaths'] else '-'] for k, c in cells]) + '\n'
if opt['j3-dir']:
    j = C.jloads(C.readFile(os.path.join(os.path.abspath(opt['j3-dir']), 'j3_' + safe + '.json')))
    rows = []
    for k, v in j['res'].items():
        L, t, p = k.split('/')
        if t != opt['trieb']:
            continue
        c = v['pool']

        def pct(a, d):
            return 100 * a / d if d > 0 else NAN
        sp3 = v.get('spass7') and v['spass7'].get('3')
        rows.append([L, p, 'Jugend', f(pct(c['def'][2][3], c['aliveStage'][3]), 1), f(pct(c['defStrong'][2][3], c['aliveStage'][3]), 1), f(pct(c['mode'][2][3], c['aliveStage'][3]), 1),
                     f(pct(c['mode'][1][3], c['aliveStage'][3]), 1), f(sp3['med'], 1) + ' (' + S(sp3['n']) + ')' if sp3 else '-'])
    md += '## Jugend-Langeweile (Spieltrieb Jugend ' + opt['trieb'] + ' %; Anteil der Lebenszeit der Jugend)\n\n' + C.mdTable(
        ['Stufe', 'Profil', 'Lebensstufe', 'Langeweile-Mangel %', 'davon starke Zone %', 'Nickerchen %', 'Nachtschlaf %', 'Spaß 7:00 Median (n)'], rows) + '\n'
if opt['out']:
    C.writeFile(os.path.abspath(opt['out']), md)
print(md)
