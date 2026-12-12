"""Balancing-Bausteine (Python, nur Standardbibliothek): Varianten-Register, Lauf mit Zwischenspeicher, Kennzahlen.

  VARIANTS / variantsOf(sel)     Register aller Varianten: id -> { exp, label, sets }. E0 = Standard (Standardwerte der exe = Paket A);
                                 alle historischen Varianten (E1 ... L_*, R1*, A*) tragen ALT (Werte vor dem Balancing) als Basis
  ALT                            --set-Liste der Werte vor dem Balancing (setPreBalancing in tools/sim/test.cpp); Variante "ALT"
  PAKET_G / PAKET_U / PAKET_A    --set-Listen der Pakete (Delta auf ALT); PAKET_A = endgueltige Standardwerte (bereinigt)
  runVariant(opts)               pflege_sim.exe mit --agg --no-trace, Ergebnis gzip im Rohdaten-Ordner zwischengespeichert
  metrics(json, lvl, prof)       flaches Kennzahlen-Objekt je Stufe x Profil aus summary + agg
  exeHash(exe)                   SHA-256-Praefix der exe (fuer params.json)

Kennzahlen kommen ausschliesslich aus summary/agg der exe (exakt, ueber alle Laeufe); nichts wird geschaetzt. Ausnahme
ist der Median der Lebensdauer: die Todeszeiten stehen einzeln im Aggregat, Engel-Leben nur als Summe -> Engel werden mit
ihrem exakten Mittel angesetzt (Engel-Leben dauern 24495-24510 min, je nach Schluepfzeit 15-30 min; Streuung <= 0,011 d).
"""
import os
import re

import common as C
from common import div, jdumps, jsSum

LEVELS = ['normal', 'schwer', 'ultra']
PROFILES = ['aktiv', 'normal', 'faul']
CAUSES = ['Verhungern', 'Müdigkeit', 'Langeweile', 'Häufchen', 'Schmutz']
ACTS = ['Füttern', 'Spielen', 'Baden', 'Sauber', 'Medizin', 'Licht', 'Abgabe', 'Blick', 'Kuchen', 'Abholung']
TARGET = {'normal': 5, 'schwer': 25, 'ultra': 46}   # Referenz Sterberate Profil "normal" in %

PAKET_G = [
    'hp.verhungern_unter=20', 'hp.langeweile_unter=20', 'hygiene.dreckig_unter=20', 'hp.mittel_unter=50', 'hp.mittel_faktor=25',
    'hp.medizin_modus=1', 'allein.max_pro_tag=0', 'schlaf.haeufchen_nacht_max=1', 'schlaf.schonzeit_haeufchen=1',
    'schlaf.schonzeit_spass_modus=1', 'schlaf.schonzeit_spass=50', 'aktionen.spielen_ab_hp=60',
    'profile.aktiv.verhalten.licht_morgen=100', 'profile.normal.verhalten.licht_morgen=90', 'profile.faul.verhalten.licht_morgen=50'
]
STARK20 = ['hp.verhungern_unter=20', 'hp.langeweile_unter=20', 'hygiene.dreckig_unter=20']
LICHT = ['profile.aktiv.verhalten.licht_morgen=100', 'profile.normal.verhalten.licht_morgen=90', 'profile.faul.verhalten.licht_morgen=50']
D_AUS = ['allein.max_pro_tag=0']
E_HAEUF = ['schlaf.haeufchen_nacht_max=1', 'schlaf.schonzeit_haeufchen=1']


def plus(base, extra):
    """Ersetzt/ergaenzt --set-Werte (spaeterer Wert gewinnt ohnehin in der exe; hier nur lesbar zusammensetzen)."""
    return list(base) + list(extra)


