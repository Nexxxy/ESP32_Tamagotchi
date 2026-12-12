"""Trace-Kennzahlen der Balancing-Runde (nicht im Aggregat der exe): Anteil der Lebenszeit mit HP < Schwelle und
Haeufchen beim ersten Blick des Tages.

  uv run --project helper/analysis helper/analysis/balancing_trace.py --variants E0,E3_G [--lives 100] [--seed 1] [--thr own|80,60,50]
       [--out ordner] [--tag balancing] [--exe pfad]

Quelle: traces.first (Lauf 0) von pflege_sim.exe; je Aufruf --runs 10 --seed <s> --level alle -> 9 Beispiel-Leben (3 Stufen x 3
Profile). Seeds seed..seed+lives-1 ergeben `lives` Leben je Stufe x Profil. Das sind ANDERE Leben als die N Laeufe des Seeds
(seedFor hasht Seed und Laufnummer). Definitionen:
  HP-Anteil     Minuten mit hp[i] < Schwelle / Lebensminuten (ab Ende des Eis bis Lebensende, einschliesslich Schlaf und Betreuung;
                Todes-Minute mit HP 0 eingerechnet), gepoolt ueber alle Leben; "own" = aktionen.spielen_ab_hp der Variante.
  Erster Blick  erste Minute eines Kalendertags mit Aktionscode 0-8 (Aktion oder Draufschauen, auch Abgabe/Abholung) im Abschnitt
                "morgen_ab" <= Minute des Tages < "nacht_ab" (der Blick vor Morgen ab oder nachts zaehlt nicht).
  Haeufchen     Zahl der Haeufchen mit Beginn <= i <= Ende (Ende = Minute der Entfernung; ein im selben Blick entferntes
                Haeufchen zaehlt noch mit; nie entfernte Haeufchen haben Ende = Lebensende).
  Tage          nur Tage, an denen das Tier lebt und es ab "morgen_ab" einen solchen Blick gab.
"""
import math
import os
import re
import sys

import balancing as B
import common as C
from common import Args, S, div, jdumps, jsJoin, nowMs

opt = C.parseArgs(sys.argv[1:], {
    'variants': {'def': 'E0,E3_G'}, 'lives': {'def': 100, 'num': True}, 'seed': {'def': 1, 'num': True}, 'thr': {'def': 'own'}, 'out': {'def': ''},
    'tag': {'def': 'balancing'}, 'exe': {'def': ''}
})
t0 = nowMs()
exe = C.findExe(opt.exe or None)
hash_ = B.exeHash(exe)
date = C.today()
outDir = os.path.abspath(opt.out) if opt.out else os.path.join(C.OUT_DIR, date + '-' + opt.tag)
C.mkdirp(outDir)
variants = B.variantsOf(opt.variants)
f = C.fmt


