"""Nachbearbeitung der Raster-Ergebnisse (balancing_raster.py): aus raster_<stufe>.csv je Basis
  (a) Treffer mit Abbau moeglichst nahe 100 % je Stufe (Treffer = Sterberate Profil "normal" im Ziel +- tol),
      zusaetzlich naechster Abbau zum Standard-Abbau der Stufe (aus raster_params.json des Raster-Ordners gelesen),
  (b) Treffer-Kombination mit gleichem hp_verlust auf allen drei Stufen (Schnittmenge der hp_verlust-Werte der Treffer).

  uv run --project helper/analysis helper/analysis/balancing_raster_extra.py --dirs out/2026-12-11-raster-r3-U_K0,out/...  [--tol 2] [--out datei.md]
--dirs: Raster-Ordner (relativ zu helper/analysis oder absolut); je Ordner wird <ordner>/treffer_extra.md geschrieben,
--out zusaetzlich eine gemeinsame Datei. Kennzahlen je Treffer: Sterberate a/n/f, Pflege-min a/n/f, Lebensdauer Mittel/Median a/n/f.
"""
import os
import sys

import balancing as B
import common as C
from common import S, jsJoin

opt = C.parseArgs(sys.argv[1:], {'dirs': {'def': ''}, 'tol': {'def': 2, 'num': True}, 'out': {'def': ''}})
if not opt.dirs:
    print('--dirs fehlt', file=sys.stderr)
    sys.exit(1)
f = C.fmt


def num(s):
    return C.jsNumber(S(s).replace(',', '.', 1))


P3 = ['aktiv', 'normal', 'faul']


def defAbbau(dir_):
    """Standard-Abbau der Stufe: aus raster_params.json des Raster-Ordners (defAbbau bzw. bei aelteren Raster-Ordnern der mit "fine"
    markierte Abbau-Wert in spec); nichts hart verdrahtet."""
    file = os.path.join(dir_, 'raster_params.json')
    if not os.path.exists(file):
        raise RuntimeError('raster_params.json fehlt in ' + dir_ + ' (Standard-Abbau nicht ermittelbar)')
    p = C.jloads(C.readFile(file))
    o = {}
    for L in B.LEVELS:
        if p.get('defAbbau'):
            o[L] = p['defAbbau'].get(L)
        else:
            fine = next((a for a in p['spec'][L]['abbau'] if a[1] == 'fine'), [])
            o[L] = fine[0] if len(fine) else None
        if o[L] is None:
            raise RuntimeError('Standard-Abbau fuer ' + L + ' nicht ermittelbar in ' + dir_)
    return o


def loadLevel(dir_, L):
    file = os.path.join(dir_, 'raster_' + L + '.csv')
    if not os.path.exists(file):
        return None
    out = []
    for r in C.readCsv(file):
        o = {'abbau': num(r['abbau']), 'hp': num(r['hp_verlust']), 'mf': num(r['mittel_faktor'])}
        for p in P3:
            o['dr_' + p] = num(r[p + '_deathRate'])
            o['min_' + p] = num(r[p + '_minPerDay'])
            o['lm_' + p] = num(r[p + '_lifeMean'])
            o['lmed_' + p] = num(r[p + '_lifeMedian'])
            o['ang_' + p] = num(r[p + '_angels'])
        out.append(o)
    return out


def cell(h, k, d):
    return jsJoin([f(h[k + '_' + p], d) for p in P3], ' / ')


def row(L, h):
    return [L, h['abbau'], h['hp'], cell(h, 'dr', 1), cell(h, 'min', 1), cell(h, 'lm', 1) + ' | ' + cell(h, 'lmed', 1)]


HEAD = ['Stufe', 'abbau', 'hp_verlust', 'Sterberate % a/n/f', 'Pflege-min/Tag a/n/f', 'Leben Mittel d a/n/f | Median d a/n/f']

all_ = ''
for d0 in opt.dirs.split(','):
    dir_ = d0 if os.path.isabs(d0) else os.path.abspath(os.path.join(C.HERE, d0))
    name = os.path.basename(dir_)
    md = '## ' + name + '\n\n'
    hits = {}
    for L in B.LEVELS:
        rows = loadLevel(dir_, L)
        if rows is None:
            continue
        hits[L] = [r for r in rows if abs(r['dr_normal'] - B.TARGET[L]) <= opt.tol]
        md += '- ' + L + ': ' + S(len(hits[L])) + ' Treffer von ' + S(len(rows)) + ' Kombinationen (Ziel ' + S(B.TARGET[L]) + ' % +- ' + S(opt.tol) + ' Pkt. auf Profil normal)\n'
    md += '\n### (a) Treffer mit Abbau am nächsten bei 100 % (alle Treffer mit minimalem Abstand; bei Gleichstand beide Seiten)\n\n'
    rowsA = []
    for L in B.LEVELS:
        h = hits.get(L) or []
        if not h:
            rowsA.append([L, '-', '-', 'kein Treffer', '', ''])
            continue
        dmin = min(abs(x['abbau'] - 100) for x in h)
        for x in sorted([x for x in h if abs(x['abbau'] - 100) == dmin], key=lambda x: (x['abbau'], x['hp'])):
            rowsA.append(row(L, x))
    md += C.mdTable(HEAD, rowsA) + '\n'
    DEFAB = defAbbau(dir_)
    md += '### (a2) Zusatz: Treffer mit Abbau am nächsten beim Standard-Abbau der Stufe (Normal ' + S(DEFAB['normal']) + ', Schwer ' + S(DEFAB['schwer']) + ', Ultra ' + S(DEFAB['ultra']) + '; aus raster_params.json)\n\n'
    rowsA = []
    for L in B.LEVELS:
        h = hits.get(L) or []
        if not h:
            rowsA.append([L, '-', '-', 'kein Treffer', '', ''])
            continue
        dmin = min(abs(x['abbau'] - DEFAB[L]) for x in h)
        for x in sorted([x for x in h if abs(x['abbau'] - DEFAB[L]) == dmin], key=lambda x: (x['abbau'], x['hp'])):
            rowsA.append(row(L, x))
    md += C.mdTable(HEAD, rowsA) + '\n'
    md += '### (b) Gleicher hp_verlust auf allen drei Stufen (alle Treffer-Kombinationen je gemeinsamem hp_verlust)\n\n'
    sets = [list(dict.fromkeys(x['hp'] for x in (hits.get(L) or []))) for L in B.LEVELS]
    common = sorted(v for v in sets[0] if all(v in s for s in sets))
    if not common:
        md += ('Kein hp_verlust-Wert, der auf allen drei Stufen ein Treffer ist (Treffer-hp_verlust Normal: ' + jsJoin(sorted(sets[0]), ',') +
               '; Schwer: ' + jsJoin(sorted(sets[1]), ',') + '; Ultra: ' + jsJoin(sorted(sets[2]), ',') + ').\n\n')
    else:
        rowsB = []
        for v in common:
            for L in B.LEVELS:
                for x in sorted([x for x in hits[L] if x['hp'] == v], key=lambda x: x['abbau']):
                    rowsB.append(row(L, x))
        md += 'Gemeinsame hp_verlust-Werte: ' + jsJoin(common, ', ') + '\n\n' + C.mdTable(HEAD, rowsB) + '\n'
    C.writeFile(os.path.join(dir_, 'treffer_extra.md'), md)
    all_ += md
if opt.out:
    C.writeFile(os.path.abspath(opt.out), '# Raster-Nachbearbeitung\n\n' + all_)
print(all_)
