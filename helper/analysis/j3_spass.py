"""J3 "Spaß in der Jugend": je Konfiguration und Spieltrieb-Wert der Jugend (alter.jugend.spieltrieb) und Profil (aktiv, normal, faul):
Tod %, Pflege-min/Tag (gesamt und je Lebensstufe), je Lebensstufe der Anteil der Lebenszeit mit Langeweile-Mangel (davon starke Zone), der Anteil
im Nickerchen (und im Nachtschlaf) und der Median von Spaß um 7:00 (aus den Beispiel-Laeufen, alle Tage).

  python helper/analysis/j3_spass.py --name Standard [--set pfad=wert ...] [--trieb 200,180,150] [--profile aktiv,normal] [--seeds 1,2,3,4] [--runs 500]
       [--probe 200] [--tag j3] [--force] [--exe pfad]
  --trieb  Spieltrieb Jugend in % (Schema-Schritt 10: 175 wird von der exe auf 180 gerundet und bricht hier ab; Werte auf 10er-Raster angeben).
Definitionen (aus dem exakten Aggregat --agg, alle Laeufe): Mangel-Anteil = defMinStage[Langeweile] / aliveStage (Zone stark + mittel; zaehlt auch in
Betreuung und Schonzeit-Schlaf), starke Zone = defStrongMinStage[Langeweile] / aliveStage, Nickerchen = modeStage[2] / aliveStage.
Spass um 7:00: Median ueber alle Tage der Beispiel-Leben (Seeds 1..--probe, Lauf 0, Profil, Stufe), Zustand nach der Minute 7:00.
"""
import os
import re
import sys

import balancing as B
import common as C
import pool as P
import szenario as SZ
from common import NAN, S, jdumps

opt = C.parseArgs(sys.argv[1:], {
    'name': {'def': 'Standard'}, 'set': {'multi': True}, 'trieb': {'def': '200,180,150'}, 'profile': {'def': 'aktiv,normal'}, 'seeds': {'def': '1,2,3,4'}, 'runs': {'def': 500, 'num': True},
    'probe': {'def': 200, 'num': True}, 'tag': {'def': 'j3'}, 'force': {'flag': True}, 'exe': {'def': ''}, 'out': {'def': ''}, 'levels': {'def': 'normal,schwer,ultra'}
})
t0 = C.nowMs()
exe = C.findExe(opt['exe'] or None)
hash_ = B.exeHash(exe)
date = C.today()
outDir = os.path.abspath(opt['out']) if opt['out'] else os.path.join(C.OUT_DIR, date + '-' + opt['tag'])
rawDir = os.path.join(outDir, 'raw')
C.mkdirp(rawDir)
seeds = [C.jsNumber(x) for x in opt['seeds'].split(',')]
tr = [C.jsNumber(x) for x in opt['trieb'].split(',')]
profs = opt['profile'].split(',')
levels = opt['levels'].split(',')
f = C.fmt
STAGES = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']


def pct(a, b):
    return 100 * a / b if b > 0 else NAN


safe = re.sub(r'\W+', '_', opt['name'], flags=re.ASCII)

md = ('# J3 Spaß in der Jugend: ' + opt['name'] + '\n\nexe ' + hash_ + '; Seeds ' + ','.join(S(x) for x in seeds) + ' x ' + S(opt['runs']) + ' Läufe; Spaß um 7:00 aus ' + S(opt['probe']) +
      ' Beispiel-Leben je Zelle (alle Tage). `--set`: ' + (' '.join(opt['set']) if len(opt['set']) else '(Standardwerte der exe)') + '\n\n')
res = {}
for L in levels:
    lvl = B.LEVELS.index(L) if L in B.LEVELS else -1
    for t in tr:
        sets = opt['set'] + ['alter.jugend.spieltrieb=' + S(t)]
        jsons = P.runSeeds({'exe': exe, 'hash': hash_, 'id': 'j3_' + safe + '_' + L + '_t' + S(t), 'sets': sets, 'level': L, 'runs': opt['runs'], 'seeds': seeds, 'rawDir': rawDir, 'force': opt['force']})
        warn = C.jsSum([len(j.get('warnings') or []) + len(j.get('errors') or []) for j in jsons])
        if warn:
            raise RuntimeError('Warnungen/Fehler der exe: ' + L + ' trieb ' + S(t))
        for p in profs:
            c = P.pool(jsons, lvl, p)
            sp = SZ.sampleStates(exe, sets, L, p, opt['probe'], 420, {})
            sm = SZ.summarize(sp)
            res[L + '/' + S(t) + '/' + p] = {'pool': c, 'spass7': {k: {'n': sm[k]['n'], 'med': sm[k]['med']['spass'], 'q25': sm[k]['q25']['spass']} for k in sm}}
            print('  ' + opt['name'] + ' ' + L + ' trieb ' + S(t) + ' ' + p + ' (' + S(C.nowMs() - t0) + ' ms)')
            md += '## ' + L + ', Spieltrieb Jugend ' + S(t) + ' %, Profil ' + p + '\n\n'
            md += ('Leben ' + S(c['runs']) + ', Tode ' + S(c['deaths']) + ' (**' + f(c['rate'], 2) + ' %**, 95-%-Intervall ' + f(c['ci'][0], 1) + '–' + f(c['ci'][1], 1) + '), Pflege **' + f(c['minPerDay'], 1) +
                   ' min/Tag**, Ursachen V/M/L/H/S ' + '/'.join(S(x) for x in c['causes']) + ', Tod je Stufe ' + '/'.join(S(x) for x in c['deathStage'][1:]) + '\n\n')
            md += C.mdTable(['Lebensstufe', 'Lebenszeit min', 'Langeweile-Mangel % Lebenszeit', 'davon starke Zone % Lebenszeit', 'Nickerchen % Lebenszeit', 'Nachtschlaf % Lebenszeit', 'Pflege-min/Tag', 'Spaß 7:00 Median (25 %)', 'n Spaß 7:00'],
                            [[STAGES[s - 1], f(c['aliveStage'][s], 0), f(pct(c['def'][2][s], c['aliveStage'][s]), 1), f(pct(c['defStrong'][2][s], c['aliveStage'][s]), 1), f(pct(c['mode'][2][s], c['aliveStage'][s]), 1),
                              f(pct(c['mode'][1][s], c['aliveStage'][s]), 1), f(c['minPerDayStage'][s - 1], 1),
                              f(sm[s]['med']['spass'], 1) + ' (' + f(sm[s]['q25']['spass'], 1) + ')' if s in sm else '-', sm[s]['n'] if s in sm else 0] for s in (1, 2, 3, 4, 5)]) + '\n'
C.writeFile(os.path.join(outDir, 'j3_' + safe + '.md'), md)
C.writeFile(os.path.join(outDir, 'j3_' + safe + '.json'), jdumps({'name': opt['name'], 'sets': opt['set'], 'seeds': seeds, 'runs': opt['runs'], 'probe': opt['probe'], 'exe': hash_, 'res': res}, 1))
print('fertig in ' + S(C.nowMs() - t0) + ' ms -> ' + outDir)
