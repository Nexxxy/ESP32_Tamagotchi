"""Raster ueber schwierigkeit.<stufe>.abbau (und optional hp_verlust) auf die Ziel-Sterberaten 5/25/46 % (Profil normal), je Zelle mehrere Seeds
gepoolt. Basis = Standardwerte der exe (oder --variant / --alt / --set).

  uv run --project helper/analysis helper/analysis/raster_ziel.py --levels normal --abbau 60-100 [--hp 70] [--seeds 1,2,3,4] [--runs 500] [--tol 2] [--tag j-raster]
       [--variant A] [--alt] [--set pfad=wert ...] [--force] [--exe pfad] [--out ordner]
  --abbau  Bereich "von-bis" (Schritt 5, Schema-Schritt) oder Komma-Liste; --hp ebenso ("70" oder "70-100" oder "70,80"); Schritt 5.
  Ausgabe: raster_<stufe>_<hp-Text>.csv (alle Profile), raster_<stufe>_<hp-Text>.md (Tabelle + Treffer); je Zelle Leben = Seeds x Laeufe.
  Treffer = Sterberate Profil normal innerhalb Ziel +- tol Prozentpunkte (Normal 5, Schwer 25, Ultra 46).
"""
import os
import re
import sys

import balancing as B
import common as C
import pool as P
from common import S, jsJoin, nowMs

opt = C.parseArgs(sys.argv[1:], {
    'levels': {'def': 'normal,schwer,ultra'}, 'abbau': {'def': ''}, 'hp': {'def': '70'}, 'seeds': {'def': '1,2,3,4'}, 'runs': {'def': 500, 'num': True}, 'tol': {'def': 2, 'num': True},
    'tag': {'def': 'j-raster'}, 'variant': {'def': ''}, 'alt': {'flag': True}, 'set': {'multi': True}, 'force': {'flag': True}, 'exe': {'def': ''}, 'out': {'def': ''}
})
t0 = nowMs()
exe = C.findExe(opt.exe or None)
hash_ = B.exeHash(exe)
date = C.today()
outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, date + '-' + opt.tag)
rawDir = os.path.join(outDir, 'raw')
C.mkdirp(rawDir)
seeds = [C.jsNumber(x) for x in opt.seeds.split(',')]
base = (B.VARIANTS[opt.variant]['sets'] if opt.variant else B.ALT if opt.alt else []) + list(opt['set'])
f = C.fmt
DEF_RANGE = {'normal': '60-100', 'schwer': '90-160', 'ultra': '115-200'}


def list_(txt):
    if ',' in txt:
        return [C.jsNumber(x) for x in txt.split(',')]
    m = re.match(r'^(\d+)-(\d+)$', txt)
    if not m:
        return [C.jsNumber(txt)]
    out = []
    v = C.jsNumber(m.group(1))
    while v <= C.jsNumber(m.group(2)):
        out.append(v)
        v += 5
    return out


hps = list_(opt.hp)
hpTxt = 'h' + S(hps[0]) if len(hps) == 1 else 'h' + S(hps[0]) + '-' + S(hps[-1])
levels = opt.levels.split(',')
baseName = opt.variant or ('ALT' if opt.alt else 'Standard')
print('exe ' + hash_ + ', Basis ' + baseName + ', Stufen ' + jsJoin(levels) + ', hp_verlust ' + jsJoin(hps) + ', Seeds ' + jsJoin(seeds) + ' x ' + S(opt.runs))

for L in levels:
    lvl = B.LEVELS.index(L)
    abs_ = list_(opt.abbau or DEF_RANGE[L])
    rows = []
    for hv in hps:
        for ab in abs_:
            sets = base + ['schwierigkeit.' + L + '.hp_verlust=' + S(hv), 'schwierigkeit.' + L + '.abbau=' + S(ab)]
            jsons = P.runSeeds({'exe': exe, 'hash': hash_, 'id': 'r_' + L + '_h' + S(hv) + '_a' + S(ab), 'sets': sets, 'level': L, 'runs': opt.runs, 'seeds': seeds, 'rawDir': rawDir, 'force': opt.force})
            warn = 0
            for j in jsons:
                warn = warn + len(j.get('warnings') or []) + len(j.get('errors') or [])
            if warn:
                raise RuntimeError('Warnungen/Fehler der exe bei ' + L + ' h' + S(hv) + ' a' + S(ab))
            cell = {'hv': hv, 'ab': ab}
            for p in B.PROFILES:
                cell[p] = P.pool(jsons, lvl, p)
            rows.append(cell)
    target = B.TARGET[L]
    # CSV
    head = ['level', 'hp_verlust', 'abbau', 'leben']
    for p in B.PROFILES:
        for c in ['tod_pct', 'ci_lo', 'ci_hi', 'engel', 'pflege_min', 'leben_mittel_d', 'krankheiten']:
            head.append(p + '_' + c)
    for p in B.PROFILES:
        for c in B.CAUSES:
            head.append(p + '_ursache_' + c)

    def numCell(x):
        return S(x).replace('.', ',', 1) if isinstance(x, (int, float)) and not isinstance(x, bool) else x

    lines = [C.csvLine(head)]
    for r in rows:
        cells = [L, r['hv'], r['ab'], r['normal'].runs]
        for p in B.PROFILES:
            cells += [numCell(x) for x in [r[p].rate, r[p].ci[0], r[p].ci[1], r[p].angels, r[p].minPerDay, r[p].lifeMean, r[p].illnessPerLife]]
        for p in B.PROFILES:
            cells += r[p].causes
        lines.append(C.csvLine(cells))
    C.writeFile(os.path.join(outDir, 'raster_' + L + '_' + hpTxt + '.csv'), '\n'.join(lines) + '\n')
    # Markdown
    md = ('# Raster ' + L + ', hp_verlust ' + jsJoin(hps, '/') + ', Basis ' + baseName + '\n\nexe ' + hash_ + '; Seeds ' + jsJoin(seeds, ',') + ' x ' + S(opt.runs) + ' = ' + S(len(seeds) * opt.runs) +
          ' Leben je Zelle und Profil; Ziel Profil normal ' + S(target) + ' % +- ' + S(opt.tol) + ' Pkt. (fett = Treffer).\n\n`--set` Basis: ' + (' '.join(base) if base else '(keine)') + '\n\n')
    tableRows = []
    for r in rows:
        hit = abs(r['normal'].rate - target) <= opt.tol
        b = (lambda s, hit=hit: '**' + s + '**' if hit else s)
        tableRows.append([r['hv'], r['ab'], r['normal'].runs, f(r['aktiv'].rate, 2), b(f(r['normal'].rate, 2)) + ' (' + f(r['normal'].ci[0], 1) + '–' + f(r['normal'].ci[1], 1) + ')', f(r['faul'].rate, 1),
                          jsJoin([f(r[p].minPerDay, 1) for p in B.PROFILES], '/'), r['normal'].angels, jsJoin(r['normal'].causes, '/'), f(r['normal'].lifeMean, 2), 'ja' if hit else ''])
    md += C.mdTable(['hp_verlust', 'abbau', 'Leben', 'Tod % aktiv', 'Tod % normal (95-%-Intervall)', 'Tod % faul', 'Pflege-min aktiv/normal/faul', 'Engel normal', 'Ursachen normal V/M/L/H/S', 'Leben Mittel d normal', 'Treffer'],
                    tableRows) + '\n'
    C.writeFile(os.path.join(outDir, 'raster_' + L + '_' + hpTxt + '.md'), md)
    print(md)
print('fertig in ' + S(nowMs() - t0) + ' ms -> ' + outDir)
