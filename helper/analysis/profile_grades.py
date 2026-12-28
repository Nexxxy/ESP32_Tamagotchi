"""Kid profiles (aktiv, normal, faul) against the four difficulty grades (Leicht, Normal, Schwer, Ultra).

  uv run --project helper/analysis helper/analysis/profile_grades.py [--seeds 1,2,3,4,5,6] [--runs 500] [--out <dir>]
       [--parts checks,1,2,3,4] [--workers 24] [--force]

  checks  sim-config.yml against the defaults; native level_sim against pflege_sim; protocol route through level_proxy.py
          (a) without replacement on Normal (testkind --compare), (b) with replacement on Leicht (testkind hash = level_sim hash)
  1       Normal/Schwer/Ultra x profiles (pflege_sim --agg)
  2       Leicht (level_sim, betreuung=0) and Normal with betreuung=0
  3       sensitivity against the mini game assumptions (time per round, skill)
  4       kids between aktiv/normal/faul (mixed profiles, set on profile "normal")

Needs the built exes (.\\bz.ps1 build //tools/sim:pflege_sim //tools/sim:testkind) and the loaded environment
(. .\\start_env.ps1, for HOST_CC_BIN). The exes are copied into <out>/exe so that all runs use one state.
Output (<out>): bericht.md, cells.csv, cells.json, mixed_profiles.csv, checks.json, raw/*.json.gz (cache), exe/.
"""
import math
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import balancing as B
import common as C
import level_sim as L
from common import S, jdumps, nowMs
from grade_common import CAUSES, STAGES, cell, mix_profile, mix_sets, total

opt = C.parseArgs(sys.argv[1:], {
    'seeds': {'def': '1,2,3,4,5,6'}, 'runs': {'def': 500, 'num': True}, 'out': {'def': ''}, 'parts': {'def': 'checks,1,2,3,4'},
    'workers': {'def': max(1, (os.cpu_count() or 4) - 8), 'num': True}, 'force': {'flag': True}
})

T0 = nowMs()
SEEDS = [C.jsNumber(x) for x in opt.seeds.split(',')]
RUNS = opt.runs
PARTS = opt.parts.split(',')
OUT = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, C.today() + '-profile-grade')
RAW = os.path.join(OUT, 'raw')
EXE_DIR = os.path.join(OUT, 'exe')
C.mkdirp(RAW)
C.mkdirp(EXE_DIR)

PROFILES = B.PROFILES
LEVELS = B.LEVELS                      # normal, schwer, ultra (level index 0..2)
EASY = 4
LEVEL_LABEL = {'leicht': 'Leicht', 'normal': 'Normal', 'schwer': 'Schwer', 'ultra': 'Ultra'}
NO_DAYCARE = ['profile.' + p + '.verhalten.betreuung=0' for p in PROFILES]


def progress(msg):
    print('[' + C.toFixed((nowMs() - T0) / 1000, 1) + ' s] ' + msg, flush=True)


def copy_exe(name):
    """Freeze the current build in <out>/exe (kept if it already exists, so a re-run uses the same state)."""
    dst = os.path.join(EXE_DIR, name)
    if not os.path.exists(dst) or opt.force:
        src = os.path.join(os.path.dirname(C.findExe(None)), name)
        shutil.copyfile(src, dst)
    return dst


PFLEGE = copy_exe('pflege_sim.exe')
TESTKIND = copy_exe('testkind.exe')
PFLEGE_HASH = B.exeHash(PFLEGE)
LEVELSIM = L.build(EXE_DIR, force=opt.force)
LEVELSIM_HASH = B.exeHash(LEVELSIM)
progress('exes ready: pflege_sim ' + PFLEGE_HASH + ', testkind ' + B.exeHash(TESTKIND) + ', level_sim ' + LEVELSIM_HASH)

POOL = ThreadPoolExecutor(max_workers=int(opt.workers))


# ---------------------------------------------------------------------------------------------------------------------
# runs
# ---------------------------------------------------------------------------------------------------------------------

def run_std(vid, sets, seed, profile=None, runs=None):
    """pflege_sim --agg, all three levels, cached."""
    return B.runVariant({'exe': PFLEGE, 'hash': PFLEGE_HASH, 'id': vid + '_s' + S(seed), 'sets': sets, 'level': 'alle', 'profile': profile,
                         'runs': runs or RUNS, 'seed': seed, 'rawDir': RAW, 'force': opt.force})['json']


