"""Schultag 7:30-16:00 ohne Aktion aus ECHTEN Morgenstaenden (Fragerunde K2).

  uv run --project helper/analysis helper/analysis/schultag_echt.py --name K --set pfad=wert ... [--levels normal] [--probe 600] [--cap 0] [--workers 12]
       [--alt-szen] [--reps 5] [--tag k2-echt] [--force] [--exe pfad] [--out ordner] [--variant A] [--alt]

Ablauf je Stufe (--levels, Standard normal): Zustaende nach der Minute 7:29 an Wochentagen (Mo-Fr) aus den Beispiel-Leben (traces.first) der Seeds
1..--probe, Profil normal, Stufe = die gerechnete Stufe, mit der --set-Liste der Konfiguration (echt.py: sampleReal). --cap N: hoechstens N nicht kranke
Zustaende je Lebensstufe (0 = alle). Jeder Zustand wird in der Konsole (echt.py: Worker) so weit moeglich nachgebaut (Haeufchen-Zahl, Liegezeit des
aeltesten Haeufchens +-15 min, Betriebsart, Licht) und der Schultag 510 Minuten ohne Aktion gerechnet.
Match-Stufe je Zustand: 0 = Zahl, Betriebsart, Licht und Liegezeit passen; 1 = Liegezeit weicht ab; 2 = Betriebsart/Licht weichen ab (stattdessen wach,
Licht an), Zahl passt; 3 = auch die Haeufchen-Zahl weicht ab (wach, Licht an); fehlgeschlagen = nicht gerechnet.
Kranke Morgen (krank-Flag im Trace) werden mitgerechnet, aber getrennt ausgewiesen und zaehlen nicht zum Ziel.
--alt-szen: zusaetzlich die alten Szenarien typisch/schwach (Median / 25-%-Quantil je Wert aus denselben Zustaenden, wach, Licht an) mit Haeufchen 0 UND 1
(statt gerundet), je --reps Konsolen-Laeufe.
Ausgabe: <out>/echt_<name>_<stufe>.json (Zustaende + Ergebnisse), echt_<name>.md. Ergebnis des Zustandssatzes wird zwischengespeichert (--force: neu).
"""
import math
import os
import re
import sys
import threading
import traceback
from concurrent.futures import ThreadPoolExecutor

import balancing as B
import common as C
import echt as E
import szenario as SZ
from common import NAN, S, jdumps, jloads, jsRound, toFixed
from simcon import Con

opt = C.parseArgs(sys.argv[1:], {
    'name': {'def': 'K'}, 'levels': {'def': 'normal'}, 'set': {'multi': True}, 'variant': {'def': ''}, 'alt': {'flag': True}, 'probe': {'def': 600, 'num': True},
    'cap': {'def': 0, 'num': True}, 'workers': {'def': 12, 'num': True}, 'alt-szen': {'flag': True}, 'reps': {'def': 5, 'num': True}, 'tag': {'def': 'k2-echt'},
    'force': {'flag': True}, 'exe': {'def': ''}, 'out': {'def': ''}, 'budget': {'def': 150, 'num': True}, 'seed-from': {'def': 1, 'num': True}
})
exe = C.findExe(opt.exe or None)
date = C.today()
outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.HERE, 'out', date + '-' + opt.tag)
C.mkdirp(outDir)
sets = list(B.VARIANTS[opt.variant]['sets'] if opt.variant else (B.ALT if opt.alt else [])) + opt.set
safe = re.sub(r'\W+', '_', opt.name, flags=re.ASCII)
f = C.fmt
STAGE = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
CAUSES = ['Verhungern', 'Müdigkeit', 'Langeweile', 'Häufchen', 'Schmutz']


def clock(m):
    t = 7.5 + m / 60
    h = math.floor(t)
    mi = jsRound((t - h) * 60)
    return S(h) + ':' + S(mi).rjust(2, '0')


def q(xs, p):
    return C.quantile(xs, p) if len(xs) else NAN


def jsKeyOrder(keys):
    """Reihenfolge der Schluessel eines JavaScript-Objekts: ganzzahlige zuerst aufsteigend, dann in Einfuegereihenfolge."""
    ints = []
    rest = []
    for k in keys:
        if re.fullmatch(r'0|[1-9][0-9]*', k) and int(k) < 4294967295:
            ints.append(k)
        else:
            rest.append(k)
    return sorted(ints, key=int) + rest


def counts(arr):
    o = {}
    for x in arr:
        k = S(x)
        o[k] = o.get(k, 0) + 1
    return {k: o[k] for k in jsKeyOrder(list(o.keys()))}


