"""Schultag-Szenario: Ueberlebt ein Tier 7:30-16:00 (8,5 h) ohne jede Aktion (keine Abgabe, kein Fuettern, kein Licht ...), aus dem ueblichen
Morgenstand, in jeder Lebensstufe? Messung ueber die Konsole (pflege_sim.exe --console, minutenweise).

  uv run --project helper/analysis helper/analysis/schultag.py [--name Standard] [--levels normal,schwer,ultra] [--set pfad=wert ...] [--variant A] [--alt]
       [--probe 200] [--seeds 20] [--profile normal] [--zufall] [--morgen <Name>] [--tag j-schultag] [--force] [--exe pfad] [--out ordner]
--morgen <Name>  Morgenstaende aus dem Cache der Konfiguration <Name> (morgen_<Name>_<stufe>.json, gleicher Ordner) statt neu zu ziehen: gleicher Startzustand fuer alle Konfigurationen.

Morgenstand: Zustand nach der Minute 7:29 an Wochentagen (Mo-Fr) aus den Beispiel-Laeufen (traces.first) der Seeds 1..--probe, Profil --profile
(Standard normal), Stufe = die gerechnete Stufe, je Lebensstufe (Baby ... Alt); gleiche --set-Liste wie das Szenario (Kandidaten wirken auf die Morgenstaende).
  typisch   = Median von HP, Satt, Fit, Spass, Hyg; Haeufchen = Median (x,5 nach unten gerundet)
  schwach   = 25-%-Quantil von HP, Satt, Fit, Spass, Hyg; Haeufchen = aufgerundetes 75-%-Quantil (die Werte werden einzeln gezogen, der gemeinsame
              Zustand ist damit schlechter als ein typischer schwacher Morgen)
  krank     = wie typisch/schwach, aber HP x (1 - hp.krankheit_verlust/100) (HP unter hp.krank_unter -> Tier krank)
Ablauf je Szenario und Seed (Konsole): neues Leben, Stufe erreichen (frueher Stufen 1 h, Zielstufe 240 h), Abend Licht aus, 7:00 Licht an (Tier wach),
nach 7:29 die Werte setzen, 510 x "time run 1" (7:30 bis 16:00). Haeufchen-Ziel: Mahlzeit am Vorabend, Seeds ab --seed-start werden durchprobiert, bis die
Zahl stimmt (hoechstens 40 Versuche je Lauf). Zufallskrankheit aus (mit --zufall: Konfigurationswert wirkt waehrend des Schultags).
Ausgabe: schultag_<name>.md/.json und morgen_<name>_<stufe>.json (Morgenstaende, Cache).
"""
import math
import os
import re
import sys
import traceback

import balancing as B
import common as C
import szenario as SZ
from common import S, div, jdumps, jloads, toFixed
from simcon import Con

opt = C.parseArgs(sys.argv[1:], {
    'name': {'def': 'Standard'}, 'levels': {'def': 'normal,schwer,ultra'}, 'set': {'multi': True}, 'variant': {'def': ''}, 'alt': {'flag': True},
    'probe': {'def': 200, 'num': True}, 'seeds': {'def': 20, 'num': True}, 'profile': {'def': 'normal'}, 'zufall': {'flag': True},
    'tag': {'def': 'j-schultag'}, 'force': {'flag': True}, 'exe': {'def': ''}, 'out': {'def': ''},
    'stages': {'def': '1,2,3,4,5'}, 'dauer': {'def': 510, 'num': True}, 'morgen': {'def': ''}
})
exe = C.findExe(opt.exe or None)
date = C.today()
outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.HERE, 'out', date + '-' + opt.tag)
C.mkdirp(outDir)
sets = list(B.VARIANTS[opt.variant]['sets'] if opt.variant else (B.ALT if opt.alt else [])) + opt.set
levels = opt.levels.split(',')
stagesWanted = [C.jsNumber(x) for x in opt.stages.split(',')]
STAGE_NAMES = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
f = C.fmt


def _w(s):
    return re.sub(r'\W+', '_', s, flags=re.ASCII)


safe = _w(opt.name) + ('_m' + _w(opt.morgen) if opt.morgen else '')
CHECK = [8 * 60, 9 * 60, 10 * 60, 12 * 60, 14 * 60, 16 * 60]   # Uhrzeiten fuer HP-Verlauf


def roundHalfDown(x):
    return math.ceil(x - 0.5)


def scenarios(sm, krankVerlust):
    out = []

    def mk(name, q, hpFactor, h):
        return {'name': name, 'hp': q['hp'] * hpFactor, 'satt': q['satt'], 'fit': q['fit'], 'spass': q['spass'], 'hyg': q['hyg'], 'h': h}
    out.append(mk('typisch', sm['med'], 1, roundHalfDown(sm['med']['h'])))
    out.append(mk('schwach', sm['q25'], 1, math.ceil(sm['q75']['h'])))
    out.append(mk('krank typisch', sm['med'], 1 - krankVerlust / 100, roundHalfDown(sm['med']['h'])))
    out.append(mk('krank schwach', sm['q25'], 1 - krankVerlust / 100, math.ceil(sm['q75']['h'])))
    return out


