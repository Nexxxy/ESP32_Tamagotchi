"""Szenario-Bausteine fuer Konsolen-Auswertungen (Schultag, Abend-Luecke): Zustaende aus echten Laeufen ziehen und ein Tier ueber die
Konsole (pflege_sim.exe --console, Protokoll: src/core/console/PROTOCOL.md) in einen vorgegebenen Zustand versetzen.

  sampleStates(exe, sets, level, profile, n, minuteOfDay, opts)   Zustaende (nach der Minute <minuteOfDay>) aus den Beispiel-Laeufen
                             (traces.first) der Seeds 1..n (je Aufruf --runs 10, Lauf 0): Liste { seed, stage, dow, mode, lamp, krank, hp, satt, fit,
                             spass, hyg, h }; opts.weekdays = nur Mo-Fr (startDow 0 = Montag)
  summarize(rows)            je Lebensstufe 1-5: n, Median, 25-%- und 75-%-Quantil je Wert, Haeufigkeit je Modus, Anteil Licht an, krank
  prepare(con, spec)         neues Leben in der Konsole bis zum Szenariozeitpunkt, siehe Kommentar dort
  stepTo(con, h, m)          Konsole bis zur Uhrzeit h:m vorspulen

Konsolen-Leben: die Stufen vor der Zielstufe werden auf 1 h gekuerzt, die Zielstufe auf 240 h verlaengert (bleibt waehrend des Szenarios
konstant); Zufallskrankheit ist aus (hp.krankheit_chance 0) ausser spec.zufall. Das Test-Kind gibt es in der Konsole nicht: ohne Befehl keine Aktion.
Zeilen (rows) sind einfache Dicts (Zugriff row['hp']); Stufen-Schluessel von summarize sind int.
"""
import math

import common as C
from simcon import mod as modOf

STAGE_KEYS = ['baby', 'kind', 'jugend', 'erwachsen', 'alt']   # Stufe 1-5


def sampleStates(exe, sets, level, profile, n, minuteOfDay, opts=None):
    opts = opts or {}
    rows = []
    for s in range(1, n + 1):
        r = C.runSim(exe, C.simArgs({'runs': 10, 'seed': s, 'level': level, 'profile': profile, 'sets': sets}))['json']
        lv = list(r['byLevel'].keys())[0]
        t = r['byLevel'][lv][profile]['traces']['first']
        for i in range(1, t['len']):
            abs_ = t['startMin'] + i
            if abs_ % 1440 != minuteOfDay:
                continue
            dow = (t['startDow'] + math.floor(abs_ / 1440)) % 7
            if opts.get('weekdays') and dow > 4:
                continue
            stage = next((k for k, e in enumerate(t['ends']) if i < e), -1)
            if stage < 1:
                continue
            st = t['state'][i]
            h = 0
            for k in range(0, len(t['poops']), 2):
                if t['poops'][k] <= i and i < t['poops'][k + 1]:
                    h += 1
            rows.append({'seed': s, 'stage': stage, 'dow': dow, 'mode': st & 7, 'lamp': (st >> 3) & 1, 'krank': (st >> 4) & 1,
                         'hp': t['hp'][i], 'satt': t['satt'][i], 'fit': t['fit'][i], 'spass': t['spass'][i], 'hyg': t['hyg'][i], 'h': h})
    return rows


VALS = ['hp', 'satt', 'fit', 'spass', 'hyg', 'h']


def summarize(rows):
    out = {}
    for stage in range(1, 6):
        a = [r for r in rows if r['stage'] == stage]
        if not a:
            continue
        o = {'n': len(a), 'q25': {}, 'med': {}, 'q75': {}, 'mode': [len([r for r in a if r['mode'] == m]) for m in (0, 1, 2, 3)],
             'lamp': len([r for r in a if r['lamp']]), 'krank': len([r for r in a if r['krank']])}
        for v in VALS:
            xs = [r[v] for r in a]
            o['q25'][v] = C.quantile(xs, 0.25)
            o['med'][v] = C.quantile(xs, 0.5)
            o['q75'][v] = C.quantile(xs, 0.75)
        out[stage] = o
    return out


