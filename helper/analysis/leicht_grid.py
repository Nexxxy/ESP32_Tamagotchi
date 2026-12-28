"""Grid of the decay / HP loss factors for the level Leicht (which uses the factors of Normal in the game).

  uv run --project helper/analysis helper/analysis/leicht_grid.py [--seeds 1,2,3,4,5,6] [--runs 500] [--out <dir>] [--workers 24]
       [--previous <out dir of profile_grades.py>] [--force]

  R1  abbau 80,70,60,50,45,40,35,30 at hp_verlust 70; aktiv, normal, two mixed profiles (25 / 50 % towards faul), faul
  R2  hp_verlust 50 at abbau 80,60,50,40; normal, mixed 50 %, faul
  R3  school days: values of the pet before school starts and before the midday section (abbau 80,60,50,40; profile normal)
  R4  zeitaufwand.spielen=1.5 at abbau 80,60,50,40; aktiv and normal

All runs use level_sim (level 4, betreuung=0); the factors are set with --raw-abbau / --raw-hp-verlust (values below the
schema minimum of 50 are possible that way). The reference rows are Normal with the standard values (with daycare).
Needs the built exes and . .\\start_env.ps1. Output: bericht.md, cells.csv, school.csv, checks.json, raw/, exe/.
"""
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import balancing as B
import common as C
import level_sim as L
from common import S, jdumps, jsRound, nowMs
from grade_common import CAUSES, STAGES, cell, mix_profile, mix_sets

opt = C.parseArgs(sys.argv[1:], {
    'seeds': {'def': '1,2,3,4,5,6'}, 'runs': {'def': 500, 'num': True}, 'out': {'def': ''},
    'workers': {'def': max(1, (os.cpu_count() or 4) - 8), 'num': True}, 'previous': {'def': ''}, 'force': {'flag': True}
})

T0 = nowMs()
SEEDS = [C.jsNumber(x) for x in opt.seeds.split(',')]
RUNS = opt.runs
OUT = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, C.today() + '-leicht-abbau')
PREVIOUS = os.path.abspath(opt.previous) if opt.previous else os.path.join(C.OUT_DIR, C.today() + '-profile-grade')
RAW = os.path.join(OUT, 'raw')
EXE_DIR = os.path.join(OUT, 'exe')
C.mkdirp(RAW)
C.mkdirp(EXE_DIR)

PROFILES = B.PROFILES
EASY = 4
NO_DAYCARE = ['profile.' + p + '.verhalten.betreuung=0' for p in PROFILES]
ABBAU_R1 = [80, 70, 60, 50, 45, 40, 35, 30]
ABBAU_SUB = [80, 60, 50, 40]
PLAY_TIME = 'zeitaufwand.spielen=1.5'
P_LABEL = {'aktiv': 'aktiv', 'normal': 'normal', 'nf25': 'n→f 25', 'nf50': 'n→f 50', 'faul': 'faul'}
STD_PROFILES = ['aktiv', 'normal', 'faul']


def progress(msg):
    print('[' + C.toFixed((nowMs() - T0) / 1000, 1) + ' s] ' + msg, flush=True)


def copy_exe(name):
    dst = os.path.join(EXE_DIR, name)
    if not os.path.exists(dst) or opt.force:
        shutil.copyfile(os.path.join(os.path.dirname(C.findExe(None)), name), dst)
    return dst


PFLEGE = copy_exe('pflege_sim.exe')
TESTKIND = copy_exe('testkind.exe')
LEVELSIM = L.build(EXE_DIR, force=opt.force)
LEVELSIM_HASH = B.exeHash(LEVELSIM)
progress('exes ready: pflege_sim ' + B.exeHash(PFLEGE) + ', testkind ' + B.exeHash(TESTKIND) + ', level_sim ' + LEVELSIM_HASH)
POOL = ThreadPoolExecutor(max_workers=int(opt.workers))


def run_one(vid, level, sets, seed, extra, runs=None):
    """One level_sim call, cached (same arguments and same exe)."""
    args = L.args_for(level, runs or RUNS, seed, sets, extra)
    path = os.path.join(RAW, vid + '_s' + S(seed) + '.json.gz')
    if not opt.force and os.path.exists(path):
        c = C.gunzipJson(path)
        if c['args'] == args and c['exeHash'] == LEVELSIM_HASH:
            return c['json']
    j = L.run(LEVELSIM, level, runs or RUNS, seed, sets, extra)
    C.gzipJson(path, {'args': args, 'exeHash': LEVELSIM_HASH, 'json': j})
    return j


