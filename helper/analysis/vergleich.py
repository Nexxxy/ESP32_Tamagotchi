"""Vergleich zweier Pflege-Frequenz-Ergebnisordner (Referenz = frueher gerechnet, z. B. mit dem JS-Kern; neu = pflegefrequenz.py).

  python helper/analysis/vergleich.py --mode exact --ref <ordner> --new <ordner> [--out datei.md]
       Zelle fuer Zelle (raw_counts.csv, denominators.csv): Anzahl, Minuten, Zeitpunkte, Schonzeit-/Kindnacht-/Wochenende-
       Zaehler, Tage, Minuten je Betriebsart. Ausgabe: Zahl identischer Zellen, alle Abweichungen.
  python helper/analysis/vergleich.py --mode agg --ref <ordner> --new <ordner> [--out datei.md]
       Referenz raw_counts.csv (gepoolt ueber alle Laeufe) gegen agg_stage.csv / agg_total.csv des neuen Ordners
       (Teil A von pflegefrequenz.py, aus dem exe-Aggregat). Je Kennzahl alt / neu / Differenz.
  python helper/analysis/vergleich.py --mode stat --ref <ordner> --new <ordner> [--out datei.md]
       raw_counts.csv gegen raw_counts.csv (verschiedene Stichproben): Anzahl pro Tag alt / neu, Differenz absolut und in %.
"""
import math
import os
import sys

import common as C
from common import NAN, S, jsSum, writeFile


def num(v):
    return NAN if (v == '' or v is None) else C.jsNumber(v)


def isNaN(x):
    return x != x


def U(v):
    """JavaScript String(undefined) fuer fehlende CSV-Spalten."""
    return 'undefined' if v is None else v