def summarizeStage(items):
    # items: [{row, res}], nur gerechnete (nicht failed)
    ok = [x for x in items if not x['res'].get('failed')]
    alive = [x for x in ok if x['res']['death'] is None]
    dead = [x for x in ok if x['res']['death'] is not None]
    hp = [x['res']['hpMin'] for x in ok]
    causes = counts([x['res']['cause'] for x in dead])
    return {
        'n': len(ok), 'failed': len(items) - len(ok), 'alive': len(alive), 'dead': len(dead),
        'rate': 100 * len(alive) / len(ok) if len(ok) else NAN,
        'hp5': q(hp, 0.05), 'hp25': q(hp, 0.25), 'hp50': q(hp, 0.5),
        'causes': causes, 'deathMin': [x['res']['death'] for x in dead],
        'deathMed': q([x['res']['death'] for x in dead], 0.5) if len(dead) else NAN
    }


def causeName(k):
    if re.fullmatch(r'0|[1-9][0-9]*', k) and int(k) < len(CAUSES):
        return CAUSES[int(k)]
    return 'Code ' + k


def causeStr(c):
    return ', '.join(causeName(k) + ' ' + S(c[k]) for k in sorted(c.keys())) or '-'


def scenarioRun(level, stage, sc, replicate):
    for attempt in range(40):
        seed = replicate * 100 + attempt + 1
        con = Con(exe, {'sets': sets})
        try:
            try:
                d = SZ.prepare(con, {'stage': stage, 'level': level, 'seed': seed, 'phase': 'morgen', 'haeufchen': sc['h'], 'zufall': False})
            except RuntimeError as e:
                if re.search('tot', str(e)):
                    continue
                raise
            if not d['haeufchenOk']:
                continue
            for k in ('hp', 'satt', 'fit', 'spass', 'hyg'):
                con.must('set ' + k + ' ' + toFixed(sc[k], 2))
            st = con.must('get')
            r = {'seed': seed, 'hpMin': st['hp'], 'death': None, 'cause': None, 'modus0': d['modus'], 'licht0': d['licht']}
            for t in range(1, 511):
                st = con.cmd('time run 1')
                if not st['ok']:
                    r['error'] = st['raw']
                    break
                if st['hp'] < r['hpMin']:
                    r['hpMin'] = st['hp']
                if st['tot']:
                    r['death'] = t
                    r['cause'] = st['ursache']
                    r['hpMin'] = min(r['hpMin'], st['hp'])
                    break
            return r
        finally:
            con.close()
    return {'failed': True}


def pool(tasks, n):
    out = [None] * len(tasks)
    lock = threading.Lock()
    nxt = [0]

    def work():
        while True:
            with lock:
                i = nxt[0]
                nxt[0] += 1
            if i >= len(tasks):
                break
            out[i] = tasks[i]()

    with ThreadPoolExecutor(max_workers=max(1, int(n))) as ex:
        for fu in [ex.submit(work) for _ in range(int(n))]:
            fu.result()
    return out


