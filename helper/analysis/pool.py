"""Mehrere Seeds zusammenfassen (Python, nur Standardbibliothek): Sterberate mit Wilson-Intervall, Pflegezeit, Todesursachen,
Todesstufe, Tageszeit des Todes. Aufbauend auf balancing.py (runVariant liest/schreibt den Rohdaten-Zwischenspeicher).

  pool(jsons, lvl, prof)     jsons = Liste der exe-JSONs (je Seed ein Aufruf mit --agg), lvl 0-2, prof aktiv|normal|faul
  runSeeds(opts)             opts = { exe, hash, id, sets, level, runs, seeds, rawDir, force } -> Liste JSONs (Cache gzip)
  wilson(k, n)               95-%-Intervall in % [lo, hi]

Tageszeit des Todes: Todesminute = deathTimes * 1440 (Minuten seit Start), Uhrzeit = (simulation.start_uhrzeit + Minute) mod 1440.
Das Ergebnis von pool ist ein Args-Objekt (Zugriff als p.rate oder p['rate']).
"""
import math

import balancing as B
import common as C
from common import NAN, Args, div, jsRound


def wilson(k, n):
    if not n:
        return [NAN, NAN]
    z = 1.959964
    p = k / n
    d = 1 + z * z / n
    c = (p + z * z / (2 * n)) / d
    h = z * math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / d
    return [100 * (c - h), 100 * (c + h)]


def mean(a):
    return div(B.sum(a), len(a))


def sd(a):
    m = mean(a)
    return math.sqrt(B.sum([(x - m) * (x - m) for x in a]) / (len(a) - 1)) if len(a) > 1 else 0


def pool(jsons, lvl, prof):
    os_ = [j['byLevel'][C.S(lvl)][prof] for j in jsons]
    startMin = jsons[0]['config']['simulation']['start_uhrzeit']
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
    hour = [0] * 24
    for t in times:
        m = (startMin + jsRound(t * 1440)) % 1440
        hour[math.floor(m / 60)] += 1

    def sum6(key):
        return [B.sum([o['agg'][key][k] for o in os_]) for k in range(6)]

    def sumStage(key):
        return [[B.sum([o['agg'][key][s][c] for o in os_]) for s in range(6)] for c in range(5)]

    rates = [100 * o['summary']['deaths'] / o['summary']['runs'] for o in os_]
    aliveDays = B.sum([o['summary']['aliveDays'] for o in os_])
    actsPerDay = B.sum([B.sum([B.sum(r) for r in o['agg']['actStage']]) - B.sum([r[7] for r in o['agg']['actStage']]) for o in os_]) / aliveDays

    def stageMin(s):
        # null * Zahl = 0 in JavaScript (Stufe ohne Lebenszeit hat minPerDay null)
        return div(B.sum([(o['summary']['stages'][s - 1]['minPerDay'] or 0) * (o['summary']['stages'][s - 1]['days'] or 0) for o in os_]),
                   B.sum([(o['summary']['stages'][s - 1]['days'] or 0) for o in os_]))

    return Args(
        runs=runs, deaths=deaths, angels=angels, rate=100 * deaths / runs, ci=wilson(deaths, runs), rates=rates, rateSd=sd(rates),
        rateMin=min(rates), rateMax=max(rates),
        lifeMean=w(lambda o: o['summary']['lifeDays'], lambda o: o['summary']['runs']), lifeMedian=B.median(times + angLife),
        minPerDay=w(lambda o: o['summary']['minPerDay'], lambda o: o['summary']['aliveDays']),
        looksPerDay=w(lambda o: o['summary']['looksPerDay'], lambda o: o['summary']['aliveDays']),
        actionsPerDay=actsPerDay, illnessPerLife=w(lambda o: o['summary']['illnessPerLife'], lambda o: o['summary']['runs']),
        causes=[B.sum([o['agg']['deathCause'][k] for o in os_]) for k in range(5)],   # Verhungern, Müdigkeit, Langeweile, Häufchen, Schmutz
        deathStage=sum6('deathStage'),   # Index 1-5 = Baby ... Alt
        deathHour=hour, aliveDays=aliveDays,
        aliveStage=sum6('aliveStage'),
        **{
            'def': sumStage('defMinStage'),
            'defStrong': sumStage('defStrongMinStage'),
            'mode': sumStage('modeStage'),   # wach, Nachtschlaf, Nickerchen, Betreuung, Ei
            'minPerDayStage': [stageMin(s) for s in (1, 2, 3, 4, 5)],
        })


def runSeeds(o):
    """Je Seed ein exe-Aufruf (Cache), Ergebnis = Liste der JSONs."""
    g = o.get
    return [B.runVariant({'exe': g('exe'), 'id': g('id') + '_s' + C.S(s), 'sets': g('sets'), 'level': g('level') or 'alle', 'profile': g('profile'),
                          'runs': g('runs'), 'seed': s, 'rawDir': g('rawDir'), 'force': g('force'), 'hash': g('hash')})['json'] for s in g('seeds')]
