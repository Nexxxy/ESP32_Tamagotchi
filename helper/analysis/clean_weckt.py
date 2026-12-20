"""Vorher/Nachher-Vergleich zweier pflege_sim.exe (z. B. Regeländerung "ausgeführte Reinigung weckt ein schlafendes Tier"): gleiche Läufe,
gleiche Seeds, je Stufe x Profil; Vorher, Nachher und Differenz.

  uv run --project helper/analysis helper/analysis/clean_weckt.py --vorher <exe> --nachher <exe> [--runs 300] [--seeds 1] [--lives 300] [--lives-seed 1]
       [--thr 80,60,50] [--out ordner] [--force]

Teil A (exakt, `--agg --no-trace`, `--level alle`, alle Profile; je Seed ein Aufruf, `--seeds` Komma-Liste oder Bereich a-b; Seeds werden gepoolt):
  Sterberate, Engel, Lebensdauer (Mittel/Median), Pflege-min/Tag, Blicke/Tag, Reinigungen (Sauber machen, Anzahl je Haeufchen) je Tag und Leben,
  Weckvorgaenge durch Aktionen (wokeStage, ALLE Aktionen) je Leben/Tag, begonnene Nickerchen/Nachtschlaf-Phasen je Leben, Weckvorgaenge je Schlafphase,
  Anteile Betriebsart (modeStage), Zufallskrankheiten je Leben, Mangel-Minuten je Tag, Haeufchen erschienen je Tag, Todesursachen.
Teil B (aus traces.first = Lauf 0 je Aufruf; `--lives` Aufrufe mit `--runs 10`, Seeds `--lives-seed` .. +lives-1; ANDERE Leben als Teil A):
  mittlere Satt/Fit/Spass/Hyg/HP ueber die Lebensminuten (ab Ende des Eis, einschliesslich Schlaf und Betreuung), Anteil Lebenszeit mit HP < Schwelle,
  Haeufchen beim ersten Blick des Tages (Definition wie balancing_trace.py), Reinigungen (Aktionscode 3), Weckvorgaenge (Code 10) gesamt, nach
  Betriebsart vor dem Wecken (state[i-1]&7: 1 Nachtschlaf, 2 Nickerchen) und "durch Reinigung" (Code 10 unmittelbar gefolgt von Code 3 in
  derselben Minute; die Reinigung ist die erste Pflege-Aktion nach Medizin, ein Wecken durch eine frühere Aktion steht vor deren Code).
Ausgabe: <out>/vergleich.md, vergleich.csv, params.json; Rohdaten Teil A als raw/<exe>_<seed>.json.gz.
"""
import math
import os
import re
import sys

import balancing as B
import common as C
from common import Args, S, div, jdumps, nowMs

opt = C.parseArgs(sys.argv[1:], {
    'vorher': {'def': ''}, 'nachher': {'def': ''}, 'runs': {'def': 300, 'num': True}, 'seeds': {'def': '1'}, 'lives': {'def': 300, 'num': True},
    'lives-seed': {'def': 1, 'num': True}, 'thr': {'def': '80,60,50'}, 'out': {'def': ''}, 'force': {'flag': True}
})
if not opt['vorher'] or not opt['nachher']:
    print('--vorher und --nachher (exe-Pfade) fehlen', file=sys.stderr)
    sys.exit(1)
t0 = nowMs()
exes = {'vorher': os.path.abspath(opt['vorher']), 'nachher': os.path.abspath(opt['nachher'])}
hashes = {k: C.sha256File(v) for k, v in exes.items()}
outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, C.today() + '-clean-weckt')
rawDir = os.path.join(outDir, 'raw')
C.mkdirp(rawDir)
thrs = [C.jsNumber(x) for x in opt.thr.split(',')]


def seedList(t):
    out = []
    for part in t.split(','):
        m = re.match(r'^(\d+)-(\d+)$', part.strip())
        if m:
            out += list(range(int(m.group(1)), int(m.group(2)) + 1))
        elif part.strip():
            out.append(int(part))
    return out


seeds = seedList(opt.seeds)
f = C.fmt
LEVELS = B.LEVELS
PROFILES = B.PROFILES
TAGS = ['vorher', 'nachher']