# Seit dem Einbau von Paket A (A115) sind die Standardwerte der exe = Paket A. Alle historischen Varianten (E1 ... L_*) sind
# Deltas auf die Werte VOR dem Balancing: ALT = setPreBalancing() aus tools/sim/test.cpp (Quelle der Wahrheit; hier als --set-Liste).
# Das Licht-Fenster "Licht aus bis Taghell (8:00)" ist kein Regler und gilt auch fuer ALT (neu gegenueber den Runden 1-4).
ALT = [
    'hp.verhungern_unter=10', 'hp.langeweile_unter=10', 'hygiene.dreckig_unter=20', 'hp.mittel_unter=0', 'hp.mittel_faktor=25',
    'hp.mittel_erholung=0', 'hp.medizin_modus=0', 'aktionen.spielen_ab_hp=80', 'aktionen.spielen_krank_spass=0', 'aktionen.spielen_krank_fitness=100',
    'allein.max_pro_tag=360', 'schlaf.haeufchen_nacht_max=0', 'schlaf.schonzeit_haeufchen=0', 'schlaf.schonzeit_spass_modus=0', 'schlaf.schonzeit_spass=25',
    'schlaf.aufwachen_licht=1', 'betreuung.modus=0', 'betreuung.abbau=50', 'betreuung.satt_min=40', 'betreuung.fitness_min=40', 'betreuung.spass_min=10',
    'schwierigkeit.normal.abbau=100', 'schwierigkeit.normal.hp_verlust=100', 'schwierigkeit.normal.krankheit=100',
    'schwierigkeit.schwer.abbau=110', 'schwierigkeit.schwer.hp_verlust=165', 'schwierigkeit.schwer.krankheit=200',
    'schwierigkeit.ultra.abbau=115', 'schwierigkeit.ultra.hp_verlust=200', 'schwierigkeit.ultra.krankheit=200',
    'profile.aktiv.verhalten.licht_morgen=0', 'profile.normal.verhalten.licht_morgen=0', 'profile.faul.verhalten.licht_morgen=0',
    'profile.aktiv.verhalten.nacht_licht=0', 'profile.normal.verhalten.nacht_licht=0', 'profile.faul.verhalten.nacht_licht=0',
    # Fragerunde J (Stand 12.12.): neue Regler mit neutralem Wert = alte Regel. Der Heil-Buff-Bugfix (volle 60 min) ist kein Regler und gilt auch fuer ALT.
    'hp.langeweile_muede_pause=0', 'hp.medizin_ablehnen=0', 'schlaf.nacht_medizin_weckt=0', 'schlaf.wieder_einschlafen_aus=0',
    'schlaf.wieder_einschlafen_an=0', 'schlaf.unruhig_nickerchen=0', 'betreuung.max_dauer=8'   # betreuung.spass_min steht oben (ALT 10, Paket U/A 20)
]


def uniq(sets):
    """Letzter Wert je Schluessel gewinnt, Reihenfolge des ersten Auftretens bleibt (bereinigte --set-Liste)."""
    m = {}
    for s in sets:
        i = s.index('=')
        m[s[:i]] = s[i + 1:]
    return [k + '=' + v for k, v in m.items()]


VARIANTS = {}


def def_(id, exp, label, sets):
    """Historische Variante: Delta auf ALT (reproduzierbar, unabhaengig von den Standardwerten der exe)."""
    VARIANTS[id] = {'id': id, 'exp': exp, 'label': label, 'sets': ALT + list(sets)}


def defStd(id, exp, label, sets):
    """Variante relativ zu den Standardwerten der exe (Paket A), ohne ALT."""
    VARIANTS[id] = {'id': id, 'exp': exp, 'label': label, 'sets': list(sets)}


def KID(a, n, f):
    out = []
    for p, v in (('aktiv', a), ('normal', n), ('faul', f)):
        for k in ('fuettern_unter', 'spielen_unter', 'baden_unter'):
            out.append('profile.' + p + '.reaktion.' + k + '=' + C.S(v))
    return out


defStd('E0', 'E0', 'Standard (Standardwerte der exe = Paket A)', [])
def_('ALT', 'E0', 'ALT = Werte vor dem Balancing (frueherer "Ist-Stand" E0)', [])
for v in (60, 50, 40):
    def_('E1_' + str(v), 'E1', 'spielen_ab_hp=' + str(v), ['aktionen.spielen_ab_hp=' + str(v)])
def_('E2a', 'E2', 'a: Stark-Schwellen 20', STARK20)
for f in (15, 25, 40):
    def_('E2b_' + str(f), 'E2', 'b: a + mittel_unter=50, mittel_faktor=' + str(f), plus(STARK20, ['hp.mittel_unter=50', 'hp.mittel_faktor=' + str(f)]))