def main():
    t0 = C.nowMs()
    hash_ = B.exeHash(exe)
    seedFrom = opt['seed-from']
    md = ('# Schultag aus echten Morgenständen: ' + opt.name + '\n\nexe ' + hash_ + '; Morgenstände = Zustand nach 7:29 an Mo-Fr aus den Beispiel-Leben (traces.first) der Seeds ' +
          S(seedFrom) + '-' + S(seedFrom + opt.probe - 1) + ', Profil normal; `--set`: ' + (' '.join(sets) if len(sets) else '(Standardwerte der exe)') + '\n\n')
    all_ = {'name': opt.name, 'sets': sets, 'exe': hash_, 'probe': opt.probe, 'levels': {}}
    for level in opt.levels.split(','):
        cache = os.path.join(outDir, 'echt_' + safe + '_' + level + '.json')
        if not opt.force and os.path.exists(cache):
            data = jloads(C.readFile(cache))
        else:
            tS = C.nowMs()
            rowsAll = E.sampleReal(exe, sets, level, 'normal', opt.probe, seedFrom)
            rows = E.pickSample(rowsAll, opt.cap) if opt.cap else rowsAll
            print(level + ': ' + S(len(rowsAll)) + ' Zustände gezogen (' + S(C.nowMs() - tS) + ' ms), rechne ' + S(len(rows)), file=sys.stderr)
            res = E.runAll(exe, sets, rows, {'workers': opt.workers, 'level': level, 'budget': opt.budget})
            data = {'level': level, 'rowsAll': len(rowsAll), 'items': [{'row': row, 'res': res[i]} for i, row in enumerate(rows)], 'ms': C.nowMs() - tS}
            C.writeFile(cache, jdumps(data))
        all_['levels'][level] = {'ms': data['ms']}
        print(level + ': Schultag-Läufe fertig (' + S(data['ms']) + ' ms)', file=sys.stderr)
        md += '## Stufe ' + level + '\n\n'

        def byStage(s):
            return [x for x in data['items'] if x['row']['stage'] == s]
        # A: Morgenstände und Nachbau
        rowsA = []
        for s in range(1, 6):
            it = byStage(s)
            nk = [x for x in it if not x['row']['krank']]
            kr = [x for x in it if x['row']['krank']]
            lv = counts(['F' if x['res'].get('failed') else x['res']['level'] for x in it])
            modeTarget = counts(['m' + S(x['row']['mode']) + 'l' + S(x['row']['lamp']) for x in nk])
            rowsA.append([STAGE[s], len(it), len(nk), len(kr), ' / '.join(S(lv.get(S(k)) or 0) for k in [0, 1, 2, 3, 'F']),
                          ' '.join(k + ':' + S(modeTarget[k]) for k in sorted(modeTarget.keys())), counts([x['row']['h'] for x in nk]), ''])
        rowsA2 = []
        for r in rowsA:
            r[6] = ' '.join('H' + k + ':' + S(v) for k, v in r[6].items())
            rowsA2.append(r[0:7])
        md += ('### Morgenstände (alle, kranke getrennt) und Nachbau in der Konsole\n\n' +
               C.mdTable(['Lebensstufe', 'Zustände', 'nicht krank', 'krank', 'Match-Stufe 0 / 1 / 2 / 3 / fehlgeschlagen',
                          'Betriebsart m (0 wach, 1 Nachtschlaf, 2 Nickerchen) / Licht l (nicht krank)', 'Häufchen-Zahl (nicht krank)'], rowsA2) + '\n')
        # B: Ergebnis
        rowsB = []
        rowsC = []
        rowsK = []
        rowsH = []
        goal = {}
        for s in range(1, 6):
            nk = [x for x in byStage(s) if not x['row']['krank']]
            kr = [x for x in byStage(s) if x['row']['krank']]
            a = summarizeStage(nk)
            k = summarizeStage(kr)
            goal[s] = a
            rowsB.append([STAGE[s], S(a['n']) + (' (+' + S(a['failed']) + ' fehlgeschl.)' if a['failed'] else ''), a['alive'], f(a['rate'], 1),
                          'ja' if a['rate'] >= 75 else 'NEIN', 'ja' if a['rate'] >= 90 else 'nein',
                          f(a['hp5'], 1) + ' / ' + f(a['hp25'], 1) + ' / ' + f(a['hp50'], 1)])
            hours = counts([math.floor(7.5 + m / 60) for m in a['deathMin']])
            rowsC.append([STAGE[s], a['dead'], causeStr(a['causes']), clock(a['deathMed']) if a['dead'] else '-',
                          (clock(q(a['deathMin'], 0.1)) + ' - ' + clock(q(a['deathMin'], 0.9))) if a['dead'] else '-',
                          '/'.join(S(hours.get(S(h)) or 0) for h in range(7, 17))])
            rowsK.append([STAGE[s], k['n'], k['alive'], f(k['rate'], 1), f(k['hp5'], 1) + ' / ' + f(k['hp25'], 1) + ' / ' + f(k['hp50'], 1), causeStr(k['causes'])])
            for h in (0, 1, 2):
                sub = [x for x in nk if (x['row']['h'] >= 2 if h == 2 else x['row']['h'] == h)]
                if not len(sub):
                    continue
                z = summarizeStage(sub)
                rowsH.append([STAGE[s], 'H2+' if h == 2 else 'H' + S(h), z['n'], f(z['rate'], 1), f(z['hp50'], 1)])
            for i, nm in enumerate(['wach/Licht an', 'Nachtschlaf/Licht aus', 'Nickerchen', 'sonstige']):
                def pick(x, i=i):
                    r = x['row']
                    if i == 0:
                        return r['mode'] == 0 and r['lamp'] == 1
                    if i == 1:
                        return r['mode'] == 1 and r['lamp'] == 0
                    if i == 2:
                        return r['mode'] == 2
                    return not ((r['mode'] == 0 and r['lamp'] == 1) or (r['mode'] == 1 and r['lamp'] == 0) or r['mode'] == 2)
                sub = [x for x in nk if pick(x)]
                if not len(sub):
                    continue
                z = summarizeStage(sub)
                rowsH.append([STAGE[s], nm, z['n'], f(z['rate'], 1), f(z['hp50'], 1)])
        md += ('### Ergebnis (nicht kranke Morgen; Ziel: Überleben ≥ 75 % in jeder Lebensstufe)\n\n' +
               C.mdTable(['Lebensstufe', 'n', 'erreichen 16:00', 'Überleben %', '≥ 75 %', '≥ 90 %', 'HP-Minimum 5 / 25 / 50 %-Quantil'], rowsB) + '\n')
        goalOk = all(goal[s]['rate'] >= 75 for s in range(1, 6))
        goal90 = all(goal[s]['rate'] >= 90 for s in range(1, 6))
        md += '**Ziel (≥ 75 % in allen 5 Lebensstufen): ' + ('erfüllt' if goalOk else 'NICHT erfüllt') + '; ≥ 90 % in allen: ' + ('ja' if goal90 else 'nein') + '**\n\n'
        md += ('### Todesursachen und -uhrzeiten (nicht kranke Morgen)\n\n' +
               C.mdTable(['Lebensstufe', 'Tote', 'Ursachen', 'Todesuhrzeit Median', '10 % - 90 %', 'Tote je Stunde 7/8/…/16'], rowsC) + '\n')
        md += '### Überleben nach Häufchen-Zahl und Betriebsart des Morgens (nicht krank)\n\n' + C.mdTable(['Lebensstufe', 'Gruppe', 'n', 'Überleben %', 'HP-Minimum Median'], rowsH) + '\n'
        md += '### Kranke Morgen (zählen nicht zum Ziel)\n\n' + C.mdTable(['Lebensstufe', 'n', 'erreichen 16:00', 'Überleben %', 'HP-Minimum 5/25/50', 'Ursachen'], rowsK) + '\n'
        all_['levels'][level]['goal'] = {s: {'n': goal[s]['n'], 'alive': goal[s]['alive'], 'rate': goal[s]['rate'], 'hp5': goal[s]['hp5'], 'hp25': goal[s]['hp25'],
                                              'hp50': goal[s]['hp50'], 'causes': goal[s]['causes'], 'deathMed': goal[s]['deathMed']} for s in range(1, 6)}
        all_['levels'][level]['goalOk'] = goalOk
        all_['levels'][level]['goal90'] = goal90

        if opt['alt-szen']:
            summ = SZ.summarize([x['row'] for x in data['items']])
            tasks = []
            meta = []
            for s in range(1, 6):
                if s not in summ:
                    continue
                for nm, src in (('typisch', summ[s]['med']), ('schwach', summ[s]['q25'])):
                    for h in (0, 1):
                        sc = {'name': nm, 'hp': src['hp'], 'satt': src['satt'], 'fit': src['fit'], 'spass': src['spass'], 'hyg': src['hyg'], 'h': h}
                        meta.append({'s': s, 'sc': sc})
                        for r in range(int(opt.reps)):
                            tasks.append(lambda s=s, sc=sc, r=r: scenarioRun(level, s, sc, r))
            print(level + ': alte Szenarien, ' + S(len(tasks)) + ' Läufe', file=sys.stderr)
            resAll = pool(tasks, opt.workers)
            rowsS = []
            store = []
            reps = int(opt.reps)
            for i, m in enumerate(meta):
                rr = [x for x in resAll[i * reps:(i + 1) * reps] if not x.get('failed')]
                dead = [x for x in rr if x['death'] is not None]
                hp = [x['hpMin'] for x in rr]
                rowsS.append([STAGE[m['s']], m['sc']['name'], 'H' + S(m['sc']['h']), '/'.join(f(v, 1) for v in [m['sc']['hp'], m['sc']['satt'], m['sc']['fit'], m['sc']['spass'], m['sc']['hyg']]),
                              len(rr), S(len(dead)) + '/' + S(len(rr)),
                              f(q(hp, 0), 1) + ' / ' + f(q(hp, 0.5), 1) + ' / ' + f(q(hp, 1), 1), clock(q([x['death'] for x in dead], 0.5)) if len(dead) else '-',
                              causeStr(counts([x['cause'] for x in dead]))])
                store.append({'stage': m['s'], 'sc': m['sc'], 'runs': rr})
            md += ('### Alte Szenarien typisch/schwach mit Häufchen 0 und 1 (wach, Licht an; Werte = Median bzw. 25-%-Quantil je Wert aus allen ' + S(len(data['items'])) +
                   ' Morgenständen inkl. kranker; Läufe ' + S(opt.reps) + ' je Zelle)\n\n' +
                   C.mdTable(['Lebensstufe', 'Szenario', 'Häufchen', 'Start HP/Satt/Fit/Spaß/Hyg', 'Läufe', 'Tote', 'HP-Min min / med / max', 'Todesuhrzeit', 'Ursachen'], rowsS) + '\n')
            all_['levels'][level]['alt'] = store
    C.writeFile(os.path.join(outDir, 'echt_' + safe + '.md'), md)
    C.writeFile(os.path.join(outDir, 'echt_' + safe + '_summary.json'), jdumps(all_))
    print(md)
    print('fertig in ' + S(C.nowMs() - t0) + ' ms -> ' + os.path.join(outDir, 'echt_' + safe + '.md'))


try:
    main()
except Exception:
    traceback.print_exc()
    sys.exit(1)