# Kontroll-Blicke in der Nacht (Runde 3, profile.*.verhalten.nacht_licht). Aus dem Trace abgeleitet (die exe zaehlt sie nicht):
#   Licht-an bei Nachtschlaf  Licht-an-Aktion (Code 5) in Minute i mit Lampe aus in i-1 und Modus Nachtschlaf (1) in i-1 oder i.
#                   Das Morgen-Ritual (licht_morgen) macht dasselbe, sobald das Kind ab morgen_ab schaut (Tier schlaeft oft noch bis 7:00+).
#   Kontroll-Blick  (verifiziert) Licht-an bei Nachtschlaf UND Lampe wieder aus innerhalb von 10 Minuten (Licht-aus des Kindes,
#                   nightLightOff). Nur diese zaehlen als Kontroll-Blicke. Das Morgen-Ritual laesst die Lampe an.
#   Unverifiziert   Licht-an bei Nachtschlaf, Lampe bleibt > 10 Minuten an. Licht-Regel: das Kind kann die Lampe ausschalten ab
#                   licht_aus_ab bis taghell_ab (8:00, Konzept; vor dem Umbau nur bis schonzeit_bis 7:00); Kontroll-Blicke gibt es nur
#                   in der Schonzeit (bis schonzeit_bis 7:00), ihr Licht-aus (1-3 Minuten spaeter) liegt damit immer im Licht-Fenster,
#                   "Licht bleibt ueber das Ende der Schonzeit an" kommt bei einem Kontroll-Blick nicht mehr vor. Lampe bleibt an =
#                   Morgen-Ritual. "morgen" = Start in [morgen_ab, taghell_ab) (Morgen-Ritual; Kontroll-Blicke gehoeren hier nicht hin),
#                   davon "spaet" = Start in den letzten 6 Minuten vor schonzeit_bis (Kennzahl aus Runde 3 beibehalten, damit vergleichbar;
#                   zaehlt jetzt nur noch Morgen-Ritual), "sonst" = alle uebrigen Startzeiten (nach taghell_ab bzw. vor morgen_ab).
#   Nacht           Kalendernacht (Fenster ab schonzeit_ab), in der das Tier mindestens eine Minute im Nachtschlaf war.
#   mit Medizin     im selben Blick auch Aktionscode 4 in Minute i.
#   Licht-Dauer     Minuten von i bis zur ersten Minute mit Lampe aus.
#   Aufgewacht      Modus != Nachtschlaf in einer Minute m mit i <= m <= min(Lampe-aus-Minute, i+60) (Modus in i-1 war Nachtschlaf).
#                   Natuerliches Aufwachen ist nicht trennbar; "frueh" = Blick-Start vor 6:00 oder ab schonzeit_ab (davon wenig beruehrt).
def nightAnalyse(t, cfg, a):
    sc = cfg['schlaf']
    st = t['startMin']
    length = t['len']
    state = t['state']
    ab = sc['schonzeit_ab']
    bis = sc['schonzeit_bis']
    morgenAb = cfg['tagesabschnitte']['morgen_ab']
    taghell = sc['taghell_ab']

    def mode(i):
        return state[i] & 7

    def lamp(i):
        return (state[i] & 8) != 0

    def modOf(i):
        return (st + i) % 1440

    def nid(i):
        return math.floor((st + i - ab) / 1440)

    nights = set()
    for i in range(t['ends'][0], length):
        if mode(i) == 1:
            nights.add(nid(i))
    a['nights'] += len(nights)
    byMin = {}
    acts = t['acts']
    for q in range(0, len(acts), 2):
        m = acts[q]
        byMin.setdefault(m, []).append(acts[q + 1])
    nightsWithLook = set()
    for i, codes in byMin.items():
        if i < 1 or i >= length or 5 not in codes:
            continue
        if lamp(i - 1) or not lamp(i):
            continue
        if not (mode(i - 1) == 1 or mode(i) == 1):
            continue
        med = 4 in codes
        off = i + 1
        while off < length and lamp(off):
            off += 1
        dur = off - i
        woke = False
        m = i
        while m <= off and m <= i + 60 and m < length:
            if mode(m) != 1:
                woke = True
            m += 1
        mo = modOf(i)
        if dur > 10:   # unverifiziert (Lampe bleibt an: Morgen-Ritual; Kontroll-Blicke schalten im Licht-Fenster bis taghell_ab wieder aus)
            if mo >= morgenAb and mo < taghell:
                a['ambMorgen'] += 1
                if mo >= bis - 6 and mo < bis:
                    a['ambSpaet'] += 1
                    if woke:
                        a['ambSpaetWoke'] += 1
            else:
                a['ambSonst'] += 1
            continue
        a['looks'] += 1
        nightsWithLook.add(nid(i))
        if med:
            a['med'] += 1
        if woke:
            a['woke'] += 1
            if med:
                a['wokeMed'] += 1
            if mo < 360 or mo >= ab:
                a['wokeEarly'] += 1
        a['durHist'][0 if dur == 1 else 1 if dur == 2 else 2 if dur == 3 else 3] += 1
        a['durSum'] += dur
    a['nightsLook'] += len(nightsWithLook)