def_('E2c', 'E2', 'c: b(25) + medizin_modus=1', plus(STARK20, ['hp.mittel_unter=50', 'hp.mittel_faktor=25', 'hp.medizin_modus=1']))
def_('E2d', 'E2', 'd: allein.max_pro_tag=0', D_AUS)
def_('E2e', 'E2', 'e: d + haeufchen_nacht_max=1 + schonzeit_haeufchen=1', plus(D_AUS, E_HAEUF))
for v in (25, 50, 100):
    def_('E2f_' + str(v), 'E2', 'f: e + schonzeit_spass_modus=1, schonzeit_spass=' + str(v),
         plus(plus(D_AUS, E_HAEUF), ['schlaf.schonzeit_spass_modus=1', 'schlaf.schonzeit_spass=' + str(v)]))
def_('E2g', 'E2', 'g: licht_morgen 100/90/50 (aktiv/normal/faul)', LICHT)
# Zusatz (nicht verlangt): dieselben Regeln einzeln auf Standard, ohne die Vorstufen der Ketten
def_('E2x_mittel25', 'E2x', 'Zusatz: nur mittel_unter=50, mittel_faktor=25 (Stark-Schwellen Standard)', ['hp.mittel_unter=50', 'hp.mittel_faktor=25'])
def_('E2x_medizin1', 'E2x', 'Zusatz: nur medizin_modus=1', ['hp.medizin_modus=1'])
def_('E2x_haeufchen', 'E2x', 'Zusatz: nur haeufchen_nacht_max=1 + schonzeit_haeufchen=1', E_HAEUF)
def_('E2x_spass50', 'E2x', 'Zusatz: nur schonzeit_spass_modus=1, schonzeit_spass=50', ['schlaf.schonzeit_spass_modus=1', 'schlaf.schonzeit_spass=50'])
def_('E3_G', 'E3', 'Paket G', PAKET_G)
def_('E3_G_spielen50', 'E3', 'Paket G, spielen_ab_hp=50', plus(PAKET_G, ['aktionen.spielen_ab_hp=50']))
def_('E3_G_mittel40', 'E3', 'Paket G, mittel_unter=40', plus(PAKET_G, ['hp.mittel_unter=40']))
def_('E3_G_faktor15', 'E3', 'Paket G, mittel_faktor=15', plus(PAKET_G, ['hp.mittel_faktor=15']))
def_('E3_G_faktor40', 'E3', 'Paket G, mittel_faktor=40', plus(PAKET_G, ['hp.mittel_faktor=40']))
def_('E3x_G_modus0', 'E3x', 'Zusatz: Paket G, aber hp.medizin_modus=0', plus(PAKET_G, ['hp.medizin_modus=0']))
def_('E5_G_krank0', 'E5', 'Paket G, hp.krankheit_chance=0', plus(PAKET_G, ['hp.krankheit_chance=0']))
def_('E5_E0_krank0', 'E5', 'Zusatz: ALT (frueherer Ist-Stand), hp.krankheit_chance=0', ['hp.krankheit_chance=0'])

# Runde 2: Basis R1 = Paket G + ruhiges Spiel unter spielen_ab_hp (Spaß 50 %, Fitness 50 %) + Erholung in der Mittel-Zone
R1 = PAKET_G + ['aktionen.spielen_krank_spass=50', 'aktionen.spielen_krank_fitness=50', 'hp.mittel_erholung=1']
def_('R1', 'R1', 'R1 = Paket G + spielen_krank_spass=50, spielen_krank_fitness=50, mittel_erholung=1', R1)
def_('R1q30', 'R1', 'R1, spielen_krank_spass=30', plus(R1, ['aktionen.spielen_krank_spass=30']))
def_('R1m0', 'R1', 'R1, hp.mittel_erholung=0 (nur ruhiges Spiel)', plus(R1, ['hp.mittel_erholung=0']))
def_('R1e0', 'R1', 'R1, spielen_krank_spass=0 (nur Erholung)', plus(R1, ['aktionen.spielen_krank_spass=0']))
def_('R1u40', 'R1', 'R1, hp.mittel_unter=40', plus(R1, ['hp.mittel_unter=40']))
def_('R1f15', 'R1', 'R1, hp.mittel_faktor=15', plus(R1, ['hp.mittel_faktor=15']))
def_('R1f40', 'R1', 'R1, hp.mittel_faktor=40', plus(R1, ['hp.mittel_faktor=40']))
def_('R1sp50', 'R1', 'R1, aktionen.spielen_ab_hp=50', plus(R1, ['aktionen.spielen_ab_hp=50']))
def_('R1kid', 'R1', 'R1, Kind reagiert früher (reaktion.{fuettern,spielen,baden}_unter aktiv 70, normal 60, faul 40)', plus(R1, KID(70, 60, 40)))
def_('R1al', 'R1', 'R1 + allein.max_pro_tag=360 (Allein-Schutz an)', plus(R1, ['allein.max_pro_tag=360']))
def_('R1med0', 'R1', 'R1 + hp.medizin_modus=0 (Referenz)', plus(R1, ['hp.medizin_modus=0']))
for _v in list(VARIANTS.values()):
    if re.match(r'^R1', _v['id']):
        _v['exp'] = 'R2'   # Gruppe "R2" (die Id "R1" selbst bleibt einzeln waehlbar)