def runs_of(vid, level, sets, extra=()):
    return list(POOL.map(lambda s: run_one(vid, level, sets, s, list(extra)), SEEDS))


def raw_factors(abbau, hp):
    return ['--raw-abbau', S(abbau), '--raw-hp-verlust', S(hp)]


# profile values for the mixed profiles: from the default configuration of the exe
def default_config():
    r = subprocess.run([PFLEGE, '--runs', '10', '--seed', '1', '--level', '0', '--no-trace', '--json', '-', '--quiet'], capture_output=True,
                       stdin=subprocess.DEVNULL, check=True)
    return C.jloads(r.stdout.decode('utf-8'))['config']


CFG = default_config()
MIX = {'nf25': mix_profile(CFG, 'normal', 'faul', 0.25), 'nf50': mix_profile(CFG, 'normal', 'faul', 0.5)}


def mix_easy_sets(key):
    return mix_sets(MIX[key]) + ['profile.normal.verhalten.betreuung=0']


# ---------------------------------------------------------------------------------------------------------------------
# grid runs
# ---------------------------------------------------------------------------------------------------------------------

CELLS = {}     # (abbau, hp, play, profile) -> metrics; abbau 'ref' = Normal standard with daycare
SCHOOL = {}    # abbau or 'ref' -> {'before_school': [per stage values], 'before_midday': [...]}


def parts_of(jsons, prof):
    return [j['profiles'][prof] for j in jsons]


def add(key, parts, prof):
    m = cell(parts, 'leicht' if key[0] != 'ref' else 'normal', prof, S(key[0]))
    m['abbau'], m['hp_verlust'], m['play_min'] = key[0], key[1], key[2]
    seed_cells = [cell([p], 'x', prof, 'x') for p in parts]
    for k in ('hp_mean', 'hp_pct_sick', 'def_pct_Verhungern', 'rounds_day', 'feed_day'):
        m[k + '_min'] = min(c[k] for c in seed_cells)
        m[k + '_max'] = max(c[k] for c in seed_cells)
    CELLS[(key[0], key[1], key[2], prof)] = m


def merge_school(jsons, prof):
    out = {}
    for t in ('before_school', 'before_midday'):
        stages = []
        for st in range(5):
            d = {'sick': 0, 'hp': [], 'satt': [], 'spass': [], 'hyg': []}
            for j in jsons:
                x = j['profiles'][prof]['school'][t][st]
                d['sick'] += x['sick']
                for k in ('hp', 'satt', 'spass', 'hyg'):
                    d[k] += x[k]
            stages.append(d)
        out[t] = stages
    return out


def grid_config(abbau, hp, profiles, mixes, school):
    tag = 'A' + S(abbau) + '_H' + S(hp)
    extra = raw_factors(abbau, hp) + (['--school', 'normal'] if school else [])
    std = runs_of('easy_' + tag, EASY, NO_DAYCARE, extra)
    for p in profiles:
        add((abbau, hp, 5), parts_of(std, p), p)
    for key in mixes:
        js = runs_of(key + '_' + tag, EASY, mix_easy_sets(key), raw_factors(abbau, hp))
        add((abbau, hp, 5), parts_of(js, 'normal'), 'normal')
        m = CELLS.pop((abbau, hp, 5, 'normal'))
        m['profile'] = key
        CELLS[(abbau, hp, 5, key)] = m
        if 'normal' in profiles:
            add((abbau, hp, 5), parts_of(std, 'normal'), 'normal')
    if school:
        SCHOOL[abbau] = merge_school(std, 'normal')


# reference: Normal with standard values (with daycare), same seeds
ref_std = runs_of('ref', 0, [], ['--school', 'normal'])
for p in STD_PROFILES:
    add(('ref', 70, 5), parts_of(ref_std, p), p)
for key in ('nf25', 'nf50'):
    js = runs_of('ref_' + key, 0, mix_sets(MIX[key]))
    add(('ref', 70, 5), parts_of(js, 'normal'), 'normal')
    m = CELLS.pop(('ref', 70, 5, 'normal'))
    m['profile'] = key
    CELLS[('ref', 70, 5, key)] = m
add(('ref', 70, 5), parts_of(ref_std, 'normal'), 'normal')
SCHOOL['ref'] = merge_school(ref_std, 'normal')
progress('reference done')

