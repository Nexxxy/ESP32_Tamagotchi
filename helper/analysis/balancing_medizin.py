"""E6 Nur-Medizin-Szenario ueber die Konsole von pflege_sim.exe (--console): ein Tier, um das sich niemand kuemmert ausser
"alle 30 min Medizin, wenn moeglich".

  uv run --project helper/analysis helper/analysis/balancing_medizin.py [--seeds 20] [--stufe normal] [--interval 30] [--sample 360] [--exe pfad]
       [--tag balancing] [--out ordner] [--show 1]

Szenarien (Spalten der Ausgabe):
  Variante   Standard = Standardwerte der exe (= Paket A) | ALT = Werte vor dem Balancing | Paket G = ALT + Paket G | oder per
             --bases Varianten-Ids (nur der Balance-Anteil; die profile.*-Regler (licht_morgen, nacht_licht) sind Kind-Profile und
             wirken ohne Kind nicht und werden nicht gesetzt)
  Pflege     "nur Medizin": nach jedem Schritt von `interval` Minuten `act medizin` (Fehler "nicht moeglich" wird mitgezaehlt),
             sonst NICHTS (kein Fuettern, Spielen, Baden, Sauber machen, Licht, Betreuung, Blick).
             "Medizin + Licht aus 18:00": zusaetzlich `act licht` je Tag im ersten Schritt, dessen letzte gerechnete Minute
             ab schlaf.licht_aus_ab (18:00) liegt (bei Schritt 30 min und Start 15:00: Zustand 18:29). `act` wirkt in der
             zuletzt gerechneten Minute der Konsole.
Ablauf: start seed=<s> stufe=<stufe> (Startuhr 15:00), dann je Schritt `time run <interval>` und `act medizin`; Befehle als
Skript auf stdin der exe, Antworten werden geparst. Mehrere Seeds (s = 1..N, direkter Startwert, nicht seedFor).
"""
import math
import os
import re
import subprocess
import sys

import balancing as B
import common as C
from common import Args, S, jdumps, jsJoin, nowMs

opt = C.parseArgs(sys.argv[1:], {
    'bases': {'def': ''}, 'seeds': {'def': 20, 'num': True}, 'stufe': {'def': 'normal'}, 'interval': {'def': 30, 'num': True}, 'sample': {'def': 360, 'num': True},
    'exe': {'def': ''}, 'tag': {'def': 'balancing'}, 'out': {'def': ''}, 'show': {'def': 1, 'num': True}
})
t0 = nowMs()
exe = C.findExe(opt.exe or None)
hash_ = B.exeHash(exe)
date = C.today()
outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, date + '-' + opt.tag)
C.mkdirp(outDir)
f = C.fmt


def num(x):
    """JavaScript Number(x): fehlender Wert (undefined) -> NaN."""
    return C.NAN if x is None else C.jsNumber(x)


# Seit Paket A sind die Standardwerte der exe = Paket A; die frueheren Standardwerte heissen ALT (balancing.py), Paket G ist ein Delta auf ALT.
def noProfile(sets):
    return [s for s in sets if not s.startswith('profile.')]   # profile.* wirken ueber die Konsole nicht (kein Kind)


G_BAL = noProfile(B.ALT + B.PAKET_G)
# Standard ohne --bases: Standard (Paket A), ALT, Paket G (auf ALT), Zusatz: Paket G mit medizin_modus=0, Zusatz: ALT mit medizin_modus=1
VARS = [['Standard (Paket A)', []], ['ALT (vor dem Balancing)', noProfile(B.ALT)], ['Paket G (auf ALT)', G_BAL], ['Zusatz: Paket G mit medizin_modus=0', G_BAL + ['hp.medizin_modus=0']],
        ['Zusatz: ALT mit medizin_modus=1', noProfile(B.ALT) + ['hp.medizin_modus=1']]]
# --bases Standard,ALT,A,R1,U_K0: stattdessen diese Basen (Varianten-Ids aus balancing.py, "Standard" = Standardwerte der exe = E0; profile.*-Sets entfallen)
if opt.bases:
    VARS = [[b, [] if b == 'Standard' else noProfile(B.VARIANTS[b]['sets'])] for b in opt.bases.split(',')]
