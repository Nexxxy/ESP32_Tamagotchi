"""Vorher/Nachher-Vergleich zweier pflege_sim.exe fuer die Regel "Lebensende wartet in der Betreuung" (PoC 5): gleiche Laeufe, gleiche Seeds,
je Stufe x Profil; Vorher, Nachher, Differenz. Allgemein nutzbar fuer jede Regelaenderung, die Lebensdauer/Verhalten betrifft.

  uv run --project helper/analysis helper/analysis/lebensende_vergleich.py --vorher <exe> --nachher <exe> [--runs 500] [--seeds 1-20]
       [--lives 9999] [--lives-seed 1] [--workers 16] [--out ordner] [--force] [--skip-c]

Teil A (exakt, `--agg --no-trace`, `--level alle`, alle Profile; je Seed ein Aufruf, Seeds gepoolt; alles aus den Summen des Aggregats):
  Sterberate (Geist), Engel-Anteil, Lebensdauer Mittel (exakt), Median/p10/p90 (NAEHERUNG: Todeszeiten exakt aus `deathTimes`, jedes Engel-Leben mit dem
  Mittel der Engel-Leben angesetzt), mittlere Verlaengerung je Leben (Minuten, aus lifeMin), laengstes Leben (maxMin), Pflege-min/Tag, Blicke/Tag,
  Ereignisse/Tag, offene Minuten/Tag, mittlere Wartezeit, Aktionen je Tag (10 Spalten), Bedarfe je Art/Tag, Betriebsart-Anteile, Krankheiten,
  Mangel-Minuten, Haeufchen-Ausgang, Todesursachen/-stufen, Kennzahlen je Lebensstufe (Tage, min/Tag, Blicke/Tag, Ereignisse/Tag, Tode).
Teil C (exakt je Leben, aus traces.first = Lauf 0 jedes Aufrufs; `--lives` Aufrufe mit `--runs 10`, Seeds `--lives-seed`..+lives-1, beide exes mit denselben
  Seeds = gepaarte Leben; Lauf 0 jedes Seeds, ANDERE Leben als Teil A; parallele Prozesse): je Zelle Lebensende (endMin = len bei Engel, len-1 bei Tod),
  geplantes Ende `total` (= ends[-1]), Lebensdauer Mittel/Median/p10/p90 exakt, Anteil Leben mit endMin > total (nur nachher), Verlaengerung in Minuten bei
  diesen (Mittel, Median, p90, max), Ausgang dieser Leben (Engel/Tod), Plausibilitaetspruefungen (vorher: endMin <= total; Leben ohne Verlaengerung
  identisch).
Ausgabe: <out>/vergleich.md, vergleich.csv, params.json; Rohdaten Teil A als raw/<tag>_<hash>_r<runs>_s<seed>.json.gz, Teil C als raw/teilC_<tag>.json.gz.
"""
import concurrent.futures
import math
import os
import re
import subprocess
import sys

import balancing as B
import common as C
from common import Args, S, div, jdumps, nowMs

