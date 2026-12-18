"""Lebenslauf ohne Pflege: was passiert nach der Ei-Wahl, wenn niemand eine Taste drueckt (Konsole pflege_sim --console, bitgleich zum Geraet).

  python helper/analysis/lebenslauf.py [--seed 1] [--stufe normal] [--uhr 10:00] [--max 4320] [--tag lebenslauf-s1] [--exe pfad]
       [--voll 360] [--set pfad=wert ...]

Ablauf: fmt dez, evt on, start seed=.. stufe=.. uhr=.., dann minutenweise "time run 1" (bis Tod/Lebensende/--max Minuten); nach jeder Minute
"get mangel", "get mangel_stark", "get uhr", "get tag". Jede AENDERUNG von Stufe, Modus, krank, Haeufchen, Lampe, Maengeln (Hunger, Muedigkeit,
Langeweile, Haeufchen, Schmutz; schwach = Flag aktiv, stark = starke Zone) und Geraetebild (lookOf aus src/core/pet/from_game.cpp, ohne Overlays)
sowie jedes #evt wird als Ereigniszeile ausgegeben. Echtzeit nach Ei-Wahl bei Faktor 1: (Spielminute+1) x 60 s.
Ausgabe (out/<datum>-<tag>/): lebenslauf_voll.md/.csv (alle Aenderungen), lebenslauf_kurz.md (--voll Minuten komplett, danach nur Stufe, Modus,
krank, Haeufchen, Bildwechsel, Tod), pro_minute.csv (Zustand jeder Minute), evt_roh.txt (alle #evt-Zeilen), befehle.txt (Konsolenbefehle).
Das Geraetebild: minute<0 EGG; tot DEAD_GHOST; Lebensende DEAD_ANGEL; Stufe 0 EGG; Nachtschlaf/Nickerchen SLEEPING; krank SICK; Hunger HUNGRY;
Muedigkeit TIRED; Schmutz DIRTY; Langeweile BORED; sonst NORMAL (Haeufchen ohne Bild).
"""
import datetime
import os
import sys

import common as C
from simcon import Con

opt = C.parseArgs(sys.argv[1:], {
    'seed': {'def': 1, 'num': True}, 'stufe': {'def': 'normal'}, 'uhr': {'def': '10:00'}, 'max': {'def': 4320, 'num': True},
    'tag': {'def': 'lebenslauf-s1'}, 'exe': {'def': ''}, 'voll': {'def': 360, 'num': True}, 'set': {'multi': True},
})
MODES = {0: 'wach', 1: 'Nachtschlaf', 2: 'Nickerchen', 3: 'Betreuung', 4: 'Ei'}
STAGES = {0: 'Ei', 1: 'Baby', 2: 'Kind', 3: 'Teen', 4: 'Erwachsen', 5: 'Alt'}
CAUSES = {0: 'Verhungern', 1: 'Muedigkeit', 2: 'Langeweile', 3: 'Haeufchen', 4: 'Schmutz', -1: '-'}
DEF = ['Hunger', 'Muedigkeit', 'Langeweile', 'Haeufchen', 'Schmutz']
LOOK = {0: 'EGG'}


def look(s, dead, ende, minute):
    if minute < 0:
        return 'EGG'
    if dead:
        return 'DEAD_GHOST'
    if ende:
        return 'DEAD_ANGEL'
    if s['stufe'] == 0:
        return 'EGG'
    if s['modus'] in (1, 2):
        return 'SLEEPING'
    if s['krank']:
        return 'SICK'
    m = s['mangel']
    if m & 1:
        return 'HUNGRY'
    if m & 2:
        return 'TIRED'
    if m & 16:
        return 'DIRTY'
    if m & 4:
        return 'BORED'
    return 'NORMAL'