def run_native(vid, level, sets, seed, runs=None):
    """level_sim (any level), cached."""
    args = L.args_for(level, runs or RUNS, seed, sets)
    path = os.path.join(RAW, vid + '_L' + S(level) + '_s' + S(seed) + '.json.gz')
    if not opt.force and os.path.exists(path):
        c = C.gunzipJson(path)
        if c['args'] == args and c['exeHash'] == LEVELSIM_HASH:
            return c['json']
    j = L.run(LEVELSIM, level, runs or RUNS, seed, sets)
    C.gzipJson(path, {'args': args, 'exeHash': LEVELSIM_HASH, 'json': j})
    return j


def std_runs(vid, sets, profile=None):
    return list(POOL.map(lambda s: run_std(vid, sets, s, profile), SEEDS))


def native_runs(vid, level, sets):
    return list(POOL.map(lambda s: run_native(vid, level, sets, s), SEEDS))


def parts_std(jsons, lvl, prof):
    return [j['byLevel'][S(lvl)][prof] for j in jsons]


def parts_native(jsons, prof):
    return [j['profiles'][prof] for j in jsons]


CELLS = {}   # (variant, level, profile) -> metrics


def add_cell(variant, level, prof, parts):
    CELLS[(variant, level, prof)] = cell(parts, level, prof, variant)
    return CELLS[(variant, level, prof)]


# ---------------------------------------------------------------------------------------------------------------------
# checks
# ---------------------------------------------------------------------------------------------------------------------

def flat(o, prefix=''):
    if isinstance(o, dict):
        r = {}
        for k, v in o.items():
            r.update(flat(v, prefix + k + '.'))
        return r
    return {prefix[:-1]: o}


def run_pflege_raw(args):
    r = subprocess.run([PFLEGE] + args + ['--json', '-', '--quiet'], capture_output=True, stdin=subprocess.DEVNULL)
    if r.returncode != 0:
        raise RuntimeError('pflege_sim exit ' + S(r.returncode) + ': ' + r.stderr.decode('utf-8', 'replace')[:400])
    return C.jloads(r.stdout.decode('utf-8')), r.stderr.decode('utf-8', 'replace').strip()


def check_config():
    base = ['--runs', '100', '--seed', '1', '--level', 'alle', '--agg', '--no-trace']
    yml = os.path.join(C.ROOT, 'tools', 'html-helper', 'sim-config.yml')
    a, ea = run_pflege_raw(base)
    b, eb = run_pflege_raw(['--config', yml] + base)
    fa, fb = flat(a['config']), flat(b['config'])
    diffs = [[k, fa.get(k), fb.get(k)] for k in sorted(set(fa) | set(fb)) if fa.get(k) != fb.get(k)]
    cells = []
    for lvl in ('0', '1', '2'):
        for p in PROFILES:
            x, y = a['byLevel'][lvl][p], b['byLevel'][lvl][p]
            cells.append(jdumps(x['summary']) == jdumps(y['summary']) and jdumps(x['agg']) == jdumps(y['agg']))
    return {'config_values': len(fa), 'config_diffs': diffs, 'cells_equal': sum(1 for c in cells if c), 'cells': len(cells),
            'stderr_default': ea, 'stderr_yml': eb}, a['config']


def proxy_cmd():
    path = os.path.join(EXE_DIR, 'level_proxy.cmd')
    script = os.path.join(C.HERE, 'level_proxy.py')
    C.writeFile(path, '@echo off\r\n"' + sys.executable + '" "' + script + '" %*\r\n')
    return path


def run_testkind(name, level, args):
    """testkind over the stand-in; level '' = pass through. Returns exit code, output and the counters of the proxy."""
    stats = os.path.join(RAW, 'proxy_' + name + '.json')
    env = dict(os.environ)
    env['LEVEL_PROXY_TARGET'] = PFLEGE
    env['LEVEL_PROXY_LEVEL'] = level
    env['LEVEL_PROXY_STATS'] = stats
    t = nowMs()
    r = subprocess.run([TESTKIND, '--target', proxy_cmd_path] + args, capture_output=True, stdin=subprocess.DEVNULL, env=env)
    out = r.stdout.decode('utf-8', 'replace')
    C.writeFile(os.path.join(RAW, 'testkind_' + name + '.txt'), out)
    hashes = dict(re.findall(r'^(aktiv|normal|faul): \d+ Leben .*?Hash ([0-9a-f]{8})', out, flags=re.M))
    return {'exit': r.returncode, 'stderr': r.stderr.decode('utf-8', 'replace').strip(), 'out': out, 'hashes': hashes,
            'proxy': C.jloads(C.readFile(stats)) if os.path.exists(stats) else None, 's': (nowMs() - t) / 1000}