# Runde 3: Nutzer-Paket U (neue Regler betreuung.*, nacht_licht). K1 = Krankheitsfaktor Standard (Schwer/Ultra 200), K0 = Schwer/Ultra krankheit 100.
PAKET_U = [
    'hp.verhungern_unter=20', 'hp.langeweile_unter=20', 'hygiene.dreckig_unter=20', 'hp.mittel_unter=40', 'hp.mittel_faktor=25',
    'hp.mittel_erholung=1', 'hp.medizin_modus=1', 'aktionen.spielen_ab_hp=50', 'aktionen.spielen_krank_spass=50', 'aktionen.spielen_krank_fitness=50',
    'allein.max_pro_tag=0', 'schlaf.haeufchen_nacht_max=1', 'schlaf.schonzeit_haeufchen=1', 'schlaf.schonzeit_spass_modus=1', 'schlaf.schonzeit_spass=50',
    'schlaf.aufwachen_licht=2', 'betreuung.modus=1', 'betreuung.abbau=50', 'betreuung.satt_min=40', 'betreuung.fitness_min=50', 'betreuung.spass_min=20',
    'profile.aktiv.verhalten.licht_morgen=100', 'profile.normal.verhalten.licht_morgen=90', 'profile.faul.verhalten.licht_morgen=50',
    'profile.aktiv.verhalten.nacht_licht=100', 'profile.normal.verhalten.nacht_licht=100', 'profile.faul.verhalten.nacht_licht=100'
]
K0 = ['schwierigkeit.schwer.krankheit=100', 'schwierigkeit.ultra.krankheit=100']


def PROF3(key, v):
    return ['profile.' + p + '.verhalten.' + key + '=' + C.S(v) for p in ('aktiv', 'normal', 'faul')]


U_VAR = [   # [id, Label, Zusatz-Sets (spaeterer Wert gewinnt)]
    ['U', 'Paket U', []],
    ['U50', 'U, hp.mittel_unter=50', ['hp.mittel_unter=50']],
    ['Ub25', 'U, betreuung.abbau=25', ['betreuung.abbau=25']],
    ['Ub75', 'U, betreuung.abbau=75', ['betreuung.abbau=75']],
    ['Uak3', 'U, schlaf.aufwachen_licht=3', ['schlaf.aufwachen_licht=3']],
    ['Ukid', 'U, Kind reagiert früher (reaktion.{fuettern,spielen,baden}_unter aktiv 70, normal 60, faul 40)', KID(70, 60, 40)],
    ['L_G1', 'U, aber aktionen.spielen_ab_hp=80 (ruhiges Spiel bleibt)', ['aktionen.spielen_ab_hp=80']],
    ['L_G3', 'U, aber allein.max_pro_tag=360', ['allein.max_pro_tag=360']],
    ['L_G4', 'U, aber aufwachen_licht=1, alle licht_morgen=0, alle nacht_licht=0', ['schlaf.aufwachen_licht=1'] + PROF3('licht_morgen', 0) + PROF3('nacht_licht', 0)],
    ['L_G4n', 'U, aber alle nacht_licht=0', PROF3('nacht_licht', 0)],
    ['L_G5', 'U, aber betreuung.modus=0, Untergrenzen Standard (satt 40, fitness 40, spass 10)', ['betreuung.modus=0', 'betreuung.satt_min=40', 'betreuung.fitness_min=40', 'betreuung.spass_min=10']],
    ['L_G6', 'U, aber schonzeit_haeufchen=0, haeufchen_nacht_max=0', ['schlaf.schonzeit_haeufchen=0', 'schlaf.haeufchen_nacht_max=0']],
    ['L_zone', 'U, aber hp.mittel_unter=0, Stark-Schwellen Standard (verhungern 10, langeweile 10, dreckig 20)', ['hp.mittel_unter=0', 'hp.verhungern_unter=10', 'hp.langeweile_unter=10', 'hygiene.dreckig_unter=20']],
    ['L_med', 'U, aber hp.medizin_modus=0', ['hp.medizin_modus=0']],
    ['L_nacht', 'U, aber schlaf.schonzeit_spass_modus=0', ['schlaf.schonzeit_spass_modus=0']]
]
for _id, _label, _extra in U_VAR:
    def_(_id + '_K0', 'R3', _label + ' [K0: Schwer/Ultra krankheit 100]', PAKET_U + _extra + K0)
    def_(_id + '_K1', 'R3', _label + ' [K1: Standard-Krankheitsfaktor]', PAKET_U + _extra)

