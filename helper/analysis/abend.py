"""Abend-Luecke 18-21 Uhr: Ist ein Tier gefaehrdet, bei dem abends das Licht an bleibt und niemand mehr etwas tut? Die unruhige Nacht
(gedaempfter Abbau/HP-Verlust, HP-Boden) beginnt erst um schlaf.unruhig.ab (21:00); davor gelten die vollen Tagesregeln.

  python helper/analysis/abend.py [--name Standard] [--levels normal,schwer,ultra] [--set pfad=wert ...] [--variant A] [--probe 300] [--seeds 3]
       [--hp-schwach 30] [--bis 07:00] [--tag j-abend] [--exe pfad]

Abendstand: Zustand nach der Minute 17:59 (alle Tage) aus den Beispiel-Laeufen (traces.first) der Seeds 1..--probe, Profil normal, je Stufe/Lebensstufe.
  typisch = Median von HP, Satt, Fit, Spass, Hyg (Haeufchen Median, x,5 nach unten)
  schwach = HP = --hp-schwach (30), Satt/Fit/Spass/Hyg = 25-%-Quantil, Haeufchen = aufgerundetes 75-%-Quantil
  "muede wach" = wie typisch bzw. schwach, aber Fit = --fit-muede (5); das Tier bleibt wach (nach 18 Uhr beginnt bei Licht an kein neues Nickerchen)
  "im Nickerchen" = Tier schlaeft um 17:59 schon ein Nickerchen (Fitness vorher auf 20 gesetzt, 30 min Ruhe), Fit dann = --fit-muede; das Nickerchen endet ab
  Fitness schlaf.nickerchen_bis (70) und reicht damit ueber 21:00 hinaus - nur dann wirkt schlaf.unruhig_nickerchen
Ablauf (Konsole): Stufe erreichen (fruehere Stufen 1 h, Zielstufe 240 h), Vortag-Werte 100, 14:00 ggf. Mahlzeit fuer Haeufchen, nach 17:59 Werte setzen,
Licht bleibt AN, keine Aktion, minutenweise "time run 1" bis --bis. Zufallskrankheit aus. Je Szenario zwei Laeufe: schlaf.unruhig_nickerchen 1 (Standard) und 0.
"""
import math
import os
import re
import sys

import balancing as B
import common as C
import szenario as S
from common import NAN, jdumps, toFixed
from common import S as Str
from simcon import Con

opt = C.parseArgs(sys.argv[1:], {
    'name': {'def': 'Standard'}, 'levels': {'def': 'normal,schwer,ultra'}, 'set': {'multi': True}, 'variant': {'def': ''}, 'probe': {'def': 300, 'num': True}, 'seeds': {'def': 3, 'num': True},
    'hp-schwach': {'def': 30, 'num': True}, 'fit-muede': {'def': 5, 'num': True}, 'bis': {'def': '07:00'}, 'tag': {'def': 'j-abend'}, 'exe': {'def': ''}, 'out': {'def': ''}, 'stages': {'def': '1,2,3,4,5'}
})
exe = C.findExe(opt['exe'] or None)
date = C.today()
outDir = os.path.abspath(opt['out']) if opt['out'] else os.path.join(C.OUT_DIR, date + '-' + opt['tag'])
C.mkdirp(outDir)
base = (B.VARIANTS[opt['variant']]['sets'] if opt['variant'] else []) + opt['set']
levels = opt['levels'].split(',')
stagesWanted = [C.jsNumber(x) for x in opt['stages'].split(',')]
STAGE_NAMES = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
f = C.fmt
safe = re.sub(r'\W+', '_', opt['name'], flags=re.ASCII)
bh, bm = [C.jsNumber(x) for x in opt['bis'].split(':')]
DUR = ((bh * 60 + bm) - 18 * 60 + 1440) % 1440   # Minuten ab 18:00
CHECK = [c for c in [19 * 60, 20 * 60, 21 * 60, 22 * 60, 23 * 60, 24 * 60 + 7 * 60] if c - 18 * 60 <= DUR + 1]


def roundHalfDown(x):
    return math.ceil(x - 0.5)