def check_native():
    """level_sim against pflege_sim for the three normal levels: summary and aggregate of every seed and profile."""
    res = {'cells': 0, 'equal': 0}
    for lvl, name in enumerate(LEVELS):
        std = std_runs('base', [])
        nat = native_runs('base', lvl, [])
        for p in PROFILES:
            for a, b in zip(parts_std(std, lvl, p), parts_native(nat, p)):
                res['cells'] += 1
                if jdumps(a['summary']) == jdumps(b['summary']) and jdumps(a['agg']) == jdumps(b['agg']):
                    res['equal'] += 1
    return res


def check_protocol_passthrough():
    """(a) stand-in without replacement on Normal."""
    out = []
    for tag, sets in (('default', []), ('betreuung0', NO_DAYCARE)):
        args = ['--runs', S(RUNS), '--seed', S(SEEDS[0]), '--level', '0', '--compare', '--quiet']
        for s in sets:
            args += ['--set', s]
        r = run_testkind('pass_' + tag, '', args)
        nat = run_native('base' if not sets else 'nodaycare', 0, sets, SEEDS[0])
        direct = {p: nat['profiles'][p]['hash'] for p in PROFILES}
        out.append({'tag': tag, 'exit': r['exit'], 'stderr': r['stderr'], 'hashes': r['hashes'], 'level_sim_hashes': direct,
                    'hashes_equal': r['hashes'] == direct, 'compare_line': r['out'].strip().split('\n')[-1],
                    'compare_equal_lines': len(re.findall(r'Kennzahlen gleich, Aggregat gleich', r['out'])),
                    'proxy': r['proxy'], 's': r['s']})
    return out


def check_protocol_easy():
    """(b) stand-in with replacement: testkind over the protocol on Leicht, every seed and profile, against level_sim."""
    def one(job):
        seed, p = job
        args = ['--runs', S(RUNS), '--seed', S(seed), '--level', '0', '--profile', p, '--set', 'profile.' + p + '.verhalten.betreuung=0']
        r = run_testkind('easy_' + p + '_s' + S(seed), 'leicht', args)
        nat = run_native('easy', EASY, NO_DAYCARE, seed)
        lives = re.findall(r'Leben\s+\d+\s+seed\s+\d+\s+(Engel|Tod \(\w+\))', r['out'])
        return {'seed': seed, 'profile': p, 'exit': r['exit'], 'stderr': r['stderr'], 'hash_protocol': r['hashes'].get(p),
                'hash_level_sim': nat['profiles'][p]['hash'], 'lives': len(lives), 'deaths': sum(1 for x in lives if x != 'Engel'),
                'proxy': r['proxy'], 's': r['s']}
    return list(POOL.map(one, [(s, p) for s in SEEDS for p in PROFILES]))


# ---------------------------------------------------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------------------------------------------------

proxy_cmd_path = proxy_cmd()
CHECKS = {}
CFG_CHECK, CFG = check_config()   # CFG = default configuration of the exe (profiles for part 4)
CHECKS['config'] = CFG_CHECK
progress('config check: ' + S(len(CFG_CHECK['config_diffs'])) + ' differing values, cells equal ' + S(CFG_CHECK['cells_equal']) + '/' + S(CFG_CHECK['cells']))

# part 1 (always computed: reference for parts 3 and 4; from the cache it costs nothing)
BASE = std_runs('base', [])
BASE_NAT = [native_runs('base', lvl, []) for lvl in range(3)]
for lvl, ln in enumerate(LEVELS):
    for p in PROFILES:
        add_cell('base', ln, p, parts_std(BASE, lvl, p))
        hpc = cell(parts_native(BASE_NAT[lvl], p), ln, p, 'base')
        for k, v in hpc.items():
            if k.startswith('hp_'):
                CELLS[('base', ln, p)][k] = v