# Runde 4: Paket A = Paket U + Raster-Treffer (hp_verlust 70 / abbau 60-90-115, K0) + hp.mittel_unter=50 + aufwachen_licht=3.
# PAKET_A = endgueltige, bereinigte --set-Liste (ultra.abbau=115 nach der Abbau-Nachrechnung); sie gleicht den Standardwerten der exe.
A_SETS = ['hp.mittel_unter=50', 'schlaf.aufwachen_licht=3', 'schwierigkeit.schwer.krankheit=100', 'schwierigkeit.ultra.krankheit=100',
          'schwierigkeit.normal.hp_verlust=70', 'schwierigkeit.schwer.hp_verlust=70', 'schwierigkeit.ultra.hp_verlust=70',
          'schwierigkeit.normal.abbau=60', 'schwierigkeit.schwer.abbau=90', 'schwierigkeit.ultra.abbau=115']
PAKET_A = uniq(PAKET_U + A_SETS)
def_('A', 'R4', 'Paket A explizit = ALT + PAKET_A (liefert dieselben Zahlen wie E0 = Standard)', PAKET_A)
def_('A115', 'R4', 'Alias von A (Name aus Runde 4)', PAKET_A)
def_('A120', 'R4', 'Paket A mit schwierigkeit.ultra.abbau=120 (Stand des Auftrags Runde 4, vor der Abbau-Nachrechnung)', PAKET_A + ['schwierigkeit.ultra.abbau=120'])


def variantsOf(sel=None):
    """sel: Liste/Komma-Text aus Experiment-Namen (E0,E1,E2,E2x,E3,E5), Varianten-Ids oder "alle"."""
    if isinstance(sel, (list, tuple)):
        parts = list(sel)
    else:
        parts = [s.strip() for s in str(sel or 'alle').split(',') if s.strip()]
    out = []

    def add(v):
        if v not in out:
            out.append(v)
    for p in parts:
        if p == 'alle':
            for v in VARIANTS.values():
                add(v)
        elif p in VARIANTS:
            add(VARIANTS[p])
        else:
            hits = [v for v in VARIANTS.values() if v['exp'] == p]
            if not hits:
                raise RuntimeError('Unbekannte Variante/Experiment: ' + p)
            for v in hits:
                add(v)
    return out


def exeHash(exe):
    return C.sha256File(exe)[:12]


