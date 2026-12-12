"""Echte Morgenstaende (7:29, Mo-Fr) aus Beispiel-Leben und Schultag-Lauf ueber die Konsole (Fragerunde K2).

  sampleReal(exe, sets, level, profile, nSeeds)   Zustaende nach der Minute 7:29 an Wochentagen aus traces.first der Seeds 1..nSeeds:
       { seed, stage, dow, mode, lamp, krank, hp, satt, fit, spass, hyg, h (Haeufchen), age (Liegezeit des aeltesten Haeufchens, Minuten, so wie die
         Spiellogik zaehlt: Minuten ausserhalb des Schonzeit-Nachtschlafs), ageRaw (Minuten seit Erscheinen) }
  pickSample(rows, cap)      je Lebensstufe hoechstens cap nicht kranke Zustaende (gleichmaessig ueber die Liste verteilt) + alle kranken
  Worker                     ein Konsolen-Prozess; run(row) bereitet das Tier moeglichst wie den echten Morgen vor und rechnet den Schultag
  runAll(exe, sets, rows, opts)   mehrere Zustaende parallel (Threads, je einer mit eigenem Konsolen-Prozess) abarbeiten

Was die Konsole setzen kann: hp, satt, fit, spass, hyg (nach dem Vorbereiten, 7:29), Haeufchen-ZAHL und -ALTER nur indirekt (Mahlzeit zu gewuerfelter
Zeit, Versuche mit anderem Seed bis Zahl, Betriebsart, Licht und Liegezeit passen), Betriebsart/Licht ueber den Ablauf (Licht an um 7:00 / nicht /
wecken). NICHT setzbar: unruhige Nacht (unruhig), allein-Uhr, Heil-Buff, Haeufchen-Uhr, Zufallszahl-Strom, Wochentag.
"""
import math
import re
import sys
import threading
from concurrent.futures import ThreadPoolExecutor

import common as C
from common import S, jsRound
from simcon import Con

STAGE_KEYS = ['baby', 'kind', 'jugend', 'erwachsen', 'alt']
SCH_AB = 1080
SCH_BIS = 420


def inSchonzeit(mod):
    return mod >= SCH_AB or mod < SCH_BIS


def sampleReal(exe, sets, level, profile, nSeeds, frm=None):
    rows = []
    frm = frm or 1
    for s in range(frm, frm + nSeeds):
        r = C.runSim(exe, C.simArgs({'runs': 10, 'seed': s, 'level': level, 'profile': profile, 'sets': sets}))['json']
        lv = list(r['byLevel'].keys())[0]
        t = r['byLevel'][lv][profile]['traces']['first']
        for i in range(1, t['len']):
            abs_ = t['startMin'] + i
            if abs_ % 1440 != 449:
                continue
            dow = (t['startDow'] + math.floor(abs_ / 1440)) % 7
            if dow > 4:
                continue
            stage = next((k for k, e in enumerate(t['ends']) if i < e), -1)
            if stage < 1:
                continue
            st = t['state'][i]
            h = 0
            oldest = -1
            for k in range(0, len(t['poops']), 2):
                if t['poops'][k] <= i and i < t['poops'][k + 1]:
                    h += 1
                    if oldest < 0 or t['poops'][k] < oldest:
                        oldest = t['poops'][k]
            age = 0
            ageRaw = 0
            if h:
                ageRaw = i - oldest
                for j in range(oldest + 1, i + 1):
                    prot = (t['state'][j] & 7) == 1 and inSchonzeit((t['startMin'] + j) % 1440)
                    if not prot:
                        age += 1
            rows.append({'seed': s, 'stage': stage, 'dow': dow, 'mode': st & 7, 'lamp': (st >> 3) & 1, 'krank': (st >> 4) & 1,
                         'hp': t['hp'][i], 'satt': t['satt'][i], 'fit': t['fit'][i], 'spass': t['spass'][i], 'hyg': t['hyg'][i],
                         'h': h, 'age': age, 'ageRaw': ageRaw})
    return rows


def pickSample(rows, cap):
    out = []
    for stage in range(1, 6):
        a = [r for r in rows if r['stage'] == stage and not r['krank']]
        if len(a) <= cap:
            out += a
        else:
            for k in range(cap):
                out.append(a[math.floor((k + 0.5) * len(a) / cap)])
        out += [r for r in rows if r['stage'] == stage and r['krank']]
    return out


def parseEvt(lines):
    out = []
    for l in lines:
        m = re.match(r'#evt (-?\d+) (\S+)(?: (\S+))?', l)
        if m:
            out.append({'min': int(m.group(1)), 'name': m.group(2), 'val': m.group(3)})
    return out


def _parseIntHex(s):
    """parseInt(s, 16) (NaN -> None)."""
    if s is None:
        return None
    m = re.match(r'\s*([+-]?)(?:0[xX])?([0-9a-fA-F]+)', s)
    if not m:
        return None
    v = int(m.group(2), 16)
    return -v if m.group(1) == '-' else v