progress('part 1 done')

if '2' in PARTS or 'checks' in PARTS:
    easy = native_runs('easy', EASY, NO_DAYCARE)
    nod = std_runs('nodaycare', NO_DAYCARE)
    nod_nat = native_runs('nodaycare', 0, NO_DAYCARE)
    for p in PROFILES:
        add_cell('easy', 'leicht', p, parts_native(easy, p))
        for lvl, ln in enumerate(LEVELS):
            add_cell('nodaycare', ln, p, parts_std(nod, lvl, p))
        hpc = cell(parts_native(nod_nat, p), 'normal', p, 'nodaycare')
        for k, v in hpc.items():
            if k.startswith('hp_'):
                CELLS[('nodaycare', 'normal', p)][k] = v
    progress('part 2 done')

if 'checks' in PARTS:
    CHECKS['native'] = check_native()
    progress('level_sim vs pflege_sim: ' + S(CHECKS['native']['equal']) + '/' + S(CHECKS['native']['cells']) + ' equal')
    CHECKS['pass'] = check_protocol_passthrough()
    progress('protocol pass-through: ' + ', '.join(x['tag'] + ' exit ' + S(x['exit']) + ' equal ' + S(x['hashes_equal']) for x in CHECKS['pass']))
    CHECKS['easy'] = check_protocol_easy()
    ok = sum(1 for x in CHECKS['easy'] if x['exit'] == 0 and x['hash_protocol'] == x['hash_level_sim'])
    progress('protocol on Leicht: ' + S(ok) + '/' + S(len(CHECKS['easy'])) + ' equal to level_sim')

SENS = [
    ('a', 'zeitaufwand.spielen=1', ['zeitaufwand.spielen=1']),
    ('b', 'zeitaufwand.spielen=1.5', ['zeitaufwand.spielen=1.5']),
    ('c', 'geschick alle 30', ['profile.' + p + '.reaktion.geschick=30' for p in PROFILES]),
    ('d', 'geschick alle 15', ['profile.' + p + '.reaktion.geschick=15' for p in PROFILES]),
    ('e', 'a + c', ['zeitaufwand.spielen=1'] + ['profile.' + p + '.reaktion.geschick=30' for p in PROFILES]),
]
if '3' in PARTS:
    for key, label, sets in SENS:
        js = std_runs('sens_' + key, sets)
        for lvl, ln in enumerate(LEVELS):
            for p in PROFILES:
                add_cell('sens_' + key, ln, p, parts_std(js, lvl, p))
        progress('part 3 ' + key + ' done')

# part 4: mixed profiles, set on the profile "normal"
MIXES = [('nf00', 'normal', 'faul', 0.0, 'normal (Kontrolle 0 %)'), ('nf25', 'normal', 'faul', 0.25, 'normal -> faul 25 %'),
         ('nf50', 'normal', 'faul', 0.5, 'normal -> faul 50 %'), ('nf75', 'normal', 'faul', 0.75, 'normal -> faul 75 %'),
         ('nf100', 'normal', 'faul', 1.0, 'faul (Kontrolle 100 %)'), ('an00', 'aktiv', 'normal', 0.0, 'aktiv (Kontrolle 0 %)'),
         ('an50', 'aktiv', 'normal', 0.5, 'aktiv -> normal 50 %')]
MIXVALUES = {m[0]: mix_profile(CFG, m[1], m[2], m[3]) for m in MIXES}
CONTROL = {'nf00': 'normal', 'nf100': 'faul', 'an00': 'aktiv'}
if '4' in PARTS:
    ctl = {'std': [], 'easy': []}
    for key, a, b, t, label in MIXES:
        sets = mix_sets(MIXVALUES[key])
        js = std_runs('mix_' + key, sets, 'normal')
        ez = native_runs('mixeasy_' + key, EASY, sets + ['profile.normal.verhalten.betreuung=0'])
        for lvl, ln in enumerate(LEVELS):
            add_cell('mix_' + key, ln, 'normal', parts_std(js, lvl, 'normal'))
        add_cell('mix_' + key, 'leicht', 'normal', parts_native(ez, 'normal'))
        if key in CONTROL:
            ref = CONTROL[key]
            for lvl, ln in enumerate(LEVELS):
                eq = [jdumps(x['agg']) == jdumps(y['agg']) for x, y in zip(parts_std(js, lvl, 'normal'), parts_std(BASE, lvl, ref))]
                ctl['std'].append([key, ln, sum(1 for e in eq if e), len(eq)])
            if ('easy', 'leicht', ref) in CELLS:
                easy = native_runs('easy', EASY, NO_DAYCARE)
                eq = [jdumps(x['agg']) == jdumps(y['agg']) for x, y in zip(parts_native(ez, 'normal'), parts_native(easy, ref))]
                ctl['easy'].append([key, 'leicht', sum(1 for e in eq if e), len(eq)])
        progress('part 4 ' + key + ' done')
    CHECKS['mix_controls'] = ctl