def hms(sec):
    return '%d:%02d:%02d' % (sec // 3600, sec % 3600 // 60, sec % 60)


def defs(m):
    return ','.join(DEF[i] for i in range(5) if m >> i & 1) or '-'


exe = C.findExe(opt.exe or None)
con = Con(exe, {'sets': list(opt.set or [])})
cmds = []


def run(line):
    cmds.append(line)
    d = con.cmd(line)
    if not d['ok']:
        raise RuntimeError(line + ' -> ' + d['raw'])
    return d


def getv(name):
    return run('get ' + name)[name]


t0 = datetime.datetime.now()
run('fmt dez')
run('evt on')
st = run('start seed=%d stufe=%s uhr=%s' % (opt.seed, opt.stufe, opt.uhr))
print('start:', st['raw'], file=sys.stderr)
enden = st['enden']
prev = None
rows = []      # (minute, uhr, tag, [(kat, text)], look, werte)
pm = []        # pro Minute
evtRaw = []
final = ''
for i in range(int(opt.max)):
    d = run('time run 1')
    for l in d['_evt']:
        evtRaw.append(l)
    minute = d['min']
    s = {'stufe': d['stufe'], 'modus': d['modus'], 'krank': d['krank'], 'hauf': d['haeufchen'], 'licht': d['licht']}
    s['mangel'] = int(str(getv('mangel')), 16)
    s['stark'] = int(str(getv('mangel_stark')), 16)
    uhr = getv('uhr')
    tag = getv('tag')
    dead = d['tot'] == 1
    stop = d['stop']
    ende = stop == 'ende'
    lk = look(s, dead, ende, minute)
    items = []
    for l in d['_evt']:
        p = l.split()
        if len(p) >= 3 and p[0] == '#evt':
            name = p[2]
            val = ' '.join(p[3:])
            kat = {'schlupf': 'STUFE', 'stufe': 'STUFE', 'haeufchen': 'HAUF', 'krank': 'KRANK', 'nickerchen': 'MODUS', 'nachtschlaf': 'MODUS',
                   'tod': 'TOD', 'engel': 'TOD'}.get(name, 'EVT')
            items.append((kat, '#evt ' + name + (' ' + val if val else '')))
    if prev is None:
        items.append(('STUFE', 'Start: Stufe %s, Modus %s' % (STAGES[s['stufe']], MODES[s['modus']])))
    else:
        if s['stufe'] != prev['stufe']:
            items.append(('STUFE', 'Stufe %s -> %s' % (STAGES[prev['stufe']], STAGES[s['stufe']])))
        if s['modus'] != prev['modus']:
            items.append(('MODUS', 'Modus %s -> %s' % (MODES[prev['modus']], MODES[s['modus']])))
        if s['krank'] != prev['krank']:
            items.append(('KRANK', 'krank ' + ('JA' if s['krank'] else 'nein')))
        if s['hauf'] != prev['hauf']:
            items.append(('HAUF', 'Haeufchen %d -> %d' % (prev['hauf'], s['hauf'])))
        if s['licht'] != prev['licht']:
            items.append(('LICHT', 'Lampe ' + ('an' if s['licht'] else 'aus')))
        if s['mangel'] != prev['mangel']:
            items.append(('MANGEL', 'Mangel %s -> %s' % (defs(prev['mangel']), defs(s['mangel']))))
        if s['stark'] != prev['stark']:
            items.append(('MANGEL', 'stark %s -> %s' % (defs(prev['stark']), defs(s['stark']))))
        if lk != prev['look']:
            items.append(('BILD', 'Bild %s -> %s' % (prev['look'], lk)))
    if dead:
        items.append(('TOD', 'TOD, Ursache %s (%s)' % (d['ursache'], CAUSES.get(d['ursache'], '?'))))
    if ende and not dead:
        items.append(('TOD', 'Lebensende als Engel'))
    s['look'] = lk
    prev = s
    pm.append([minute, hms((minute + 1) * 60), uhr, tag, s['stufe'], s['modus'], s['krank'], s['hauf'], s['licht'], hex(s['mangel']), hex(s['stark']),
               lk, d['hp'], d['satt'], d['fit'], d['spass'], d['hyg']])
    if items:
        rows.append((minute, uhr, tag, items, lk, (d['hp'], d['satt'], d['fit'], d['spass'], d['hyg'])))
    if dead or ende:
        final = d['raw'] + '\n' + 'stop=' + str(stop)
        break
else:
    final = 'Limit %d Minuten erreicht, Tier lebt' % opt.max
con.close()
secs = (datetime.datetime.now() - t0).total_seconds()


def fmtrow(r, kats=None):
    minute, uhr, tag, items, lk, w = r
    its = [t for k, t in items if kats is None or k in kats]
    if not its:
        return None
    return [minute, hms((minute + 1) * 60), '%s, Tag %s' % (uhr, tag), '; '.join(its), lk,
            '/'.join(str(int(C.jsRound(x))) for x in w)]


HEAD = ['Spielminute', 'Echtzeit (Faktor 1)', 'Spieluhr, Tag', 'Ereignis', 'Bild danach', 'HP/Satt/Fit/Spass/Hyg']
KURZ = {'STUFE', 'MODUS', 'KRANK', 'HAUF', 'BILD', 'TOD'}
full = [fmtrow(r) for r in rows]
kurz = []
for r in rows:
    f = fmtrow(r, None if r[0] < opt.voll else KURZ)
    if f:
        kurz.append(f)
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', datetime.date.today().strftime('%Y-%m-%d') + '-' + opt.tag)
C.mkdirp(out)
hdr = 'Seed %d, Stufe %s, Start-Uhr %s, enden=%s, max %d min. Spieluhr/Tag laut Konsole (get uhr/tag, Tag 0-basiert).\n\n' % (
    opt.seed, opt.stufe, opt.uhr, ','.join(str(x) for x in enden.split(',')) if isinstance(enden, str) else enden, opt.max)
with open(os.path.join(out, 'lebenslauf_voll.md'), 'w', encoding='utf-8', newline='\n') as f:
    f.write(hdr + C.mdTable(HEAD, full) + '\nEnde: ' + final + '\n')
with open(os.path.join(out, 'lebenslauf_kurz.md'), 'w', encoding='utf-8', newline='\n') as f:
    f.write(hdr + 'Bis Spielminute %d alle Ereignisse, danach nur Stufe, Modus, krank, Haeufchen, Bildwechsel, Tod.\n\n' % opt.voll + C.mdTable(HEAD, kurz) + '\nEnde: ' + final + '\n')
with open(os.path.join(out, 'lebenslauf_voll.csv'), 'w', encoding='utf-8', newline='\n') as f:
    f.write(C.csvLine(HEAD) + '\n' + '\n'.join(C.csvLine(r) for r in full) + '\n')
with open(os.path.join(out, 'pro_minute.csv'), 'w', encoding='utf-8', newline='\n') as f:
    f.write(C.csvLine(['minute', 'echtzeit', 'uhr', 'tag', 'stufe', 'modus', 'krank', 'haeufchen', 'licht', 'mangel', 'mangel_stark', 'bild',
                       'hp', 'satt', 'fit', 'spass', 'hyg']) + '\n' + '\n'.join(C.csvLine(r) for r in pm) + '\n')
with open(os.path.join(out, 'evt_roh.txt'), 'w', encoding='utf-8', newline='\n') as f:
    f.write('\n'.join(evtRaw) + '\n')
with open(os.path.join(out, 'befehle.txt'), 'w', encoding='utf-8', newline='\n') as f:
    f.write('\n'.join(cmds[:4]) + '\n# danach je Minute: time run 1, get mangel, get mangel_stark, get uhr, get tag (%d Befehle gesamt)\n' % len(cmds))
print('fertig: %d Minuten, %d Ereigniszeilen (voll), %d (kurz), %.1f s, Ordner %s' % (len(pm), len(full), len(kurz), secs, out))
print(final)