def refill(con):
    """Alle Werte auf 100 (Vorbereitung: das unversorgte Tier soll nicht vor dem Szenario sterben)."""
    for k in ('hp', 'satt', 'fit', 'spass', 'hyg'):
        con.must('set ' + k + ' 100')


def stepTo(con, h, m, refillAll=False):
    """Konsole bis Uhrzeit h:m (naechstes Auftreten, 0 min wenn schon dort); mit refill alle 60 min Werte auf 100 (nicht in der Minute vor dem Ziel)."""
    t = con.must('time')
    n = ((h * 60 + m) - modOf(t) + 1440) % 1440
    if not n:
        return con.must('get')
    d = None
    while n > 0:
        k = min(60, n) if refillAll else n
        d = con.must('time run ' + C.S(k))
        n -= k
        if refillAll and n > 0:
            refill(con)
    return d


def prepare(con, spec):
    """spec = { stage 1-5, level, seed, phase: 'morgen' | 'abend', haeufchen (Zahl), zufall (bool: Zufallskrankheit nach der Vorbereitung wieder auf den Konfigurationswert) }
    'morgen': Start 17:00, Stufe erreichen, 20:00 ggf. Mahlzeit (Haeufchen), 21:00 Licht aus, 7:00 Licht an, Ende nach der Minute 7:29.
    'abend':  (spec.nap: Tier im Nickerchen um 17:59, d.napOk) Start 17:00, Stufe erreichen, am Folgetag 14:00 ggf. Mahlzeit (Haeufchen), Ende nach der Minute 17:59; Licht bleibt an.
    Rueckgabe: Statuszeile am Ende (haeufchen = tatsaechliche Zahl); Haeufchen-Ziel nicht erreichbar -> Statuszeile mit .haeufchenOk = false.
    Der Aufrufer setzt danach die Werte (set hp/satt/...) und rechnet das Szenario."""
    sg = spec.get
    idx = sg('stage') - 1
    chance = con.must('get hp.krankheit_chance')['hp.krankheit_chance']
    con.must('set hp.krankheit_chance 0')
    for i in range(5):
        con.must('set alter.' + STAGE_KEYS[i] + '.dauer ' + (C.S(1) if i < idx else C.S(240)))
    con.must('start seed=' + C.S(sg('seed')) + ' stufe=' + C.S(sg('level')) + ' uhr=17:00')
    for k in range(idx + 1):
        con.must('time run until stufe')
    refill(con)

    def feed():
        if not sg('haeufchen'):
            return
        con.must('set satt 30')
        con.must('act fuettern')

    d = None
    if sg('phase') == 'morgen':
        stepTo(con, 20, 0, True)
        feed()
        stepTo(con, 21, 0, True)
        con.must('act licht')
        stepTo(con, 7, 0, True)
        con.must('act licht_an')
        d = stepTo(con, 7, 29)
    else:
        # Folgetag: die Stufe ist am Vorabend erreicht; bis 14:00 des naechsten Tages laufen lassen
        t = con.must('time')
        if modOf(t) >= 14 * 60:
            stepTo(con, 0, 0, True)   # Mitternacht ueberschreiten
        stepTo(con, 14, 0, True)
        feed()
        if sg('nap'):
            # Tier ins Nickerchen schicken: Fitness unter schlaf.nickerchen_unter, 30 min Ruhe; das Nickerchen laeuft ueber 17:59 hinaus weiter
            stepTo(con, 17, 29, True)
            con.must('set fit 20')
            d = stepTo(con, 17, 59)
            d['napOk'] = d.modus == 2
        else:
            d = stepTo(con, 17, 59, True)
    if sg('zufall'):
        con.must('set hp.krankheit_chance ' + C.S(chance))
    d['haeufchenOk'] = (d.haeufchen == (sg('haeufchen') or 0))
    return d