# ---------------------------------------------------------------------------------------------------------------------
# report
# ---------------------------------------------------------------------------------------------------------------------

def f(x, d=1):
    return '–' if x is None or (isinstance(x, float) and not math.isfinite(x)) else C.toFixed(x, d)


def ci(m):
    return f(m['ci_lo']) + '–' + f(m['ci_hi'])


def table(head, rows):
    return C.mdTable(head, rows) + '\n'


def main_tables(keys, title):
    """keys: list of (label level, label profile, cell key)."""
    md = '### ' + title + ': Tod, Lebensdauer, Aufwand\n\n'
    md += table(['Stufe', 'Profil', 'Leben', 'Tode', 'Tod %', '95-%-Intervall', 'Seed-Spanne %', 'Engel %', 'Leben Mittel d', 'Leben Median d',
                 'Todesalter Median d', 'Pflege-min/Tag', 'Blicke/Tag', 'Spielrunden/Tag'],
                [[a, b, m['runs'], m['deaths'], f(m['death_pct']), ci(m), f(m['seed_min']) + '–' + f(m['seed_max']), f(m['angel_pct']),
                  f(m['life_mean_d'], 2), f(m['life_median_d'], 2), f(m['death_age_median_d'], 2), f(m['care_min_day']), f(m['looks_day']),
                  f(m['rounds_day'], 2)] for a, b, m in ((a, b, CELLS[k]) for a, b, k in keys)])
    md += '### ' + title + ': Todesursachen (% der Tode)\n\n'
    md += table(['Stufe', 'Profil', 'Tode'] + CAUSES, [[a, b, CELLS[k]['deaths']] + [f(CELLS[k]['cause_pct_' + c]) for c in CAUSES] for a, b, k in keys])
    md += '### ' + title + ': Todesstufe (% der Tode)\n\n'
    md += table(['Stufe', 'Profil', 'Tode'] + STAGES, [[a, b, CELLS[k]['deaths']] + [f(CELLS[k]['stage_pct_' + s]) for s in STAGES] for a, b, k in keys])
    md += '### ' + title + ': Anteil der Lebenszeit (nach dem Ei) mit Mangel / davon starker Mangel, in %\n\n'
    md += table(['Stufe', 'Profil'] + [c + ' (alle / stark)' for c in CAUSES],
                [[a, b] + [f(CELLS[k]['def_pct_' + c]) + ' / ' + f(CELLS[k]['strong_pct_' + c]) for c in CAUSES] for a, b, k in keys])
    return md


def hp_table(keys, title):
    md = '### ' + title + ': HP und Krankheit (Anteil der Lebenszeit nach dem Ei)\n\n'
    md += table(['Stufe', 'Profil', 'HP Mittel', 'HP < 50 %', 'HP < 20 %', 'HP <= 10 %', 'krank %', 'Zufallskrankheiten/Leben'],
                [[a, b, f(CELLS[k]['hp_mean']), f(CELLS[k]['hp_pct_below50']), f(CELLS[k]['hp_pct_below20'], 2), f(CELLS[k]['hp_pct_atMost10'], 2),
                  f(CELLS[k]['hp_pct_sick']), f(CELLS[k]['illness_per_life'], 2)] for a, b, k in keys])
    return md