CARE = [['nur Medizin', False], ['Medizin + Licht aus 18:00', True]]
START_MIN = 900               # Startuhr 15:00 (PC-Vorgabe simulation.start_uhrzeit)
# schlaf.licht_aus_ab aus der Konfiguration der exe lesen (Standard 18:00)
LICHT_AUS = C.runSim(exe, C.simArgs({'runs': 1, 'seed': 1, 'level': 'normal', 'profile': 'normal', 'noTrace': True}))['json']['config']['schlaf']['licht_aus_ab']
maxSteps = math.ceil(24600 / opt.interval) + 2


def parseKv(line):
    o = {}
    for w in re.split(r'\s+', re.sub(r'^> ok\s*', '', line)):
        i = w.find('=')
        if i > 0:
            o[w[:i]] = w[i + 1:]
    return o


def life(sets, licht, seed):
    cmds = []
    for s in sets:
        i = s.index('=')
        cmds.append('set ' + s[:i] + ' ' + s[i + 1:])
    cmds.append('start seed=' + S(seed) + ' stufe=' + opt.stufe)
    plan = []   # je Schritt: { licht: bool }
    for k in range(1, maxSteps + 1):
        cmds.append('time run ' + S(opt.interval))
        # Uhr der zuletzt gerechneten Minute (min = k*interval - 1): Licht aus beim ersten Schritt, dessen Zustand ab licht_aus_ab liegt
        clock = (START_MIN + k * opt.interval - 1) % 1440
        doLicht = bool(licht) and clock >= LICHT_AUS and clock < LICHT_AUS + opt.interval
        cmds.append('act medizin')
        if doLicht:
            cmds.append('act licht')
        plan.append(doLicht)
    r = subprocess.run([exe, '--console'], input=('\n'.join(cmds) + '\n').encode('utf-8'), capture_output=True)
    if r.returncode != 0:
        raise RuntimeError('exe Exit ' + S(r.returncode) + ' ' + r.stderr.decode('utf-8', errors='replace'))
    lines = [l for l in re.split(r'\r?\n', r.stdout.decode('utf-8')) if l.startswith('> ')]
    p = 0
    # Antworten: je set eine, dann start, dann je Schritt time run, act medizin, [act licht]
    for i in range(len(sets)):
        if not lines[p].startswith('> ok'):
            raise RuntimeError('set fehlgeschlagen: ' + lines[p])
        p += 1
    if not lines[p].startswith('> ok'):
        raise RuntimeError('start fehlgeschlagen: ' + lines[p])
    steps = []
    medOk = medErr = lichtOk = lichtErr = 0
    last = parseKv(lines[p])
    p += 1
    errs = {}
    for k in range(maxSteps):
        tr = lines[p]
        p += 1
        if not tr.startswith('> ok'):
            raise RuntimeError('time run: ' + tr)
        st = parseKv(tr)
        if st.get('tot') == '1' or st.get('stop') == 'ende':   # Tod bzw. Lebensende: kein Medizin-Versuch mehr
            steps.append(st)
            last = st
            break
        am = lines[p]
        p += 1
        if am.startswith('> ok'):
            medOk += 1
            st = {**st, **parseKv(am)}
        else:
            medErr += 1
            why = re.sub(r'^> err act: medizin: ', '', am)
            errs[why] = errs.get(why, 0) + 1
        if plan[k]:
            al = lines[p]
            p += 1
            if al.startswith('> ok'):
                lichtOk += 1
                st = {**st, **parseKv(al)}
            else:
                lichtErr += 1
        steps.append(st)
        last = st
        if st.get('tot') == '1' or 'stop=ende' in tr:
            break
    return {'steps': steps, 'medOk': medOk, 'medErr': medErr, 'lichtOk': lichtOk, 'lichtErr': lichtErr, 'errs': errs, 'last': last, 'cmds': len(cmds)}