def runOne(level, stage, sc, replicate):
    for attempt in range(40):
        seed = replicate * 100 + attempt + 1
        con = Con(exe, {'sets': sets})
        try:
            try:
                d = SZ.prepare(con, {'stage': stage, 'level': level, 'seed': seed, 'phase': 'morgen', 'haeufchen': sc['h'], 'zufall': opt.zufall})
            except RuntimeError as e:
                if re.search('tot', str(e)):
                    continue
                raise
            if not d['haeufchenOk']:
                continue
            pre = {'modus': d['modus'], 'hp': d['hp'], 'satt': d['satt'], 'fit': d['fit'], 'spass': d['spass'], 'hyg': d['hyg'], 'krank': d['krank']}
            for k in ('hp', 'satt', 'fit', 'spass', 'hyg'):
                con.must('set ' + k + ' ' + toFixed(sc[k], 2))
            st = con.must('get')
            start = {'hp': st['hp'], 'krank': st['krank'], 'modus': st['modus'], 'haeufchen': st['haeufchen'], 'kann': st['kann']}
            r = {'seed': seed, 'attempts': attempt + 1, 'start': start, 'hpMin': st['hp'], 'hpMinAt': 0,
                 'min': {'satt': st['satt'], 'fit': st['fit'], 'spass': st['spass'], 'hyg': st['hyg']}, 'modeMin': [0, 0, 0, 0, 0],
                 'death': None, 'cause': None, 'check': {}, 'preModus': pre['modus']}
            base = 7 * 60 + 30
            for t in range(1, int(opt.dauer) + 1):
                st = con.cmd('time run 1')
                if not st['ok']:
                    r['error'] = st['raw']
                    break
                if st['hp'] < r['hpMin']:
                    r['hpMin'] = st['hp']
                    r['hpMinAt'] = t
                for k in ('satt', 'fit', 'spass', 'hyg'):
                    if st[k] < r['min'][k]:
                        r['min'][k] = st[k]
                r['modeMin'][st['modus']] += 1
                if (base + t) in CHECK:
                    r['check'][base + t] = st['hp']
                if st['tot']:
                    r['death'] = t
                    r['cause'] = st['ursache']
                    r['hpMin'] = min(r['hpMin'], st['hp'])
                    break
            r['end'] = {'hp': st['hp'], 'satt': st['satt'], 'fit': st['fit'], 'spass': st['spass'], 'hyg': st['hyg'], 'krank': st['krank'],
                        'haeufchen': st['haeufchen'], 'modus': st['modus']}
            return r
        finally:
            con.close()
    return {'failed': True}


def jsMin(a):
    m = math.inf
    for x in a:
        if x < m:
            m = x
    return m


def jsMax(a):
    m = -math.inf
    for x in a:
        if x > m:
            m = x
    return m