def analyse(t, cfg, thrs, acc):
    nightAnalyse(t, cfg, acc['night'])
    ends = t['ends']
    length = t['len']
    startMin = t['startMin']
    from_ = ends[0]
    acc['lives'] += 1
    acc['minutes'] += length - from_
    for k, th in enumerate(thrs):
        c = 0
        hp = t['hp']
        for i in range(from_, length):
            if hp[i] < th:
                c += 1
        acc['below'][k] += c
    # erster Blick je Kalendertag
    ta = cfg['tagesabschnitte']
    poops = []
    for q in range(0, len(t['poops']), 2):
        poops.append([t['poops'][q], t['poops'][q + 1]])
    seenDay = set()
    acts = t['acts']
    for q in range(0, len(acts), 2):
        i = acts[q]
        code = acts[q + 1]
        if code > 8:
            continue
        abs_ = startMin + i
        mod = abs_ % 1440
        day = (abs_ - mod) / 1440
        if mod < ta['morgen_ab'] or mod >= ta['nacht_ab'] or day in seenDay:
            continue
        seenDay.add(day)
        n = 0
        for p in poops:
            if p[0] <= i and p[1] >= i:
                n += 1
        acc['days'] += 1
        acc['poopSum'] += n
        acc['poopHist'][min(n, 4)] += 1
        if n > acc['poopMax']:
            acc['poopMax'] = n


out = []
for v in variants:
    tv = nowMs()
    acc = Args()
    thrs = None if opt.thr == 'own' else [C.jsNumber(x) for x in opt.thr.split(',')]
    thrList = thrs
    for k in range(int(opt.lives)):
        seed = opt.seed + k
        r = C.runSim(exe, C.simArgs({'runs': 10, 'seed': seed, 'level': 'alle', 'sets': v['sets']}))
        j = r['json']
        if j.get('errors') or j.get('warnings'):
            raise RuntimeError('exe meldet: ' + jdumps([j.get('errors'), j.get('warnings')]))
        if not thrList:
            thrList = [j['config']['aktionen']['spielen_ab_hp']]
        for l in j['levels']:
            for p in j['profiles']:
                key = B.LEVELS[l] + '/' + p
                if key not in acc:
                    acc[key] = Args(lives=0, minutes=0, below=[0 for _ in thrList], days=0, poopSum=0, poopHist=[0, 0, 0, 0, 0], poopMax=0,
                                    night=Args(nights=0, nightsLook=0, looks=0, med=0, woke=0, wokeMed=0, wokeEarly=0, ambMorgen=0, ambSpaet=0, ambSpaetWoke=0, ambSonst=0, durHist=[0, 0, 0, 0], durSum=0))
                analyse(j['byLevel'][S(l)][p]['traces']['first'], j['config'], thrList, acc[key])
    print('  ' + v['id'] + ' ' + S(nowMs() - tv) + ' ms (' + S(opt.lives) + ' Aufrufe)')
    out.append({'v': v, 'thrList': thrList, 'acc': acc, 'ms': nowMs() - tv})

md = '# Trace-Kennzahlen (Beispiel-Leben, Seeds ' + S(opt.seed) + '..' + S(opt.seed + opt.lives - 1) + ')\n\n'
md += 'Je Zelle ' + S(opt.lives) + ' Leben (traces.first je Aufruf), exe sha256 ' + hash_ + '. Definitionen siehe Kopf von balancing_trace.py.\n\n'
HEAD = ['Variante'] + [l + ' ' + p for l in B.LEVELS for p in B.PROFILES]
cols = [l + '/' + p for l in B.LEVELS for p in B.PROFILES]
md += '## Anteil der Lebenszeit mit HP < Schwelle (%)\n\n'
rowsHp = []
for o in out:
    for k, th in enumerate(o['thrList']):
        rowsHp.append([o['v']['id'] + ' (HP < ' + S(th) + ')'] + [f(div(100 * o['acc'][c]['below'][k], o['acc'][c]['minutes']), 1) for c in cols])
md += C.mdTable(HEAD, rowsHp) + '\n'
md += '## Häufchen beim ersten Blick des Tages (Mittel je Tag; Verteilung 0/1/2/3/4+ in %; n Tage)\n\n'


