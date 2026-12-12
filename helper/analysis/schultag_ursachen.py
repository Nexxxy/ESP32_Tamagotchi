"""Schultag-Ergebnisse (schultag_<name>.json) je Lebensstufe x Szenario mit Start-Haeufchen, Toten, HP-Minimum, Todesuhrzeit (Median) und Todesursachen.

  uv run --project helper/analysis helper/analysis/schultag_ursachen.py --dir helper/analysis/out/2026-12-12-k-schultag --names Standard,K,K_mStandard [--levels normal] [--out datei.md]
Todesuhrzeit = 7:30 + Todesminute (wie schultag.py). Ursache = Code der exe (st.ursache, 0 Verhungern, 1 Muedigkeit, 2 Langeweile, 3 Haeufchen, 4 Schmutz) je Tod,
gezaehlt. Zellen: H = Start-Haeufchen, HP0 = Start-HP, Tote/Laeufe, HP-Minimum (Median), Todesuhrzeit (Median), Ursachen.
"""
import math
import os
import re
import sys
import traceback

import common as C
from common import S, jloads, jsRound

opt = C.parseArgs(sys.argv[1:], {'dir': {'def': ''}, 'names': {'def': 'Standard'}, 'levels': {'def': 'normal'}, 'out': {'def': ''}})
dir_ = os.path.abspath(opt.dir)
names = opt.names.split(',')
STAGE = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
f = C.fmt
CAUSES = ['Verhungern', 'Müdigkeit', 'Langeweile', 'Häufchen', 'Schmutz']


def clock(m):
    t = 7.5 + m / 60
    h = math.floor(t)
    mi = jsRound((t - h) * 60)
    return S(h) + ':' + S(mi).rjust(2, '0')


def jsKeyOrder(keys):
    """Schluessel-Reihenfolge eines JavaScript-Objekts: ganzzahlige zuerst aufsteigend, dann Einfuegereihenfolge."""
    ints = [k for k in keys if re.fullmatch(r'0|[1-9][0-9]*', k) and int(k) < 4294967295]
    rest = [k for k in keys if k not in ints]
    return sorted(ints, key=int) + rest


def causeName(k):
    if re.fullmatch(r'0|[1-9][0-9]*', k) and int(k) < len(CAUSES):
        return CAUSES[int(k)]
    return 'Code ' + k


def main():
    md = '# Schultag: Start-Haeufchen, Tote, HP-Minimum, Todesuhrzeit, Ursache\n\nOrdner ' + dir_ + '\n\n'
    for L in opt.levels.split(','):
        md += '## Stufe ' + L + '\n\n'
        rows = []
        data = [jloads(C.readFile(os.path.join(dir_, 'schultag_' + n + '.json'))) for n in names]
        for s in range(1, 6):
            scNames = [c['scenario']['name'] for c in data[0]['levels'][L]['scen'][S(s)]]
            for i, sn in enumerate(scNames):
                row = [STAGE[s], sn]
                for d in data:
                    c = d['levels'][L]['scen'][S(s)][i]
                    dead = len(c['deathMin'])
                    causes = {}
                    for x in c['causes']:
                        k = S(x)
                        causes[k] = causes.get(k, 0) + 1
                    entries = [(k, causes[k]) for k in jsKeyOrder(list(causes.keys()))]
                    row.append('H' + S(c['scenario']['h']) + ' HP0=' + f(c['scenario']['hp'], 1) + ' / ' + S(dead) + '/' + S(c['n']) + ' tot / HPmin ' + f(c['hpMin']['med'], 1) + ' / ' +
                               ((clock(C.quantile(c['deathMin'], 0.5)) + ' Uhr / ' + ', '.join(causeName(k) + ' ' + S(v) for k, v in entries)) if dead else '-'))
                rows.append(row)
        md += C.mdTable(['Lebensstufe', 'Szenario'] + names, rows) + '\n'
    if opt.out:
        C.writeFile(os.path.abspath(opt.out), md)
    print(md)


try:
    main()
except Exception:
    traceback.print_exc()
    sys.exit(1)