def main():
    args = C.parseArgs(sys.argv[1:], {'mode': {'def': 'exact'}, 'ref': {'def': None}, 'new': {'def': None}, 'out': {'def': None}, 'tol': {'def': '1e-9'}})
    if not args['ref'] or not args['new']:
        raise RuntimeError('--ref und --new (Ergebnisordner) angeben')
    tol = C.jsNumber(args['tol'])

    def same(a, b):
        return (isNaN(a) and isNaN(b)) or abs(a - b) <= tol + 1e-12 * abs(a)

    def key(r):
        return r['profil'] + '|' + r['stufe'] + '|' + r['schluessel']

    md = ''
    mode = args['mode']
    if mode == 'exact':
        A = C.readCsv(os.path.join(args['ref'], 'raw_counts.csv'))
        B = {key(r): r for r in C.readCsv(os.path.join(args['new'], 'raw_counts.csv'))}
        cols = ['laeufe_erreicht', 'laeufe_komplett', 'tage', 'anzahl', 'anzahl_schonzeit', 'anzahl_ausserhalb_schonzeit', 'anzahl_kindnacht_20_0630', 'anzahl_wochenende',
                'anzahl_werktag', 'tage_schonzeit', 'tage_werktag', 'tage_wochenende', 'minuten', 'lauf_rate_p10', 'lauf_rate_median', 'lauf_rate_p90', 'lauf_rate_n', 'zeitpunkte']
        cells = 0
        ok = 0
        diffs = []
        missing = []
        for r in A:
            b = B.get(key(r))
            if not b:
                missing.append(key(r))
                continue
            for c in cols:
                cells += 1
                if same(num(r.get(c)), num(b.get(c))):
                    ok += 1
                else:
                    diffs.append([r['profil'], r['stufe'], r['schluessel'], c, U(r.get(c)), U(b.get(c))])
        DA = C.readCsv(os.path.join(args['ref'], 'denominators.csv'))
        DB = {r['profil'] + '|' + r['stufe']: r for r in C.readCsv(os.path.join(args['new'], 'denominators.csv'))}
        dcols = ['laeufe_erreicht', 'laeufe_komplett', 'minuten', 'tage', 'min_schonzeit', 'min_kindnacht', 'min_wochenende', 'min_wach', 'min_nachtschlaf', 'min_nickerchen', 'min_betreuung']
        dcells = 0
        dok = 0
        ddiffs = []
        for r in DA:
            b = DB.get(r['profil'] + '|' + r['stufe'])
            if not b:
                continue
            for c in dcols:
                dcells += 1
                if same(num(r.get(c)), num(b.get(c))):
                    dok += 1
                else:
                    ddiffs.append([r['profil'], r['stufe'], '-', c, U(r.get(c)), U(b.get(c))])
        md += '# Vergleich exakt: ' + args['ref'] + ' gegen ' + args['new'] + '\n\n'
        md += 'raw_counts.csv: ' + S(ok) + ' von ' + S(cells) + ' Zellen identisch (' + S(len(A)) + ' Zeilen, ' + S(len(missing)) + ' ohne Gegenstück). denominators.csv: ' + S(dok) + ' von ' + S(dcells) + ' identisch.\n\n'
        byKey = {}
        for d in diffs + ddiffs:
            byKey[d[2]] = byKey.get(d[2], 0) + 1
        md += 'Abweichungen je Schlüssel (Zellen): ' + (', '.join(k + ' ' + S(v) for k, v in byKey.items()) if len(byKey) else 'keine') + '\n\n'
        if diffs or ddiffs:
            md += C.mdTable(['Profil', 'Stufe', 'Schlüssel', 'Spalte', 'Referenz', 'neu'], diffs + ddiffs)
    elif mode == 'agg':
        R = C.readCsv(os.path.join(args['ref'], 'raw_counts.csv'))

        def get(pk, st, k, col):
            for x in R:
                if x['profil'] == pk and x['stufe'] == st and x['schluessel'] == k:
                    return num(x.get(col))
            return NAN
        Sg = C.readCsv(os.path.join(args['new'], 'agg_stage.csv'))
        Tt = C.readCsv(os.path.join(args['new'], 'agg_total.csv'))
        rows = []

        # tol: Rundungsspielraum der Referenz-CSV (tage 4 Nachkommastellen -> Minuten +-0,08; min_pro_tag/pro_tag 3-4 Stellen)
        def cmp(pk, st, name, a, b, t=None):
            rows.append([pk, st, name, C.fmt(a, 4), C.fmt(b, 4), C.fmt(b - a, 4),
                         'ja' if same(a, b) else ('ja (Rundung der Referenz-CSV)' if (t is not None and abs(a - b) <= t) else 'NEIN')])
        for r in Sg:
            pk, st = r['profil'], r['stufe']
            cmp(pk, st, 'Läufe erreicht', get(pk, st, 'blicke', 'laeufe_erreicht'), num(r['laeufe_erreicht']))
            cmp(pk, st, 'Läufe komplett', get(pk, st, 'blicke', 'laeufe_komplett'), num(r['laeufe_komplett']))
            cmp(pk, st, 'Lebensminuten', get(pk, st, 'blicke', 'tage') * 1440, num(r['minuten']), 0.08)
            cmp(pk, st, 'Blicke (Anzahl)', get(pk, st, 'blicke', 'anzahl'), num(r['blicke']))
            cmp(pk, st, 'Blicke pro Tag', get(pk, st, 'blicke', 'pro_tag'), num(r['blicke_pro_tag']), 0.00006)
            cmp(pk, st, 'Bedarfe (Anzahl)', get(pk, st, 'sum_bedarf', 'anzahl'), num(r['bedarfe']))
            cmp(pk, st, 'Bedarfe pro Tag', get(pk, st, 'sum_bedarf', 'pro_tag'), num(r['bedarfe_pro_tag']), 0.00006)
            cmp(pk, st, 'Pflegeminuten inkl. Draufschauen', get(pk, st, 'sum_mit_drauf', 'minuten'), num(r['pflegeminuten']))
            cmp(pk, st, 'Pflegemin pro Tag', get(pk, st, 'sum_mit_drauf', 'min_pro_tag'), num(r['pflegemin_pro_tag']), 0.0006)
        stages = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']

        def sumRef(pk, k, col):
            return jsSum([get(pk, st, k, col) for st in stages])

        def need(pk, n):
            for x in Tt:
                if x['profil'] == pk and x['kennzahl'] == n:
                    return num(x.get('anzahl_gesamt'))
            return NAN
        pks = list(dict.fromkeys(r['profil'] for r in Sg))
        for pk in pks:
            # Code 5 heisst "Licht" (Licht an und aus); aeltere Ergebnisordner tragen noch die Bezeichnung "Licht aus"
            ALIAS = {'Licht': 'Licht aus'}

            def tg(n, col, pk=pk):
                for x in Tt:
                    if x['profil'] == pk and (x['kennzahl'] == n or (ALIAS.get(n) and x['kennzahl'] == ALIAS[n])):
                        return num(x.get(col))
                return NAN
            pairs = [
                ['Minuten Füttern gesamt', sumRef(pk, 'fuettern_ges', 'minuten'), tg('Füttern gesamt (Fisch + Kuchen)', 'minuten_gesamt')],
                ['Minuten Spielen', sumRef(pk, 'spielen', 'minuten'), tg('Spielen (je Runde)', 'minuten_gesamt')],
                ['Minuten Baden', sumRef(pk, 'baden', 'minuten'), tg('Baden', 'minuten_gesamt')],
                ['Minuten Sauber', sumRef(pk, 'sauber', 'minuten'), tg('Sauber machen (je Häufchen)', 'minuten_gesamt')],
                ['Minuten Medizin', sumRef(pk, 'medizin', 'minuten'), tg('Medizin', 'minuten_gesamt')],
                ['Minuten Licht', sumRef(pk, 'licht', 'minuten'), tg('Licht', 'minuten_gesamt')],
                ['Minuten Betreuung (abgeben+abholen)', sumRef(pk, 'betr_abgabe', 'minuten') + sumRef(pk, 'betr_abholen', 'minuten'), tg('Betreuung (abgeben + abholen)', 'minuten_gesamt')],
                ['Minuten Draufschauen', sumRef(pk, 'drauf', 'minuten'), tg('Nur draufschauen', 'minuten_gesamt')],
                ['Anzahl Füttern+Kuchen (abgeleitet)', sumRef(pk, 'fuettern_ges', 'anzahl'), tg('Füttern gesamt (Fisch + Kuchen)', 'anzahl_gesamt')],
                ['Anzahl Spielen (abgeleitet)', sumRef(pk, 'spielen', 'anzahl'), tg('Spielen (je Runde)', 'anzahl_gesamt')],
                ['Anzahl Baden (abgeleitet)', sumRef(pk, 'baden', 'anzahl'), tg('Baden', 'anzahl_gesamt')],
                ['Anzahl Sauber (abgeleitet)', sumRef(pk, 'sauber', 'anzahl'), tg('Sauber machen (je Häufchen)', 'anzahl_gesamt')],
                ['Anzahl Medizin (abgeleitet)', sumRef(pk, 'medizin', 'anzahl'), tg('Medizin', 'anzahl_gesamt')],
                ['Anzahl Licht (abgeleitet)', sumRef(pk, 'licht', 'anzahl'), tg('Licht', 'anzahl_gesamt')],
                ['Anzahl Betreuung (abgeleitet)', sumRef(pk, 'betr_abgabe', 'anzahl') + sumRef(pk, 'betr_abholen', 'anzahl'), tg('Betreuung (abgeben + abholen)', 'anzahl_gesamt')],
                ['Anzahl Draufschauen (abgeleitet)', sumRef(pk, 'drauf', 'anzahl'), tg('Nur draufschauen', 'anzahl_gesamt')],
                ['Bedarf Hunger', sumRef(pk, 'n_hunger', 'anzahl'), need(pk, 'Bedarf Hunger')],
                ['Bedarf Langeweile', sumRef(pk, 'n_langeweile', 'anzahl'), need(pk, 'Bedarf Langeweile')],
                ['Bedarf Hygiene', sumRef(pk, 'n_hygiene', 'anzahl'), need(pk, 'Bedarf Hygiene')],
                ['Bedarf Häufchen-Phase', sumRef(pk, 'n_haeufchen_phase', 'anzahl'), need(pk, 'Bedarf Häufchen-Phase')],
                ['Bedarf Krank', sumRef(pk, 'n_krank', 'anzahl'), need(pk, 'Bedarf Krank')],
                ['Zufallskrankheiten', sumRef(pk, 'n_zufallskrank', 'anzahl'), need(pk, 'Zufallskrankheiten')]
            ]
            for p in pairs:
                cmp(pk, 'alle Stufen', p[0], p[1], p[2])
        ok = len([r for r in rows if r[6] != 'NEIN'])
        md += '# Vergleich Referenz (' + args['ref'] + ') gegen exe-Aggregat (' + args['new'] + ')\n\n' + S(ok) + ' von ' + S(len(rows)) + ' Kennzahlen identisch (Toleranz ' + args['tol'] + ').\n\n'
        md += C.mdTable(['Profil', 'Stufe', 'Kennzahl', 'Referenz', 'neu (exe)', 'Differenz', 'identisch'], rows)
    elif mode == 'stat':
        A = C.readCsv(os.path.join(args['ref'], 'raw_counts.csv'))
        B = {key(r): r for r in C.readCsv(os.path.join(args['new'], 'raw_counts.csv'))}
        rows = []
        for r in A:
            b = B.get(key(r))
            if not b:
                continue
            x = num(r.get('pro_tag'))
            y = num(b.get('pro_tag'))
            rows.append([r['profil'], r['stufe'], r['schluessel'], b.get('quelle') or '', C.fmt(x, 3), C.fmt(y, 3), C.fmt(y - x, 3),
                         '-' if (isNaN(x) or x == 0) else C.fmt(100 * (y - x) / x, 1) + ' %'])
        md += '# Vergleich pro Tag: Referenz (' + args['ref'] + ') gegen neu (' + args['new'] + ', andere Stichprobe)\n\n'
        md += '## Kompakt (Zelle: Referenz / neu pro Tag, Differenz in %)\n\n'
        stagesAll = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
        for pk in dict.fromkeys(r[0] for r in rows):
            md += '### ' + pk + '\n\n'
            keysAll = list(dict.fromkeys(r[2] for r in rows if r[0] == pk))

            def line(k, pk=pk):
                first = next(r for r in rows if r[0] == pk and r[2] == k)

                def cell(st):
                    r = next((x for x in rows if x[0] == pk and x[1] == st and x[2] == k), None)
                    return r[4] + ' / ' + r[5] + ' (' + r[7] + ')' if r else '-'
                return [k + ' (' + first[3] + ')'] + [cell(st) for st in stagesAll]
            md += C.mdTable(['Schlüssel (Quelle)'] + stagesAll, [line(k) for k in keysAll]) + '\n'
        md += '## Alle Zeilen\n\n'
        md += C.mdTable(['Profil', 'Stufe', 'Schlüssel', 'Quelle', 'Referenz pro Tag', 'neu pro Tag', 'Differenz', 'Differenz %'], rows)
    else:
        raise RuntimeError('--mode exact|agg|stat')

    if args['out']:
        writeFile(args['out'], md)
    else:
        sys.stdout.write(md)


main()