def poopCell(o, c):
    a = o['acc'][c]
    return f(div(a['poopSum'], a['days']), 2) + ' [' + jsJoin([f(div(100 * h, a['days']), 0) for h in a['poopHist']], '/') + '] n=' + S(a['days']) if a['days'] else 'n=0'


md += C.mdTable(HEAD, [[o['v']['id']] + [poopCell(o, c) for c in cols] for o in out]) + '\n'


def pct(a, b):
    return f(div(100 * a, b), 1) if b else '-'


md += '## Kontroll-Blicke in der Nacht: Blicke je Nacht (Anteil Nächte mit Blick %; n Nächte)\n\n'


def nightCell(o, c):
    n = o['acc'][c]['night']
    return f(div(n['looks'], n['nights']), 2) + ' (' + pct(n['nightsLook'], n['nights']) + ' %; n=' + S(n['nights']) + ')' if n['nights'] else 'n=0'


md += C.mdTable(HEAD, [[o['v']['id']] + [nightCell(o, c) for c in cols] for o in out]) + '\n'
md += '## Kontroll-Blicke: aufgewacht (Anzahl/Blicke = %; davon Blick mit Medizin: aufgewacht/Blicke; Blick-Start vor 6:00 oder ab Schonzeit: aufgewacht)\n\n'


def wokeCell(o, c):
    n = o['acc'][c]['night']
    return S(n['woke']) + '/' + S(n['looks']) + ' = ' + pct(n['woke'], n['looks']) + ' % (Med ' + S(n['wokeMed']) + '/' + S(n['med']) + '; früh ' + S(n['wokeEarly']) + ')' if n['looks'] else '0 Blicke'


md += C.mdTable(HEAD, [[o['v']['id']] + [wokeCell(o, c) for c in cols] for o in out]) + '\n'
md += '## Licht an bei Nachtschlaf, Lampe bleibt > 10 Minuten an (Morgen-Ritual; Kontroll-Blicke schalten im Licht-Fenster bis Taghell 8:00 wieder aus): morgen (morgen_ab bis Taghell) / davon spät (letzte 6 Min. vor Ende der Schonzeit 7:00; davon aufgewacht) / sonst -- Anzahl\n\n'


def ambCell(o, c):
    n = o['acc'][c]['night']
    return S(n['ambMorgen']) + ' / ' + S(n['ambSpaet']) + ' (' + S(n['ambSpaetWoke']) + ') / ' + S(n['ambSonst'])


md += C.mdTable(HEAD, [[o['v']['id']] + [ambCell(o, c) for c in cols] for o in out]) + '\n'
md += '## Kontroll-Blicke: Licht-Dauer bis Lampe aus, Verteilung 1/2/3/4-10 Minuten (Anzahl), mittlere Dauer\n\n'


def durCell(o, c):
    n = o['acc'][c]['night']
    return '[' + jsJoin(n['durHist'], '/') + '] Ø ' + f(div(n['durSum'], n['looks']), 2) + ' min' if n['looks'] else '0 Blicke'


md += C.mdTable(HEAD, [[o['v']['id']] + [durCell(o, c) for c in cols] for o in out]) + '\n'
md += '## Lebensminuten je Zelle (Nenner)\n\n'
md += C.mdTable(HEAD, [[o['v']['id']] + [o['acc'][c]['minutes'] for c in cols] for o in out]) + '\n'
tag = re.sub(r'[^A-Za-z0-9_,]', '', opt.variants).replace(',', '+')
C.writeFile(os.path.join(outDir, 'trace_' + tag + '.md'), md)
C.writeFile(os.path.join(outDir, 'trace_' + tag + '.json'), jdumps({'exeSha256': hash_, 'lives': opt.lives, 'seed': opt.seed, 'thr': opt.thr,
                                                                     'variants': [{'id': o['v']['id'], 'sets': o['v']['sets'], 'thr': o['thrList'], 'ms': o['ms'], 'cells': o['acc']} for o in out]}, 1))
print(md)
print('fertig in ' + S(nowMs() - t0) + ' ms -> ' + outDir)