def runOne(level, stage, sc, unr, replicate):
    for attempt in range(40):
        seed = replicate * 100 + attempt + 1
        con = Con(exe, {'sets': base + ['schlaf.unruhig_nickerchen=' + Str(unr)]})
        try:
            try:
                d = S.prepare(con, {'stage': stage, 'level': level, 'seed': seed, 'phase': 'abend', 'haeufchen': sc['h'], 'nap': sc['nap']})
            except RuntimeError as e:
                if re.search(r'tot', str(e)):
                    continue
                raise
            if not d['haeufchenOk'] or (sc['nap'] and not d.get('napOk')):
                continue
            for k in ['hp', 'satt', 'fit', 'spass', 'hyg']:
                con.must('set ' + k + ' ' + toFixed(sc[k], 2))
            st = con.must('get')
            r = {'seed': seed, 'hpMin': st['hp'], 'hpMinAt': 0, 'check': {}, 'modeAt': {}, 'nap21_23': 0, 'death': None, 'cause': None, 'startModus': st['modus'], 'startLicht': st['licht']}
            for t in range(1, DUR + 1):
                st = con.cmd('time run 1')
                if not st['ok']:
                    r['error'] = st['raw']
                    break
                if st['hp'] < r['hpMin']:
                    r['hpMin'] = st['hp']
                    r['hpMinAt'] = t
                ab = 18 * 60 + t
                if ab in CHECK:
                    r['check'][ab] = st['hp']
                    r['modeAt'][ab] = st['modus']
                if ab >= 21 * 60 and ab < 23 * 60 and st['modus'] == 2:
                    r['nap21_23'] += 1
                if st.get('tot'):
                    r['death'] = t
                    if 'ursache' in st:
                        r['cause'] = st['ursache']
                    else:
                        del r['cause']   # JSON.stringify laesst undefined weg
                    r['hpMin'] = min(r['hpMin'], st['hp'])
                    break
            r['end'] = {k: st[k] for k in ['hp', 'satt', 'fit', 'spass', 'hyg', 'krank', 'modus', 'haeufchen'] if k in st}
            return r
        finally:
            con.close()
    return {'failed': True}


