"""Bestaetigungsrechnung mit grosser Stichprobe (Runde 4): eine Variante ueber mehrere Seeds, gepoolt, mit 95-%-Intervall und Seed-Streuung;
optional Abbau-Nachrechnung je Stufe.

  uv run --project helper/analysis helper/analysis/balancing_bestaetigung.py --base A [--seeds 1,2,3,4,5] [--runs 500] [--tag balancing-r4]
       [--sweep schwer,ultra] [--range 15] [--step 5] [--force] [--exe pfad] [--out ordner]

Ablauf: je Seed ein Aufruf  pflege_sim.exe --runs N --seed S --level alle --agg --no-trace --set <Basis> .
Pool: Sterberate = Summe Tode / Summe Laeufe (Wilson-95-%-Intervall); Streuung = Min/Max und Standardabweichung (n-1) der Seed-Raten;
  Lebensdauer Mittel = laufgewichtet, Median aus allen Todeszeiten + Engel mit exaktem Mittel; Pflege-min/Blicke je Tag gewichtet mit
  aliveDays; Krankheiten je Leben gewichtet mit Laeufen; Todesursachen und Engel Summen.
--sweep: Stufen (normal,schwer,ultra), fuer die der Abbau (schwierigkeit.<stufe>.abbau) um den Wert der Basis +- --range in --step
  Schritten nachgerechnet wird (hp_verlust bleibt wie in der Basis); gleiche Seeds/Laeufe, nur diese Stufe (--level <stufe>).
"""
import math
import os
import sys

import balancing as B
import common as C
from common import Args, S, div, jdumps, jsJoin, nowMs

opt = C.parseArgs(sys.argv[1:], {
    'base': {'def': 'A'}, 'seeds': {'def': '1,2,3,4,5'}, 'runs': {'def': 500, 'num': True}, 'tag': {'def': 'balancing-r4'}, 'sweep': {'def': ''},
    'range': {'def': 15, 'num': True}, 'step': {'def': 5, 'num': True}, 'force': {'flag': True}, 'exe': {'def': ''}, 'out': {'def': ''}
})
t0 = nowMs()
exe = C.findExe(opt.exe or None)
hash_ = B.exeHash(exe)
date = C.today()
outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, date + '-' + opt.tag)
rawDir = os.path.join(outDir, 'raw')
C.mkdirp(rawDir)
seeds = [C.jsNumber(x) for x in opt.seeds.split(',')]
v0 = B.VARIANTS.get(opt.base)
if not v0:
    raise RuntimeError('Unbekannte Basis ' + opt.base)
f = C.fmt


def wilson(k, n):
    z = 1.959964
    p = div(k, n)
    d = 1 + z * z / n
    c = (p + z * z / (2 * n)) / d
    h = z * math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / d
    return [100 * (c - h), 100 * (c + h)]


def sd(a):
    m = C.mean(a)
    return math.sqrt(B.sum([(x - m) * (x - m) for x in a]) / (len(a) - 1)) if len(a) > 1 else 0


def pool(jsons, lvl, prof):
    """jsons: ein JSON je Seed; lvl = Stufen-Index 0-2."""
    os_ = [j['byLevel'][S(lvl)][prof] for j in jsons]
    runs = B.sum([o['summary']['runs'] for o in os_])
    deaths = B.sum([o['summary']['deaths'] for o in os_])
    angels = B.sum([o['summary']['angels'] for o in os_])

    def w(fn, wt):
        return div(B.sum([fn(o) * wt(o) for o in os_]), B.sum([wt(o) for o in os_]))
    times = []
    for o in os_:
        times += o['agg']['deathTimes']
    angLife = []
    for o in os_:
        a = o['agg']
        if a['angels'] > 0:
            m = (a['lifeMin'] / 1440 - B.sum(a['deathTimes'])) / a['angels']
            for _ in range(int(a['angels'])):
                angLife.append(m)
    all_ = times + angLife
    causes = [B.sum([o['agg']['deathCause'][k] for o in os_]) for k, c in enumerate(B.CAUSES)]
    rates = [100 * o['summary']['deaths'] / o['summary']['runs'] for o in os_]
    ci = wilson(deaths, runs)
    actsPerDay = div(B.sum([(B.sum([B.sum(r) for r in o['agg']['actStage']]) - B.sum([r[7] for r in o['agg']['actStage']])) for o in os_]), B.sum([o['summary']['aliveDays'] for o in os_]))
    return Args(
        runs=runs, deaths=deaths, angels=angels, rate=100 * deaths / runs, ci=ci, rates=rates, rateSd=sd(rates), rateMin=min(rates), rateMax=max(rates),
        lifeMean=w(lambda o: o['summary']['lifeDays'], lambda o: o['summary']['runs']), lifeMedian=B.median(all_),
        minPerDay=w(lambda o: o['summary']['minPerDay'], lambda o: o['summary']['aliveDays']), looksPerDay=w(lambda o: o['summary']['looksPerDay'], lambda o: o['summary']['aliveDays']),
        actionsPerDay=actsPerDay, illnessPerLife=w(lambda o: o['summary']['illnessPerLife'], lambda o: o['summary']['runs']), causes=causes)


