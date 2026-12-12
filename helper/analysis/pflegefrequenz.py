"""Pflege-Frequenz: wie oft muss sich das Kind pro Tag um das Tier kuemmern, je Spieler-Profil, Lebensstufe, Aktion/Anlass.

Aufruf (aus dem Projekt-Root; vorher .\\bz.ps1 build //tools/sim:pflege_sim):
  uv run --project helper/analysis helper/analysis/pflegefrequenz.py [--profile aktiv,normal,faul] [--runs 100] [--seed 1] [--level normal|schwer|ultra|0|1|2]
       [--config pfad.yml] [--set pfad=wert]... [--source agg|trace|both] [--lives N] [--exe pfad] [--out ordner] [--tag thema]

Quellen (beide aus pflege_sim.exe, Standard: both):
  agg    EIN Aufruf mit --agg: Rohdaten-Aggregat ueber alle Laeufe (exakt, alle N Laeufe des Seeds). Enthaelt je Stufe nur
         Lebensminuten, Blicke, Bedarfe (Summe), Pflegeminuten (Summe) und Wach-Kennzahlen; je Aktion nur Minuten ueber alle
         Stufen. Anzahl je Aktion = Minuten / Zeitaufwand (abgeleitet), nicht je Stufe.
  trace  N Aufrufe (Seed, Seed+1, ... Seed+lives-1) mit je 10 Laeufen; verwendet wird der Beispiel-Lauf (Lauf 0) jedes
         Aufrufs und daraus pro Minute alles rekonstruiert (pflegetrace.py). Das sind ANDERE Leben als die N Laeufe des
         Seeds (die exe liefert Minuten-Reihen nur fuer Lauf 0 und den ersten Todes-Lauf, Seed ist auf 1-9999 und Laeufe
         auf mind. 10 geklemmt). --lives 1 = exakt Lauf 0 von --seed.
Ergebnis: helper/analysis/out/<JJJJ-MM-TT>-<tag>/ (tables.md, raw_counts.csv, intervals.csv, denominators.csv, agg_stage.csv,
agg_total.csv, params.json).
"""
import math
import os
import sys

import common as C
import pflegetrace as T
from common import S, div, jdumps, jsSum, toFixed, writeFile


def err(*a):
    print(*a, file=sys.stderr)