results = []
md = '# E6 Nur-Medizin-Szenario (Konsole)\n\n'
md += 'exe sha256 ' + hash_ + ', Stufe ' + opt.stufe + ', Startuhr 15:00, Schritt ' + S(opt.interval) + ' min, Seeds 1..' + S(opt.seeds) + ' (direkter Startwert). Definitionen siehe Kopf von balancing_medizin.py.\n\n'
summaryRows = []
curves = []
for vn, sets in VARS:
    for cn, licht in CARE:
        lives = []
        s = 1
        while s <= opt.seeds:
            d = {'seed': s}
            d.update(life(sets, licht, s))
            lives.append(d)
            s += 1
        days = [num(l['last'].get('min')) / 1440 for l in lives]
        causes = [0, 0, 0, 0, 0]
        angels = len([l for l in lives if l['last'].get('tot') != '1'])
        for l in lives:
            if l['last'].get('tot') == '1':
                causes[int(num(l['last'].get('ursache')))] += 1
        results.append({'variant': vn, 'care': cn, 'lives': lives})
        summaryRows.append([vn, cn, opt.seeds, f(C.mean(days), 2), f(B.median(days), 2), f(min(days), 2), f(max(days), 2),
                            angels, jsJoin(causes, '/'), f(C.mean([l['medOk'] for l in lives]), 1), f(C.mean([l['medErr'] for l in lives]), 1), f(C.mean([l['lichtOk'] for l in lives]), 1),
                            jsJoin([len([l for l in lives if num(l['last'].get('stufe')) == st]) for st in [1, 2, 3, 4, 5]], '/')])
        # Verlauf Seed 1..show: Wert je `sample` Minuten (erster Schritt mit min >= Vielfachem), plus Endstand
        for s in range(int(min(opt.show, len(lives)))):
            l = lives[s]
            rows = []
            nextT = 0
            for i, st in enumerate(l['steps']):
                m = num(st.get('min'))
                if m >= nextT or i == len(l['steps']) - 1:
                    if m >= nextT:
                        nextT = math.floor(m / opt.sample) * opt.sample + opt.sample
                    rows.append([f(m / 60, 1), f(m / 1440, 2), st.get('stufe'), st.get('modus'), f(num(st.get('hp')), 1), f(num(st.get('satt')), 1), f(num(st.get('fit')), 1), f(num(st.get('spass')), 1), f(num(st.get('hyg')), 1),
                                 st.get('krank'), st.get('haeufchen'), ('Tod (Ursache ' + B.CAUSES[int(num(st.get('ursache')))] + ')') if st.get('tot') == '1' else ''])
            curves.append({'variant': vn, 'care': cn, 'seed': l['seed'], 'rows': rows})

md += '## Lebensdauer und Ausgang je Szenario (' + S(opt.seeds) + ' Leben)\n\n'
md += C.mdTable(['Variante', 'Pflege', 'Leben', 'Tage Mittel', 'Tage Median', 'Tage min', 'Tage max', 'Engel', 'Tode V/M/L/H/S', 'Medizin gegeben je Leben', 'Medizin nicht möglich je Leben', 'Licht aus je Leben', 'Leben endet in Stufe 1/2/3/4/5'], summaryRows) + '\n'
md += '## Verlauf (Seed 1, ein Wert je ' + S(opt.sample / 60) + ' h; Stufe 0 Ei, 1 Baby ..; Modus 0 wach, 1 Nachtschlaf, 2 Nickerchen, 3 Betreuung)\n\n'
for c in curves:
    md += '### ' + c['variant'] + ' / ' + c['care'] + ' / Seed ' + S(c['seed']) + '\n\n'
    md += C.mdTable(['Stunde', 'Tag', 'Stufe', 'Modus', 'HP', 'Satt', 'Fit', 'Spaß', 'Hyg', 'krank', 'Häufchen', 'Ende'], c['rows']) + '\n'
md += '## Fehlerantworten von act medizin (Summe über alle Leben des Szenarios)\n\n'
errRows = []
for r in results:
    e = {}
    for l in r['lives']:
        for k in l['errs']:
            e[k] = e.get(k, 0) + l['errs'][k]
    for k in e:
        errRows.append([r['variant'], r['care'], k, e[k]])
md += C.mdTable(['Variante', 'Pflege', 'Antwort', 'Anzahl'], errRows) + '\n'
C.writeFile(os.path.join(outDir, 'e6_medizin.md'), md)
C.writeFile(os.path.join(outDir, 'e6_medizin.json'), jdumps({'script': 'helper/analysis/balancing_medizin.py', 'exeSha256': hash_, 'options': {k: v for k, v in opt.items() if v is not None}, 'paketGBalance': G_BAL,
                                                           'results': [{'variant': r['variant'], 'care': r['care'], 'lives': [{'seed': l['seed'], 'days': num(l['last'].get('min')) / 1440, 'end': l['last'], 'medOk': l['medOk'], 'medErr': l['medErr'], 'lichtOk': l['lichtOk'], 'lichtErr': l['lichtErr'], 'errs': l['errs'], 'steps': len(l['steps'])} for l in r['lives']]} for r in results],
                                                           'curves': curves}, 1))
print(md)
print('fertig in ' + S(nowMs() - t0) + ' ms -> ' + outDir)