def runSeeds(id_, sets, level):
    return [B.runVariant({'exe': exe, 'id': id_ + '_s' + S(s), 'sets': sets, 'level': level, 'runs': opt.runs, 'seed': s, 'rawDir': rawDir, 'force': opt.force, 'hash': hash_}) for s in seeds]


def warnCount(js):
    n = 0
    for j in js:
        n = n + len(j.get('warnings') or []) + len(j.get('errors') or [])
    return n


print('exe ' + hash_ + ', Basis ' + opt.base + ', Seeds ' + jsJoin(seeds) + ', Läufe je Seed ' + S(opt.runs))
base = runSeeds(opt.base, v0['sets'], 'alle')
print('  Basis: ' + ', '.join('Cache' if r['cached'] else S(r['ms']) + ' ms' for r in base))
jb = [r['json'] for r in base]
warn = warnCount(jb)
res = {'base': opt.base, 'sets': v0['sets'], 'seeds': seeds, 'runsPerSeed': opt.runs, 'exe': hash_, 'cells': {}, 'sweep': {}, 'hashes': [j.get('hashes') for j in jb]}
md = ('# Bestätigung ' + opt.base + ': ' + S(len(seeds)) + ' Seeds (' + jsJoin(seeds, ',') + ') x ' + S(opt.runs) + ' Läufe = ' + S(len(seeds) * opt.runs) + ' Leben je Stufe und Profil\n\nexe sha256 ' + hash_ +
      '. Warnungen/Fehler der exe: ' + S(warn) + '.\n\n')
md += '`--set`-Liste: ' + ' '.join(v0['sets']) + '\n\n'
T = B.TARGET
for lvl, L in enumerate(B.LEVELS):
    rows = []
    for p in B.PROFILES:
        c = pool(jb, lvl, p)
        res['cells'][L + '/' + p] = c
        rows.append([p, c])
    md += '## ' + L + ' (Ziel Profil normal ' + S(T[L]) + ' %)\n\n'
    md += C.mdTable(['Profil', 'Leben', 'Tode', 'Sterberate %', '95-%-Intervall', 'Seed-Raten % (' + jsJoin(seeds, '/') + ')', 'Seed-SD Pkt.', 'Min–Max Pkt.', 'Engel', 'Leben Mittel d', 'Leben Median d', 'Pflege-min/Tag', 'Blicke/Tag', 'Aktionen/Tag', 'Krankheiten/Leben', 'Tod V/M/L/H/S'],
                    [[p, c.runs, c.deaths, f(c.rate, 2), f(c.ci[0], 1) + '–' + f(c.ci[1], 1), jsJoin([f(r, 1) for r in c.rates], '/'), f(c.rateSd, 2), f(c.rateMin, 1) + '–' + f(c.rateMax, 1),
                      c.angels, f(c.lifeMean, 2), f(c.lifeMedian, 2), f(c.minPerDay, 1), f(c.looksPerDay, 1), f(c.actionsPerDay, 1), f(c.illnessPerLife, 2), jsJoin(c.causes, '/')] for p, c in rows]) + '\n'
    n = res['cells'][L + '/normal']
    md += ('Abstand Profil normal zum Ziel: ' + f(n.rate - T[L], 2) + ' Pkt. (' + ('mehr als 2 Pkt. daneben' if abs(n.rate - T[L]) > 2 else 'innerhalb 2 Pkt.') +
           '); Ziel im 95-%-Intervall: ' + ('ja' if (T[L] >= n.ci[0] and T[L] <= n.ci[1]) else 'nein') + '.\n\n')