# ---------------------------------------------------------------------------------------------------------------------
# Teil A: Aggregat
# ---------------------------------------------------------------------------------------------------------------------
warnings = []
timesA = {}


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
        warnings.append(tag + ' seed ' + S(seed) + ': errors=' + jdumps(j.get('errors')) + ' warnings=' + jdumps(j.get('warnings')) + ' stderr=' + r['stderr'].strip())
    C.gzipJson(file, {'args': args, 'exeHash': hashes[tag], 'ms': nowMs() - t, 'json': j})
    return j


def colSum(m, c):
    return sum(row[c] for row in m)


def poolA(jsons, lvl, prof):
    os_ = [j['byLevel'][S(lvl)][prof] for j in jsons]
    runs = sum(o['summary']['runs'] for o in os_)
    days = sum(o['summary']['aliveDays'] for o in os_)
    deaths = sum(o['summary']['deaths'] for o in os_)
    angels = sum(o['summary']['angels'] for o in os_)

    def tot(fn):
        return sum(fn(o['agg']) for o in os_)

    def wd(key):
        return div(sum(o['summary'][key] * o['summary']['aliveDays'] for o in os_), days)
    times = []
    angLife = []
    for o in os_:
        a = o['agg']
        times += a['deathTimes']
        if a['angels'] > 0:
            m = div(div(a['lifeMin'], 1440) - sum(a['deathTimes']), a['angels'])
            angLife += [m] * int(a['angels'])
    allT = times + angLife
    m = Args(runs=runs, aliveDays=days)
    m['deathRate'] = 100 * deaths / runs
    m['angelRate'] = 100 * angels / runs
    m['lifeMean'] = days / runs
    m['lifeMedian'] = C.quantile(allT, 0.5)
    m['minPerDay'] = wd('minPerDay')
    m['looksPerDay'] = wd('looksPerDay')
    cleans = tot(lambda a: colSum(a['actStage'], 3))
    m['cleansPerDay'] = cleans / days
    m['cleansPerLife'] = cleans / runs
    woke = tot(lambda a: sum(a['wokeStage']))
    naps = tot(lambda a: sum(a['napStartStage']))
    nights = tot(lambda a: sum(a['nightStartStage']))
    m['wokePerLife'] = woke / runs
    m['wokePerDay'] = woke / days
    m['napStartPerLife'] = naps / runs
    m['nightStartPerLife'] = nights / runs
    m['wokePerSleepPhase'] = div(woke, naps + nights)
    mode = [tot(lambda a, k=k: colSum(a['modeStage'], k)) for k in range(5)]
    life = sum(mode[:4]) + 0.0
    for k, n in enumerate(['wach', 'nachtschlaf', 'nickerchen', 'betreuung']):
        m['mode_' + n + '_pct'] = div(100 * mode[k], life)
    m['illnessPerLife'] = tot(lambda a: sum(a['illnessStage'])) / runs
    for k, c in enumerate(B.CAUSES):
        m['defMinPerDay_' + c] = tot(lambda a, k=k: colSum(a['defMinStage'], k)) / days
    m['poopAppearedPerDay'] = tot(lambda a: colSum(a['poopStage'], 0)) / days
    for k, c in enumerate(B.CAUSES):
        m['cause_' + c] = tot(lambda a, k=k: a['deathCause'][k])
    return m


jsA = {tag: [runAgg(tag, s) for s in seeds] for tag in TAGS}
tA = nowMs() - t0
print('Teil A fertig: ' + S(tA) + ' ms (' + S(len(seeds)) + ' Seeds x ' + S(opt.runs) + ' Läufe je exe)')
cellsA = {tag: {(l, p): poolA(jsA[tag], l, p) for l in range(3) for p in PROFILES} for tag in TAGS}

# ---------------------------------------------------------------------------------------------------------------------
# Teil B: Traces
# ---------------------------------------------------------------------------------------------------------------------


def newAccB():
    return Args(lives=0, minutes=0, below=[0] * len(thrs), sum_satt=0.0, sum_fit=0.0, sum_spass=0.0, sum_hyg=0.0, sum_hp=0.0,
                days=0, poopSum=0, cleans=0, wokes=0, wokeNight=0, wokeNap=0, wokeOther=0, wokeClean=0, wokeCleanNight=0, wokeCleanNap=0,
                nightMin=0, napMin=0, awakeMin=0)