LEVELS = B.LEVELS
PROFILES = B.PROFILES
TAGS = ['vorher', 'nachher']
ACT_NAMES = ['Füttern', 'Spielen', 'Baden', 'Sauber machen', 'Medizin', 'Licht', 'Abgabe Betreuung', 'Blick ohne Aktion', 'Kuchen', 'Abholung Betreuung']
STAGE_NAMES = ['Ei', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
MODE_NAMES = ['wach', 'nachtschlaf', 'nickerchen', 'betreuung', 'ei']


def seedList(t):
    out = []
    for part in t.split(','):
        m = re.match(r'^(\d+)-(\d+)$', part.strip())
        if m:
            out += list(range(int(m.group(1)), int(m.group(2)) + 1))
        elif part.strip():
            out.append(int(part))
    return out


def cCall(exe, seed):
    """Teil C, ein Aufruf (laeuft in einem Arbeitsprozess): je Zelle Kurz-Datensatz des Lebens Lauf 0."""
    r = subprocess.run([exe, '--runs', '10', '--seed', str(seed), '--level', 'alle', '--json', '-', '--quiet'], cwd=C.ROOT, capture_output=True,
                       stdin=subprocess.DEVNULL)
    err = r.stderr.decode('utf-8', errors='replace')
    j = C.jloads(r.stdout.decode('utf-8'))
    warn = bool(j.get('errors') or j.get('warnings') or re.search(r'Hinweis|Fehler', err))
    cells = {}
    for l in j['levels']:
        for p in j['profiles']:
            t = j['byLevel'][str(l)][p]['traces']['first']
            angel = t['end'] == 'engel'
            n = t['len']
            cells[str(l) + '/' + p] = [n if angel else n - 1, 1 if angel else 0, t['ends'][-1], t['cause'], t['stage']]
    return seed, cells, (err.strip() if warn else '')


def cCallArgs(a):
    return cCall(*a)


def main():
    opt = C.parseArgs(sys.argv[1:], {
        'vorher': {'def': ''}, 'nachher': {'def': ''}, 'runs': {'def': 500, 'num': True}, 'seeds': {'def': '1-20'}, 'lives': {'def': 9999, 'num': True},
        'lives-seed': {'def': 1, 'num': True}, 'workers': {'def': 16, 'num': True}, 'out': {'def': ''}, 'force': {'flag': True}, 'skip-c': {'flag': True}
    })
    if not opt['vorher'] or not opt['nachher']:
        print('--vorher und --nachher (exe-Pfade) fehlen', file=sys.stderr)
        sys.exit(1)
    t0 = nowMs()
    exes = {'vorher': os.path.abspath(opt['vorher']), 'nachher': os.path.abspath(opt['nachher'])}
    hashes = {k: C.sha256File(v) for k, v in exes.items()}
    outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, C.today() + '-lebensende-betreuung')
    rawDir = os.path.join(outDir, 'raw')
    C.mkdirp(rawDir)
    seeds = seedList(opt.seeds)
    f = C.fmt
    warnings = []
    timesA = {}

    # -----------------------------------------------------------------------------------------------------------------
    # Teil A
    # -----------------------------------------------------------------------------------------------------------------
    def runAgg(tag, seed):
        file = os.path.join(rawDir, tag + '_' + hashes[tag][:12] + '_r' + S(opt.runs) + '_s' + S(seed) + '.json.gz')
        args = C.simArgs({'runs': opt.runs, 'seed': seed, 'level': 'alle', 'agg': True, 'noTrace': True})
        if not opt.force and os.path.exists(file):
            try:
                c = C.gunzipJson(file)
                if c['args'] == args:
                    return c['json']
            except Exception:
                pass
        t = nowMs()
        r = C.runSim(exes[tag], args)
        j = r['json']
        timesA[tag + '/' + S(seed)] = nowMs() - t
        if j.get('errors') or j.get('warnings') or re.search(r'Hinweis|Fehler', r['stderr']):
            warnings.append(tag + ' seed ' + S(seed) + ': errors=' + jdumps(j.get('errors')) + ' warnings=' + jdumps(j.get('warnings')) +
                            ' stderr=' + r['stderr'].strip())
        C.gzipJson(file, {'args': args, 'exeHash': hashes[tag], 'ms': nowMs() - t, 'json': j})
        return j

    def vsum(os_, fn):
        return sum(fn(o['agg']) for o in os_)

    def colSum(m, c):
        return sum(row[c] for row in m)

    def poolA(jsons, lvl, prof):
        os_ = [j['byLevel'][S(lvl)][prof] for j in jsons]
        T = lambda fn: vsum(os_, fn)
        runs = sum(o['summary']['runs'] for o in os_)
        deaths = T(lambda a: a['deaths'])
        angels = T(lambda a: a['angels'])
        lifeMin = T(lambda a: a['lifeMin'])
        alive = T(lambda a: sum(a['alive']))
        days = alive / 1440
        m = Args(runs=runs, aliveDays=days)
        m['deathRate'] = 100 * deaths / runs
        m['angelRate'] = 100 * angels / runs
        m['lifeMean'] = lifeMin / runs / 1440
        times = []
        for o in os_:
            times += o['agg']['deathTimes']
        angMean = div(lifeMin / 1440 - sum(times), angels)
        allT = times + [angMean] * int(angels)
        m['lifeMedianApprox'] = C.quantile(allT, 0.5)
        m['lifeP10Approx'] = C.quantile(allT, 0.1)
        m['lifeP90Approx'] = C.quantile(allT, 0.9)
        m['angelLifeMeanDays'] = angMean
        m['totalMinSum'] = lifeMin
        m['maxLifeMin'] = max(o['agg']['maxMin'] for o in os_)
        m['alivePerLife_min'] = alive / runs
        m['minPerDay'] = T(lambda a: sum(a['kidAct'])) / days
        m['looksPerDay'] = T(lambda a: sum(a['looks'])) / days
        m['eventsPerDay'] = T(lambda a: sum(a['events'])) / days
        m['openMinPerDay'] = T(lambda a: sum(a['openMin'])) / days
        m['meanWait'] = div(T(lambda a: sum(a['waitSum'])), T(lambda a: sum(a['waitCnt'])))
        m['alonePerDay'] = T(lambda a: a['aloneMin']) / days
        m['illnessPerLife'] = T(lambda a: a['illness']) / runs
        m['lightNightsPerLife'] = T(lambda a: a['lightNights']) / runs
        m['deathLightNightRate'] = 100 * T(lambda a: a['deathLightNight']) / runs
        for k, n in enumerate(['Hunger', 'Langeweile', 'Hygiene', 'Haeufchen', 'Krank']):
            m['kindPerDay_' + n] = T(lambda a, k=k: a['eventsKind'][k]) / days
        for k, n in enumerate(ACT_NAMES):
            m['act_' + n + '_perDay'] = T(lambda a, k=k: colSum(a['actStage'], k)) / days
            m['act_' + n + '_perLife'] = T(lambda a, k=k: colSum(a['actStage'], k)) / runs
        for k, n in enumerate(MODE_NAMES):
            m['mode_' + n + '_min_perLife'] = T(lambda a, k=k: colSum(a['modeStage'], k)) / runs
        life = T(lambda a: sum(colSum(a['modeStage'], k) for k in range(4)))
        for k, n in enumerate(MODE_NAMES[:4]):
            m['mode_' + n + '_pct'] = div(100 * T(lambda a, k=k: colSum(a['modeStage'], k)), life)
        m['woke_perLife'] = T(lambda a: sum(a['wokeStage'])) / runs
        for k, n in enumerate(['erschienen', 'wartet', 'verfallen_betreuung', 'uebersprungen']):
            m['poop_' + n + '_perDay'] = T(lambda a, k=k: colSum(a['poopStage'], k)) / days
        for k, c in enumerate(B.CAUSES):
            m['defMinPerDay_' + c] = T(lambda a, k=k: colSum(a['defMinStage'], k)) / days
        for k, c in enumerate(B.CAUSES):
            m['cause_' + c] = T(lambda a, k=k: a['deathCause'][k])
        for s in range(1, 6):
            sd = T(lambda a, s=s: a['aliveStage'][s]) / 1440
            m['stage_' + STAGE_NAMES[s] + '_days'] = sd
            m['stage_' + STAGE_NAMES[s] + '_minPerDay'] = div(T(lambda a, s=s: a['kidStage'][s]), sd)
            m['stage_' + STAGE_NAMES[s] + '_looksPerDay'] = div(T(lambda a, s=s: a['looksStage'][s]), sd)
            m['stage_' + STAGE_NAMES[s] + '_eventsPerDay'] = div(T(lambda a, s=s: a['eventsStage'][s]), sd)
            m['stage_' + STAGE_NAMES[s] + '_deaths'] = T(lambda a, s=s: a['deathStage'][s])
        return m

    jsA = {tag: [runAgg(tag, s) for s in seeds] for tag in TAGS}
    tA = nowMs() - t0
    print('Teil A fertig: ' + S(tA) + ' ms (' + S(len(seeds)) + ' Seeds x ' + S(opt.runs) + ' Läufe je exe)')
    cellsA = {tag: {(l, p): poolA(jsA[tag], l, p) for l in range(3) for p in PROFILES} for tag in TAGS}

    # -----------------------------------------------------------------------------------------------------------------
    # Teil C
    # -----------------------------------------------------------------------------------------------------------------
    recC = {}
    timeC = {}
    if not opt['skip-c']:
        lseeds = list(range(int(opt['lives-seed']), int(opt['lives-seed']) + int(opt.lives)))
        for tag in TAGS:
            file = os.path.join(rawDir, 'teilC_' + tag + '_' + hashes[tag][:12] + '_s' + S(lseeds[0]) + '-' + S(lseeds[-1]) + '.json.gz')
            if not opt.force and os.path.exists(file):
                recC[tag] = C.gunzipJson(file)['recs']
                print('Teil C ' + tag + ': aus Cache')
                continue
            tb = nowMs()
            recs = {}
            with concurrent.futures.ProcessPoolExecutor(max_workers=int(opt.workers)) as ex:
                for k, (seed, cells, warn) in enumerate(ex.map(cCallArgs, [(exes[tag], s) for s in lseeds], chunksize=8)):
                    if warn:
                        warnings.append(tag + ' Teil C seed ' + S(seed) + ': ' + warn)
                    recs[S(seed)] = cells
                    if (k + 1) % 1000 == 0:
                        print('  Teil C ' + tag + ' ' + S(k + 1) + '/' + S(len(lseeds)) + ' ' + S(nowMs() - tb) + ' ms', flush=True)
            C.gzipJson(file, {'exeHash': hashes[tag], 'recs': recs})
            recC[tag] = recs
            timeC[tag] = nowMs() - tb
            print('Teil C ' + tag + ': ' + S(timeC[tag]) + ' ms (' + S(len(lseeds)) + ' Aufrufe)')

    def cellC(l, p):
        keys = sorted(recC['vorher'].keys(), key=int)
        v = [recC['vorher'][k][str(l) + '/' + p] for k in keys]
        n = [recC['nachher'][k][str(l) + '/' + p] for k in keys]
        m = Args(n=len(keys))
        for tag, arr in (('vorher', v), ('nachher', n)):
            life = [x[0] / 1440 for x in arr]
            m[tag + '_lifeMean'] = sum(life) / len(life)
            m[tag + '_lifeMedian'] = C.quantile(life, 0.5)
            m[tag + '_lifeP10'] = C.quantile(life, 0.1)
            m[tag + '_lifeP90'] = C.quantile(life, 0.9)
            m[tag + '_angelRate'] = 100 * sum(x[1] for x in arr) / len(arr)
            m[tag + '_deathRate'] = 100 * sum(1 - x[1] for x in arr) / len(arr)
        ext = [x[0] - x[2] for x in n if x[0] > x[2]]
        m['nachher_extShare'] = 100 * len(ext) / len(n)
        m['nachher_extCount'] = len(ext)
        m['vorher_endAfterTotal'] = sum(1 for x in v if x[0] > x[2])
        m['nachher_extMean'] = div(sum(ext), len(ext))
        m['nachher_extMedian'] = C.quantile(ext, 0.5)
        m['nachher_extP90'] = C.quantile(ext, 0.9)
        m['nachher_extMax'] = max(ext) if ext else None
        m['nachher_extMin'] = min(ext) if ext else None
        m['nachher_extMeanAllLives'] = sum(ext) / len(n)
        m['ext_endAngel'] = sum(1 for x in n if x[0] > x[2] and x[1] == 1)
        m['ext_endDeath'] = sum(1 for x in n if x[0] > x[2] and x[1] == 0)
        pairs = list(zip(v, n))
        m['check_diff_without_ext'] = sum(1 for a, b in pairs if b[0] <= b[2] and a != b)
        m['check_total_differs'] = sum(1 for a, b in pairs if a[2] != b[2])
        m['check_vorher_angel_len_ne_total'] = sum(1 for a in v if a[1] == 1 and a[0] != a[2])
        m['diff_lifeMean_extlives_days'] = div(sum(b[0] - a[0] for a, b in pairs if b[0] > b[2]), len(ext)) / 1440 if ext else None
        # vorher-Ausgang der verlaengerten Leben
        m['ext_vorher_angel'] = sum(1 for a, b in pairs if b[0] > b[2] and a[1] == 1)
        m['ext_vorher_death'] = sum(1 for a, b in pairs if b[0] > b[2] and a[1] == 0)
        return m

    cellsC = {(l, p): cellC(l, p) for l in range(3) for p in PROFILES} if recC else {}

    # -----------------------------------------------------------------------------------------------------------------
    # Ausgabe
    # -----------------------------------------------------------------------------------------------------------------
    def cellTxt(v, n, d):
        if v is None or n is None:
            return '-'
        return f(v, d) + ' → ' + f(n, d) + ' (' + ('+' if n - v >= 0 else '') + f(n - v, d) + ')'

    def tableFor(cells, key, d, title):
        rows = []
        for l in range(3):
            rows.append([LEVELS[l]] + [cellTxt(cells['vorher'][(l, p)][key], cells['nachher'][(l, p)][key], d) for p in PROFILES])
        return '### ' + title + '\n\n' + C.mdTable(['Stufe'] + PROFILES, rows) + '\n'

    def tableOne(cells, key, d, title):
        rows = [[LEVELS[l]] + [f(cells[(l, p)][key], d) for p in PROFILES] for l in range(3)]
        return '### ' + title + '\n\n' + C.mdTable(['Stufe'] + PROFILES, rows) + '\n'

    n = int(opt.runs) * len(seeds)
    md = '# Vergleich vorher / nachher (Lebensende wartet in der Betreuung)\n\n'
    md += 'exe vorher: `' + opt.vorher + '`  sha256 ' + hashes['vorher'] + '\nexe nachher: `' + opt.nachher + '`  sha256 ' + hashes['nachher'] + '\n\n'
    md += 'Zellen: `vorher → nachher (Differenz nachher − vorher)`. Stufe x Profil (' + ' / '.join(PROFILES) + ').\n\n'
    md += '## Teil A: exaktes Aggregat (' + S(opt.runs) + ' Läufe je Seed, Seeds ' + S(opt.seeds) + ', je Zelle n = ' + S(n) + ' Leben)\n\n'
    A_ITEMS = [
        ('deathRate', 2, 'Tod-Anteil (Geist) %'), ('angelRate', 2, 'Engel-Anteil %'), ('lifeMean', 4, 'Lebensdauer Mittel (Tage, exakt)'),
        ('lifeMedianApprox', 4, 'Lebensdauer Median (Tage, Näherung: Engel-Leben als Engel-Mittel)'), ('lifeP10Approx', 4, 'Lebensdauer p10 (Tage, Näherung)'),
        ('lifeP90Approx', 4, 'Lebensdauer p90 (Tage, Näherung)'), ('angelLifeMeanDays', 5, 'Mittleres Engel-Leben (Tage)'),
        ('maxLifeMin', 0, 'Längstes Leben (Minuten)'), ('minPerDay', 3, 'Pflege-Minuten je Lebenstag'), ('looksPerDay', 3, 'Blicke je Lebenstag'),
        ('eventsPerDay', 3, 'Ereignisse (Bedarfe) je Lebenstag'), ('openMinPerDay', 2, 'Offene Bedarfs-Minuten je Lebenstag'), ('meanWait', 3, 'Mittlere Wartezeit (min)'),
        ('alonePerDay', 3, 'Allein-Minuten je Lebenstag'), ('illnessPerLife', 3, 'Zufallskrankheiten je Leben'), ('lightNightsPerLife', 3, 'Licht-an-Nächte je Leben'),
        ('deathLightNightRate', 3, 'Tod in Licht-an-Nacht % der Leben'), ('woke_perLife', 3, 'Weckvorgänge durch Aktionen je Leben'),
        ('alivePerLife_min', 2, 'Lebensminuten je Leben (Mittel)')
    ] + [('kindPerDay_' + k, 3, 'Bedarfe je Lebenstag: ' + k) for k in ['Hunger', 'Langeweile', 'Hygiene', 'Haeufchen', 'Krank']] + \
        [('act_' + k + '_perDay', 3, 'Aktionen je Lebenstag: ' + k) for k in ACT_NAMES] + [('act_' + k + '_perLife', 2, 'Aktionen je Leben: ' + k) for k in ACT_NAMES] + \
        [('mode_' + k + '_pct', 3, 'Anteil Lebensminuten ' + k + ' %') for k in MODE_NAMES[:4]] + \
        [('mode_' + k + '_min_perLife', 2, 'Minuten je Leben ' + k) for k in MODE_NAMES[:4]] + \
        [('poop_' + k + '_perDay', 3, 'Häufchen-Uhr je Lebenstag: ' + k) for k in ['erschienen', 'wartet', 'verfallen_betreuung', 'uebersprungen']] + \
        [('defMinPerDay_' + c, 2, 'Mangel-Minuten je Lebenstag ' + c) for c in B.CAUSES] + [('cause_' + c, 0, 'Todesursache ' + c + ' (Anzahl Tode)') for c in B.CAUSES]
    for s in range(1, 6):
        sn = STAGE_NAMES[s]
        A_ITEMS += [('stage_' + sn + '_days', 1, 'Stufe ' + sn + ': Lebenstage gesamt'), ('stage_' + sn + '_minPerDay', 3, 'Stufe ' + sn + ': Pflege-min je Tag'),
                    ('stage_' + sn + '_looksPerDay', 3, 'Stufe ' + sn + ': Blicke je Tag'), ('stage_' + sn + '_eventsPerDay', 3, 'Stufe ' + sn + ': Ereignisse je Tag'),
                    ('stage_' + sn + '_deaths', 0, 'Stufe ' + sn + ': Tode')]
    for key, d, title in A_ITEMS:
        md += tableFor(cellsA, key, d, title)
    md += '### Nenner Teil A: Lebenstage je Zelle (vorher / nachher)\n\n' + C.mdTable(
        ['Stufe'] + PROFILES, [[LEVELS[l]] + [f(cellsA['vorher'][(l, p)]['aliveDays'], 1) + ' / ' + f(cellsA['nachher'][(l, p)]['aliveDays'], 1) for p in PROFILES] for l in range(3)]) + '\n'
    # Verlaengerung aus Teil A (Summe)
    rows = []
    for l in range(3):
        rows.append([LEVELS[l]] + [f(cellsA['nachher'][(l, p)]['totalMinSum'] - cellsA['vorher'][(l, p)]['totalMinSum'], 0) + ' min = ' +
                                    f((cellsA['nachher'][(l, p)]['totalMinSum'] - cellsA['vorher'][(l, p)]['totalMinSum']) / n, 4) + ' min/Leben' for p in PROFILES])
    md += '### Summe der Verlängerung aller ' + S(n) + ' Leben je Zelle (nachher − vorher, aus lifeMin, exakt)\n\n' + C.mdTable(['Stufe'] + PROFILES, rows) + '\n'

    if cellsC:
        nC = cellsC[(0, 'aktiv')]['n']
        md += '## Teil C: Lebensende je Leben (traces.first, Lauf 0 je Seed, Seeds ' + S(opt['lives-seed']) + '..' + S(opt['lives-seed'] + opt.lives - 1) + ', n = ' + S(nC) + ' Leben je Zelle, gepaart vorher/nachher)\n\n'
        cv = {'vorher': {k: Args(**{kk[len('vorher_'):]: vv for kk, vv in c.items() if kk.startswith('vorher_')}) for k, c in cellsC.items()},
              'nachher': {k: Args(**{kk[len('nachher_'):]: vv for kk, vv in c.items() if kk.startswith('nachher_')}) for k, c in cellsC.items()}}
        for key, d, title in [('lifeMean', 4, 'Lebensdauer Mittel (Tage)'), ('lifeMedian', 4, 'Lebensdauer Median (Tage)'), ('lifeP10', 4, 'Lebensdauer p10 (Tage)'),
                              ('lifeP90', 4, 'Lebensdauer p90 (Tage)'), ('angelRate', 2, 'Engel-Anteil %'), ('deathRate', 2, 'Tod-Anteil (Geist) %')]:
            md += tableFor(cv, key, d, title)
        for key, d, title in [('nachher_extShare', 2, 'Anteil Leben mit Ende in der Betreuung (endMinute > total), nachher %'),
                              ('nachher_extCount', 0, 'Anzahl Leben mit endMinute > total, nachher'),
                              ('vorher_endAfterTotal', 0, 'Anzahl Leben mit endMinute > total, vorher (Kontrolle, erwartet 0)'),
                              ('nachher_extMean', 1, 'Verlängerung bei diesen Leben: Mittel (Minuten)'), ('nachher_extMedian', 1, 'Verlängerung bei diesen: Median (Minuten)'),
                              ('nachher_extP90', 1, 'Verlängerung bei diesen: p90 (Minuten)'), ('nachher_extMin', 0, 'Verlängerung bei diesen: Minimum (Minuten)'),
                              ('nachher_extMax', 0, 'Verlängerung bei diesen: Maximum (Minuten)'),
                              ('nachher_extMeanAllLives', 3, 'Verlängerung gemittelt über alle Leben (Minuten)'),
                              ('ext_endAngel', 0, 'verlängerte Leben: Ende als Engel (nachher)'), ('ext_endDeath', 0, 'verlängerte Leben: Ende als Tod (nachher)'),
                              ('ext_vorher_angel', 0, 'verlängerte Leben: vorher Engel'), ('ext_vorher_death', 0, 'verlängerte Leben: vorher Tod'),
                              ('check_diff_without_ext', 0, 'Prüfung: Leben ohne Verlängerung, die sich vorher/nachher unterscheiden (erwartet 0)'),
                              ('check_total_differs', 0, 'Prüfung: Leben mit abweichendem geplantem Ende total (erwartet 0)'),
                              ('check_vorher_angel_len_ne_total', 0, 'Prüfung: vorher Engel mit endMinute != total (erwartet 0)')]:
            md += tableOne(cellsC, key, d, title)
    C.writeFile(os.path.join(outDir, 'vergleich.md'), md)

    rowsCsv = [C.csvLine(['teil', 'stufe', 'profil', 'kennzahl', 'vorher', 'nachher', 'differenz'])]
    for l in range(3):
        for p in PROFILES:
            for k in cellsA['vorher'][(l, p)].keys():
                v = cellsA['vorher'][(l, p)][k]
                nn = cellsA['nachher'][(l, p)][k]
                dv = (nn - v) if (v is not None and nn is not None) else None
                rowsCsv.append(C.csvLine(['A', LEVELS[l], p, k, v, nn, dv]))
            if cellsC:
                for k, v in cellsC[(l, p)].items():
                    rowsCsv.append(C.csvLine(['C', LEVELS[l], p, k, '', v, '']))
    C.writeFile(os.path.join(outDir, 'vergleich.csv'), '\n'.join(rowsCsv) + '\n')
    C.writeFile(os.path.join(outDir, 'params.json'), jdumps({
        'script': 'helper/analysis/lebensende_vergleich.py', 'exes': exes, 'sha256': hashes, 'runs': opt.runs, 'seeds': seeds, 'lives': opt.lives,
        'livesSeed': opt['lives-seed'], 'msPartA': tA, 'msPartC': timeC, 'warnings': warnings, 'totalMs': nowMs() - t0}, 1))
    print(md)
    print('Warnungen der exe: ' + (jdumps(warnings) if warnings else 'keine'))
    print('fertig in ' + S(nowMs() - t0) + ' ms -> ' + outDir)


if __name__ == '__main__':
    main()
