"""Make level Normal more thrilling: variants of the difficulty and HP parameters on the new baseline B0
(alter.baby.portion = 75 %), computed with FROZEN programs and a source snapshot, so that parallel work on the
product sources cannot change the numbers. No Bazel call.

  uv run --project helper/analysis helper/analysis/normal_thrill.py --part checks,step1,combos
  uv run --project helper/analysis helper/analysis/normal_thrill.py --part confirm,curve --candidates a,b,c
  uv run --project helper/analysis helper/analysis/normal_thrill.py --part school --candidates a,b,c [--illness 0,1]

--out (default out/<folder of 2026-12-28-normal-thrill>) must hold exe/pflege_sim.exe, exe/level_sim.exe,
snapshot/ (sources, generated headers under snapshot/generated). level_sim is rebuilt with the current
native/level_sim.cpp against the snapshot into <out>/build/ (g++ from HOST_CC_BIN, load start_env.ps1 first).

Measures per cell (profile x variant x level): death rate (Wilson), death stage and causes, thrill (share of lives
whose HP fell below 50/30/20, HP episodes per life, median lowest HP, HP mean, sick minutes, random illnesses and
medicine per life), effort (care minutes, play rounds, meals per day); school day with forgotten daycare
(method of schultag_echt.py, research 9.39) and the day course of the adult stage.
"""
import gzip
import hashlib
import os
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor

import common as C
import echt as E
import pool as P
from common import S
from grade_common import CAUSES, STAGES, cell, mix_sets

opt = C.parseArgs(sys.argv[1:], {
    'out': {'def': ''}, 'part': {'def': 'checks,step1'}, 'candidates': {'def': ''}, 'workers': {'def': 12, 'num': True},
    'runs': {'def': 500, 'num': True}, 'probe': {'def': 600, 'num': True}, 'seed-from': {'def': 101, 'num': True},
    'illness': {'def': '0,1'}, 'mixed': {'def': ''}, 'force': {'flag': True}})

OUT = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, '2026-12-28-normal-thrill')
SNAP = os.path.join(OUT, 'snapshot')
PFLEGE = os.path.join(OUT, 'exe', 'pflege_sim.exe')
FROZEN_LEVEL_SIM = os.path.join(OUT, 'exe', 'level_sim.exe')
RAW = os.path.join(OUT, 'raw')
MIXED = opt.mixed or os.path.join(C.OUT_DIR, '2026-12-24-profile-grade', 'mixed_profiles.csv')
STEP1_SEEDS = [1, 2, 3, 4, 5, 6]
CONFIRM_SEEDS = list(range(101, 111))
PROFILES = ['aktiv', 'normal', 'nf25', 'faul']
LABEL = {'aktiv': 'aktiv', 'normal': 'normal', 'nf25': 'n→f 25', 'faul': 'faul'}
PORTION = 75
HOURS = list(range(24))

SOURCES = ['tools/sim/' + n for n in ['cli.cpp', 'config.cpp', 'jsfmt.cpp', 'sim.cpp', 'sim_console.cpp', 'value.cpp', 'yaml.cpp']] + [
    'src/core/console/console.cpp', 'src/core/game/game.cpp', 'src/core/game/off_time.cpp', 'src/core/game/snapshot.cpp',
    'src/core/rng/jsmath.cpp']


# ---------------------------------------------------------------------------------------------------------------------
# variants
# ---------------------------------------------------------------------------------------------------------------------

def var(vid, group, sets, portion=PORTION):
    return {'id': vid, 'group': group, 'sets': sets, 'portion': portion}


def abbau(x):
    return 'schwierigkeit.normal.abbau=' + S(x)


def hpv(x):
    return 'schwierigkeit.normal.hp_verlust=' + S(x)


def krank(x):
    return 'schwierigkeit.normal.krankheit=' + S(x)


def kverl(x):
    return 'hp.krankheit_verlust=' + S(x)


def tol(x):
    return 'hygiene.haeufchen_toleranz=' + S(x)


def erh(x):
    return 'hp.erholung=' + S(x)


def mf(x):
    return 'hp.mittel_faktor=' + S(x)


REFERENCE = [var('HEUTE', 'Referenz', [], portion=None), var('B0', 'Referenz', [])]
V1 = [var('a' + S(a) + '_h' + S(h), 'V1', [abbau(a), hpv(h)]) for a in (80, 85, 90, 95, 100) for h in (70, 75, 80, 85)
      if not (a == 80 and h == 70)]
