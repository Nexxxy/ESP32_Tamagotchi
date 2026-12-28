"""Shared parts of the "kid profiles against difficulty grades" analyses (profile_grades.py, leicht_grid.py):
metrics of one cell pooled over seeds, and mixed kid profiles between two schema profiles.

  cell(parts, level, profile, variant)   parts = per seed {summary, agg[, hp]} of pflege_sim --agg or level_sim
  mix_profile(cfg, a, b, t) / mix_sets   values on the way from profile a to b, set on profile "normal"
"""
import os

import balancing as B
import common as C
import pool as P
from common import S, jsRound, jsSum

STAGES = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
CAUSES = B.CAUSES


def total(xs):
    return jsSum(xs)


def cell(parts, level, prof, variant):
    """parts: per seed {summary, agg[, hp]}."""
    sm = [p['summary'] for p in parts]
    ag = [p['agg'] for p in parts]
    runs = total([s['runs'] for s in sm])
    deaths = total([s['deaths'] for s in sm])
    angels = total([s['angels'] for s in sm])
    days = total([s['aliveDays'] for s in sm])
    minutes = total([total(a['aliveStage']) for a in ag])
    dt = []
    for a in ag:
        dt += a['deathTimes']
    ang = []
    for a in ag:
        if a['angels'] > 0:
            m = (a['lifeMin'] / 1440 - total(a['deathTimes'])) / a['angels']
            ang += [m] * int(a['angels'])
    lo, hi = P.wilson(deaths, runs)
    rates = [100 * s['deaths'] / s['runs'] for s in sm]

    def per_day(col):
        return total([total([r[col] for r in a['actStage']]) for a in ag]) / days

    def share(key, c):
        return 100 * total([total([r[c] for r in a[key]]) for a in ag]) / minutes

    m = {'variant': variant, 'level': level, 'profile': prof, 'runs': runs, 'deaths': deaths, 'death_pct': 100 * deaths / runs,
         'ci_lo': lo, 'ci_hi': hi, 'seed_min': min(rates), 'seed_max': max(rates), 'angels': angels, 'angel_pct': 100 * angels / runs,
         'life_mean_d': total([a['lifeMin'] for a in ag]) / 1440 / runs, 'life_median_d': B.median(dt + ang),
         'death_age_median_d': B.median(dt) if dt else None,
         'care_min_day': total([total(a['kidStage']) for a in ag]) / days,
         'looks_day': total([total(a['looksStage']) for a in ag]) / days,
         'rounds_day': per_day(1), 'cake_day': per_day(8), 'feed_day': per_day(0), 'bath_day': per_day(2), 'clean_day': per_day(3),
         'medicine_day': per_day(4), 'light_day': per_day(5), 'daycare_in_day': per_day(6), 'daycare_out_day': per_day(9),
         'look_only_day': per_day(7), 'illness_per_life': total([s['illnessPerLife'] * s['runs'] for s in sm]) / runs}
    for k, c in enumerate(CAUSES):
        n = total([a['deathCause'][k] for a in ag])
        m['cause_n_' + c] = n
        m['cause_pct_' + c] = 100 * n / deaths if deaths else None
    for i, st in enumerate(STAGES):
        n = total([a['deathStage'][i + 1] for a in ag])
        m['stage_n_' + st] = n
        m['stage_pct_' + st] = 100 * n / deaths if deaths else None
    for k, c in enumerate(CAUSES):
        m['def_pct_' + c] = share('defMinStage', k)
        m['strong_pct_' + c] = share('defStrongMinStage', k)
    for i, name in enumerate(['awake', 'night_sleep', 'nap', 'daycare']):
        m['mode_pct_' + name] = 100 * total([total([r[i] for r in a['modeStage']]) for a in ag]) / minutes
    if 'hp' in parts[0]:
        hpm = total([p['hp']['minutes'] for p in parts])
        m['hp_mean'] = total([p['hp']['hpSum'] for p in parts]) / hpm
        for key in ['below50', 'below20', 'atMost10', 'sick']:
            m['hp_pct_' + key] = 100 * total([p['hp'][key] for p in parts]) / hpm
    return m


# ---------------------------------------------------------------------------------------------------------------------
# schema, profile mixing
# ---------------------------------------------------------------------------------------------------------------------

def schema_params():
    s = C.jloads(C.readFile(os.path.join(C.ROOT, 'tools', 'sim', 'schema', 'params.json')))
    out = {}
    for g in s['groups']:
        for p in g.get('params', []):
            out[p['path']] = p
    return out


PARAMS = {}  # filled on first use: importing this module must not depend on the current schema file


def snap(path, x):
    """Round to the step of the schema (ties up) and clamp to min..max."""
    if not PARAMS:
        PARAMS.update(schema_params())
    p = PARAMS[path]
    v = jsRound(x / p['step'] + 1e-9) * p['step']
    return C.jsNum(float(min(p['max'], max(p['min'], v))))


def mix_profile(cfg, a, b, t):
    """Values of the way from profile a to profile b at fraction t: reaction and behaviour linear, look intervals over the rate."""
    pa, pb = cfg['profile'][a], cfg['profile'][b]
    out = {}
    for sec in pa['blick']:
        x, y = pa['blick'][sec], pb['blick'][sec]
        rate = (1 - t) * (1 / x if x > 0 else 0) + t * (1 / y if y > 0 else 0)
        out['blick.' + sec] = snap('profile.normal.blick.' + sec, 1 / rate) if rate > 0 else 0
    for grp in ('reaktion', 'verhalten'):
        for k in pa[grp]:
            out[grp + '.' + k] = snap('profile.normal.' + grp + '.' + k, (1 - t) * pa[grp][k] + t * pb[grp][k])
    return out


def mix_sets(values):
    return ['profile.normal.' + k + '=' + S(v) for k, v in values.items()]