if opt.sweep:
    md += '# Abbau-Nachrechnung (hp_verlust unverändert, gleiche Seeds/Läufe)\n\n'
    for L in opt.sweep.split(','):
        lvl = B.LEVELS.index(L) if L in B.LEVELS else -1
        if lvl < 0:
            raise RuntimeError('Unbekannte Stufe ' + L)
        key = 'schwierigkeit.' + L + '.abbau='
        cen = C.jsNumber([s for s in v0['sets'] if s.startswith(key)][-1].split('=')[1])
        rowsS = []
        v = cen - opt.range
        while v <= cen + opt.range:
            sets = v0['sets'] + [key + S(v)]
            r = runSeeds(opt.base + '_' + L + '_abbau' + S(v), sets, L)
            jj = [x['json'] for x in r]
            warnS = warnCount(jj)
            if warnS:
                raise RuntimeError('Warnungen bei ' + L + ' abbau ' + S(v))
            out = {}
            for p in B.PROFILES:
                out[p] = pool(jj, lvl, p)
            res['sweep'].setdefault(L, {})[S(v)] = out
            print('  Sweep ' + L + ' abbau ' + S(v) + ' ' + jsJoin([x['ms'] for x in r], '/') + ' ms')
            rowsS.append([v, out])
            v += opt.step
        md += '## ' + L + ' (Ziel ' + S(T[L]) + ' %, Basis-Abbau ' + S(cen) + ')\n\n'
        md += C.mdTable(['abbau', 'Sterberate % a', 'Sterberate % normal (95-%-Intervall)', 'Abstand zum Ziel Pkt.', 'Seed-Raten normal %', 'Seed-SD Pkt.', 'Sterberate % f', 'Engel a/n/f', 'Pflege-min a/n/f', 'Leben Mittel d a/n/f', 'Leben Median d a/n/f', 'Krankheiten/Leben n', 'Tod normal V/M/L/H/S'],
                        [[v, f(o['aktiv'].rate, 2), f(o['normal'].rate, 2) + ' (' + f(o['normal'].ci[0], 1) + '–' + f(o['normal'].ci[1], 1) + ')', f(o['normal'].rate - T[L], 2), jsJoin([f(r, 1) for r in o['normal'].rates], '/'), f(o['normal'].rateSd, 2),
                          f(o['faul'].rate, 2), jsJoin([o[p].angels for p in B.PROFILES], '/'), jsJoin([f(o[p].minPerDay, 1) for p in B.PROFILES], '/'), jsJoin([f(o[p].lifeMean, 2) for p in B.PROFILES], '/'),
                          jsJoin([f(o[p].lifeMedian, 2) for p in B.PROFILES], '/'), f(o['normal'].illnessPerLife, 2), jsJoin(o['normal'].causes, '/')] for v, o in rowsS]) + '\n'
        best = rowsS[0]
        for r in rowsS[1:]:
            if abs(r[1]['normal'].rate - T[L]) < abs(best[1]['normal'].rate - T[L]):
                best = r
        md += 'Abbau mit kleinstem Abstand zum Ziel: ' + S(best[0]) + ' (Sterberate normal ' + f(best[1]['normal'].rate, 2) + ' %, Abstand ' + f(best[1]['normal'].rate - T[L], 2) + ' Pkt.)\n\n'
C.writeFile(os.path.join(outDir, 'bestaetigung.md'), md)
C.writeFile(os.path.join(outDir, 'bestaetigung.json'), jdumps(res, 1))
print(md)
print('fertig in ' + S(nowMs() - t0) + ' ms -> ' + outDir)
