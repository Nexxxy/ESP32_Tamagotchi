"""Kompakt-Uebersicht je Variante (eine Zeile) aus metrics.csv der Balancing-Runde (+ optional trace_<x>.json).

  uv run --project helper/analysis helper/analysis/balancing_kompakt.py --dir out/2026-12-11-balancing-r3 [--trace trace_R3.json] [--out datei.md]

Spalten: Sterberate % Profil normal (N/S/U), Engel Profil aktiv (N/S/U, von Laeufen), Engel Profil normal, Sterberate % aktiv,
Pflege-min/Tag aktiv und normal (je N/S/U), Blicke je Tag aktiv/normal (Stufe Normal), Krankheiten; mit --trace: Anteil HP < Schwelle
(Profil normal, N/S/U) und Haeufchen beim ersten Blick (Profil normal, N/S/U).
"""
import os
import sys

import balancing as B
import common as C
from common import S, div, jsJoin

opt = C.parseArgs(sys.argv[1:], {'dir': {'def': ''}, 'trace': {'def': ''}, 'out': {'def': ''}})
if not opt.dir:
    print('--dir fehlt', file=sys.stderr)
    sys.exit(1)
dir_ = opt.dir if os.path.isabs(opt.dir) else os.path.abspath(os.path.join(C.HERE, opt.dir))
f = C.fmt


def num(s):
    return C.jsNumber(S(s).replace(',', '.', 1))


rows = C.readCsv(os.path.join(dir_, 'metrics.csv'))
ids = list(dict.fromkeys(r['variante'] for r in rows))


def get(id_, l, p):
    for r in rows:
        if r['variante'] == id_ and r['level'] == l and r['profile'] == p:
            return r
    return None


def three(id_, p, fn):
    return jsJoin([fn(get(id_, l, p)) for l in B.LEVELS], ' / ')


tr = None
if opt.trace:
    tr = C.jloads(C.readFile(os.path.join(dir_, opt.trace)))


def trv(id_):
    if not tr:
        return None
    for v in tr['variants']:
        if v['id'] == id_:
            return v
    return None


head = ['Variante', 'Sterberate % normal N/S/U', 'Sterberate % aktiv N/S/U', 'Engel aktiv N/S/U (von ' + (S(rows[0]['runs']) if rows else '?') + ')', 'Engel normal N/S/U',
        'Pflege-min/Tag aktiv N/S/U', 'Pflege-min/Tag normal N/S/U', 'Blicke/Tag aktiv / normal (Normal)', 'Krankheiten/Leben normal N/S/U']
if tr:
    head += ['HP<Schwelle % normal N/S/U', 'Häufchen 1. Blick normal N/S/U', 'Kontroll-Blicke/Nacht aktiv (Normal)']
table = []
for id_ in ids:
    r = [id_, three(id_, 'normal', lambda x: f(num(x['deathRate']), 1)), three(id_, 'aktiv', lambda x: f(num(x['deathRate']), 1)), three(id_, 'aktiv', lambda x: x['angels']), three(id_, 'normal', lambda x: x['angels']),
         three(id_, 'aktiv', lambda x: f(num(x['minPerDay']), 1)), three(id_, 'normal', lambda x: f(num(x['minPerDay']), 1)),
         f(num(get(id_, 'normal', 'aktiv')['looksPerDay']), 1) + ' / ' + f(num(get(id_, 'normal', 'normal')['looksPerDay']), 1),
         three(id_, 'normal', lambda x: f(num(x['illnessPerLife']), 2))]
    if tr:
        v = trv(id_)
        if v:
            def c(l, v=v):
                return v['cells'][l + '/normal']
            r.append(jsJoin([f(div(100 * c(l)['below'][0], c(l)['minutes']), 1) for l in B.LEVELS], ' / ') + ' (<' + S(v['thr'][0]) + ')')
            r.append(jsJoin([f(div(c(l)['poopSum'], c(l)['days']), 2) if c(l)['days'] else '-' for l in B.LEVELS], ' / '))
            n = v['cells']['normal/aktiv']['night']
            r.append(f(div(n['looks'], n['nights']), 2) if n['nights'] else '-')
        else:
            r += ['', '', '']
    table.append(r)
md = '# Kompakt je Variante\n\n' + C.mdTable(head, table) + '\n'
if opt.out:
    C.writeFile(os.path.abspath(opt.out), md)
print(md)