def analyseB(t, cfg, acc):
    ends = t['ends']
    n = t['len']
    a = ends[0]
    acc['lives'] += 1
    acc['minutes'] += n - a
    hp = t['hp']
    for k, th in enumerate(thrs):
        acc['below'][k] += sum(1 for i in range(a, n) if hp[i] < th)
    acc['sum_satt'] += sum(t['satt'][a:n])
    acc['sum_fit'] += sum(t['fit'][a:n])
    acc['sum_spass'] += sum(t['spass'][a:n])
    acc['sum_hyg'] += sum(t['hyg'][a:n])
    acc['sum_hp'] += sum(hp[a:n])
    st = t['state']
    for i in range(a, n):
        mo = st[i] & 7
        if mo == 1:
            acc['nightMin'] += 1
        elif mo == 2:
            acc['napMin'] += 1
        elif mo == 0:
            acc['awakeMin'] += 1
    acts = t['acts']
    seq = [(acts[q], acts[q + 1]) for q in range(0, len(acts), 2)]
    for k, (i, code) in enumerate(seq):
        if code == 3:
            acc['cleans'] += 1
        elif code == 10:
            acc['wokes'] += 1
            prev = (st[i - 1] & 7) if i >= 1 else 0
            byClean = k + 1 < len(seq) and seq[k + 1] == (i, 3)
            if prev == 1:
                acc['wokeNight'] += 1
            elif prev == 2:
                acc['wokeNap'] += 1
            else:
                acc['wokeOther'] += 1
            if byClean:
                acc['wokeClean'] += 1
                if prev == 1:
                    acc['wokeCleanNight'] += 1
                elif prev == 2:
                    acc['wokeCleanNap'] += 1
    # Haeufchen beim ersten Blick des Tages (wie balancing_trace.py)
    ta = cfg['tagesabschnitte']
    poops = [[t['poops'][q], t['poops'][q + 1]] for q in range(0, len(t['poops']), 2)]
    seen = set()
    for (i, code) in seq:
        if code > 8:
            continue
        ab = t['startMin'] + i
        mod = ab % 1440
        day = (ab - mod) / 1440
        if mod < ta['morgen_ab'] or mod >= ta['nacht_ab'] or day in seen:
            continue
        seen.add(day)
        acc['days'] += 1
        acc['poopSum'] += sum(1 for p in poops if p[0] <= i <= p[1])


accB = {tag: {(l, p): newAccB() for l in range(3) for p in PROFILES} for tag in TAGS}
timeB = {}
for tag in TAGS:
    tb = nowMs()
    for k in range(int(opt.lives)):
        r = C.runSim(exes[tag], C.simArgs({'runs': 10, 'seed': opt['lives-seed'] + k, 'level': 'alle'}))
        j = r['json']
        if j.get('errors') or j.get('warnings') or re.search(r'Hinweis|Fehler', r['stderr']):
            warnings.append(tag + ' Teil B seed ' + S(opt['lives-seed'] + k) + ': errors=' + jdumps(j.get('errors')) + ' warnings=' + jdumps(j.get('warnings')) + ' stderr=' + r['stderr'].strip())
        for l in j['levels']:
            for p in j['profiles']:
                analyseB(j['byLevel'][S(l)][p]['traces']['first'], j['config'], accB[tag][(l, p)])
    timeB[tag] = nowMs() - tb
    print('Teil B ' + tag + ': ' + S(timeB[tag]) + ' ms (' + S(opt.lives) + ' Aufrufe)')


def metricsB(a):
    m = Args(lives=a['lives'], minutes=a['minutes'])
    life = a['minutes']
    days = life / 1440
    for k, th in enumerate(thrs):
        m['hpBelow_' + S(th) + '_pct'] = div(100 * a['below'][k], life)
    for n in ['satt', 'fit', 'spass', 'hyg', 'hp']:
        m['mean_' + n] = div(a['sum_' + n], life)
    m['poopFirstLook'] = div(a['poopSum'], a['days'])
    m['firstLookDays'] = a['days']
    m['cleansPerDay'] = div(a['cleans'], days)
    m['wokePerDay'] = div(a['wokes'], days)
    m['wokeNightPerDay'] = div(a['wokeNight'], days)
    m['wokeNapPerDay'] = div(a['wokeNap'], days)
    m['wokeCleanPerDay'] = div(a['wokeClean'], days)
    m['wokeCleanNightPerDay'] = div(a['wokeCleanNight'], days)
    m['wokeCleanNapPerDay'] = div(a['wokeCleanNap'], days)
    m['wokeCleanShare_pct'] = div(100 * a['wokeClean'], a['wokes'])
    m['wokes_total'] = a['wokes']
    m['wokeClean_total'] = a['wokeClean']
    m['wokeNight_total'] = a['wokeNight']
    m['wokeNap_total'] = a['wokeNap']
    m['cleans_total'] = a['cleans']
    m['mode_wach_pct'] = div(100 * a['awakeMin'], life)
    m['mode_nacht_pct'] = div(100 * a['nightMin'], life)
    m['mode_nick_pct'] = div(100 * a['napMin'], life)
    return m