V2 = [var('k' + S(k) + '_a' + S(a), 'V2', [krank(k), abbau(a)]) for a in (80, 85) for k in (150, 200, 250, 300)]
V3 = [var('kv70', 'V3', [kverl(70)]), var('kv80', 'V3', [kverl(80)]), var('tol45', 'V3', [tol(45)]), var('tol30', 'V3', [tol(30)]),
      var('erh1', 'V3', [erh(1)]), var('mf35', 'V3', [mf(35)]), var('mf50', 'V3', [mf(50)])]
# combinations (step V4), grouped by character: A = daily pressure, E = sudden events, G = mixed
COMBOS = [
    var('A_a85_h75_tol45', 'V4-A', [abbau(85), hpv(75), tol(45)]),
    var('A_a85_tol45', 'V4-A', [abbau(85), tol(45)]),
    var('A_a85_mf35', 'V4-A', [abbau(85), mf(35)]),
    var('A_a80_h75_mf35', 'V4-A', [hpv(75), mf(35)]),
    var('A_a85_erh1', 'V4-A', [abbau(85), erh(1)]),
    var('A_h75_tol45', 'V4-A', [hpv(75), tol(45)]),
    var('E_k200_kv70', 'V4-E', [krank(200), kverl(70)]),
    var('E_k250_kv70', 'V4-E', [krank(250), kverl(70)]),
    var('E_k300_kv70', 'V4-E', [krank(300), kverl(70)]),
    var('E_k200_kv80', 'V4-E', [krank(200), kverl(80)]),
    var('E_k250_kv80', 'V4-E', [krank(250), kverl(80)]),
    var('E_k300_kv80', 'V4-E', [krank(300), kverl(80)]),
    var('G_k150_a85', 'V4-G', [krank(150), abbau(85), hpv(75)]),
    var('G_k200_h75', 'V4-G', [krank(200), hpv(75)]),
    var('G_k200_tol45', 'V4-G', [krank(200), tol(45)]),
    var('G_k150_kv70_h75', 'V4-G', [krank(150), kverl(70), hpv(75)]),
    var('G_k200_kv70_a85', 'V4-G', [krank(200), kverl(70), abbau(85)]),
    var('G_k200_mf35', 'V4-G', [krank(200), mf(35)]),
    var('G_k150_kv70_tol45', 'V4-G', [krank(150), kverl(70), tol(45)]),
    # final choice: a sick pet always takes the medicine and it always heals (hp.medizin_hp stays 30)
    var('FINAL_med30', 'final', [krank(300), kverl(70), 'hp.medizin_ablehnen=0', 'hp.medizin_modus=0']),
]
ALL = {v['id']: v for v in REFERENCE + V1 + V2 + V3 + COMBOS}


# ---------------------------------------------------------------------------------------------------------------------
# build and run
# ---------------------------------------------------------------------------------------------------------------------