def main():
    t0 = C.nowMs()
    res = {'name': opt['name'], 'sets': base, 'exe': exe, 'levels': {}}
    md = ('# Abend-Lücke 18:00 bis ' + opt['bis'] + ', Licht an, keine Aktion: ' + opt['name'] + '\n\nexe ' + B.exeHash(exe) + '; Abendstand aus ' + Str(opt['probe']) + ' Beispiel-Leben (Seeds 1-' + Str(opt['probe']) +
          ', Profil normal, alle Tage, nach 17:59); ' + Str(opt['seeds']) + ' Konsolen-Läufe je Zelle; Zufallskrankheit aus; schwacher Stand HP ' + Str(opt['hp-schwach']) +
          '. `--set`: ' + (' '.join(base) if len(base) else '(Standardwerte der exe)') + '\n\n')
    for level in levels:
        rows = S.sampleStates(exe, base, level, 'normal', opt['probe'], 1079, {})
        C.writeFile(os.path.join(outDir, 'abend_' + safe + '_' + level + '_stand.json'), jdumps(rows))
        summ = S.summarize(rows)
        md += '## Stufe ' + level + '\n\n### Abendstand nach 17:59 (' + Str(len(rows)) + ' Zustände)\n\n'

        def line(k):
            o = summ[k]

            def q(v):
                return f(o['med'][v], 1) + ' (' + f(o['q25'][v], 1) + ')'
            return [STAGE_NAMES[k], o['n'], q('hp'), q('satt'), q('fit'), q('spass'), q('hyg'), f(o['med']['h'], 1) + ' (' + f(o['q75']['h'], 1) + ')', o['krank'], '/'.join(Str(x) for x in o['mode'][:3]), o['lamp']]
        md += C.mdTable(['Lebensstufe', 'n', 'HP med (25 %)', 'Satt med (25 %)', 'Fit med (25 %)', 'Spaß med (25 %)', 'Hyg med (25 %)', 'Häufchen med (75 %)', 'krank n', 'Modus wach/Nachtschlaf/Nickerchen', 'Licht an'],
                        [line(k) for k in summ]) + '\n'
        table = []
        res['levels'][level] = {'stand': summ, 'cells': []}
        for stage in stagesWanted:
            sm = summ.get(stage)
            if not sm:
                continue

            def mk(name, bs, hp, fit, nap, sm=sm):
                return {'name': name, 'hp': hp, 'satt': bs['satt'], 'fit': fit, 'spass': bs['spass'], 'hyg': bs['hyg'],
                        'h': roundHalfDown(sm['med']['h']) if bs is sm['med'] else math.ceil(sm['q75']['h']), 'nap': nap}
            hs = opt['hp-schwach']
            fm = opt['fit-muede']
            scs = [
                mk('typisch', sm['med'], sm['med']['hp'], sm['med']['fit'], False),
                mk('typisch, müde (Fit ' + Str(fm) + ') wach', sm['med'], sm['med']['hp'], fm, False),
                mk('typisch, im Nickerchen (Fit ' + Str(fm) + ')', sm['med'], sm['med']['hp'], fm, True),
                mk('schwach (HP ' + Str(hs) + ')', sm['q25'], hs, sm['q25']['fit'], False),
                mk('schwach (HP ' + Str(hs) + '), müde (Fit ' + Str(fm) + ') wach', sm['q25'], hs, fm, False),
                mk('schwach (HP ' + Str(hs) + '), im Nickerchen (Fit ' + Str(fm) + ')', sm['q25'], hs, fm, True)
            ]
            for sc in scs:
                cellRes = {}
                for unr in [1, 0]:
                    runs = [runOne(level, stage, sc, unr, r) for r in range(int(opt['seeds']))]
                    ok = [r for r in runs if not r.get('failed')]
                    cellRes[unr] = {'n': len(ok), 'failed': len(runs) - len(ok), 'dead': len([r for r in ok if r['death'] is not None]), 'runs': ok}
                cellRes = {0: cellRes[0], 1: cellRes[1]}   # JavaScript ordnet ganzzahlige Objektschluessel aufsteigend
                res['levels'][level]['cells'].append({'stage': stage, 'scenario': sc, 'cellRes': cellRes})
                for unr in [1, 0]:
                    c = cellRes[unr]

                    def med(fn, c=c):
                        return C.quantile([fn(r) for r in c['runs']], 0.5)

                    def chkOne(t, c=c):
                        v = [r['check'][t] for r in c['runs'] if r['check'].get(t) is not None]
                        return f(C.quantile(v, 0.5), 0) if len(v) else '†'
                    chk = [chkOne(t) for t in CHECK]
                    table.append([STAGE_NAMES[stage], sc['name'], '/'.join(f(sc[v], 1) for v in ['hp', 'satt', 'fit', 'spass', 'hyg']) + ' H' + Str(sc['h']), unr,
                                  Str(c['n']) + (' (+' + Str(c['failed']) + ' ohne Treffer)' if c['failed'] else ''), c['dead'],
                                  ' / '.join(chk), f(med(lambda r: r['hpMin']), 1),
                                  f(med(lambda r: 18 + r['death'] / 60 if r['death'] is not None else NAN), 1) + ' Uhr' if c['dead'] else '-', f(med(lambda r: r['nap21_23']), 0)])
            print(level + ' ' + STAGE_NAMES[stage] + ' fertig (' + Str(C.nowMs() - t0) + ' ms)')
        md += '### HP-Verlauf (Median über die Läufe; † = vor diesem Zeitpunkt tot)\n\n'
        md += C.mdTable(['Lebensstufe', 'Szenario', 'Start HP/Satt/Fit/Spaß/Hyg', 'unruhig_nickerchen', 'Läufe', 'Tote', 'HP ' + ' / '.join(Str(math.floor(t / 60) % 24) + ':00' for t in CHECK),
                         'HP-Minimum', 'Tod (Median)', 'Min im Nickerchen 21-23'], table) + '\n'
    C.writeFile(os.path.join(outDir, 'abend_' + safe + '.md'), md)
    C.writeFile(os.path.join(outDir, 'abend_' + safe + '.json'), jdumps(res))
    print(md)
    print('fertig in ' + Str(C.nowMs() - t0) + ' ms')


main()