def rng(seed):
    """kleiner deterministischer Zufall (mulberry32)"""
    M = 0xFFFFFFFF
    state = [seed & M]

    def nxt():
        state[0] = (state[0] + 0x6D2B79F5) & M
        t = state[0]
        t = ((t ^ (t >> 15)) * (t | 1)) & M
        t ^= (t + (((t ^ (t >> 7)) * (t | 61)) & M)) & M
        return ((t ^ (t >> 14)) & M) / 4294967296
    return nxt


def clock(m):
    return (1020 + m) % 1440   # Start 17:00


class _Tot(Exception):
    pass


class Worker:
    def __init__(self, exe, sets, opts=None):
        self.exe = exe
        self.sets = sets
        self.opts = {'budget': 150, 'tolAge': 15, 'dauer': 510, 'level': 'normal'}
        self.opts.update(opts or {})
        self.con = Con(exe, {'sets': sets})
        self.ready = False

    def init(self):
        self.con.must('evt on')
        self.con.must('set hp.krankheit_chance 0')
        self.ready = True

    def close(self):
        self.con.close()

    def refill(self):
        for k in ('hp', 'satt', 'fit', 'spass', 'hyg'):
            self.con.must('set ' + k + ' 100')

    def runTo(self, st, target, ev):
        """bis Minute target rechnen (stuendlich auffuellen, nicht vor dem letzten Stueck); sammelt Ereignisse."""
        d = st
        while d['min'] < target:
            k = min(60, target - d['min'])
            d = self.con.must('time run ' + S(k))
            if d['tot']:
                raise _Tot('tot')
            ev += parseEvt(d['_evt'])
            if d['min'] < target:
                self.refill()
        return d

    def attempt(self, row, seed, plan):
        """Ein Vorbereitungsversuch. Rueckgabe { d (Status 7:29), age }."""
        con = self.con
        idx = row['stage'] - 1
        for i in range(5):
            con.must('set alter.' + STAGE_KEYS[i] + '.dauer ' + (S(1) if i < idx else S(240)))
        d = con.must('start seed=' + S(seed) + ' stufe=' + S(self.opts['level']) + ' uhr=17:00')
        ev = []
        for k in range(idx + 1):
            d = con.must('time run until stufe')
        self.refill()
        # Haeufchen aus der Vorlaufzeit wegraeumen
        for g in range(8):
            d = con.must('get')
            if not d['haeufchen']:
                break
            con.must('act sauber')
        self.refill()
        d = con.must('get')
        reach = d['min']
        # Licht aus um 21:00 (fruehestens 30 min nach Erreichen der Stufe), Morgen 7:29 danach
        base = reach + 30
        L = base + ((1260 - clock(base) + 1440) % 1440)
        E = L + 629
        T7 = E - 29
        r = rng(plan['rseed'])
        feeds = []
        for k in range(row['h']):
            feeds.append(math.floor(reach + 5 + r() * max(1, L - 5 - (reach + 5))))
        if row['h'] == 1 and plan['zielF']:
            # Ein wartendes Haeufchen erscheint 30 min nach der Mahlzeit: Mahlzeit so legen, dass das Haeufchen die Zielliegezeit hat
            jit = jsRound((r() - 0.5) * 8)
            f = L - row['age'] - 1 if row['age'] >= 31 else E - row['age'] - 30
            feeds[0] = max(reach + 2, min(E - 31, f + jit))
        feeds.sort()
        sched = [{'m': m, 'a': 'feed'} for m in feeds]
        sched.append({'m': L, 'a': 'licht'})
        sched.append({'m': T7, 'a': 'morgen'})
        if plan['target'] == 'nap':
            sched.append({'m': T7 + 6, 'a': 'napfit'})
        sched.sort(key=lambda x: x['m'])
        for s in sched:
            d = self.runTo(d, s['m'], ev)
            if s['a'] == 'feed':
                con.must('set satt 30')
                d = con.cmd('act fuettern')
            elif s['a'] == 'licht':
                d = con.must('act licht')
            elif s['a'] == 'napfit':
                con.must('set fit ' + S(plan['napFit']))
            else:
                tgt = plan['target']   # 'wach_an' | 'schlaf_aus' | 'wach_aus' | 'nap'
                if tgt == 'wach_an' or tgt == 'nap':
                    d = con.must('act licht_an')
                elif tgt == 'wach_aus':
                    d = con.cmd('act wecken')
                # schlaf_aus: nichts
        # bis 7:29 (kein Auffuellen im letzten Stueck)
        d = self.runTo(d, E, ev)
        # Alter des aeltesten Haeufchens (Minuten ausserhalb Schonzeit-Nachtschlaf); Ereignisse: Erscheinen und Betriebsart-Wechsel
        age = 0
        appear = [e['min'] for e in ev if e['name'] == 'haeufchen' and e['min'] > reach]
        if d['haeufchen'] and len(appear):
            modes = []
            for e in ev:
                if e['name'] == 'zustand':
                    v = _parseIntHex(e['val'])
                    modes.append({'min': e['min'], 'mode': ((v >> 3) & 7) if v is not None else 0})

            # Betriebsart je Minute: Anfangsmodus unbekannt (wach), Aenderungen aus den Zustandsworten
            def modeAt(m):
                cur = 0
                for x in modes:
                    if x['min'] <= m:
                        cur = x['mode']
                    else:
                        break
                return cur
            a0 = appear[0]
            for j in range(a0 + 1, E + 1):
                if not (modeAt(j) == 1 and inSchonzeit(clock(j))):
                    age += 1
        return {'d': d, 'age': age}

    def level(self, row, res):
        d = res['d']
        cnt = d['haeufchen'] == row['h']
        mo = d['modus'] == row['mode'] and d['licht'] == row['lamp']
        ageOk = row['h'] == 0 or abs(res['age'] - row['age']) <= self.opts['tolAge']
        if cnt and mo and ageOk:
            return 0
        if cnt and mo:
            return 1
        if cnt and d['modus'] == 0 and d['licht'] == 1:
            return 2
        if d['modus'] == 0 and d['licht'] == 1:
            return 3
        return 4

    def planFor(self, row, a):
        target = 'wach_an'
        if row['mode'] == 1 and row['lamp'] == 0:
            target = 'schlaf_aus'
        elif row['mode'] == 0 and row['lamp'] == 0:
            target = 'wach_aus'
        elif row['mode'] == 2 and row['lamp'] == 1:
            target = 'nap'
        rseed = (row['seed'] * 7919 + row['stage'] * 104729 + jsRound(row['hp'] * 100) * 13 + a * 1299709) & 0xFFFFFFFF
        # Konsolen-Seed 1..9999 reicht fuer Variation
        seed = 1 + (rseed % 9990)
        return {'target': target, 'rseed': rseed, 'seed': seed, 'zielF': a % 4 != 3, 'napFit': max(0, min(100, row['fit'] - 8))}

    def run(self, row):
        """Zustand moeglichst wie row herstellen und den Schultag rechnen."""
        best = {'level': 99, 'a': -1}
        att = 0
        for a in range(self.opts['budget']):
            att += 1
            plan = self.planFor(row, a)
            try:
                res = self.attempt(row, plan['seed'], plan)
            except _Tot:
                continue
            lv = self.level(row, res)
            if lv < best['level']:
                best['level'] = lv
                best['a'] = a
                best['res'] = res
            if lv == 0:
                break
        if best['level'] >= 4:
            return {'failed': True, 'attempts': att, 'row': row}
        # Wiederholen, falls der beste Versuch nicht der letzte war
        res = best['res']
        if best['a'] != att - 1:
            plan = self.planFor(row, best['a'])
            res = self.attempt(row, plan['seed'], plan)
        con = self.con
        pre = res['d']
        achieved = {'modus': pre['modus'], 'licht': pre['licht'], 'h': pre['haeufchen'], 'age': res['age']}
        for k in ('hp', 'satt', 'fit', 'spass', 'hyg'):
            con.must('set ' + k + ' ' + C.toFixed(row[k], 2))
        st = con.must('get')
        r = {'level': best['level'], 'attempts': att, 'achieved': achieved, 'startKrank': st['krank'], 'hpMin': st['hp'], 'hpMinAt': 0,
             'death': None, 'cause': None, 'modeMin': [0, 0, 0, 0, 0], 'end': None}
        for t in range(1, self.opts['dauer'] + 1):
            st = con.cmd('time run 1')
            if not st['ok']:
                r['error'] = st['raw']
                break
            if st['hp'] < r['hpMin']:
                r['hpMin'] = st['hp']
                r['hpMinAt'] = t
            r['modeMin'][st['modus']] += 1
            if st['tot']:
                r['death'] = t
                r['cause'] = st['ursache']
                r['hpMin'] = min(r['hpMin'], st['hp'])
                break
        r['end'] = {'hp': st['hp'], 'satt': st['satt'], 'fit': st['fit'], 'spass': st['spass'], 'hyg': st['hyg'], 'h': st['haeufchen'], 'modus': st['modus']}
        return r


def runAll(exe, sets, rows, opts=None):
    """Mehrere Zustaende parallel (n Worker-Threads) abarbeiten; Fortschritt auf stderr."""
    o = {'workers': 12}
    o.update(opts or {})
    results = [None] * len(rows)
    lock = threading.Lock()
    state = {'next': 0, 'done': 0}
    t0 = C.nowMs()

    def work():
        wk = Worker(exe, sets, o)
        try:
            wk.init()
            while True:
                with lock:
                    i = state['next']
                    state['next'] += 1
                if i >= len(rows):
                    break
                results[i] = wk.run(rows[i])
                with lock:
                    state['done'] += 1
                    done = state['done']
                if done % 100 == 0:
                    print('  ' + S(done) + '/' + S(len(rows)) + ' (' + S(jsRound((C.nowMs() - t0) / 1000)) + ' s)', file=sys.stderr)
        finally:
            wk.close()

    with ThreadPoolExecutor(max_workers=o['workers']) as ex:
        futs = [ex.submit(work) for _ in range(o['workers'])]
        for f in futs:
            f.result()
    return results