for a in ABBAU_R1:
    grid_config(a, 70, STD_PROFILES, ['nf25', 'nf50'], a in ABBAU_SUB)
    progress('R1 abbau ' + S(a) + ' done')
for a in ABBAU_SUB:
    grid_config(a, 50, ['normal', 'faul'], ['nf50'], False)
    progress('R2 abbau ' + S(a) + ' done')
for a in ABBAU_SUB:
    js = runs_of('play_A' + S(a), EASY, NO_DAYCARE + [PLAY_TIME], raw_factors(a, 70))
    for p in ('aktiv', 'normal'):
        add((a, 70, 1.5), parts_of(js, p), p)
progress('R4 done')


# ---------------------------------------------------------------------------------------------------------------------
# checks
# ---------------------------------------------------------------------------------------------------------------------

def same(a, b):
    return all(jdumps(a[k]) == jdumps(b[k]) for k in ('summary', 'agg', 'hp'))


def check_raw_vs_set():
    """--raw-* against --set for values inside the schema range."""
    res = {'pairs': [], 'compared': 0, 'equal': 0}
    for a, h in ((80, 70), (70, 70), (60, 70), (50, 70), (80, 50), (60, 50), (50, 50)):
        raw = runs_of('easy_A' + S(a) + '_H' + S(h), EASY, NO_DAYCARE, raw_factors(a, h) + (['--school', 'normal'] if a in ABBAU_SUB and h == 70 else []))
        st = runs_of('set_A' + S(a) + '_H' + S(h), EASY, NO_DAYCARE + ['schwierigkeit.normal.abbau=' + S(a), 'schwierigkeit.normal.hp_verlust=' + S(h)])
        n = [same(x['profiles'][p], y['profiles'][p]) for x, y in zip(raw, st) for p in PROFILES]
        res['pairs'].append([a, h, sum(1 for e in n if e), len(n)])
        res['compared'] += len(n)
        res['equal'] += sum(1 for e in n if e)
    return res


def check_native():
    """level_sim (this build) against pflege_sim for Normal, Schwer, Ultra with standard values."""
    res = {'compared': 0, 'equal': 0}
    for seed in SEEDS:
        r = B.runVariant({'exe': PFLEGE, 'hash': B.exeHash(PFLEGE), 'id': 'pflege_std_s' + S(seed), 'sets': [], 'level': 'alle', 'runs': RUNS,
                          'seed': seed, 'rawDir': RAW, 'force': opt.force})['json']
        for lvl in range(3):
            j = run_one('std_L' + S(lvl), lvl, [], seed, [])
            for p in PROFILES:
                a, b = r['byLevel'][S(lvl)][p], j['profiles'][p]
                res['compared'] += 1
                if jdumps(a['summary']) == jdumps(b['summary']) and jdumps(a['agg']) == jdumps(b['agg']):
                    res['equal'] += 1
    return res


def check_previous():
    """Abbau 80 / hp_verlust 70 against the Leicht cells of the previous run (profile_grades.py)."""
    path = os.path.join(PREVIOUS, 'cells.json')
    if not os.path.exists(path):
        return {'compared': 0, 'equal': 0, 'note': 'previous run not found'}
    old = {(c['variant'], c['level'], c['profile']): c for c in C.jloads(C.readFile(path))}
    keys = ['death_pct', 'care_min_day', 'looks_day', 'rounds_day', 'feed_day', 'medicine_day'] + ['def_pct_' + c for c in CAUSES]
    res = {'compared': 0, 'equal': 0}
    for prof, variant, hp_too in (('aktiv', 'easy', True), ('normal', 'easy', True), ('faul', 'easy', True), ('nf25', 'mix_nf25', False),
                                  ('nf50', 'mix_nf50', False)):
        o = old[(variant, 'leicht', 'normal' if prof.startswith('nf') else prof)]
        m = CELLS[(80, 70, 5, prof)]
        for k in keys + (['hp_mean', 'hp_pct_sick', 'hp_pct_below50'] if hp_too else []):
            res['compared'] += 1
            if abs(o[k] - m[k]) < 1e-9:
                res['equal'] += 1
    return res


