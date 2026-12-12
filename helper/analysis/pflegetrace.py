"""Pflege-Frequenz aus den Beispiel-Laeufen (traces) von pflege_sim.exe.

Ersatz fuer die fruehere Instrumentierung des JS-Kerns (Haken A.h.*). Die exe liefert je Profil nur EINEN Beispiel-Lauf
mit Minuten-Reihen (traces.first = Lauf 0 des Seeds; traces.death = erster Todes-Lauf). Daraus werden die Ereignisse
je Minute rekonstruiert:

  exakt aus dem Trace:   Aktionen (acts: Minute/Code), Geweckt, Zufallskrankheit, Haeufchen (poops), Blicke
                         (verschiedene Minuten mit Aktion), Bedarf Haeufchen-Phase, Bedarf Krank, Mangel Haeufchen,
                         Schlaf-Beginn und Betriebsart-Minuten (aus state), Schonzeit/Kindnacht/Wochenende (aus Config)
  Naeherung (Endwerte):  Bedarf Hunger/Langeweile/Hygiene und Mangel Verhungern/Muede/Langeweile/Dreckig. Der Trace
                         speichert die Werte am Minutenende (nach den Kind-Aktionen), der Simulator wertet sie vor den
                         Kind-Aktionen derselben Minute aus: Beginnt ein Bedarf in einer Minute, in der das Kind sofort
                         handelt, fehlt er im Trace.
  nicht ableitbar:       Haeufchen-Uhr abgelaufen ohne Haeufchen (keine Mahlzeit / in Betreuung)

Zeilen-Schluessel und Definitionen wie im frueheren pflegefrequenz.js (JS-Haken), damit Ausgaben vergleichbar bleiben.
"""
import re

import common as C