cellsB = {tag: {k: metricsB(v) for k, v in accB[tag].items()} for tag in TAGS}

# ---------------------------------------------------------------------------------------------------------------------
# Ausgabe
# ---------------------------------------------------------------------------------------------------------------------
PRO3 = ['aktiv', 'normal', 'faul']


def cellTxt(v, n, d):
    if v is None or n is None:
        return '-'
    return f(v, d) + ' → ' + f(n, d) + ' (' + ('+' if n - v >= 0 else '') + f(n - v, d) + ')'


def tableFor(cells, key, d, title):
    rows = []
    for l in range(3):
        rows.append([LEVELS[l]] + [cellTxt(cells['vorher'][(l, p)][key], cells['nachher'][(l, p)][key], d) for p in PRO3])
    return '### ' + title + '\n\n' + C.mdTable(['Stufe'] + PRO3, rows) + '\n'


md = '# Vergleich vorher / nachher (' + S(opt.vorher) + ' / ' + S(opt.nachher) + ')\n\n'
md += 'exe vorher sha256 ' + hashes['vorher'] + '\nexe nachher sha256 ' + hashes['nachher'] + '\n\n'
md += 'Zellen: `vorher → nachher (Differenz nachher − vorher)`. Stufe x Profil (aktiv / normal / faul).\n\n'
md += '## Teil A: exaktes Aggregat (' + S(opt.runs) + ' Läufe je Seed, Seeds ' + S(opt.seeds) + ', je Zelle n = ' + S(opt.runs * len(seeds)) + ' Leben)\n\n'
A_ITEMS = [
    ('deathRate', 1, 'Sterberate %'), ('angelRate', 1, 'Engel-Anteil %'), ('lifeMean', 2, 'Lebensdauer Mittel (Tage)'), ('lifeMedian', 2, 'Lebensdauer Median (Tage)'),
    ('minPerDay', 2, 'Pflege-Minuten je Lebenstag'), ('looksPerDay', 2, 'Blicke je Lebenstag'), ('illnessPerLife', 3, 'Zufallskrankheiten je Leben'),
    ('cleansPerDay', 3, 'Reinigungen (Sauber machen je Häufchen) je Lebenstag'), ('cleansPerLife', 2, 'Reinigungen je Leben'),
    ('wokePerLife', 3, 'Weckvorgänge durch Aktionen (alle Aktionen) je Leben'), ('wokePerDay', 4, 'Weckvorgänge durch Aktionen je Lebenstag'),
    ('napStartPerLife', 2, 'Begonnene Nickerchen je Leben'), ('nightStartPerLife', 2, 'Begonnene Nachtschlaf-Phasen je Leben'),
    ('wokePerSleepPhase', 4, 'Weckvorgänge je begonnene Schlafphase (Nickerchen + Nachtschlaf)'),
    ('mode_wach_pct', 2, 'Anteil Lebensminuten wach %'), ('mode_nachtschlaf_pct', 2, 'Anteil Lebensminuten Nachtschlaf %'),
    ('mode_nickerchen_pct', 2, 'Anteil Lebensminuten Nickerchen %'), ('mode_betreuung_pct', 2, 'Anteil Lebensminuten Betreuung %'),
    ('poopAppearedPerDay', 3, 'Häufchen erschienen je Lebenstag')
] + [('defMinPerDay_' + c, 1, 'Mangel-Minuten je Lebenstag ' + c) for c in B.CAUSES] + [('cause_' + c, 0, 'Todesursache ' + c + ' (Anzahl Tode)') for c in B.CAUSES]
for key, d, title in A_ITEMS:
    md += tableFor(cellsA, key, d, title)
md += '### Nenner Teil A: Lebenstage je Zelle (vorher / nachher)\n\n' + C.mdTable(['Stufe'] + PRO3, [[LEVELS[l]] + [f(cellsA['vorher'][(l, p)]['aliveDays'], 0) + ' / ' + f(cellsA['nachher'][(l, p)]['aliveDays'], 0) for p in PRO3] for l in range(3)]) + '\n'

