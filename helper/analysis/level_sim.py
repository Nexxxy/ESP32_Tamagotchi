"""Build and run native/level_sim.cpp: the direct simulator run for any game level, including Leicht (game level 4),
which pflege_sim --level does not accept. The helper links the unchanged sources of tools/sim and src/core with the
PC compiler of the project (HOST_CC_BIN, set by start_env.ps1) and the generated headers of the Bazel build
(.\\bz.ps1 build //tools/sim:pflege_sim //tools/sim:testkind first). Nothing outside helper/analysis/out is written.

  uv run --project helper/analysis helper/analysis/level_sim.py --out <dir> [--level 4] [--runs 500] [--seed 1] [--set path=value ...]

Module use:  exe = level_sim.build(out_dir);  json = level_sim.run(exe, level, runs, seed, sets)
"""
import os
import subprocess
import sys

import common as C

SOURCES = [
    'helper/analysis/native/level_sim.cpp',
    'tools/sim/cli.cpp', 'tools/sim/config.cpp', 'tools/sim/jsfmt.cpp', 'tools/sim/sim.cpp', 'tools/sim/sim_console.cpp',
    'tools/sim/value.cpp', 'tools/sim/yaml.cpp',
    'src/core/console/console.cpp', 'src/core/game/game.cpp', 'src/core/game/off_time.cpp', 'src/core/game/snapshot.cpp',
    'src/core/rng/jsmath.cpp',
]


def generated_include_dir():
    """bazel-out/.../bin of the pflege_sim build (holds balance_gen.h and sim_params_gen.h)."""
    exe = C.findExe(None)
    d = os.path.dirname(os.path.dirname(os.path.dirname(exe)))   # <bin>/tools/sim/pflege_sim.exe -> <bin>
    if not os.path.exists(os.path.join(d, 'tools', 'sim', 'sim_params_gen.h')):
        raise RuntimeError('generated headers not found under ' + d)
    return d


def build(out_dir, force=False):
    exe = os.path.join(out_dir, 'level_sim.exe')
    newest = max(os.path.getmtime(os.path.join(C.ROOT, s)) for s in SOURCES)
    if not force and os.path.exists(exe) and os.path.getmtime(exe) >= newest:
        return exe
    cc_bin = os.environ.get('HOST_CC_BIN')
    if not cc_bin:
        raise RuntimeError('HOST_CC_BIN not set: load the environment first (. .\\start_env.ps1)')
    os.makedirs(out_dir, exist_ok=True)
    env = dict(os.environ)
    env['PATH'] = cc_bin + os.pathsep + env.get('PATH', '')
    cmd = [os.path.join(cc_bin, 'g++.exe'), '-std=gnu++17', '-ffp-contract=off', '-O2', '-static',
           '-I', C.ROOT, '-I', generated_include_dir(), '-o', exe] + [os.path.join(C.ROOT, s) for s in SOURCES]
    r = subprocess.run(cmd, cwd=out_dir, env=env, capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode != 0:
        raise RuntimeError('build of level_sim failed:\n' + r.stderr[:4000])
    return exe


def args_for(level, runs, seed, sets, extra=()):
    a = ['--level', str(level), '--runs', str(runs), '--seed', str(seed)]
    for s in sets:
        a += ['--set', s]
    return a + list(extra)


def run(exe, level, runs, seed, sets, extra=()):
    """extra: further options of level_sim (--raw-abbau, --raw-hp-verlust, --school)."""
    r = subprocess.run([exe] + args_for(level, runs, seed, sets, extra), capture_output=True, stdin=subprocess.DEVNULL)
    err = r.stderr.decode('utf-8', errors='replace').strip()
    if r.returncode != 0 or err:
        raise RuntimeError('level_sim exit ' + str(r.returncode) + ': ' + err[:600])
    return C.jloads(r.stdout.decode('utf-8'))


if __name__ == '__main__':
    opt = C.parseArgs(sys.argv[1:], {'out': {'def': ''}, 'level': {'def': 4, 'num': True}, 'runs': {'def': 100, 'num': True},
                                     'seed': {'def': 1, 'num': True}, 'set': {'multi': True}})
    out_dir = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, C.today() + '-level-sim')
    j = run(build(out_dir), opt.level, opt.runs, opt.seed, list(opt['set']))
    for name, p in j['profiles'].items():
        s = p['summary']
        print(name, 'level', j['level'], 'runs', s['runs'], 'death %', s['deathRate'], 'care min/day', C.toFixed(s['minPerDay'], 1), 'hash', p['hash'])