def main():
    t0 = C.nowMs()
    res = {'name': opt.name, 'sets': sets, 'exe': exe}
    if opt.zufall:   # JavaScript: undefined (Flag nicht gesetzt) wird von JSON.stringify weggelassen
        res['zufall'] = True
    res.update({'probe': opt.probe, 'seeds': opt.seeds, 'profile': opt.profile, 'levels': {}})
    md = ('# Schultag 7:30-16:00 ohne Aktion: ' + opt.name + '\n\nexe ' + B.exeHash(exe) + '; Morgenstand aus ' + S(opt.probe) + ' Beispiel-Leben (Seeds 1-' + S(opt.probe) +
          ', Profil ' + opt.profile + ', Mo-Fr, nach 7:29); je Szenario ' + S(opt.seeds) +
          ' Konsolen-Läufe (Häufchen-Uhr des Tieres unterschiedlich); Zufallskrankheit ' + ('an' if opt.zufall else 'aus') + '. `--set`: ' +
          (' '.join(sets) if len(sets) else '(Standardwerte der exe)') + '\n\n')
    for level in levels:
        cache = os.path.join(outDir, 'morgen_' + (_w(opt.morgen) if opt.morgen else safe) + '_' + level + '.json')
        if opt.morgen and not os.path.exists(cache):
            raise RuntimeError('Morgenstaende fehlen: ' + cache)
        if (opt.morgen or not opt.force) and os.path.exists(cache):
            rows = jloads(C.readFile(cache))
        else:
            rows = SZ.sampleStates(exe, sets, level, opt.profile, opt.probe, 449, {'weekdays': True})
            C.writeFile(cache, jdumps(rows))
        summ = SZ.summarize(rows)
        kv = C.runSim(exe, C.simArgs({'runs': 10, 'seed': 1, 'level': level, 'profile': opt.profile, 'sets': sets, 'noTrace': True}))['json']['config']['hp']['krankheit_verlust']
        lres = {'morgen': summ, 'scen': {}}
        res['levels'][level] = lres
        md += '## Stufe ' + level + '\n\n### Morgenstand nach 7:29 (Mo-Fr, ' + S(len(rows)) + ' Zustände)\n\n'
        trows = []
        for k, o in summ.items():
            def q(v, o=o):
                return f(o['med'][v], 1) + ' (' + f(o['q25'][v], 1) + ')'
            trows.append([STAGE_NAMES[k], o['n'], q('hp'), q('satt'), q('fit'), q('spass'), q('hyg'), f(o['med']['h'], 1) + ' (' + f(o['q75']['h'], 1) + ')',
                          o['krank'], '/'.join(S(x) for x in o['mode'][0:3]), o['lamp']])
        md += C.mdTable(['Lebensstufe', 'n', 'HP med (25 %)', 'Satt med (25 %)', 'Fit med (25 %)', 'Spaß med (25 %)', 'Hyg med (25 %)', 'Häufchen med (75 %)',
                         'krank n', 'Modus wach/Nachtschlaf/Nickerchen', 'Licht an'], trows) + '\n'
        table = []
        for stage in stagesWanted:
            if stage not in summ:
                continue
            for sc in scenarios(summ[stage], kv):
                runs = []
                for r in range(int(opt.seeds)):
                    runs.append(runOne(level, stage, sc, r))
                ok = [r for r in runs if not r.get('failed')]
                dead = [r for r in ok if r['death'] is not None]
                hpMins = [r['hpMin'] for r in ok]
                cell = {'stage': stage, 'scenario': sc, 'n': len(ok), 'failed': len(runs) - len(ok), 'dead': len(dead),
                        'hpMin': {'min': jsMin(hpMins), 'med': C.quantile(hpMins, 0.5), 'max': jsMax(hpMins)},
                        'hpEnd': C.quantile([r['end']['hp'] for r in ok], 0.5), 'deathMin': [r['death'] for r in dead], 'causes': [r['cause'] for r in dead], 'runs': runs}
                lres['scen'].setdefault(stage, []).append(cell)
                mm = [r['end'] for r in ok]

                def med(k, mm=mm):
                    return C.quantile([x[k] for x in mm], 0.5)
                chk = [C.quantile([r['check'][c] for r in ok if c in r['check']], 0.5) for c in CHECK]
                modeSum = 0
                for r in ok:
                    modeSum = modeSum + r['modeMin'][1] + r['modeMin'][2]
                table.append([STAGE_NAMES[stage], sc['name'], '/'.join(f(v, 1) for v in [sc['hp'], sc['satt'], sc['fit'], sc['spass'], sc['hyg']]) + ' H' + S(sc['h']),
                              S(len(ok)) + (' (+' + S(cell['failed']) + ' ohne Treffer)' if cell['failed'] else ''),
                              S(len(dead)) + ' (' + f(100 * len(dead) / len(ok) if len(ok) else math.nan, 0) + ' %)',
                              f(cell['hpMin']['min'], 1) + ' / ' + f(cell['hpMin']['med'], 1) + ' / ' + f(cell['hpMin']['max'], 1),
                              ('Min ' + C.fmt(C.quantile(cell['deathMin'], 0.5) / 60 + 7.5, 1) + ' Uhr (Median)') if len(dead) else '-',
                              '/'.join(f(v, 0) for v in chk), '/'.join(f(v, 0) for v in [med('hp'), med('satt'), med('fit'), med('spass'), med('hyg')]),
                              f(div(modeSum, len(ok)), 0)])
        md += '### Ergebnis (Start-Werte HP/Satt/Fit/Spaß/Hyg und Häufchen; HP-Minimum min/median/max über die Läufe)\n\n'
        md += C.mdTable(['Lebensstufe', 'Szenario', 'Start HP/Satt/Fit/Spaß/Hyg', 'Läufe', 'Tote (bis 16:00)', 'HP-Minimum min / med / max', 'Tod',
                         'HP-Median 8/9/10/12/14/16 Uhr', 'Median Ende HP/Satt/Fit/Spaß/Hyg', 'Min. Schlaf (Nacht+Nickerchen)'], table) + '\n'
        print('Stufe ' + level + ' fertig (' + S(C.nowMs() - t0) + ' ms)')
    mdFile = os.path.join(outDir, 'schultag_' + safe + '.md')
    C.writeFile(mdFile, md)
    C.writeFile(os.path.join(outDir, 'schultag_' + safe + '.json'), jdumps(res))
    print(md)
    print('fertig in ' + S(C.nowMs() - t0) + ' ms -> ' + mdFile)


try:
    main()
except Exception:
    traceback.print_exc()
    sys.exit(1)