def build():
    out_dir = os.path.join(OUT, 'build')
    exe = os.path.join(out_dir, 'level_sim_thrill.exe')
    src = [os.path.join(C.HERE, 'native', 'level_sim.cpp')] + [os.path.join(SNAP, s) for s in SOURCES]
    if not opt.force and os.path.exists(exe) and os.path.getmtime(exe) >= max(os.path.getmtime(s) for s in src):
        return exe
    cc_bin = os.environ.get('HOST_CC_BIN')
    if not cc_bin:
        raise RuntimeError('HOST_CC_BIN not set: load the environment first (. .\\start_env.ps1)')
    os.makedirs(out_dir, exist_ok=True)
    env = dict(os.environ)
    env['PATH'] = cc_bin + os.pathsep + env.get('PATH', '')
    cmd = [os.path.join(cc_bin, 'g++.exe'), '-std=gnu++17', '-ffp-contract=off', '-O2', '-static',
           '-I', SNAP, '-I', os.path.join(SNAP, 'generated'), '-o', exe] + src
    r = subprocess.run(cmd, cwd=out_dir, env=env, capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode != 0:
        raise RuntimeError('build failed:\n' + r.stderr[:4000])
    return exe


def sha(path):
    with open(path, 'rb') as fh:
        return hashlib.sha256(fh.read()).hexdigest()[:12]


def run_exe(exe, args):
    r = subprocess.run([exe] + args, capture_output=True, stdin=subprocess.DEVNULL)
    err = r.stderr.decode('utf-8', errors='replace').strip()
    if r.returncode != 0 or err:
        raise RuntimeError(os.path.basename(exe) + ' exit ' + str(r.returncode) + ' ' + ' '.join(args) + ': ' + err[:600])
    return C.jloads(r.stdout.decode('utf-8'))


def cached(exe, exe_hash, args):
    key = hashlib.sha1((exe_hash + '\n' + '\n'.join(args)).encode('utf-8')).hexdigest()[:20]
    path = os.path.join(RAW, key + '.json.gz')
    if not opt.force and os.path.exists(path):
        with gzip.open(path, 'rb') as fh:
            return C.jloads(fh.read().decode('utf-8'))
    j = run_exe(exe, args)
    with gzip.open(path, 'wb', compresslevel=4) as fh:
        fh.write(C.jdumps(j).encode('utf-8'))
    return j


def mixed_sets():
    rows = [line.split(';') for line in C.readFile(MIXED).strip().split('\n')]
    row = next(r for r in rows[1:] if r[0] == 'nf25')
    return mix_sets(dict(zip(rows[0][1:], row[1:])))


def args_for(v, prof, seed, level, runs, play=None, curve=False):
    a = ['--level', str(level), '--runs', str(runs), '--seed', str(seed), '--per-life', '1']
    a += ['--profiles', 'normal' if prof == 'nf25' else prof]
    if v['portion']:
        a += ['--raw-baby-portion', str(v['portion'])]
    sets = list(v['sets'])
    if prof == 'nf25':
        sets += mixed_sets()
    if play is not None:
        sets.append('zeitaufwand.spielen=' + S(play))
    for s in sets:
        a += ['--set', s]
    if curve:
        a += ['--curve', 'normal']
    return a


def run_cells(exe, exe_hash, specs, seeds, what):
    """specs: list of (key, variant, profile, level, play, curve). Returns {key: [per seed profile results]}."""
    t0 = time.time()
    tasks = []
    for key, v, prof, level, play, curve in specs:
        for s in seeds:
            tasks.append((key, prof, args_for(v, prof, s, level, opt.runs, play, curve)))
    with ThreadPoolExecutor(max_workers=int(opt.workers)) as ex:
        res = list(ex.map(lambda t: cached(exe, exe_hash, t[2]), tasks))
    out = {}
    for (key, prof, _), j in zip(tasks, res):
        out.setdefault(key, []).append(j['profiles']['normal' if prof == 'nf25' else prof])
    print(what + ': ' + str(len(specs)) + ' cells x ' + str(len(seeds)) + ' seeds in ' + str(round(time.time() - t0)) + ' s', flush=True)
    return out


def median(a):
    return C.quantile(a, 0.5) if len(a) else None


def metrics(parts, v, prof, level):
    m = cell(parts, level, prof, v['id'])
    lives = {k: [] for k in ['min_hp', 'died', 'ep50', 'ep30', 'ep20']}
    for p in parts:
        for k in lives:
            lives[k] += p['lives'][k]
    n = len(lives['died'])
    alive = [i for i in range(n) if not lives['died'][i]]
    for name, idx in (('all', range(n)), ('surv', alive)):
        cnt = len(idx)
        m['n_' + name] = cnt
        for thr, ep in ((50, 'ep50'), (30, 'ep30'), (20, 'ep20')):
            m['lives_below' + str(thr) + '_' + name] = 100 * sum(1 for i in idx if lives['min_hp'][i] < thr) / cnt if cnt else None
            m['episodes' + str(thr) + '_' + name] = sum(lives[ep][i] for i in idx) / cnt if cnt else None
        m['minhp_median_' + name] = median([lives['min_hp'][i] for i in idx])
    m['medicine_life'] = sum(sum(r[4] for r in p['agg']['actStage']) for p in parts) / m['runs']
    m['group'] = v['group']
    m['sets'] = ' '.join(v['sets'])
    return m


def fmt(x, d=1):
    return '-' if x is None else C.toFixed(x, d)


def table(head, rows):
    return C.mdTable(head, rows) + '\n'


def row_thrill(m):
    stages = '/'.join(S(int(m['stage_n_' + s])) for s in STAGES)
    causes = '/'.join(S(int(m['cause_n_' + c])) for c in CAUSES)
    return [m['variant'], LABEL[m['profile']], int(m['runs']),
            fmt(m['death_pct']) + ' [' + fmt(m['ci_lo']) + '-' + fmt(m['ci_hi']) + ']', fmt(m['seed_min']) + '-' + fmt(m['seed_max']),
            stages, causes,
            fmt(m['lives_below50_all']) + ' / ' + fmt(m['lives_below30_all']) + ' / ' + fmt(m['lives_below20_all']),
            fmt(m['lives_below50_surv']) + ' / ' + fmt(m['lives_below30_surv']) + ' / ' + fmt(m['lives_below20_surv']),
            fmt(m['episodes50_all'], 2) + ' / ' + fmt(m['episodes30_all'], 2) + ' / ' + fmt(m['episodes20_all'], 2),
            fmt(m['episodes50_surv'], 2) + ' / ' + fmt(m['episodes30_surv'], 2) + ' / ' + fmt(m['episodes20_surv'], 2),
            fmt(m['minhp_median_all']) + ' / ' + fmt(m['minhp_median_surv']), fmt(m['hp_mean']), fmt(m['hp_pct_sick']),
            fmt(m['illness_per_life'], 2), fmt(m['medicine_life'], 2), fmt(m['care_min_day']), fmt(m['rounds_day'], 2), fmt(m['feed_day'], 2)]


HEAD = ['Variante', 'Profil', 'Leben', 'Tod % [Wilson 95]', 'Seeds min-max', 'Tote je Stufe B/K/J/E/A', 'Tote je Ursache V/M/L/H/S',
        'Leben mit HP <50/<30/<20 %', 'davon Überlebte <50/<30/<20 %', 'Episoden je Leben 50/30/20', 'Episoden Überlebte 50/30/20',
        'Min-HP Median alle/Überl.', 'HP Mittel', 'krank %', 'Zufallskr./Leben', 'Medizin/Leben', 'Pflege-min/Tag', 'Runden/Tag', 'Mahlz./Tag']


def write_cells(name, cells):
    keys = list(cells[0].keys())
    lines = [';'.join(keys)]
    for m in cells:
        lines.append(';'.join('' if m[k] is None else S(m[k]) for k in keys))
    C.writeFile(os.path.join(OUT, name + '.csv'), '\n'.join(lines) + '\n')


def evaluate(exe, exe_hash, variants, seeds, name, profiles=PROFILES, level=0, play=None, curve=False):
    specs = []
    for v in variants:
        for prof in profiles:
            specs.append(((v['id'], prof), v, prof, level, play, curve and prof == 'normal'))
    parts = run_cells(exe, exe_hash, specs, seeds, name)
    cells = [metrics(parts[key], v, prof, level) for key, v, prof, _, _, _ in specs]
    return cells, parts


# ---------------------------------------------------------------------------------------------------------------------
# checks
# ---------------------------------------------------------------------------------------------------------------------

def check(results, name, ok, total, note=''):
    results.append({'name': name, 'ok': ok, 'total': total, 'note': note})
    print(('PASS ' if ok == total else 'FAIL ') + name + ': ' + str(ok) + '/' + str(total) + ' ' + note, flush=True)


def checks(exe, exe_hash):
    t0 = time.time()
    results = []
    base = ['--level', '0', '--runs', '200']
    # 1. rebuilt level_sim = frozen level_sim
    ok = total = 0
    for level in (0, 1, 2):
        for sets in ([], [abbau(90), hpv(75)], [krank(250), kverl(80), tol(45)]):
            for seed in (1, 2):
                a = ['--level', str(level), '--runs', '200', '--seed', str(seed)]
                for s in sets:
                    a += ['--set', s]
                new, old = run_exe(exe, a), run_exe(FROZEN_LEVEL_SIM, a)
                for p in ('aktiv', 'normal', 'faul'):
                    for k in ('summary', 'agg', 'hp'):
                        total += 1
                        ok += 1 if new['profiles'][p][k] == old['profiles'][p][k] else 0
    check(results, 'neu gebautes level_sim = eingefrorenes level_sim.exe (summary, agg, hp; Stufen N/S/U, 3 Parametersätze)', ok, total)
    # 2. level_sim = frozen pflege_sim
    ok = total = 0
    for level, name in ((0, 'normal'), (1, 'schwer'), (2, 'ultra')):
        for sets in ([], [abbau(90), hpv(75), erh(1), mf(35)], [krank(250), kverl(80), tol(45)]):
            j = C.runSim(PFLEGE, C.simArgs({'runs': 500, 'seed': 3, 'level': name, 'agg': True, 'noTrace': True, 'sets': sets}))['json']
            a = ['--level', str(level), '--runs', '500', '--seed', '3']
            for s in sets:
                a += ['--set', s]
            new = run_exe(exe, a)
            lv = list(j['byLevel'].keys())[0]
            for p in ('aktiv', 'normal', 'faul'):
                for k in ('summary', 'agg'):
                    total += 1
                    ok += 1 if new['profiles'][p][k] == j['byLevel'][lv][p][k] else 0
    check(results, 'level_sim = eingefrorenes pflege_sim.exe (summary, agg; 500 Leben, Seed 3)', ok, total)
    # 3. raw baby portion
    ok = total = 0
    for portion in (50, 70, 80):
        a = base + ['--seed', '1']
        raw = run_exe(exe, a + ['--raw-baby-portion', str(portion)])
        ref = run_exe(exe, a + ([] if portion == 50 else ['--set', 'alter.baby.portion=' + str(portion)]))
        for p in ('aktiv', 'normal', 'faul'):
            total += 1
            ok += 1 if raw['profiles'][p] == ref['profiles'][p] else 0
    meals = run_exe(exe, base + ['--seed', '1', '--raw-baby-portion', str(PORTION)])
    total += 1
    ok += 1 if abs(meals['factors']['babyMealSatt'] - 30) < 1e-9 else 0
    check(results, '--raw-baby-portion 50/70/80 = --set alter.baby.portion; bei 75 sind es 30 Satt je Baby-Mahlzeit', ok, total)
    # 4. mornings = echt.sampleReal
    a = run_exe(exe, ['--level', '0', '--seed', '1', '--mornings', '40'])['mornings']
    b = E.sampleReal(PFLEGE, [], 'normal', 'normal', 40)
    ok = sum(1 for x, y in zip(a, b) if x == y)
    check(results, 'Morgenstände aus level_sim = echt.sampleReal aus pflege_sim-Traces (Seeds 1-40)', ok, max(len(a), len(b)))
    # 5. per-life values = own computation from pflege_sim traces (life 0 of each seed)
    ok = total = 0
    for seed in range(1, 31):
        j = C.runSim(PFLEGE, C.simArgs({'runs': 10, 'seed': seed, 'level': 'normal', 'profile': 'normal', 'sets': []}))['json']
        t = j['byLevel'][list(j['byLevel'].keys())[0]]['normal']['traces']['first']
        hp = t['hp'][t['ends'][0]:t['len']]
        counts = []
        for thr in (50, 30, 20):
            inside, c = False, 0
            for x in hp:
                if not inside and x < thr:
                    inside, c = True, c + 1
                elif inside and x >= 60:
                    inside = False
            counts.append(c)
        lv = run_exe(exe, ['--level', '0', '--runs', '10', '--seed', str(seed), '--profiles', 'normal', '--per-life', '1'])['profiles']['normal']['lives']
        total += 1
        ok += 1 if (abs(lv['min_hp'][0] - min(hp)) < 0.006 and [lv['ep50'][0], lv['ep30'][0], lv['ep20'][0]] == counts) else 0
    check(results, 'Min-HP und Episoden je Leben = eigene Rechnung aus pflege_sim-Traces (Leben 0, Seeds 1-30)', ok, total)
    # 6. curve: number of samples = adult minutes of the aggregate
    j = run_exe(exe, ['--level', '0', '--runs', '200', '--seed', '1', '--profiles', 'normal', '--curve', 'normal'])['profiles']['normal']
    adult = j['agg']['aliveStage'][4]
    ok = total = 0
    for k in ('hp', 'satt', 'spass', 'hyg'):
        total += 1
        n = sum(sum(h[1::2]) for h in j['curve'][k])
        ok += 1 if abs(n - adult) <= 200 else 0
    check(results, 'Tagesverlauf: Stichprobenzahl = Erwachsenen-Minuten des Aggregats (±1 Minute je Leben)', ok, total)
    C.writeFile(os.path.join(OUT, 'checks.json'), C.jdumps(results))
    print('checks in ' + str(round(time.time() - t0)) + ' s')


# ---------------------------------------------------------------------------------------------------------------------
# step 1 and combinations
# ---------------------------------------------------------------------------------------------------------------------

def compact(cells):
    """One row per variant: profile normal in detail, death rate of the other profiles."""
    by = {(m['variant'], m['profile']): m for m in cells}
    ids = []
    for m in cells:
        if m['variant'] not in ids:
            ids.append(m['variant'])
    rows = []
    for vid in ids:
        r = row_thrill(by[(vid, 'normal')])
        rows.append([vid] + [fmt(by[(vid, p)]['death_pct']) for p in ('aktiv', 'nf25', 'faul')] + r[3:])
    return table(['Variante', 'Tod % aktiv', 'Tod % n→f25', 'Tod % faul'] + ['normal: ' + h for h in HEAD[3:]], rows)


def step1(exe, exe_hash):
    cells, _ = evaluate(exe, exe_hash, REFERENCE + V1 + V2 + V3, STEP1_SEEDS, 'step1')
    write_cells('step1_cells', cells)
    md = '# Schritt 1 (Seeds 1-6 x ' + S(opt.runs) + ', Stufe Normal)\n\n' + compact(cells)
    md += '\n## Alle Profile\n\n' + table(HEAD, [row_thrill(m) for m in cells])
    # V3 and the baseline on Schwer and Ultra
    hard = []
    for level, name in ((1, 'Schwer'), (2, 'Ultra')):
        c, _ = evaluate(exe, exe_hash, REFERENCE + V3, STEP1_SEEDS, 'step1 ' + name, level=level)
        write_cells('step1_v3_' + name.lower(), c)
        hard.append((name, c))
    by = {name: {(m['variant'], m['profile']): m for m in c} for name, c in hard}
    n0 = {(m['variant'], m['profile']): m for m in cells}
    rows = []
    for v in REFERENCE + V3:
        for p in PROFILES:
            k = (v['id'], p)
            rows.append([v['id'], LABEL[p]] + [fmt(x[k]['death_pct']) + ' [' + fmt(x[k]['ci_lo']) + '-' + fmt(x[k]['ci_hi']) + ']'
                                               for x in (n0, by['Schwer'], by['Ultra'])])
    md += '\n## V3: Tod % auf allen Stufen\n\n' + table(['Variante', 'Profil', 'Normal', 'Schwer', 'Ultra'], rows)
    C.writeFile(os.path.join(OUT, 'step1.md'), md)


def combos(exe, exe_hash):
    cells, _ = evaluate(exe, exe_hash, COMBOS, STEP1_SEEDS, 'combos')
    write_cells('combo_cells', cells)
    C.writeFile(os.path.join(OUT, 'combos.md'), '# Kombinationen (Seeds 1-6 x ' + S(opt.runs) + ')\n\n' + compact(cells) +
                '\n## Alle Profile\n\n' + table(HEAD, [row_thrill(m) for m in cells]))


# ---------------------------------------------------------------------------------------------------------------------
# confirmation, day course
# ---------------------------------------------------------------------------------------------------------------------

def chosen():
    ids = [x for x in opt.candidates.split(',') if x]
    missing = [x for x in ids if x not in ALL]
    if missing:
        raise RuntimeError('unknown candidates: ' + ', '.join(missing))
    return REFERENCE + [ALL[x] for x in ids]


def hist_quantile(flat, q):
    """flat = bin,count,bin,count... with bins of 0.1; linear interpolation like C.quantile."""
    bins, counts = flat[0::2], flat[1::2]
    n = sum(counts)
    if not n:
        return None
    pos = (n - 1) * q
    lo, hi = int(pos), int(pos) + (1 if pos > int(pos) else 0)

    def value(i):
        acc = 0
        for b, c in zip(bins, counts):
            acc += c
            if i < acc:
                return b / 10
        return bins[-1] / 10

    a, b = value(lo), value(hi)
    return a + (b - a) * (pos - int(pos))


def merge(flats):
    d = {}
    for f in flats:
        for b, c in zip(f[0::2], f[1::2]):
            d[b] = d.get(b, 0) + c
    out = []
    for b in sorted(d):
        out += [b, d[b]]
    return out


def confirm(exe, exe_hash):
    variants = chosen()
    cells, parts = evaluate(exe, exe_hash, variants, CONFIRM_SEEDS, 'confirm', curve=True)
    write_cells('confirm_cells', cells)
    fast, _ = evaluate(exe, exe_hash, variants, CONFIRM_SEEDS, 'confirm spielen=1.5', play=1.5)
    write_cells('confirm_cells_spielen15', fast)
    md = '# Schritt 2 (Seeds 101-110 x ' + S(opt.runs) + ', Stufe Normal)\n\n' + table(HEAD, [row_thrill(m) for m in cells])
    f15 = {(m['variant'], m['profile']): m for m in fast}
    rows = []
    for m in cells:
        x = f15[(m['variant'], m['profile'])]
        rows.append([m['variant'], LABEL[m['profile']]] +
                    [fmt(m[k], d) + ' → ' + fmt(x[k], d) for k, d in (('care_min_day', 1), ('rounds_day', 2), ('feed_day', 2),
                                                                      ('death_pct', 1), ('hp_mean', 1), ('hp_pct_sick', 1))])
    md += '\n## Aufwand: zeitaufwand.spielen 5 → 1,5\n\n' + table(
        ['Variante', 'Profil', 'Pflege-min/Tag', 'Runden/Tag', 'Mahlz./Tag', 'Tod %', 'HP Mittel', 'krank %'], rows)
    C.writeFile(os.path.join(OUT, 'confirm.md'), md)
    # day course, profile normal, adult stage
    lines = ['variant;hour;samples;hp_median;hp_q10;satt_median;satt_q10;spass_median;spass_q10;hyg_median;hyg_q10']
    curves = {}
    for v in variants:
        ps = parts[(v['id'], 'normal')]
        for h in HOURS:
            row = []
            n = 0
            for k in ('hp', 'satt', 'spass', 'hyg'):
                f = merge([p['curve'][k][h] for p in ps])
                n = sum(f[1::2])
                row += [hist_quantile(f, 0.5), hist_quantile(f, 0.1)]
            curves[(v['id'], h)] = row
            lines.append(';'.join([v['id'], str(h), str(n)] + [fmt(x, 2) for x in row]))
    C.writeFile(os.path.join(OUT, 'curve_adult.csv'), '\n'.join(lines) + '\n')
    md = '# Tagesverlauf Profil normal, Stufe Erwachsen (Median / 10-%-Quantil je Uhrstunde)\n\n'
    for i, name in enumerate(['HP', 'Satt', 'Spaß', 'Hygiene']):
        rows = [[str(h)] + [fmt(curves[(v['id'], h)][2 * i]) + ' / ' + fmt(curves[(v['id'], h)][2 * i + 1]) for v in variants] for h in HOURS]
        md += '## ' + name + '\n\n' + table(['Uhr'] + [v['id'] for v in variants], rows) + '\n'
    C.writeFile(os.path.join(OUT, 'curve_adult.md'), md)


# ---------------------------------------------------------------------------------------------------------------------
# school day with forgotten daycare
# ---------------------------------------------------------------------------------------------------------------------

BaseWorker = E.Worker


class IllnessWorker(BaseWorker):
    """Like echt.Worker, but the random illness is switched on again for the school day itself."""

    def attempt(self, row, seed, plan):
        self.con.must('set hp.krankheit_chance 0')
        res = BaseWorker.attempt(self, row, seed, plan)
        self.con.must('set hp.krankheit_chance 6')
        return res


def school(exe, exe_hash):
    variants = chosen()
    summary = []
    for illness in [int(x) for x in opt.illness.split(',')]:
        E.Worker = IllnessWorker if illness else BaseWorker
        for v in variants:
            path = os.path.join(OUT, 'school_' + v['id'] + '_ill' + str(illness) + '.json')
            if not opt.force and os.path.exists(path):
                data = C.jloads(C.readFile(path))
            else:
                t0 = time.time()
                a = ['--level', '0', '--seed', str(opt['seed-from']), '--mornings', str(opt.probe)]
                if v['portion']:
                    a += ['--raw-baby-portion', str(v['portion'])]
                for s in v['sets']:
                    a += ['--set', s]
                rows = run_exe(exe, a)['mornings']
                res = E.runAll(PFLEGE, v['sets'], rows, {'workers': int(opt.workers), 'level': 'normal', 'budget': 150})
                data = {'items': [{'row': r, 'res': x} for r, x in zip(rows, res)], 'seconds': round(time.time() - t0)}
                C.writeFile(path, C.jdumps(data))
            print('school ' + v['id'] + ' illness=' + str(illness) + ': ' + str(len(data['items'])) + ' mornings, ' + str(data['seconds']) + ' s', flush=True)
            for stage in range(1, 6):
                items = [x for x in data['items'] if x['row']['stage'] == stage]
                nk = [x for x in items if not x['row']['krank'] and not x['res'].get('failed')]
                kr = [x for x in items if x['row']['krank'] and not x['res'].get('failed')]
                alive = sum(1 for x in nk if x['res']['death'] is None)
                lo, hi = P.wilson(len(nk) - alive, len(nk)) if nk else (None, None)
                levels = [sum(1 for x in nk if x['res']['level'] == k) for k in range(4)]
                summary.append({'variant': v['id'], 'illness': illness, 'stage': STAGES[stage - 1], 'n': len(nk), 'alive': alive,
                                'survival': 100 * alive / len(nk) if nk else None, 'lo': 100 - hi if nk else None, 'hi': 100 - lo if nk else None,
                                'hp_min_median': median([x['res']['hpMin'] for x in nk]), 'hp_min_q5': C.quantile([x['res']['hpMin'] for x in nk], 0.05) if nk else None,
                                'sick_mornings': len(kr), 'sick_alive': sum(1 for x in kr if x['res']['death'] is None),
                                'failed': sum(1 for x in items if x['res'].get('failed')), 'match': '/'.join(str(x) for x in levels)})
    E.Worker = BaseWorker
    write_cells('school_illness' + opt.illness.replace(',', ''), summary)
    md = '# Schultag mit vergessener Abgabe (Morgenstände: Seeds ' + S(opt['seed-from']) + '..' + S(opt['seed-from'] + opt.probe - 1) + ')\n\n'
    for illness in [int(x) for x in opt.illness.split(',')]:
        rows = []
        for v in variants:
            x = [s for s in summary if s['variant'] == v['id'] and s['illness'] == illness]
            rows.append([v['id']] + [fmt(s['survival']) + ' [' + fmt(s['lo']) + '-' + fmt(s['hi']) + '] (n=' + S(s['n']) + ')' for s in x] +
                        [fmt(min(s['survival'] for s in x)), ' / '.join(S(s['sick_alive']) + ' von ' + S(s['sick_mornings']) for s in x)])
        md += ('## Zufallskrankheit am Schultag ' + ('an' if illness else 'aus (Methode 9.39)') + ': Überleben % nicht kranker Morgen\n\n' +
               table(['Variante'] + STAGES + ['Minimum', 'kranke Morgen: überlebt je Stufe'], rows) + '\n')
    rows = [[s['variant'], s['illness'], s['stage'], s['n'], s['alive'], fmt(s['survival']), fmt(s['hp_min_q5']), fmt(s['hp_min_median']),
             s['sick_mornings'], s['failed'], s['match']] for s in summary]
    md += '## Details\n\n' + table(['Variante', 'Krankheit an', 'Stufe', 'n', 'überlebt', '%', 'HP-Min 5 %', 'HP-Min Median', 'kranke Morgen',
                                    'nicht nachbaubar', 'Match 0/1/2/3'], rows)
    C.writeFile(os.path.join(OUT, 'school_illness' + opt.illness.replace(',', '') + '.md'), md)


def main():
    t0 = time.time()
    os.makedirs(RAW, exist_ok=True)
    exe = build()
    exe_hash = sha(exe)
    print('level_sim_thrill ' + exe_hash + ', pflege_sim ' + sha(PFLEGE) + ', frozen level_sim ' + sha(FROZEN_LEVEL_SIM))
    parts = opt.part.split(',')
    for name, fn in (('checks', checks), ('step1', step1), ('combos', combos), ('confirm', confirm), ('school', school)):
        if name in parts:
            fn(exe, exe_hash)
    print('total ' + str(round(time.time() - t0)) + ' s')


if __name__ == '__main__':
    main()