def act_table(keys, title):
    md = '### ' + title + ': Aktionen je Tag und Betriebsart-Anteile\n\n'
    md += table(['Stufe', 'Profil', 'Füttern', 'Spielen', 'Kuchen', 'Baden', 'Sauber', 'Medizin', 'Licht', 'Abgabe', 'Nur Blick',
                 'wach %', 'Nachtschlaf %', 'Nickerchen %', 'Betreuung %'],
                [[a, b] + [f(CELLS[k][x], 2) for x in ('feed_day', 'rounds_day', 'cake_day', 'bath_day', 'clean_day', 'medicine_day', 'light_day',
                                                       'daycare_in_day', 'look_only_day')] +
                 [f(CELLS[k]['mode_pct_' + x]) for x in ('awake', 'night_sleep', 'nap', 'daycare')] for a, b, k in keys])
    return md


def keys_for(variant, levels, profiles=PROFILES):
    return [(LEVEL_LABEL[ln], p, (variant, ln, p)) for ln in levels for p in profiles]


if set(['checks', '1', '2', '3', '4']) <= set(PARTS):
    md = '# Kinder-Profile gegen die vier Schwierigkeitsgrade (Simulator)\n\n'
    md += '## Methode\n\n'
    md += ('- Seeds ' + ','.join(S(s) for s in SEEDS) + ' x ' + S(RUNS) + ' Leben = ' + S(len(SEEDS) * RUNS) + ' Leben je Zelle, gepoolt. Leben r eines Seeds '
           'benutzt seedFor(seed, r), in allen Varianten dieselben Startwerte.\n'
           '- Standardwerte des Schemas (kein --config). pflege_sim sha256 ' + PFLEGE_HASH + ', testkind ' + B.exeHash(TESTKIND) + ', level_sim ' + LEVELSIM_HASH + '.\n'
           '- Normal/Schwer/Ultra: `pflege_sim.exe --runs ' + S(RUNS) + ' --seed <s> --level alle --agg --no-trace [--set ...]`.\n'
           '- Leicht: `level_sim.exe --level 4 --runs ' + S(RUNS) + ' --seed <s> --set profile.<p>.verhalten.betreuung=0` (helper/analysis/native/level_sim.cpp: '
           'dieselben Quelldateien tools/sim und src/core, Regeln mit game::compile für Stufe 4). Gegengeprüft über das Protokoll: '
           '`testkind.exe --target level_proxy.cmd --runs ' + S(RUNS) + ' --seed <s> --level 0 --profile <p> --set profile.<p>.verhalten.betreuung=0` '
           '(Stellvertreter ersetzt in `start` stufe=0 durch stufe=leicht).\n'
           '- Tod %: Tode / Leben, Intervall nach Wilson (95 %). Engel % = Rest. Lebensdauer: Median über alle Leben (Engel mit ihrem Mittel), '
           'Todesalter-Median nur Tote. Pflege-min/Tag, Blicke/Tag, Spielrunden/Tag: Summen über alle Leben / gelebte Tage nach dem Ei.\n'
           '- Mangel-Anteile: Minuten mit deficit(c) bzw. deficitStrong(c) am Minutenende / gelebte Minuten nach dem Ei. Die Ursachen überlappen sich, '
           'ein Anteil "mit irgendeinem Mangel" liegt nicht vor. Langeweile zählt auch, wenn sie wegen Müdigkeit ruht (kein HP-Verlust).\n'
           '- HP- und Krankheits-Anteile: aus den Minuten-Reihen aller Leben in level_sim (das Aggregat der exe hat sie nicht).\n\n')

    md += '## Prüfungen\n\n'
    c = CHECKS['config']
    md += ('- sim-config.yml gegen Standardwerte: ' + S(c['config_values']) + ' Konfigurationswerte verglichen, ' + S(len(c['config_diffs'])) +
           ' Abweichungen' + (': ' + jdumps(c['config_diffs']) if c['config_diffs'] else '') + '; Lauf --runs 100 --seed 1 --level alle mit und ohne '
           '--config: ' + S(c['cells_equal']) + '/' + S(c['cells']) + ' Zellen (summary und agg) identisch; Meldungen der exe: ' +
           (c['stderr_yml'] or 'keine') + '.\n')
    c = CHECKS['native']
    md += '- level_sim gegen pflege_sim (Normal, Schwer, Ultra, je Seed und Profil, summary und agg): ' + S(c['equal']) + '/' + S(c['cells']) + ' identisch.\n'
    for x in CHECKS['pass']:
        md += ('- (a) Stellvertreter ohne Ersetzung, Normal, Seed ' + S(SEEDS[0]) + ', ' + S(RUNS) + ' Leben je Profil, ' + x['tag'] + ': Exit ' + S(x['exit']) +
               ', `' + x['compare_line'] + '` (' + S(x['compare_equal_lines']) + '/3 Profile Kennzahlen und Aggregat gleich), Profil-Hashes ' +
               jdumps(x['hashes']) + ', gleich level_sim: ' + ('ja' if x['hashes_equal'] else 'NEIN') + '; Konsole meldete ' + jdumps(x['proxy']['reported']) + '.\n')
    ez = CHECKS['easy']
    rep = {}
    for x in ez:
        for k, v in x['proxy']['reported'].items():
            rep[k] = rep.get(k, 0) + v
    md += ('- (b) Stellvertreter mit Ersetzung, Leicht, ' + S(len(ez)) + ' testkind-Läufe (' + S(len(SEEDS)) + ' Seeds x 3 Profile x ' + S(RUNS) + ' Leben): ' +
           'Exit 0 in ' + S(sum(1 for x in ez if x['exit'] == 0)) + '/' + S(len(ez)) + ', stderr leer in ' + S(sum(1 for x in ez if not x['stderr'])) + '/' + S(len(ez)) +
           ', "> err"-Antworten ' + S(total([x['proxy']['errors'] for x in ez])) + ', start-Befehle ' + S(total([x['proxy']['starts'] for x in ez])) +
           ', davon ersetzt ' + S(total([x['proxy']['rewritten'] for x in ez])) + ', Antworten auf `get schwierigkeit` nach jedem start: ' + jdumps(rep) +
           '; Kennzahlen-Hash testkind = level_sim in ' + S(sum(1 for x in ez if x['hash_protocol'] == x['hash_level_sim'])) + '/' + S(len(ez)) +
           '; Tode über das Protokoll: ' + S(total([x['deaths'] for x in ez])) + ' von ' + S(total([x['lives'] for x in ez])) + ' Leben.\n')
    ctl = CHECKS['mix_controls']
    md += ('- Misch-Kontrollen (0 % / 100 % auf Profil normal gesetzt ergibt exakt das Originalprofil, agg je Seed): ' +
           S(total([r[2] for r in ctl['std'] + ctl['easy']])) + '/' + S(total([r[3] for r in ctl['std'] + ctl['easy']])) + ' identisch.\n\n')

    md += '## Teil 1: Normal, Schwer, Ultra\n\n'
    k1 = keys_for('base', LEVELS)
    md += main_tables(k1, 'Teil 1') + hp_table(k1, 'Teil 1') + act_table(k1, 'Teil 1')

    md += '## Teil 2: Leicht (betreuung=0) und Normal mit betreuung=0\n\n'
    k2 = []
    for p in PROFILES:
        k2 += [('Leicht (betreuung=0)', p, ('easy', 'leicht', p)), ('Normal (betreuung=0)', p, ('nodaycare', 'normal', p)),
               ('Normal (Standard)', p, ('base', 'normal', p))]
    md += main_tables(k2, 'Teil 2') + hp_table(k2, 'Teil 2') + act_table(k2, 'Teil 2')
    md += '### Zusatz: Schwer und Ultra mit betreuung=0 (Differenz zu Teil 1 in Prozentpunkten)\n\n'
    md += table(['Stufe', 'Profil', 'Tod % betreuung=0', '95-%-Intervall', 'Tod % Standard', 'Differenz PP', 'Pflege-min/Tag'],
                [[LEVEL_LABEL[ln], p, f(CELLS[('nodaycare', ln, p)]['death_pct']), ci(CELLS[('nodaycare', ln, p)]), f(CELLS[('base', ln, p)]['death_pct']),
                  f(CELLS[('nodaycare', ln, p)]['death_pct'] - CELLS[('base', ln, p)]['death_pct']), f(CELLS[('nodaycare', ln, p)]['care_min_day'])]
                 for ln in ('schwer', 'ultra') for p in PROFILES])

    md += '## Teil 3: Empfindlichkeit gegen das Minispiel\n\n'
    md += ('Varianten: ' + '; '.join(k + ') ' + lab for k, lab, _ in SENS) + '. Streuung des Geschicks bleibt 15. Differenz = Variante minus Teil 1.\n\n')
    for key, label, sets in SENS:
        rows = []
        for ln in LEVELS:
            for p in PROFILES:
                m, b = CELLS[('sens_' + key, ln, p)], CELLS[('base', ln, p)]
                rows.append([LEVEL_LABEL[ln], p, f(m['death_pct']), ci(m), f(b['death_pct']), f(m['death_pct'] - b['death_pct']), f(m['care_min_day']),
                             f(b['care_min_day']), f(m['rounds_day'], 2), f(b['rounds_day'], 2), f(m['looks_day']), f(m['life_mean_d'], 2),
                             f(m['def_pct_Langeweile']), f(b['def_pct_Langeweile'])])
        md += '### Variante ' + key + ') ' + label + ' (`' + ' '.join(sets) + '`)\n\n'
        md += table(['Stufe', 'Profil', 'Tod %', '95-%-Intervall', 'Tod % Teil 1', 'Differenz PP', 'Pflege-min/Tag', 'Teil 1', 'Spielrunden/Tag', 'Teil 1',
                     'Blicke/Tag', 'Leben Mittel d', 'Langeweile-Mangel %', 'Teil 1'], rows)

    md += '## Teil 4: Kinder zwischen den Profilen\n\n### Erzeugte Profilwerte (per --set auf profile.normal)\n\n'
    keys = list(MIXVALUES['nf00'].keys())
    md += table(['Wert'] + [m[4] for m in MIXES], [[k] + [MIXVALUES[m[0]][k] for m in MIXES] for k in keys])
    md += ('Rundung: auf die Schrittweite des Schemas, Gleichstand aufwärts. Blick: Rate = 1/Abstand (0 = Rate 0) linear gemischt, Abstand = 1/Rate, '
           'auf 5 min, höchstens 480. Auf Leicht wird zusätzlich betreuung=0 gesetzt.\n\n')
    order = ['an00', 'an50', 'nf00', 'nf25', 'nf50', 'nf75', 'nf100']
    labels = {m[0]: m[4] for m in MIXES}
    rows = []
    for ln in ['leicht'] + LEVELS:
        for key in order:
            m = CELLS[('mix_' + key, ln, 'normal')]
            rows.append([LEVEL_LABEL[ln], labels[key], m['runs'], m['deaths'], f(m['death_pct']), ci(m), f(m['care_min_day']), f(m['looks_day']),
                         f(m['life_mean_d'], 2), f(m['life_median_d'], 2), f(m['death_age_median_d'], 2), f(m['rounds_day'], 2), f(m['angel_pct'])])
    md += '### Ergebnisse\n\n'
    md += table(['Stufe', 'Profil', 'Leben', 'Tode', 'Tod %', '95-%-Intervall', 'Pflege-min/Tag', 'Blicke/Tag', 'Leben Mittel d', 'Leben Median d',
                 'Todesalter Median d', 'Spielrunden/Tag', 'Engel %'], rows)
    k4 = [(LEVEL_LABEL[ln], labels[key], ('mix_' + key, ln, 'normal')) for ln in ['leicht'] + LEVELS for key in ('an50', 'nf25', 'nf50', 'nf75')]
    md += main_tables(k4, 'Teil 4 (Zwischenprofile)')
    C.writeFile(os.path.join(OUT, 'bericht.md'), md)

cols = list(next(iter(CELLS.values())).keys())
for m in CELLS.values():
    for k in m:
        if k not in cols:
            cols.append(k)
if set(['checks', '1', '2', '3', '4']) <= set(PARTS):
    C.writeFile(os.path.join(OUT, 'cells.csv'), '\n'.join([';'.join(cols)] + [';'.join('' if m.get(k) is None else S(m.get(k)) for k in cols) for m in CELLS.values()]) + '\n')
    C.writeFile(os.path.join(OUT, 'cells.json'), jdumps(list(CELLS.values()), 1))
    C.writeFile(os.path.join(OUT, 'mixed_profiles.csv'), '\n'.join([';'.join(['key'] + list(MIXVALUES['nf00'].keys()))] +
                [';'.join([k] + [S(v) for v in MIXVALUES[k].values()]) for k in MIXVALUES]) + '\n')
    C.writeFile(os.path.join(OUT, 'checks.json'), jdumps(CHECKS, 1))
progress('done -> ' + OUT)
