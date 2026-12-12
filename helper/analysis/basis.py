"""Basis-Auswertung einer Konfiguration (Standardwerte oder --set-Liste): je Stufe x Profil Tod %, Pflege-min/Tag, Todesursachen,
Lebensstufe beim Tod und Tageszeit des Todes (Stundenhistogramm). Mehrere Seeds gepoolt (je Seed ein exe-Aufruf).

  uv run --project helper/analysis helper/analysis/basis.py [--seeds 1,2,3,4] [--runs 500] [--set pfad=wert ...] [--label Standard] [--tag j-basis]
       [--levels normal,schwer,ultra] [--alt] [--force] [--exe pfad] [--out ordner]
  --alt   Basis = ALT (Werte vor dem Balancing, balancing.py) statt Standardwerte; --set gewinnt immer.
  --variant <id>   Basis = Variante aus balancing.py (z. B. A = Paket A ohne Fragerunde J).

Ausgabe (helper/analysis/out/<Datum>-<tag>/): basis_<label>.md (Tabellen), basis_<label>.json (Rohzahlen), raw/ (gzip-Cache der exe-Laeufe).
Definition Tageszeit des Todes: Stunde = floor(((start_uhrzeit + Todesminute) mod 1440) / 60) (Todesminute = Minuten seit Eistart).
Lebensstufe beim Tod und Tageszeit sind getrennte Randverteilungen (das Aggregat der exe hat sie nicht gemeinsam).
"""
import math
import os
import re
import sys

import balancing as B
import common as C
import pool as P
from common import S, jdumps, jsJoin, nowMs

opt = C.parseArgs(sys.argv[1:], {
    'seeds': {'def': '1,2,3,4'}, 'runs': {'def': 500, 'num': True}, 'set': {'multi': True}, 'label': {'def': 'Standard'}, 'tag': {'def': 'j-basis'},
    'levels': {'def': 'normal,schwer,ultra'}, 'alt': {'flag': True}, 'variant': {'def': ''}, 'force': {'flag': True}, 'exe': {'def': ''}, 'out': {'def': ''}
})
t0 = nowMs()
exe = C.findExe(opt.exe or None)
hash_ = B.exeHash(exe)
date = C.today()
outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, date + '-' + opt.tag)
rawDir = os.path.join(outDir, 'raw')
C.mkdirp(rawDir)
seeds = [C.jsNumber(x) for x in opt.seeds.split(',')]
sets = (B.VARIANTS[opt.variant]['sets'] if opt.variant else B.ALT if opt.alt else []) + list(opt['set'])
f = C.fmt
STAGES = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
levels = opt.levels.split(',')
labelId = re.sub(r'\W+', '_', opt.label, flags=re.ASCII)

jsons = P.runSeeds({'exe': exe, 'hash': hash_, 'id': 'basis_' + labelId, 'sets': sets, 'level': 'alle', 'runs': opt.runs, 'seeds': seeds, 'rawDir': rawDir, 'force': opt.force})
warn = 0
for j in jsons:
    warn = warn + len(j.get('warnings') or []) + len(j.get('errors') or [])
res = {'label': opt.label, 'sets': sets, 'seeds': seeds, 'runsPerSeed': opt.runs, 'exe': hash_, 'startUhr': jsons[0]['config']['simulation']['start_uhrzeit'], 'cells': {}}
md = ('# Basis ' + opt.label + '\n\nexe sha256 ' + hash_ + '; Seeds ' + jsJoin(seeds, ',') + ' x ' + S(opt.runs) + ' Läufe = ' + S(len(seeds) * opt.runs) + ' Leben je Stufe und Profil; Warnungen/Fehler der exe: ' + S(warn) +
      '.\n\n`--set`: ' + (' '.join(sets) if sets else '(keine, Standardwerte der exe)') + '\n\n')
for lvl, L in enumerate(B.LEVELS):
    if L in levels:
        for p in B.PROFILES:
            res['cells'][L + '/' + p] = P.pool(jsons, lvl, p)

cellItems = list(res['cells'].items())
md += '## Tod und Pflegezeit\n\n'
md += C.mdTable(['Stufe', 'Profil', 'Leben', 'Tode', 'Tod %', '95-%-Intervall', 'Seed-Raten % ' + jsJoin(seeds, '/'), 'Engel', 'Leben Mittel d', 'Pflege-min/Tag', 'Aktionen/Tag', 'Krankheiten/Leben'],
                [k.split('/') + [c.runs, c.deaths, f(c.rate, 2), f(c.ci[0], 1) + '–' + f(c.ci[1], 1), jsJoin([f(r, 1) for r in c.rates], '/'), c.angels, f(c.lifeMean, 2), f(c.minPerDay, 1), f(c.actionsPerDay, 1), f(c.illnessPerLife, 2)]
                 for k, c in cellItems]) + '\n'
md += '## Pflege-min/Tag je Lebensstufe\n\n'
md += C.mdTable(['Stufe', 'Profil'] + STAGES, [k.split('/') + [f(v, 1) for v in c.minPerDayStage] for k, c in cellItems]) + '\n'
md += '## Todesursachen (Anzahl Tode)\n\n'
md += C.mdTable(['Stufe', 'Profil', 'Tode'] + B.CAUSES, [k.split('/') + [c.deaths] + c.causes for k, c in cellItems]) + '\n'
md += '## Lebensstufe beim Tod (Anzahl Tode)\n\n'
md += C.mdTable(['Stufe', 'Profil', 'Tode'] + STAGES, [k.split('/') + [c.deaths] + c.deathStage[1:] for k, c in cellItems]) + '\n'
md += '## Uhrzeit des Todes (Stundenhistogramm, Anzahl Tode je Stunde 0-23, Startuhrzeit ' + S(res['startUhr']) + ' min = ' + S(math.floor(res['startUhr'] / 60)) + ':00)\n\n'
hh = [S(h) for h in range(24)]
md += C.mdTable(['Stufe', 'Profil', 'Tode'] + hh, [k.split('/') + [c.deaths] + c.deathHour for k, c in cellItems]) + '\n'
C.writeFile(os.path.join(outDir, 'basis_' + labelId + '.md'), md)
C.writeFile(os.path.join(outDir, 'basis_' + labelId + '.json'), jdumps(res, 1))
print(md)
print('fertig in ' + S(nowMs() - t0) + ' ms -> ' + outDir)