md += '## Teil B: Beispiel-Leben (traces.first; ' + S(opt.lives) + ' Leben je Zelle, Seeds ' + S(opt['lives-seed']) + '..' + S(opt['lives-seed'] + opt.lives - 1) + ')\n\n'
B_ITEMS = [(('hpBelow_' + S(th) + '_pct'), 2, 'Anteil Lebenszeit HP < ' + S(th) + ' %') for th in thrs] + [
    ('mean_hp', 2, 'Mittel HP'), ('mean_satt', 2, 'Mittel Satt'), ('mean_fit', 2, 'Mittel Fitness'), ('mean_spass', 2, 'Mittel Spaß'), ('mean_hyg', 2, 'Mittel Hygiene'),
    ('poopFirstLook', 3, 'Häufchen beim ersten Blick des Tages (Mittel)'),
    ('cleansPerDay', 3, 'Reinigungen je Lebenstag (Aktionscode 3)'), ('wokePerDay', 4, 'Weckvorgänge je Lebenstag (Code 10, alle Aktionen)'),
    ('wokeNightPerDay', 4, '  davon aus Nachtschlaf je Lebenstag'), ('wokeNapPerDay', 4, '  davon aus Nickerchen je Lebenstag'),
    ('wokeCleanPerDay', 4, 'Weckvorgänge DURCH REINIGUNG je Lebenstag'), ('wokeCleanNightPerDay', 4, '  davon aus Nachtschlaf je Lebenstag'),
    ('wokeCleanNapPerDay', 4, '  davon aus Nickerchen je Lebenstag'), ('wokeCleanShare_pct', 2, 'Anteil Weckvorgänge durch Reinigung an allen Weckvorgängen %'),
    ('mode_wach_pct', 2, 'Anteil Lebensminuten wach % (Trace)'), ('mode_nacht_pct', 2, 'Anteil Lebensminuten Nachtschlaf % (Trace)'), ('mode_nick_pct', 2, 'Anteil Lebensminuten Nickerchen % (Trace)'),
    ('wokes_total', 0, 'Weckvorgänge gesamt (Summe über alle Leben der Zelle)'), ('wokeClean_total', 0, 'Weckvorgänge durch Reinigung gesamt'),
    ('wokeNight_total', 0, 'Weckvorgänge aus Nachtschlaf gesamt'), ('wokeNap_total', 0, 'Weckvorgänge aus Nickerchen gesamt'), ('cleans_total', 0, 'Reinigungen gesamt'),
    ('firstLookDays', 0, 'Nenner: Tage mit erstem Blick'), ('minutes', 0, 'Nenner: Lebensminuten')
]
for key, d, title in B_ITEMS:
    md += tableFor(cellsB, key, d, title)
C.writeFile(os.path.join(outDir, 'vergleich.md'), md)

# CSV (lang)
rowsCsv = [C.csvLine(['teil', 'stufe', 'profil', 'kennzahl', 'vorher', 'nachher', 'differenz'])]
for teil, cells in (('A', cellsA), ('B', cellsB)):
    for l in range(3):
        for p in PRO3:
            for k in cells['vorher'][(l, p)].keys():
                v = cells['vorher'][(l, p)][k]
                n = cells['nachher'][(l, p)][k]
                dv = (n - v) if (v is not None and n is not None and not (isinstance(v, float) and math.isnan(v))) else None
                rowsCsv.append(C.csvLine([teil, LEVELS[l], p, k, v, n, dv]))
C.writeFile(os.path.join(outDir, 'vergleich.csv'), '\n'.join(rowsCsv) + '\n')
C.writeFile(os.path.join(outDir, 'params.json'), jdumps({
    'script': 'helper/analysis/clean_weckt.py', 'exes': exes, 'sha256': hashes, 'runs': opt.runs, 'seeds': seeds, 'lives': opt.lives, 'livesSeed': opt['lives-seed'], 'thr': thrs,
    'msPartA': tA, 'msPartB': timeB, 'warnings': warnings, 'totalMs': nowMs() - t0}, 1))
print(md)
print('Warnungen der exe: ' + (jdumps(warnings) if warnings else 'keine'))
print('fertig in ' + S(nowMs() - t0) + ' ms -> ' + outDir)