def check_school():
    """--school against the traces of pflege_sim (run 0 of each seed, Normal, profile normal): its values are the first
    entries of every list."""
    res = {'seeds': 0, 'samples': 0, 'equal': 0}
    start_minutes = (CFG['tagesabschnitte']['schule_ab'] - 1, CFG['tagesabschnitte']['mittag_ab'] - 1)
    for seed in SEEDS:
        r = subprocess.run([PFLEGE, '--runs', '10', '--seed', S(seed), '--level', '0', '--profile', 'normal', '--json', '-', '--quiet'],
                           capture_output=True, stdin=subprocess.DEVNULL, check=True)
        t = C.jloads(r.stdout.decode('utf-8'))['byLevel']['0']['normal']['traces']['first']
        j = L.run(LEVELSIM, 0, 10, seed, [], ['--school', 'normal'])
        for which, minute in zip(('before_school', 'before_midday'), start_minutes):
            per_stage = [[] for _ in range(5)]
            for i in range(t['ends'][0], min(t['len'], len(t['hp']))):
                a = t['startMin'] + i
                if a % 1440 != minute or (t['startDow'] + a // 1440) % 7 >= 5:
                    continue
                st = 0
                while st < 4 and i >= t['ends'][st + 1]:
                    st += 1
                per_stage[st].append(i)
            for st in range(5):
                got = j['profiles']['normal']['school'][which][st]
                for k, i in enumerate(per_stage[st]):
                    res['samples'] += 1
                    if all(abs(got[key][k] - t[key][i]) < 0.006 for key in ('hp', 'satt', 'spass', 'hyg')):
                        res['equal'] += 1
        res['seeds'] += 1
    return res


def check_protocol():
    """One grid point inside the schema range over the console protocol (testkind + level_proxy.py), seed 1."""
    a, h = 60, 50
    cmd = os.path.join(EXE_DIR, 'level_proxy.cmd')
    C.writeFile(cmd, '@echo off\r\n"' + sys.executable + '" "' + os.path.join(C.HERE, 'level_proxy.py') + '" %*\r\n')
    stats = os.path.join(RAW, 'proxy_A60_H50.json')
    env = dict(os.environ)
    env.update({'LEVEL_PROXY_TARGET': PFLEGE, 'LEVEL_PROXY_LEVEL': 'leicht', 'LEVEL_PROXY_STATS': stats})
    args = ['--runs', S(RUNS), '--seed', S(SEEDS[0]), '--level', '0', '--quiet']
    for s in NO_DAYCARE + ['schwierigkeit.normal.abbau=' + S(a), 'schwierigkeit.normal.hp_verlust=' + S(h)]:
        args += ['--set', s]
    r = subprocess.run([TESTKIND, '--target', cmd] + args, capture_output=True, stdin=subprocess.DEVNULL, env=env)
    out = r.stdout.decode('utf-8', 'replace')
    C.writeFile(os.path.join(RAW, 'testkind_A60_H50.txt'), out)
    hashes = dict(re.findall(r'^(aktiv|normal|faul): \d+ Leben .*?Hash ([0-9a-f]{8})', out, flags=re.M))
    nat = run_one('easy_A60_H50', EASY, NO_DAYCARE, SEEDS[0], raw_factors(a, h))
    return {'abbau': a, 'hp_verlust': h, 'seed': SEEDS[0], 'exit': r.returncode, 'stderr': r.stderr.decode('utf-8', 'replace').strip(),
            'hashes': hashes, 'level_sim': {p: nat['profiles'][p]['hash'] for p in PROFILES}, 'proxy': C.jloads(C.readFile(stats))}


protocol = POOL.submit(check_protocol)
CHECKS = {'raw_vs_set': check_raw_vs_set()}
progress('raw vs set: ' + S(CHECKS['raw_vs_set']['equal']) + '/' + S(CHECKS['raw_vs_set']['compared']))
CHECKS['native'] = check_native()
progress('level_sim vs pflege_sim: ' + S(CHECKS['native']['equal']) + '/' + S(CHECKS['native']['compared']))
CHECKS['previous'] = check_previous()
progress('80/70 vs previous run: ' + S(CHECKS['previous']['equal']) + '/' + S(CHECKS['previous']['compared']))
CHECKS['school'] = check_school()
progress('school sampling vs traces: ' + S(CHECKS['school']['equal']) + '/' + S(CHECKS['school']['samples']))
CHECKS['factors'] = []
for a, h in [(x, 70) for x in ABBAU_R1] + [(x, 50) for x in ABBAU_SUB]:
    fac = run_one('easy_A' + S(a) + '_H' + S(h), EASY, NO_DAYCARE, SEEDS[0],
                  raw_factors(a, h) + (['--school', 'normal'] if a in ABBAU_SUB and h == 70 else []))['factors']
    CHECKS['factors'].append(fac)
CHECKS['protocol'] = protocol.result()
progress('protocol spot check: exit ' + S(CHECKS['protocol']['exit']) + ', hashes equal ' + S(CHECKS['protocol']['hashes'] == CHECKS['protocol']['level_sim']))


# ---------------------------------------------------------------------------------------------------------------------
# criteria, tables
# ---------------------------------------------------------------------------------------------------------------------

def f(x, d=1):
    return '–' if x is None else C.toFixed(x, d)


def r1d(x):
    return jsRound(x * 10) / 10


def mark(ok):
    return 'ja' if ok else 'nein'


def table(head, rows):
    return C.mdTable(head, rows) + '\n'


def ref_cell(prof):
    return CELLS[('ref', 70, 5, prof)]


def own_marks(m, prof):
    """K1-K3 style test of a cell against Normal standard of the SAME profile (+ passes, - fails): HP mean, sick, hunger."""
    r = ref_cell(prof)
    return ''.join('+' if ok else '-' for ok in (r1d(m['hp_mean']) >= r1d(r['hp_mean']), r1d(m['hp_pct_sick']) <= r1d(r['hp_pct_sick']),
                                                 r1d(m['def_pct_Verhungern']) <= r1d(r['def_pct_Verhungern'])))


def grid_tables(title, profiles, abbaus, hp):
    rows, defs = [], []
    for p in profiles:
        for a in ['ref'] + abbaus:
            m = ref_cell(p) if a == 'ref' else CELLS[(a, hp, 5, p)]
            name = 'Normal Std (70)' if a == 'ref' else S(a)
            if a == 'ref':
                name = 'Normal Std 80/70'
            rows.append([P_LABEL[p], name, f(m['death_pct']), f(m['hp_mean']), f(m['hp_pct_below50']), f(m['hp_pct_below20'], 2),
                         f(m['hp_pct_atMost10'], 2), f(m['hp_pct_sick']), f(m['medicine_day'], 2), f(m['care_min_day']), f(m['looks_day']),
                         f(m['rounds_day'], 2), f(m['feed_day'], 2), '' if a == 'ref' else own_marks(m, p)])
            defs.append([P_LABEL[p], name] + [f(m['def_pct_' + c]) + '/' + f(m['strong_pct_' + c]) for c in CAUSES])
    md = '### ' + title + ': Kennzahlen (hp_verlust ' + S(hp) + ')\n\n'
    md += table(['Profil', 'Abbau', 'Tod %', 'HP Mittel', 'HP<50 %', 'HP<20 %', 'HP<=10 %', 'krank %', 'Medizin/Tag', 'Pflege-min/Tag',
                 'Blicke/Tag', 'Runden/Tag', 'Mahlzeiten/Tag', 'vs eigenes Std (HP, krank, Hunger)'], rows)
    md += '### ' + title + ': Mangel alle/stark in % der Lebenszeit (hp_verlust ' + S(hp) + ')\n\n'
    md += table(['Profil', 'Abbau', 'Hunger', 'Müdigkeit', 'Langeweile', 'Häufchen', 'Schmutz'], defs)
    return md


def criteria():
    rows = []
    ref = ref_cell('normal')
    configs = [(a, 70) for a in ABBAU_R1] + [(a, 50) for a in ABBAU_SUB]
    for a, h in configs:
        n, fa = CELLS[(a, h, 5, 'normal')], CELLS[(a, h, 5, 'faul')]
        profs = [p for p in ('aktiv', 'normal', 'nf25', 'nf50', 'faul') if (a, h, 5, p) in CELLS]
        deaths = sum(CELLS[(a, h, 5, p)]['deaths'] for p in profs)

        def close(m, key, thr):
            return ' (knapp)' if m[key + '_min'] <= thr <= m[key + '_max'] else ''

        def rng(m, key, d=1):
            return f(m[key], d) + ' [' + f(m[key + '_min'], d) + '–' + f(m[key + '_max'], d) + ']'

        k1 = r1d(n['hp_mean']) >= 94.7
        k2 = r1d(n['hp_pct_sick']) <= 1.2
        k3 = r1d(n['def_pct_Verhungern']) <= 38.4
        k4 = r1d(fa['hp_pct_sick']) <= 33
        k5 = n['rounds_day'] >= 2 and n['feed_day'] >= 2
        k6 = deaths == 0
        rows.append([S(a) + '/' + S(h),
                     mark(k1) + close(n, 'hp_mean', 94.7) + ': ' + rng(n, 'hp_mean'),
                     mark(k2) + close(n, 'hp_pct_sick', 1.2) + ': ' + rng(n, 'hp_pct_sick'),
                     mark(k3) + close(n, 'def_pct_Verhungern', 38.4) + ': ' + rng(n, 'def_pct_Verhungern'),
                     mark(k4) + close(fa, 'hp_pct_sick', 33) + ': ' + rng(fa, 'hp_pct_sick'),
                     mark(k5) + (close(n, 'rounds_day', 2) or close(n, 'feed_day', 2)) + ': ' + rng(n, 'rounds_day', 2) + ' / ' + rng(n, 'feed_day', 2),
                     mark(k6) + ': ' + S(deaths) + ' Tote (' + S(len(profs)) + ' Profile)',
                     S(sum(1 for k in (k1, k2, k3, k4, k5, k6) if k)) + '/6'])
    md = '## Kriterien-Matrix (Abbau/hp_verlust)\n\n'
    md += ('Schwellen: K1 HP Mittel normal >= 94.7; K2 krank % normal <= 1.2; K3 Hunger-Mangel % normal <= 38.4; K4 krank % faul <= 33; '
           'K5 normal >= 2 Spielrunden und >= 2 Mahlzeiten je Tag; K6 0 Tote. Verglichen wird der auf eine Stelle gerundete Wert (K5: ungerundet). '
           'In Klammern Min–Max der Seeds; „knapp“ = die Schwelle liegt innerhalb der Seed-Spanne. Exakte Referenzwerte dieses Laufs: HP Mittel ' +
           f(ref['hp_mean'], 3) + ', krank ' + f(ref['hp_pct_sick'], 3) + ' %, Hunger ' + f(ref['def_pct_Verhungern'], 3) + ' %, faul krank ' +
           f(ref_cell('faul')['hp_pct_sick'], 3) + ' %.\n\n')
    md += table(['Abbau/HP', 'K1 HP Mittel', 'K2 krank %', 'K3 Hunger %', 'K4 faul krank %', 'K5 Runden/Mahlzeiten', 'K6 Tod', 'erfüllt'], rows)
    return md


def school_tables():
    md, csv = '', ['abbau;time;stage;n;metric;median;q10;sick_pct']
    for t, title in (('before_school', 'R3: Stand um 7:30 (letzte Minute vor Schulbeginn), Mo–Fr'),
                     ('before_midday', 'R3: Stand um 13:00 (letzte Minute vor Mittag), Mo–Fr')):
        rows = []
        for a in ABBAU_SUB + ['ref']:
            for st, name in enumerate(STAGES):
                d = SCHOOL[a][t][st]
                n = len(d['hp'])
                label = 'Normal Std (mit Betreuung)' if a == 'ref' else S(a)
                row = [label, name, n]
                for k in ('hp', 'satt', 'spass', 'hyg'):
                    med, q10 = C.quantile(d[k], 0.5), C.quantile(d[k], 0.1)
                    row.append(f(med) + ' / ' + f(q10))
                    csv.append(';'.join([S(a), t, name, S(n), k, f(med, 2), f(q10, 2), f(100 * d['sick'] / n, 2) if n else '']))
                row.append(f(100 * d['sick'] / n) if n else '–')
                rows.append(row)
        md += '## ' + title + ' (Profil normal, hp_verlust 70)\n\n'
        md += 'Je Zelle Median / 10-%-Quantil über alle Leben x Schultage der Stufe (n).\n\n'
        md += table(['Abbau', 'Stufe', 'n', 'HP', 'Satt', 'Spaß', 'Hygiene', 'krank %'], rows)
    C.writeFile(os.path.join(OUT, 'school.csv'), '\n'.join(csv) + '\n')
    return md


def play_table():
    rows = []
    for p in ('aktiv', 'normal'):
        for a in ABBAU_SUB:
            x, y = CELLS[(a, 70, 5, p)], CELLS[(a, 70, 1.5, p)]
            rows.append([p, S(a), f(x['care_min_day']), f(y['care_min_day']), f(x['rounds_day'], 2), f(y['rounds_day'], 2),
                         f(x['hp_mean']), f(y['hp_mean']), f(x['hp_pct_sick']), f(y['hp_pct_sick'])])
    md = '## R4: zeitaufwand.spielen=1.5 gegen 5 (hp_verlust 70)\n\n'
    md += table(['Profil', 'Abbau', 'Pflege-min 5', 'Pflege-min 1.5', 'Runden 5', 'Runden 1.5', 'HP Mittel 5', 'HP Mittel 1.5', 'krank % 5',
                 'krank % 1.5'], rows)
    return md


c = CHECKS
md = '# Raster der Abbau-Faktoren für die Stufe Leicht\n\n'
md += ('Seeds ' + ','.join(S(s) for s in SEEDS) + ' x ' + S(RUNS) + ' Leben = ' + S(len(SEEDS) * RUNS) + ' je Zelle. level_sim sha256 ' + LEVELSIM_HASH +
       ', pflege_sim ' + B.exeHash(PFLEGE) + '. Aufruf je Seed: `level_sim.exe --level 4 --runs ' + S(RUNS) + ' --seed <s> --set profile.<p>.verhalten.betreuung=0 '
       '--raw-abbau <a> --raw-hp-verlust <h> [--school normal] [--set ' + PLAY_TIME + ']`. Referenz: `--level 0` mit Standardwerten (mit Betreuung).\n\n')
md += '## Prüfungen\n\n'
md += ('- `--raw-*` gegen `--set` (Werte 80/70, 70/70, 60/70, 50/70, 80/50, 60/50, 50/50; je Seed x Profil, summary, agg, hp): ' +
       S(c['raw_vs_set']['equal']) + '/' + S(c['raw_vs_set']['compared']) + ' identisch.\n')
md += '- level_sim gegen pflege_sim (N/S/U Standard, summary und agg): ' + S(c['native']['equal']) + '/' + S(c['native']['compared']) + ' identisch.\n'
md += '- Zelle 80/70 gegen den vorigen Lauf (Leicht): ' + S(c['previous']['equal']) + '/' + S(c['previous']['compared']) + ' Kennzahlen identisch.\n'
md += ('- Schultag-Stichprobe gegen die Trace von pflege_sim (Normal, Leben 0 je Seed, ' + S(c['school']['seeds']) + ' Seeds): ' + S(c['school']['equal']) + '/' +
       S(c['school']['samples']) + ' Messpunkte identisch.\n')
x = c['protocol']
md += ('- Protokollweg (testkind + Stellvertreter), Abbau 60 / hp_verlust 50, Seed ' + S(x['seed']) + ', 3 Profile x ' + S(RUNS) + ': Exit ' + S(x['exit']) +
       ', Hashes ' + jdumps(x['hashes']) + (' = level_sim' if x['hashes'] == x['level_sim'] else ' ABWEICHEND von level_sim') + ', Konsole: ' +
       jdumps(x['proxy']['reported']) + ', Fehlerantworten ' + S(x['proxy']['errors']) + '.\n')
md += '- Verwendete Faktoren laut level_sim (abbau, hp_verlust, Satt-Abbau/min, HP-Verlust Hunger/min): ' + '; '.join(
    S(x['abbau']) + '/' + S(x['hp_verlust']) + ' ' + C.toFixed(x['rSatt'], 6) + ' ' + C.toFixed(x['lossHunger'], 6) for x in c['factors']) + '.\n\n'
md += criteria()
md += '## R1: Raster Abbau\n\n' + grid_tables('R1', ['aktiv', 'normal', 'nf25', 'nf50', 'faul'], ABBAU_R1, 70)
md += '## R2: hp_verlust 50\n\n' + grid_tables('R2', ['normal', 'nf50', 'faul'], ABBAU_SUB, 50)
md += school_tables()
md += play_table()
C.writeFile(os.path.join(OUT, 'bericht.md'), md)

cols = []
for m in CELLS.values():
    for k in m:
        if k not in cols:
            cols.append(k)
C.writeFile(os.path.join(OUT, 'cells.csv'), '\n'.join([';'.join(cols)] + [';'.join('' if m.get(k) is None else S(m.get(k)) for k in cols) for m in CELLS.values()]) + '\n')
C.writeFile(os.path.join(OUT, 'checks.json'), jdumps(CHECKS, 1))
progress('done -> ' + OUT)