STAGES = [1, 2, 3, 4, 5]
STAGE_LABELS = ['Ei', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt']
CODE_KEY = {0: 'fuettern', 1: 'spielen', 2: 'baden', 3: 'sauber', 4: 'medizin', 5: 'licht', 7: 'drauf', 8: 'kuchen'}

# [Schluessel, Gruppe, Bezeichnung, Zuordnung, Quelle]; Quelle: E exakt (Trace), N Naeherung (Trace-Endwerte), X nicht ableitbar
ROWS = [
    ['fuettern', 'Aktion', 'Füttern Fisch/Knochen (je Portion)', 'acts Code 0 „Füttern“; Satt +40 × Portion-Faktor der Stufe', 'E'],
    ['kuchen', 'Aktion', 'Kuchen (Ersatz fürs Spielen)', 'acts Code 8 „Kuchen“; zählt in kidAct[0] mit Füttern', 'E'],
    ['fuettern_ges', 'Aktion', 'Füttern gesamt (Fisch + Kuchen)', 'Codes 0 + 8 (kidAct[0])', 'E'],
    ['spielen', 'Aktion', 'Spielen (je Runde)', 'acts Code 1 „Spielen“; max. Runden je Blick laut Profil', 'E'],
    ['baden', 'Aktion', 'Baden', 'acts Code 2 „Baden“', 'E'],
    ['sauber', 'Aktion', 'Sauber machen (je Häufchen)', 'acts Code 3 „Sauber machen“; eine Aktion je weggeräumtem Häufchen', 'E'],
    ['medizin', 'Aktion', 'Medizin', 'acts Code 4 „Medizin“', 'E'],
    ['licht', 'Aktion', 'Licht', 'acts Code 5 „Licht“ (Licht an oder aus: Morgen-Ritual, Kontroll-Blick in der Nacht mit anschließendem Licht aus, Abend-Ritual; Code 5 unterscheidet nicht)', 'E'],
    ['betr_abgabe', 'Aktion', 'Betreuung: abgeben', 'acts Code 6, state der Minute = Betreuung (3)', 'E'],
    ['betr_abholen', 'Aktion', 'Betreuung: abholen', 'acts Code 6, state der Minute ≠ Betreuung', 'E'],
    ['drauf', 'Aktion', 'Nur draufschauen (Blick ohne Aktion)', 'acts Code 7 „Draufschauen“ (nur wenn der Blick sonst nichts kostet)', 'E'],
    ['blicke', 'Aktion', 'Blicke insgesamt (Besuche beim Tier)', 'verschiedene Minuten mit mind. einer Aktion Code 0-8 (ein Blick je Minute; Blick in Betreuung ohne Pflege hat keine Aktion und zählt auch im Simulator nicht)', 'E'],
    ['geweckt', 'Aktion', 'Tier geweckt (Folge von Pflege bei Schlaf)', 'acts Code 10 „Geweckt“', 'E'],
    ['sum_alle', 'Summe', 'Summe Eingriffe (alle Aktionen außer Draufschauen)', 'Codes 0,8,1,2,3,4,5,6', 'E'],
    ['sum_kern', 'Summe', 'Summe Kernpflege (ohne Licht und Betreuung)', 'Codes 0,8,1,2,3,4', 'E'],
    ['sum_mit_drauf', 'Summe', 'Summe inkl. Draufschauen (= Minuten-Summe des Simulators)', 'Codes 0-8 (ohne Geweckt)', 'E'],
    ['n_haeufchen', 'Anlass', 'Häufchen erscheint', 'poops: Beginn je Häufchen', 'E'],
    ['n_haeufchen_aus', 'Anlass', 'Häufchen-Uhr abgelaufen, aber kein Häufchen (keine Mahlzeit)', 'NICHT im Trace (Zustand poopFed der Spiellogik)', 'X'],
    ['n_haeufchen_betr', 'Anlass', 'Häufchen-Uhr abgelaufen in Betreuung (kein Häufchen)', 'NICHT im Trace (poopDue in Betreuung)', 'X'],
    ['n_hunger', 'Anlass', 'Bedarf Hunger (Satt unter {bedarf_satt} beginnt)', 'satt am Minutenende < auswertung.bedarf_satt, steigende Flanke', 'N'],
    ['n_langeweile', 'Anlass', 'Bedarf Langeweile (Spaß unter {bedarf_spass} beginnt)', 'spass am Minutenende < auswertung.bedarf_spass, steigende Flanke', 'N'],
    ['n_hygiene', 'Anlass', 'Bedarf Hygiene/dreckig (Hygiene unter {bedarf_hygiene} beginnt)', 'hyg am Minutenende < auswertung.bedarf_hygiene, steigende Flanke', 'N'],
    ['n_haeufchen_phase', 'Anlass', 'Bedarf Häufchen (erstes Häufchen einer Phase liegt)', 'poops: mind. ein Häufchen liegt (Beginn bis Entfernung einschl.), steigende Flanke', 'E'],
    ['n_krank', 'Anlass', 'Bedarf Krank (krank ohne Heil-Buff beginnt)', 'state krank und (kein Buff oder Medizin in dieser Minute), steigende Flanke', 'E'],
    ['sum_bedarf', 'Summe', 'Summe Bedarfs-Ereignisse (Hunger+Langeweile+Hygiene+Häufchen-Phase+Krank)', '= eventsPerDay des Simulators (hier mit Näherung bei Hunger/Langeweile/Hygiene)', 'N'],
    ['n_zufallskrank', 'Anlass', 'Zufallskrankheit (HP-Schlag)', 'acts Code 9 „Zufallskrankheit“', 'E'],
    ['m_verhungern', 'Mangel', 'Mangel Verhungern (Satt unter {verhungern_unter} beginnt)', 'satt < hp.verhungern_unter (Minutenende), steigende Flanke', 'N'],
    ['m_muede', 'Mangel', 'Mangel Müdigkeit (Fitness unter {muede_unter} beginnt)', 'fit < hp.muede_unter (Minutenende), steigende Flanke', 'N'],
    ['m_langeweile', 'Mangel', 'Mangel Langeweile (Spaß unter {langeweile_unter} beginnt)', 'spass < hp.langeweile_unter (Minutenende), steigende Flanke', 'N'],
    ['m_haeufchen', 'Mangel', 'Mangel Häufchen (liegt ≥ {haeufchen_toleranz} min)', 'ältestes liegendes Häufchen ≥ hygiene.haeufchen_toleranz min alt, steigende Flanke', 'E'],
    ['m_dreckig', 'Mangel', 'Mangel Schmutz (Hygiene unter {dreckig_unter} beginnt)', 'hyg < hygiene.dreckig_unter (Minutenende), steigende Flanke', 'N'],
    ['s_nickerchen', 'Schlaf', 'Nickerchen beginnt (Tier müde, Fitness unter {nickerchen_unter})', 'Betriebsart (state der Vorminute) wechselt auf Nickerchen', 'E'],
    ['s_nachtschlaf', 'Schlaf', 'Nachtschlaf beginnt (Licht aus + Schonzeit)', 'Betriebsart (state der Vorminute) wechselt auf Nachtschlaf', 'E']
]
KEYS = [r[0] for r in ROWS]
# Bezeichnungen enthalten Platzhalter {schluessel} fuer Schwellen aus der Konfiguration; setConfig(cfg) setzt die Werte der exe ein
# (ROWS[i][2] und LABEL werden an Ort und Stelle aktualisiert). Vor dem Aufruf steht "Schwelle" statt der Zahl.
TEMPLATE = {r[0]: r[2] for r in ROWS}
LABEL = {}


def setConfig(cfg):
    v = {
        'bedarf_satt': cfg['auswertung']['bedarf_satt'], 'bedarf_spass': cfg['auswertung']['bedarf_spass'], 'bedarf_hygiene': cfg['auswertung']['bedarf_hygiene'],
        'verhungern_unter': cfg['hp']['verhungern_unter'], 'muede_unter': cfg['hp']['muede_unter'], 'langeweile_unter': cfg['hp']['langeweile_unter'],
        'dreckig_unter': cfg['hygiene']['dreckig_unter'], 'haeufchen_toleranz': cfg['hygiene']['haeufchen_toleranz'], 'nickerchen_unter': cfg['schlaf']['nickerchen_unter']
    }
    for r in ROWS:
        r[2] = re.sub(r'\{(\w+)\}', lambda m: C.S(v[m.group(1)]) if (cfg and v.get(m.group(1)) is not None) else 'Schwelle', TEMPLATE[r[0]])
        LABEL[r[0]] = r[2]


for _r in ROWS:
    _r[2] = re.sub(r'\{(\w+)\}', 'Schwelle', TEMPLATE[_r[0]])
    LABEL[_r[0]] = _r[2]
SOURCE = {r[0]: r[4] for r in ROWS}
SUMS = {
    'sum_alle': ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin', 'licht', 'betr_abgabe', 'betr_abholen'],
    'sum_kern': ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin'],
    'sum_mit_drauf': ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin', 'licht', 'betr_abgabe', 'betr_abholen', 'drauf'],
    'fuettern_ges': ['fuettern', 'kuchen'],
    'sum_bedarf': ['n_hunger', 'n_langeweile', 'n_hygiene', 'n_haeufchen_phase', 'n_krank']
}
SUM_OF = {}
for _s, _ks in SUMS.items():
    for _k in _ks:
        SUM_OF.setdefault(_k, []).append(_s)


def newCell():
    return {'n': 0, 'schon': 0, 'kn': 0, 'we': 0, 'min': 0, 'gaps': [], 'runRates': [], 'pts': 0}


def newStageAcc():
    return {'runsReached': 0, 'runsComplete': 0, 'mins': 0, 'schonMin': 0, 'knMin': 0, 'weMin': 0, 'modeMin': [0, 0, 0, 0, 0], 'keys': {k: newCell() for k in KEYS}}


def newAcc():
    return {s: newStageAcc() for s in STAGES}


def inWindow(m, a, b):
    if a == b:
        return False
    return (m >= a and m < b) if a < b else (m >= a or m < b)


def analyseLife(t, cfg, acc):
    """Rechnet einen Beispiel-Lauf (Trace-Objekt aus der JSON-Ausgabe) in den Akkumulator `acc` (newAcc) ein.
    cfg = config aus der JSON-Ausgabe der exe."""
    Z = cfg['zeitaufwand']
    COST = {0: Z['fuettern'], 1: Z['spielen'], 2: Z['baden'], 3: Z['sauber'], 4: Z['medizin'], 5: Z['licht'], 6: Z['betreuung'], 7: Z['draufschauen'], 8: Z['fuettern']}
    nSatt, nSpass, nHyg = cfg['auswertung']['bedarf_satt'], cfg['auswertung']['bedarf_spass'], cfg['auswertung']['bedarf_hygiene']
    uHunger, uMuede, uLw = cfg['hp']['verhungern_unter'], cfg['hp']['muede_unter'], cfg['hp']['langeweile_unter']
    uDreck, poopTol = cfg['hygiene']['dreckig_unter'], cfg['hygiene']['haeufchen_toleranz']
    schonAb, schonBis = cfg['schlaf']['schonzeit_ab'], cfg['schlaf']['schonzeit_bis']
    tb = cfg['tagesabschnitte']
    length, ends, startMin, startDow = t['len'], t['ends'], t['startMin'], t['startDow']
    died = t['end'] == 'tod'
    lastNeed = length - 2 if died else length - 1   # im Todes-Minute laufen die Bedarfs-Ereignisse nicht mehr

    def stageAt(i):
        for s in range(len(ends)):
            if i < ends[s]:
                return s
        return 5

    def ctxAt(i):
        ab = startMin + i
        mod = ab % 1440
        day = (ab - mod) // 1440
        dow = (startDow + day) % 7
        return {'mod': mod, 'we': 1 if dow >= 5 else 0, 'schon': 1 if inWindow(mod, schonAb, schonBis) else 0,
                'kn': 1 if (mod < tb['morgen_ab'] or mod >= tb['nacht_ab']) else 0}

    run = {'ev': {}, 'mins': {}}
    for s in STAGES:
        run['ev'][s] = {}
        run['mins'][s] = 0
    events = []   # { i, key, minutes }; Reihenfolge je Minute: Aktionen, dann Rest

    def add(i, key, minutes=None):
        events.append({'i': i, 'key': key, 'minutes': minutes or 0, 'ord': len(events)})

    # Aktionen je Minute
    medAt = set()
    actMin = {}   # geordnet wie ein JS-Set
    abgabeMin = []
    acts = t['acts']
    for q in range(0, len(acts), 2):
        i, code = acts[q], acts[q + 1]
        if code == 9:
            add(i, 'n_zufallskrank')
            continue
        if code == 10:
            add(i, 'geweckt')
            continue
        if 0 <= code <= 8:
            actMin[i] = True
        if code == 4:
            medAt.add(i)
        if code == 6:
            if (t['state'][i] & 7) == 3:
                key = 'betr_abgabe'
                abgabeMin.append(i)
            else:
                key = 'betr_abholen'
        else:
            key = CODE_KEY.get(code)
        if not key:
            raise RuntimeError('Unbekannter Aktionscode ' + C.S(code))
        add(i, key, COST[code])
    for i in actMin:
        add(i, 'blicke')

    # Haeufchen: Beginn, liegend je Minute (Beginn bis Entfernung einschliesslich)
    poops = [{'s': t['poops'][q], 'e': t['poops'][q + 1]} for q in range(0, len(t['poops']), 2)]
    poops.sort(key=lambda p: p['s'])
    for p in poops:
        add(p['s'], 'n_haeufchen')

    # Minuten-Schleife (lebende Minuten): Bedarfe, Maengel, Schlaf, Betriebsart
    startStage = ends[0]
    lastMode = 0
    pi = 0
    needOpen = [False] * 5
    defPrev = [False] * 5
    active = []     # liegende Haeufchen dieser Minute, nach Beginn sortiert (aeltestes zuerst)
    tickInfo = []   # je lebender Minute: { i, st, mode, c }
    DEF_KEY = ['m_verhungern', 'm_muede', 'm_langeweile', 'm_haeufchen', 'm_dreckig']
    NEED_KEY = ['n_hunger', 'n_langeweile', 'n_hygiene', 'n_haeufchen_phase', 'n_krank']
    for i in range(startStage, length):
        st = stageAt(i)
        if st < 1:
            continue
        c = ctxAt(i)
        # Betriebsart zu Minutenbeginn: Stand am Ende der Vorminute; Ei = wach (wie die fruehere JS-Auswertung; das Ende der
        # Betreuung nach betreuung.max_dauer zaehlt erst ab der Folgeminute als wach)
        mode = (t['state'][i - 1] & 7) if i > 0 else 0
        if mode == 4:
            mode = 0
        tickInfo.append({'i': i, 'st': st, 'mode': mode, 'c': c})
        # liegende Haeufchen dieser Minute (Beginn <= i <= Entfernung)
        while pi < len(poops) and poops[pi]['s'] <= i:
            active.append(poops[pi])
            pi += 1
        for k in range(len(active) - 1, -1, -1):
            if active[k]['e'] < i:
                del active[k]
        # Maengel (Schritt 4, vor den Kind-Aktionen; auch in der Todes-Minute)
        dfl = [t['satt'][i] < uHunger, t['fit'][i] < uMuede, t['spass'][i] < uLw, len(active) > 0 and i - active[0]['s'] >= poopTol, t['hyg'][i] < uDreck]
        for k in range(5):
            if dfl[k] and not defPrev[k]:
                add(i, DEF_KEY[k])
            defPrev[k] = dfl[k]
        # Bedarfs-Ereignisse (Schritt 7)
        if i <= lastNeed:
            sick = (t['state'][i] & 16) != 0
            buff = (t['state'][i] & 32) != 0
            cond = [t['satt'][i] < nSatt, t['spass'][i] < nSpass, t['hyg'][i] < nHyg, len(active) > 0, sick and (not buff or i in medAt)]
            for k in range(5):
                if cond[k] and not needOpen[k]:
                    add(i, NEED_KEY[k])
                needOpen[k] = cond[k]
        if mode != lastMode:
            if mode == 1:
                add(i, 's_nachtschlaf')
            elif mode == 2:
                add(i, 's_nickerchen')
            lastMode = mode

    # Ereignisse in Zeitreihenfolge einrechnen
    events.sort(key=lambda e: (e['i'], e['ord']))

    def rec1(key, minutes, st, i, c):
        cell = acc[st]['keys'][key]
        cell['n'] += 1
        if c['schon']:
            cell['schon'] += 1
        if c['kn']:
            cell['kn'] += 1
        if c['we']:
            cell['we'] += 1
        cell['min'] += minutes
        run['ev'][st].setdefault(key, []).append(i)

    for e in events:
        st = stageAt(e['i'])
        if st < 1:
            continue
        c = ctxAt(e['i'])
        rec1(e['key'], e['minutes'], st, e['i'], c)
        for s in SUM_OF.get(e['key'], []):
            rec1(s, e['minutes'], st, e['i'], c)
    for x in tickInfo:
        a = acc[x['st']]
        a['mins'] += 1
        run['mins'][x['st']] += 1
        if x['c']['schon']:
            a['schonMin'] += 1
        if x['c']['kn']:
            a['knMin'] += 1
        if x['c']['we']:
            a['weMin'] += 1
        a['modeMin'][x['mode']] += 1
    # Lauf-Ende: Laeufe, Zeitpunkte, Abstaende, Lauf-Raten
    for s in STAGES:
        m = run['mins'][s]
        if m > 0:
            acc[s]['runsReached'] += 1
        if m >= ends[s] - ends[s - 1]:
            acc[s]['runsComplete'] += 1
        for k in KEYS:
            lst = run['ev'][s].get(k) or []
            cell = acc[s]['keys'][k]
            prev = None
            for tm in lst:
                if prev is None or tm != prev:
                    cell['pts'] += 1
                if prev is not None and tm != prev:
                    cell['gaps'].append(tm - prev)
                prev = tm
            if m >= 360:
                cell['runRates'].append(len(lst) / (m / 1440))
    return {'died': died, 'aliveMinutes': len(tickInfo)}