def main():
    args = C.parseArgs(sys.argv[1:], {
        'profile': {'def': 'aktiv,normal,faul'}, 'runs': {'def': None, 'num': True}, 'seed': {'def': None, 'num': True}, 'level': {'def': 'normal'},
        'config': {'def': None}, 'set': {'multi': True}, 'source': {'def': 'both'}, 'lives': {'def': None, 'num': True}, 'exe': {'def': None},
        'out': {'def': None}, 'tag': {'def': 'pflegefrequenz'}
    })
    if args['source'] not in ('agg', 'trace', 'both'):
        raise RuntimeError('--source: agg|trace|both')
    LV = {'normal': 0, 'schwer': 1, 'ultra': 2}
    levelArg = LV[args['level']] if args['level'] in LV else C.jsNumber(args['level'])
    if not (levelArg >= 0 and levelArg <= 2):
        raise RuntimeError('--level: normal|schwer|ultra|0|1|2')

    t0 = C.nowMs()
    exe = C.findExe(args['exe'])
    exeSha = C.sha256File(exe)[:12]
    profiles = [s for s in (x.strip() for x in args['profile'].split(',')) if s]
    base = {'config': args['config'], 'runs': args['runs'], 'seed': args['seed'], 'level': levelArg, 'profile': ','.join(profiles), 'sets': args['set']}

    # ---- 1. Aggregat (alle Laeufe) -------------------------------------------------------------------------------------
    main_ = C.runSim(exe, C.simArgs(dict(base, agg=True, noTrace=True)))
    J = main_['json']
    if len(J['errors']):
        raise RuntimeError('Fehler der exe: ' + ' | '.join(J['errors']))
    for w in J['warnings']:
        err('Hinweis der exe: ' + w)
    cfg = J['config']
    T.setConfig(cfg)   # Schwellen in den Zeilenbezeichnungen aus der Konfiguration der exe
    N = cfg['simulation']['laeufe']
    SEED = cfg['simulation']['seed']
    LEVEL = cfg['schwierigkeit']['stufe']
    LEVEL_LABELS = ['Normal', 'Schwer', 'Ultra']
    err('Aggregat: ' + S(N) + ' Läufe je Profil, ' + S(main_['ms']) + ' ms (exe ' + exe + ', sha ' + exeSha + ')')
    byProfile = {pk: J['byLevel'][S(LEVEL)][pk] for pk in profiles}

    outDir = args['out'] or os.path.join(C.ROOT, 'helper', 'analysis', 'out', C.today() + '-' + args['tag'])
    C.mkdirp(outDir)
    f = C.fmt
    STAGES = T.STAGES
    SL = T.STAGE_LABELS

    def PNAME(pk):
        return cfg['profile'][pk]['name']

    # ---- 2. Trace-Lebenslaeufe -----------------------------------------------------------------------------------------
    traceAcc = None
    lives = 0
    traceMs = 0
    lifeInfo = {}
    if args['source'] != 'agg':
        lives = args['lives'] or N
        if SEED + lives - 1 > 9999:
            raise RuntimeError('Seed + Lebenszahl überschreitet 9999 (Klemmung der exe): --seed/--lives anpassen')
        traceAcc = {}
        for pk in profiles:
            traceAcc[pk] = T.newAcc()
            lifeInfo[pk] = {'lives': 0, 'died': 0, 'aliveMinutes': 0}
        tt = C.nowMs()
        for k in range(lives):
            r = C.runSim(exe, C.simArgs(dict(base, runs=10, seed=SEED + k)))
            if len(r['json']['errors']):
                raise RuntimeError('Fehler der exe (Seed ' + S(SEED + k) + '): ' + ' | '.join(r['json']['errors']))
            for pk in profiles:
                tr = r['json']['byLevel'][S(LEVEL)][pk]['traces']['first']
                info = T.analyseLife(tr, r['json']['config'], traceAcc[pk])
                lifeInfo[pk]['lives'] += 1
                if info['died']:
                    lifeInfo[pk]['died'] += 1
                lifeInfo[pk]['aliveMinutes'] += info['aliveMinutes']
            if (k + 1) % 10 == 0 or k + 1 == lives:
                err('Trace-Läufe: ' + S(k + 1) + '/' + S(lives) + ', ' + toFixed((C.nowMs() - tt) / 1000, 1) + ' s')
        traceMs = C.nowMs() - tt

    # ---- 3. Aggregat-Tabellen (exakt) ----------------------------------------------------------------------------------
    Z = cfg['zeitaufwand']
    ACT = [  # Index in kidAct, Bezeichnung, Zeitaufwand je Aktion, enthaltene Zeilen
        ['Füttern gesamt (Fisch + Kuchen)', Z['fuettern']], ['Spielen (je Runde)', Z['spielen']], ['Baden', Z['baden']], ['Sauber machen (je Häufchen)', Z['sauber']],
        ['Medizin', Z['medizin']], ['Licht', Z['licht']], ['Betreuung (abgeben + abholen)', Z['betreuung']], ['Nur draufschauen', Z['draufschauen']]
    ]
    NEED = ['Hunger', 'Langeweile', 'Hygiene', 'Häufchen-Phase', 'Krank']
    aggStage = {}
    aggTotal = {}
    for pk in profiles:
        P = byProfile[pk]
        A = P['agg']
        Sm = P['summary']
        reached = {}
        complete = {}
        deaths = {}
        alive = A['runs']
        for s in STAGES:
            reached[s] = alive
            deaths[s] = A['deathStage'][s]
            alive -= A['deathStage'][s]
            complete[s] = alive

        def stageRow(s):
            days = A['aliveStage'][s] / 1440
            return {
                'stufe': SL[s], 'reached': reached[s], 'complete': complete[s], 'deaths': deaths[s], 'days': days, 'mins': A['aliveStage'][s],
                'looks': A['looksStage'][s], 'events': A['eventsStage'][s], 'kid': A['kidStage'][s],
                'looksPD': A['looksStage'][s] / days if days else None, 'eventsPD': A['eventsStage'][s] / days if days else None,
                'kidPD': A['kidStage'][s] / days if days else None,
                'awakeH': Sm['stages'][s - 1]['awakeHoursPerDay'], 'actEvery': Sm['stages'][s - 1]['actEvery'], 'needEvery': Sm['stages'][s - 1]['needEvery'],
                'dayMin': A['dayMinStage'][s], 'dayAct': A['dayActStage'][s], 'dayEv': A['dayEvStage'][s]
            }
        aggStage[pk] = [stageRow(s) for s in STAGES]
        days = jsSum(A['alive']) / 1440
        aggTotal[pk] = {
            'runs': A['runs'], 'deaths': A['deaths'], 'angels': A['angels'], 'lifeDays': Sm['lifeDays'], 'aliveDays': days, 'illness': A['illness'],
            'acts': [{'name': a[0], 'cost': a[1], 'minutes': A['kidAct'][k], 'minPD': div(A['kidAct'][k], days),
                      'count': A['kidAct'][k] / a[1] if a[1] > 0 else None,
                      'countPD': div(A['kidAct'][k] / a[1], days) if a[1] > 0 else None} for k, a in enumerate(ACT)],
            'needs': [{'name': n, 'count': A['eventsKind'][k], 'perDay': div(A['eventsKind'][k], days)} for k, n in enumerate(NEED)],
            'looks': jsSum(A['looks']), 'events': jsSum(A['events']), 'kidMinutes': jsSum(A['kidAct']),
            'aloneMin': A['aloneMin'], 'lightNights': A['lightNights']
        }

    # ---- 4. Ausgabe ----------------------------------------------------------------------------------------------------
    def rateCell(count, days):
        if not days:
            return '–'
        if count == 0:
            return '0'
        r = count / days
        x = 24 / r
        return f(r, 2 if r < 1 else 1) + '/Tag (alle ' + f(x, 0 if x >= 100 else 1) + ' h)'

    def rowLabel(k):
        return T.LABEL[k] + (' (Näherung)' if T.SOURCE[k] == 'N' else '')

    GROUPS = ['Aktion', 'Summe', 'Anlass', 'Mangel', 'Schlaf']
    GROUP_TITLE = {'Aktion': 'Spieler-Aktionen', 'Summe': 'Summen', 'Anlass': 'Anlässe / Bedarfe', 'Mangel': 'Mängel (HP-Verlust-Ursachen)', 'Schlaf': 'Schlaf des Tieres'}

    def hhmm(v):
        return S(math.floor(v / 60)).rjust(2, '0') + ':' + S(v % 60).rjust(2, '0')

    md = '# Pflege-Frequenz – Tabellen (pflege_sim.exe)\n\n'
    md += ('Parameter: Läufe je Profil ' + S(N) + ', Seed ' + S(SEED) + ', Schwierigkeit ' + LEVEL_LABELS[LEVEL] + ', Konfiguration ' + (args['config'] or 'Standardwerte der exe') +
           (' + ' + ', '.join(args['set']) if len(args['set']) else '') + ', exe sha256 ' + exeSha + ', Summary-Hash ' + S(J['hashes'].get(S(LEVEL), 'undefined')) + ', Startzeit ' +
           hhmm(cfg['simulation']['start_uhrzeit']) + ' Wochentag ' +
           ['Mo', 'Di', 'Mi', 'Do', 'Fr', 'Sa', 'So'][cfg['simulation']['start_wochentag']] + '.\n\n')

    # Teil A: exakt aus dem Aggregat
    md += '# Teil A – exakt aus dem Rohdaten-Aggregat (alle ' + S(N) + ' Läufe des Seeds)\n\n'
    md += 'Je Stufe liefert die exe nur: Lebensminuten, Blicke, Bedarfs-Ereignisse (Summe), Pflegeminuten (Summe, inkl. Draufschauen) und die Wach-Kennzahlen. Anzahl je Aktion und Stufe ist im Aggregat nicht enthalten.\n\n'
    for pk in profiles:
        a = aggStage[pk]
        g = aggTotal[pk]
        md += '## Profil ' + PNAME(pk) + '\n\n'
        md += 'Tod/Engel: ' + S(g['deaths']) + ' Tode, ' + S(g['angels']) + ' Engel von ' + S(g['runs']) + ' Läufen; mittlere Lebensdauer ' + f(g['lifeDays'], 1) + ' Tage.\n\n'
        md += '### ' + PNAME(pk) + ' – je Stufe\n\n'
        md += C.mdTable(['Kennzahl'] + [SL[s] for s in STAGES], [
            ['Läufe, die die Stufe erreichen (abgeleitet: Läufe − Tode früherer Stufen)'] + [x['reached'] for x in a],
            ['Läufe, die die Stufe komplett durchlaufen (abgeleitet)'] + [x['complete'] for x in a],
            ['Tode in der Stufe'] + [x['deaths'] for x in a],
            ['Gepoolte Zeit [Tage]'] + [f(x['days'], 2) for x in a],
            ['Ø Tage je erreichendem Lauf (abgeleitet)'] + [f(x['days'] / x['reached'], 2) if x['reached'] else '–' for x in a],
            ['Blicke pro Tag'] + [rateCell(x['looks'], x['days']) for x in a],
            ['Bedarfs-Ereignisse pro Tag (Hunger+Langeweile+Hygiene+Häufchen-Phase+Krank)'] + [rateCell(x['events'], x['days']) for x in a],
            ['Pflegezeit inkl. Draufschauen [min/Tag]'] + [f(x['kidPD'], 1) for x in a],
            ['Wach-Zeit am Tag [h/Tag]'] + [f(x['awakeH'], 1) for x in a],
            ['Takt Aktionen in Wach-Zeit am Tag [min]'] + [f(x['actEvery'], 0) for x in a],
            ['Takt Bedarfe in Wach-Zeit am Tag [min]'] + [f(x['needEvery'], 0) for x in a]
        ]) + '\n'
        md += '### ' + PNAME(pk) + ' – über alle Stufen (Anzahl = Minuten / Zeitaufwand der Aktion, abgeleitet)\n\n'
        md += 'Lebenszeit gepoolt: ' + f(g['aliveDays'], 2) + ' Tage.\n\n'
        md += C.mdTable(['Aktion', 'Zeitaufwand [min]', 'Minuten gesamt', 'Minuten/Tag', 'Anzahl gesamt (abgeleitet)', 'Anzahl/Tag (abgeleitet)'],
                        [[x['name'], f(x['cost'], 2), f(x['minutes'], 1), f(x['minPD'], 2), '–' if x['count'] is None else f(x['count'], 1),
                          '–' if x['countPD'] is None else f(x['countPD'], 3)] for x in g['acts']]) + '\n'
        md += C.mdTable(['Bedarfs-Ereignis', 'Anzahl gesamt', 'pro Tag'], [[x['name'], f(x['count'], 0), f(x['perDay'], 3)] for x in g['needs']] + [
            ['Zufallskrankheiten (HP-Schlag)', f(g['illness'], 0), f(div(g['illness'], g['aliveDays']), 3)],
            ['Blicke gesamt', f(g['looks'], 0), f(div(g['looks'], g['aliveDays']), 3)]]) + '\n'

    # Teil B: Trace-Stichprobe
    if traceAcc:
        md += '# Teil B – aus Beispiel-Läufen rekonstruiert (' + S(lives) + ' Leben je Profil, Seeds ' + S(SEED) + '–' + S(SEED + lives - 1) + ', jeweils Lauf 0)\n\n'
        md += 'ACHTUNG: Das sind andere Leben als die ' + S(N) + ' Läufe des Seeds ' + S(SEED) + ' in Teil A (die exe liefert Minuten-Reihen nur für Lauf 0); Abweichungen zu Teil A sind Stichprobenstreuung. Zeilen mit „(Näherung)“: aus Minutenend-Werten abgeleitet, siehe pflegetrace.py; „n/a“: im Trace nicht enthalten.\n\n'
        md += 'Zelle = Anzahl pro Tag (24 h Spielzeit, gepoolt: Summe der Ereignisse / Summe der in der Stufe verbrachten Tage aller Leben, die die Stufe erreichen); in Klammern 24 h / Anzahl.\n\n'
        for pk in profiles:
            acc = traceAcc[pk]
            P = PNAME(pk)

            def head(s):
                return SL[s] + ' (n=' + S(acc[s]['runsReached']) + ', ' + f(acc[s]['mins'] / 1440, 1) + ' Tage)'
            md += '## Profil ' + P + ' (Trace)\n\n'
            md += ('Leben: ' + S(lifeInfo[pk]['lives']) + ', davon Tod: ' + S(lifeInfo[pk]['died']) + '. Leben, die die Stufe erreichen / komplett durchlaufen: ' +
                   ', '.join(SL[s] + ' ' + S(acc[s]['runsReached']) + '/' + S(acc[s]['runsComplete']) for s in STAGES) + '.\n\n')
            md += '### ' + P + ' – Anzahl pro Tag (alle X h)\n\n'
            rows = []
            for grp in GROUPS:
                rows.append(['**' + GROUP_TITLE[grp] + '**'] + ['' for _ in STAGES])
                for x in [x for x in T.ROWS if x[1] == grp]:
                    rows.append([rowLabel(x[0])] + ['n/a' if T.SOURCE[x[0]] == 'X' else rateCell(acc[s]['keys'][x[0]]['n'], acc[s]['mins'] / 1440) for s in STAGES])
            md += C.mdTable(['Zeile'] + [head(s) for s in STAGES], rows) + '\n'
            md += '### ' + P + ' – tatsächlicher Abstand zwischen zwei Ereignissen derselben Art innerhalb der Stufe (Stunden)\n\n'
            md += 'Zelle: Ø / Median / Min–Max (n Abstände). Mehrere Ereignisse in derselben Minute zählen als ein Zeitpunkt.\n\n'

            def gapCell(x, s):
                if T.SOURCE[x[0]] == 'X':
                    return 'n/a'
                c = acc[s]['keys'][x[0]]
                gp = c['gaps']
                if not len(gp):
                    return '(nur 1 Zeitpunkt)' if c['n'] else '–'
                hrs = [v / 60 for v in gp]
                return f(C.mean(hrs), 1) + ' / ' + f(C.quantile(hrs, 0.5), 1) + ' / ' + f(min(hrs), 1) + '–' + f(max(hrs), 1) + ' (n=' + S(len(gp)) + ')'
            md += C.mdTable(['Zeile'] + [SL[s] for s in STAGES], [[rowLabel(x[0])] + [gapCell(x, s) for s in STAGES] for x in T.ROWS]) + '\n'
            md += '### ' + P + ' – Pflegezeit (Minuten pro Tag, Zeitaufwand laut Konfiguration)\n\n'
            md += C.mdTable(['Zeile (min/Tag)'] + [SL[s] for s in STAGES],
                            [[T.LABEL[k]] + [f(div(acc[s]['keys'][k]['min'], acc[s]['mins'] / 1440), 1) for s in STAGES]
                             for k in ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin', 'licht', 'betr_abgabe', 'betr_abholen', 'drauf', 'sum_alle', 'sum_mit_drauf']]) + '\n'
            md += ('### ' + P + ' – Verteilung Schonzeit (' + S(math.floor(cfg['schlaf']['schonzeit_ab'] / 60)) + ':' + S(cfg['schlaf']['schonzeit_ab'] % 60).rjust(2, '0') + '–' +
                   S(math.floor(cfg['schlaf']['schonzeit_bis'] / 60)) + ':' + S(cfg['schlaf']['schonzeit_bis'] % 60).rjust(2, '0') + ') vs. außerhalb\n\n')
            md += ('Zelle: Anzahl/Tag in der Schonzeit | Anzahl/Tag außerhalb | Anteil der Ereignisse in der Schonzeit. Zeitanteil der Schonzeit an der Stufenzeit: ' +
                   ', '.join(SL[s] + ' ' + f(div(100 * acc[s]['schonMin'], acc[s]['mins']), 1) + ' %' for s in STAGES) + '.\n\n')

            def schonCell(x, s):
                c = acc[s]['keys'][x[0]]
                d = acc[s]['mins'] / 1440
                if not c['n']:
                    return '0 | 0 | –'
                return f(div(c['schon'], d), 2) + ' | ' + f(div(c['n'] - c['schon'], d), 2) + ' | ' + f(div(100 * c['schon'], c['n']), 0) + ' %'
            md += C.mdTable(['Zeile'] + [SL[s] for s in STAGES], [[rowLabel(x[0])] + [schonCell(x, s) for s in STAGES]
                                                                  for x in T.ROWS if x[0] != 'drauf' and x[0] != 'blicke' and T.SOURCE[x[0]] != 'X']) + '\n'
            md += '### ' + P + ' – Zeitbasis je Stufe (Trace)\n\n'
            md += C.mdTable(['Kennzahl'] + [SL[s] for s in STAGES], [
                ['Leben, die die Stufe erreichen'] + [acc[s]['runsReached'] for s in STAGES],
                ['Leben, die die Stufe komplett durchlaufen'] + [acc[s]['runsComplete'] for s in STAGES],
                ['Tatsächlich verbrachte Zeit, gepoolt [Tage]'] + [f(acc[s]['mins'] / 1440, 2) for s in STAGES],
                ['Zeit wach / Nachtschlaf / Nickerchen / Betreuung [% der Stufenzeit]'] + [' / '.join(f(div(100 * acc[s]['modeMin'][q], acc[s]['mins']), 0) for q in (0, 1, 2, 3)) for s in STAGES],
                ['Anteil Werktage (Mo–Fr) an der Stufenzeit [%]'] + [f(100 * (1 - div(acc[s]['weMin'], acc[s]['mins'])), 0) for s in STAGES]
            ]) + '\n'
    md += '## Zuordnung der Zeilen (Teil B)\n\n'
    md += C.mdTable(['Zeile', 'Gruppe', 'Definition im Trace', 'Quelle (E exakt, N Näherung, X nicht ableitbar)'], [[x[2], x[1], x[3], x[4]] for x in T.ROWS])
    writeFile(os.path.join(outDir, 'tables.md'), md)

    # CSV (Teil B im Format des frueheren pflegefrequenz.js)
    def fx(v, d):
        return toFixed(v, d)

    if traceAcc:
        hdr = ['profil', 'stufe', 'schluessel', 'bezeichnung', 'gruppe', 'laeufe_erreicht', 'laeufe_komplett', 'tage', 'anzahl', 'pro_tag', 'alle_h',
               'anzahl_schonzeit', 'anzahl_ausserhalb_schonzeit', 'anzahl_kindnacht_20_0630', 'anzahl_wochenende', 'anzahl_werktag', 'tage_schonzeit', 'tage_werktag', 'tage_wochenende',
               'minuten', 'min_pro_tag', 'lauf_rate_p10', 'lauf_rate_median', 'lauf_rate_p90', 'lauf_rate_n', 'zeitpunkte', 'zeitpunkte_pro_tag', 'quelle']
        csv = C.csvLine(hdr) + '\n'
        icsv = C.csvLine(['profil', 'stufe', 'schluessel', 'bezeichnung', 'n_abstaende', 'mittel_h', 'median_h', 'min_h', 'max_h', 'p10_h', 'p90_h']) + '\n'
        dcsv = C.csvLine(['profil', 'stufe', 'laeufe_erreicht', 'laeufe_komplett', 'minuten', 'tage', 'min_schonzeit', 'min_kindnacht', 'min_wochenende', 'min_wach', 'min_nachtschlaf', 'min_nickerchen', 'min_betreuung']) + '\n'
        for pk in profiles:
            for s in STAGES:
                a = traceAcc[pk][s]
                d = a['mins'] / 1440
                dcsv += C.csvLine([pk, SL[s], a['runsReached'], a['runsComplete'], a['mins'], fx(d, 4), a['schonMin'], a['knMin'], a['weMin'], a['modeMin'][0], a['modeMin'][1], a['modeMin'][2], a['modeMin'][3]]) + '\n'
                for x in T.ROWS:
                    k = x[0]
                    c = a['keys'][k]
                    rr = c['runRates']
                    csv += C.csvLine([pk, SL[s], k, x[2], x[1], a['runsReached'], a['runsComplete'], fx(d, 4), c['n'], fx(c['n'] / d, 4) if d else '', fx(24 / (c['n'] / d), 3) if c['n'] else '',
                                      c['schon'], c['n'] - c['schon'], c['kn'], c['we'], c['n'] - c['we'], fx(a['schonMin'] / 1440, 4), fx((a['mins'] - a['weMin']) / 1440, 4), fx(a['weMin'] / 1440, 4),
                                      c['min'], fx(c['min'] / d, 3) if d else '',
                                      fx(C.quantile(rr, 0.1), 3) if len(rr) else '', fx(C.quantile(rr, 0.5), 3) if len(rr) else '', fx(C.quantile(rr, 0.9), 3) if len(rr) else '',
                                      len(rr), c['pts'], fx(c['pts'] / d, 4) if d else '', x[4]]) + '\n'
                    gp = [v / 60 for v in c['gaps']]
                    icsv += C.csvLine([pk, SL[s], k, x[2], len(gp), fx(C.mean(gp), 3) if len(gp) else '', fx(C.quantile(gp, 0.5), 3) if len(gp) else '',
                                       fx(min(gp), 3) if len(gp) else '', fx(max(gp), 3) if len(gp) else '', fx(C.quantile(gp, 0.1), 3) if len(gp) else '', fx(C.quantile(gp, 0.9), 3) if len(gp) else '']) + '\n'
        writeFile(os.path.join(outDir, 'raw_counts.csv'), csv)
        writeFile(os.path.join(outDir, 'intervals.csv'), icsv)
        writeFile(os.path.join(outDir, 'denominators.csv'), dcsv)
    # CSV Teil A
    scsv = C.csvLine(['profil', 'stufe', 'laeufe_erreicht', 'laeufe_komplett', 'tode_in_stufe', 'minuten', 'tage', 'blicke', 'blicke_pro_tag', 'bedarfe', 'bedarfe_pro_tag',
                      'pflegeminuten', 'pflegemin_pro_tag', 'wach_h_pro_tag', 'takt_aktion_min', 'takt_bedarf_min', 'wach_minuten', 'aktionen_wach', 'bedarfe_wach']) + '\n'
    tcsv = C.csvLine(['profil', 'kennzahl', 'zeitaufwand', 'minuten_gesamt', 'minuten_pro_tag', 'anzahl_gesamt', 'anzahl_pro_tag']) + '\n'

    def fn(v, d):
        return '' if v is None else fx(v, d)
    for pk in profiles:
        for x in aggStage[pk]:
            scsv += C.csvLine([pk, x['stufe'], x['reached'], x['complete'], x['deaths'], x['mins'], fx(x['days'], 4), x['looks'], fn(x['looksPD'], 4), x['events'],
                               fn(x['eventsPD'], 4), x['kid'], fn(x['kidPD'], 4), fn(x['awakeH'], 4),
                               fn(x['actEvery'], 4), fn(x['needEvery'], 4), x['dayMin'], x['dayAct'], x['dayEv']]) + '\n'
        for x in aggTotal[pk]['acts']:
            tcsv += C.csvLine([pk, x['name'], x['cost'], x['minutes'], fx(x['minPD'], 4), fn(x['count'], 2), fn(x['countPD'], 4)]) + '\n'
        for x in aggTotal[pk]['needs']:
            tcsv += C.csvLine([pk, 'Bedarf ' + x['name'], '', '', '', x['count'], fx(x['perDay'], 4)]) + '\n'
        tcsv += C.csvLine([pk, 'Zufallskrankheiten', '', '', '', aggTotal[pk]['illness'], fx(div(aggTotal[pk]['illness'], aggTotal[pk]['aliveDays']), 4)]) + '\n'
    writeFile(os.path.join(outDir, 'agg_stage.csv'), scsv)
    writeFile(os.path.join(outDir, 'agg_total.csv'), tcsv)
    writeFile(os.path.join(outDir, 'params.json'), jdumps({
        'source': args['source'], 'runs': N, 'seed': SEED, 'level': LEVEL_LABELS[LEVEL], 'profiles': profiles, 'config': args['config'] or 'Standardwerte der exe', 'sets': args['set'],
        'configWarnings': J['warnings'], 'exe': exe, 'exeSha': exeSha, 'summaryHash': J['hashes'], 'lives': lives, 'liveSeeds': [SEED, SEED + lives - 1] if traceAcc else None, 'lifeInfo': lifeInfo,
        'msAgg': main_['ms'], 'msTrace': traceMs, 'seconds': (C.nowMs() - t0) / 1000
    }, 2))
    err('Fertig in ' + toFixed((C.nowMs() - t0) / 1000, 1) + ' s -> ' + outDir)
    print(outDir)


main()