def runVariant(opts):
    """opts: { exe, id, sets, level ('alle'|'normal'|...), profile (Komma-Liste), runs, seed, rawDir, force, hash }
    Rohdaten: <rawDir>/<id>.json.gz = { args, exeHash, ms, json }; wird bei gleichen Argumenten und gleicher exe wiederverwendet.
    Fehler und Warnungen der exe brechen ab (z. B. unbekannter --set-Schluessel)."""
    g = opts.get
    args = C.simArgs({'runs': g('runs'), 'seed': g('seed'), 'level': g('level'), 'profile': g('profile'), 'sets': g('sets'), 'agg': True, 'noTrace': True})
    file = os.path.join(g('rawDir'), g('id') + '.json.gz') if g('rawDir') else None
    if file and not g('force') and os.path.exists(file):
        try:
            c = C.gunzipJson(file)
            if c['args'] == args and c['exeHash'] == g('hash'):
                return {'json': c['json'], 'ms': c['ms'], 'cached': True}
        except Exception:
            pass   # neu rechnen
    r = C.runSim(g('exe'), args)
    j = r['json']
    if j.get('errors') or j.get('warnings') or re.search(r'Hinweis|Fehler', r['stderr']):
        raise RuntimeError('exe meldet fuer ' + g('id') + ': errors=' + _undef(j.get('errors')) + ' warnings=' + _undef(j.get('warnings')) + ' stderr=' + r['stderr'].strip())
    if file:
        C.mkdirp(g('rawDir'))
        C.gzipJson(file, {'args': args, 'exeHash': g('hash'), 'ms': r['ms'], 'json': j})
    return {'json': j, 'ms': r['ms'], 'cached': False}


def _undef(v):
    return 'undefined' if v is None else jdumps(v)


def sum(a):
    return jsSum(a)


def colSum(m, c):
    s = 0
    for row in m:
        s = s + row[c]
    return s


def median(a):
    return C.quantile(a, 0.5)


def metrics(json, lvl, prof):
    """Kennzahlen je Stufe (lvl 0-2) und Profil aus dem JSON einer Variante."""
    o = json['byLevel'][C.S(lvl)][prof]
    s = o['summary']
    a = o['agg']
    days = s['aliveDays']
    m = {'level': LEVELS[lvl], 'profile': prof, 'runs': s['runs'], 'deaths': s['deaths'], 'deathRate': s['deathRate'], 'angels': s['angels'], 'angelRate': s['angelRate']}
    for k, c in enumerate(CAUSES):
        m['cause_' + c] = a['deathCause'][k]
    m['deathStage'] = '/'.join(C.S(x) for x in a['deathStage'][1:])
    m['lifeMean'] = s['lifeDays']
    # Median der Lebensdauer (Tage): Todeszeiten einzeln, Engel mit exaktem Mittel
    sumDeath = sum(a['deathTimes'])
    angelMean = div(div(a['lifeMin'], 1440) - sumDeath, a['angels']) if a['angels'] > 0 else None
    allT = list(a['deathTimes'])
    for _ in range(int(a['angels'])):
        allT.append(angelMean)
    m['lifeMedian'] = median(allT)
    m['angelLife'] = angelMean
    m['minPerDay'] = s['minPerDay']
    m['looksPerDay'] = s['looksPerDay']
    actsTot = sum([sum(r) for r in a['actStage']]) - colSum(a['actStage'], 7)   # alle Aktionen ausser "Blick ohne Aktion"
    m['actionsPerDay'] = div(actsTot, days)
    for k, n in enumerate(ACTS):
        m['act_' + n] = div(colSum(a['actStage'], k), days)
    for k, c in enumerate(CAUSES):
        m['def_' + c] = div(colSum(a['defMinStage'], k), days)
        m['strong_' + c] = div(colSum(a['defStrongMinStage'], k), days)
    m['eventsPerDay'] = s['eventsPerDay']
    m['alonePerDay'] = s['alonePerDay']
    m['illnessPerLife'] = s['illnessPerLife']
    m['illnessTotal'] = sum(a['illnessStage'])
    for k, n in enumerate(['appeared', 'waits', 'expired', 'skipped']):
        m['poop_' + n + '_perDay'] = div(colSum(a['poopStage'], k), days)
        m['poop_' + n + '_perLife'] = div(colSum(a['poopStage'], k), s['runs'])
    m['morningNights'] = len(a['morning'][0])
    m['morningNoLook'] = a['morningNoLook']
    for k, n in enumerate(['hp', 'satt', 'fit', 'spass', 'hyg']):
        m['morning_' + n + '_med'] = median(a['morning'][k]) if len(a['morning'][k]) else None
    m['morningDelay'] = s['morning']['delay']
    m['aliveDays'] = days
    return m


def allMetrics(json):
    rows = []
    for l in (json.get('levels') or []):
        for p in (json.get('profiles') or PROFILES):
            rows.append(metrics(json, l, p))
    return rows
