// Balancing-Bausteine (Node, nur Standardbibliothek): Varianten-Register, Lauf mit Zwischenspeicher, Kennzahlen.
//
//   VARIANTS / variantsOf(sel)     Register aller Varianten: id -> { exp, label, sets }. E0 = Standard (Standardwerte der exe = Paket A);
//                                  alle historischen Varianten (E1 ... L_*, R1*, A*) tragen ALT (Werte vor dem Balancing) als Basis
//   ALT                            --set-Liste der Werte vor dem Balancing (setPreBalancing in tools/sim/test.cpp); Variante "ALT"
//   PAKET_G / PAKET_U / PAKET_A    --set-Listen der Pakete (Delta auf ALT); PAKET_A = endgueltige Standardwerte (bereinigt)
//   runVariant(opts)               pflege_sim.exe mit --agg --no-trace, Ergebnis gzip im Rohdaten-Ordner zwischengespeichert
//   metrics(json, lvl, prof)       flaches Kennzahlen-Objekt je Stufe x Profil aus summary + agg
//   exeHash(exe)                   SHA-256-Praefix der exe (fuer params.json)
//
// Kennzahlen kommen ausschliesslich aus summary/agg der exe (exakt, ueber alle Laeufe); nichts wird geschaetzt. Ausnahme
// ist der Median der Lebensdauer: die Todeszeiten stehen einzeln im Aggregat, Engel-Leben nur als Summe -> Engel werden mit
// ihrem exakten Mittel angesetzt (Engel-Leben dauern 24495-24510 min, je nach Schluepfzeit 15-30 min; Streuung <= 0,011 d).
'use strict';

const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const crypto = require('crypto');
const C = require('./common');

const LEVELS = ['normal', 'schwer', 'ultra'];
const PROFILES = ['aktiv', 'normal', 'faul'];
const CAUSES = ['Verhungern', 'Müdigkeit', 'Langeweile', 'Häufchen', 'Schmutz'];
const ACTS = ['Füttern', 'Spielen', 'Baden', 'Sauber', 'Medizin', 'Licht', 'Abgabe', 'Blick', 'Kuchen', 'Abholung'];
const TARGET = { normal: 5, schwer: 25, ultra: 46 };   // Referenz Sterberate Profil "normal" in %

const PAKET_G = [
  'hp.verhungern_unter=20', 'hp.langeweile_unter=20', 'hygiene.dreckig_unter=20', 'hp.mittel_unter=50', 'hp.mittel_faktor=25',
  'hp.medizin_modus=1', 'allein.max_pro_tag=0', 'schlaf.haeufchen_nacht_max=1', 'schlaf.schonzeit_haeufchen=1',
  'schlaf.schonzeit_spass_modus=1', 'schlaf.schonzeit_spass=50', 'aktionen.spielen_ab_hp=60',
  'profile.aktiv.verhalten.licht_morgen=100', 'profile.normal.verhalten.licht_morgen=90', 'profile.faul.verhalten.licht_morgen=50'
];
const STARK20 = ['hp.verhungern_unter=20', 'hp.langeweile_unter=20', 'hygiene.dreckig_unter=20'];
const LICHT = ['profile.aktiv.verhalten.licht_morgen=100', 'profile.normal.verhalten.licht_morgen=90', 'profile.faul.verhalten.licht_morgen=50'];
const D_AUS = ['allein.max_pro_tag=0'];
const E_HAEUF = ['schlaf.haeufchen_nacht_max=1', 'schlaf.schonzeit_haeufchen=1'];

/** Ersetzt/ergaenzt --set-Werte (spaeterer Wert gewinnt ohnehin in der exe; hier nur lesbar zusammensetzen). */
function plus(base, extra) { return base.concat(extra); }

// Seit dem Einbau von Paket A (A115) sind die Standardwerte der exe = Paket A. Alle historischen Varianten (E1 ... L_*) sind
// Deltas auf die Werte VOR dem Balancing: ALT = setPreBalancing() aus tools/sim/test.cpp (Quelle der Wahrheit; hier als --set-Liste).
// Das Licht-Fenster "Licht aus bis Taghell (8:00)" ist kein Regler und gilt auch fuer ALT (neu gegenueber den Runden 1-4).
const ALT = [
  'hp.verhungern_unter=10', 'hp.langeweile_unter=10', 'hygiene.dreckig_unter=20', 'hp.mittel_unter=0', 'hp.mittel_faktor=25',
  'hp.mittel_erholung=0', 'hp.medizin_modus=0', 'aktionen.spielen_ab_hp=80', 'aktionen.spielen_krank_spass=0', 'aktionen.spielen_krank_fitness=100',
  'allein.max_pro_tag=360', 'schlaf.haeufchen_nacht_max=0', 'schlaf.schonzeit_haeufchen=0', 'schlaf.schonzeit_spass_modus=0', 'schlaf.schonzeit_spass=25',
  'schlaf.aufwachen_licht=1', 'betreuung.modus=0', 'betreuung.abbau=50', 'betreuung.satt_min=40', 'betreuung.fitness_min=40', 'betreuung.spass_min=10',
  'schwierigkeit.normal.abbau=100', 'schwierigkeit.normal.hp_verlust=100', 'schwierigkeit.normal.krankheit=100',
  'schwierigkeit.schwer.abbau=110', 'schwierigkeit.schwer.hp_verlust=165', 'schwierigkeit.schwer.krankheit=200',
  'schwierigkeit.ultra.abbau=115', 'schwierigkeit.ultra.hp_verlust=200', 'schwierigkeit.ultra.krankheit=200',
  'profile.aktiv.verhalten.licht_morgen=0', 'profile.normal.verhalten.licht_morgen=0', 'profile.faul.verhalten.licht_morgen=0',
  'profile.aktiv.verhalten.nacht_licht=0', 'profile.normal.verhalten.nacht_licht=0', 'profile.faul.verhalten.nacht_licht=0',
  // Fragerunde J (Stand 12.12.): neue Regler mit neutralem Wert = alte Regel. Der Heil-Buff-Bugfix (volle 60 min) ist kein Regler und gilt auch fuer ALT.
  'hp.langeweile_muede_pause=0', 'hp.medizin_ablehnen=0', 'schlaf.nacht_medizin_weckt=0', 'schlaf.wieder_einschlafen_aus=0',
  'schlaf.wieder_einschlafen_an=0', 'schlaf.unruhig_nickerchen=0', 'betreuung.max_dauer=8'   // betreuung.spass_min steht oben (ALT 10, Paket U/A 20)
];

/** Letzter Wert je Schluessel gewinnt, Reihenfolge des ersten Auftretens bleibt (bereinigte --set-Liste). */
function uniq(sets) {
  const m = new Map();
  sets.forEach(s => { const i = s.indexOf('='); m.set(s.slice(0, i), s.slice(i + 1)); });
  return [...m].map(([k, v]) => k + '=' + v);
}

const VARIANTS = {};
/** Historische Variante: Delta auf ALT (reproduzierbar, unabhaengig von den Standardwerten der exe). */
function def(id, exp, label, sets) { VARIANTS[id] = { id, exp, label, sets: ALT.concat(sets) }; }
/** Variante relativ zu den Standardwerten der exe (Paket A), ohne ALT. */
function defStd(id, exp, label, sets) { VARIANTS[id] = { id, exp, label, sets }; }

defStd('E0', 'E0', 'Standard (Standardwerte der exe = Paket A)', []);
def('ALT', 'E0', 'ALT = Werte vor dem Balancing (frueherer "Ist-Stand" E0)', []);
[60, 50, 40].forEach(v => def('E1_' + v, 'E1', 'spielen_ab_hp=' + v, ['aktionen.spielen_ab_hp=' + v]));
def('E2a', 'E2', 'a: Stark-Schwellen 20', STARK20);
[15, 25, 40].forEach(f => def('E2b_' + f, 'E2', 'b: a + mittel_unter=50, mittel_faktor=' + f, plus(STARK20, ['hp.mittel_unter=50', 'hp.mittel_faktor=' + f])));
def('E2c', 'E2', 'c: b(25) + medizin_modus=1', plus(STARK20, ['hp.mittel_unter=50', 'hp.mittel_faktor=25', 'hp.medizin_modus=1']));
def('E2d', 'E2', 'd: allein.max_pro_tag=0', D_AUS);
def('E2e', 'E2', 'e: d + haeufchen_nacht_max=1 + schonzeit_haeufchen=1', plus(D_AUS, E_HAEUF));
[25, 50, 100].forEach(v => def('E2f_' + v, 'E2', 'f: e + schonzeit_spass_modus=1, schonzeit_spass=' + v,
  plus(plus(D_AUS, E_HAEUF), ['schlaf.schonzeit_spass_modus=1', 'schlaf.schonzeit_spass=' + v])));
def('E2g', 'E2', 'g: licht_morgen 100/90/50 (aktiv/normal/faul)', LICHT);
// Zusatz (nicht verlangt): dieselben Regeln einzeln auf Standard, ohne die Vorstufen der Ketten
def('E2x_mittel25', 'E2x', 'Zusatz: nur mittel_unter=50, mittel_faktor=25 (Stark-Schwellen Standard)', ['hp.mittel_unter=50', 'hp.mittel_faktor=25']);
def('E2x_medizin1', 'E2x', 'Zusatz: nur medizin_modus=1', ['hp.medizin_modus=1']);
def('E2x_haeufchen', 'E2x', 'Zusatz: nur haeufchen_nacht_max=1 + schonzeit_haeufchen=1', E_HAEUF);
def('E2x_spass50', 'E2x', 'Zusatz: nur schonzeit_spass_modus=1, schonzeit_spass=50', ['schlaf.schonzeit_spass_modus=1', 'schlaf.schonzeit_spass=50']);
def('E3_G', 'E3', 'Paket G', PAKET_G);
def('E3_G_spielen50', 'E3', 'Paket G, spielen_ab_hp=50', plus(PAKET_G, ['aktionen.spielen_ab_hp=50']));
def('E3_G_mittel40', 'E3', 'Paket G, mittel_unter=40', plus(PAKET_G, ['hp.mittel_unter=40']));
def('E3_G_faktor15', 'E3', 'Paket G, mittel_faktor=15', plus(PAKET_G, ['hp.mittel_faktor=15']));
def('E3_G_faktor40', 'E3', 'Paket G, mittel_faktor=40', plus(PAKET_G, ['hp.mittel_faktor=40']));
def('E3x_G_modus0', 'E3x', 'Zusatz: Paket G, aber hp.medizin_modus=0', plus(PAKET_G, ['hp.medizin_modus=0']));
def('E5_G_krank0', 'E5', 'Paket G, hp.krankheit_chance=0', plus(PAKET_G, ['hp.krankheit_chance=0']));
def('E5_E0_krank0', 'E5', 'Zusatz: ALT (frueherer Ist-Stand), hp.krankheit_chance=0', ['hp.krankheit_chance=0']);

// Runde 2: Basis R1 = Paket G + ruhiges Spiel unter spielen_ab_hp (Spaß 50 %, Fitness 50 %) + Erholung in der Mittel-Zone
const R1 = PAKET_G.concat(['aktionen.spielen_krank_spass=50', 'aktionen.spielen_krank_fitness=50', 'hp.mittel_erholung=1']);
const KID = (a, n, f) => [['aktiv', a], ['normal', n], ['faul', f]].reduce((s, [p, v]) =>
  s.concat(['fuettern_unter', 'spielen_unter', 'baden_unter'].map(k => 'profile.' + p + '.reaktion.' + k + '=' + v)), []);
def('R1', 'R1', 'R1 = Paket G + spielen_krank_spass=50, spielen_krank_fitness=50, mittel_erholung=1', R1);
def('R1q30', 'R1', 'R1, spielen_krank_spass=30', plus(R1, ['aktionen.spielen_krank_spass=30']));
def('R1m0', 'R1', 'R1, hp.mittel_erholung=0 (nur ruhiges Spiel)', plus(R1, ['hp.mittel_erholung=0']));
def('R1e0', 'R1', 'R1, spielen_krank_spass=0 (nur Erholung)', plus(R1, ['aktionen.spielen_krank_spass=0']));
def('R1u40', 'R1', 'R1, hp.mittel_unter=40', plus(R1, ['hp.mittel_unter=40']));
def('R1f15', 'R1', 'R1, hp.mittel_faktor=15', plus(R1, ['hp.mittel_faktor=15']));
def('R1f40', 'R1', 'R1, hp.mittel_faktor=40', plus(R1, ['hp.mittel_faktor=40']));
def('R1sp50', 'R1', 'R1, aktionen.spielen_ab_hp=50', plus(R1, ['aktionen.spielen_ab_hp=50']));
def('R1kid', 'R1', 'R1, Kind reagiert früher (reaktion.{fuettern,spielen,baden}_unter aktiv 70, normal 60, faul 40)', plus(R1, KID(70, 60, 40)));
def('R1al', 'R1', 'R1 + allein.max_pro_tag=360 (Allein-Schutz an)', plus(R1, ['allein.max_pro_tag=360']));
def('R1med0', 'R1', 'R1 + hp.medizin_modus=0 (Referenz)', plus(R1, ['hp.medizin_modus=0']));
Object.values(VARIANTS).forEach(v => { if (/^R1/.test(v.id)) v.exp = 'R2'; });   // Gruppe "R2" (die Id "R1" selbst bleibt einzeln waehlbar)

// Runde 3: Nutzer-Paket U (neue Regler betreuung.*, nacht_licht). K1 = Krankheitsfaktor Standard (Schwer/Ultra 200), K0 = Schwer/Ultra krankheit 100.
const PAKET_U = [
  'hp.verhungern_unter=20', 'hp.langeweile_unter=20', 'hygiene.dreckig_unter=20', 'hp.mittel_unter=40', 'hp.mittel_faktor=25',
  'hp.mittel_erholung=1', 'hp.medizin_modus=1', 'aktionen.spielen_ab_hp=50', 'aktionen.spielen_krank_spass=50', 'aktionen.spielen_krank_fitness=50',
  'allein.max_pro_tag=0', 'schlaf.haeufchen_nacht_max=1', 'schlaf.schonzeit_haeufchen=1', 'schlaf.schonzeit_spass_modus=1', 'schlaf.schonzeit_spass=50',
  'schlaf.aufwachen_licht=2', 'betreuung.modus=1', 'betreuung.abbau=50', 'betreuung.satt_min=40', 'betreuung.fitness_min=50', 'betreuung.spass_min=20',
  'profile.aktiv.verhalten.licht_morgen=100', 'profile.normal.verhalten.licht_morgen=90', 'profile.faul.verhalten.licht_morgen=50',
  'profile.aktiv.verhalten.nacht_licht=100', 'profile.normal.verhalten.nacht_licht=100', 'profile.faul.verhalten.nacht_licht=100'
];
const K0 = ['schwierigkeit.schwer.krankheit=100', 'schwierigkeit.ultra.krankheit=100'];
const PROF3 = (key, v) => ['aktiv', 'normal', 'faul'].map(p => 'profile.' + p + '.verhalten.' + key + '=' + v);
const U_VAR = [   // [id, Label, Zusatz-Sets (spaeterer Wert gewinnt)]
  ['U', 'Paket U', []],
  ['U50', 'U, hp.mittel_unter=50', ['hp.mittel_unter=50']],
  ['Ub25', 'U, betreuung.abbau=25', ['betreuung.abbau=25']],
  ['Ub75', 'U, betreuung.abbau=75', ['betreuung.abbau=75']],
  ['Uak3', 'U, schlaf.aufwachen_licht=3', ['schlaf.aufwachen_licht=3']],
  ['Ukid', 'U, Kind reagiert früher (reaktion.{fuettern,spielen,baden}_unter aktiv 70, normal 60, faul 40)', KID(70, 60, 40)],
  ['L_G1', 'U, aber aktionen.spielen_ab_hp=80 (ruhiges Spiel bleibt)', ['aktionen.spielen_ab_hp=80']],
  ['L_G3', 'U, aber allein.max_pro_tag=360', ['allein.max_pro_tag=360']],
  ['L_G4', 'U, aber aufwachen_licht=1, alle licht_morgen=0, alle nacht_licht=0', ['schlaf.aufwachen_licht=1'].concat(PROF3('licht_morgen', 0), PROF3('nacht_licht', 0))],
  ['L_G4n', 'U, aber alle nacht_licht=0', PROF3('nacht_licht', 0)],
  ['L_G5', 'U, aber betreuung.modus=0, Untergrenzen Standard (satt 40, fitness 40, spass 10)', ['betreuung.modus=0', 'betreuung.satt_min=40', 'betreuung.fitness_min=40', 'betreuung.spass_min=10']],
  ['L_G6', 'U, aber schonzeit_haeufchen=0, haeufchen_nacht_max=0', ['schlaf.schonzeit_haeufchen=0', 'schlaf.haeufchen_nacht_max=0']],
  ['L_zone', 'U, aber hp.mittel_unter=0, Stark-Schwellen Standard (verhungern 10, langeweile 10, dreckig 20)', ['hp.mittel_unter=0', 'hp.verhungern_unter=10', 'hp.langeweile_unter=10', 'hygiene.dreckig_unter=20']],
  ['L_med', 'U, aber hp.medizin_modus=0', ['hp.medizin_modus=0']],
  ['L_nacht', 'U, aber schlaf.schonzeit_spass_modus=0', ['schlaf.schonzeit_spass_modus=0']]
];
U_VAR.forEach(([id, label, extra]) => {
  def(id + '_K0', 'R3', label + ' [K0: Schwer/Ultra krankheit 100]', PAKET_U.concat(extra, K0));
  def(id + '_K1', 'R3', label + ' [K1: Standard-Krankheitsfaktor]', PAKET_U.concat(extra));
});

// Runde 4: Paket A = Paket U + Raster-Treffer (hp_verlust 70 / abbau 60-90-115, K0) + hp.mittel_unter=50 + aufwachen_licht=3.
// PAKET_A = endgueltige, bereinigte --set-Liste (ultra.abbau=115 nach der Abbau-Nachrechnung); sie gleicht den Standardwerten der exe.
const A_SETS = ['hp.mittel_unter=50', 'schlaf.aufwachen_licht=3', 'schwierigkeit.schwer.krankheit=100', 'schwierigkeit.ultra.krankheit=100',
  'schwierigkeit.normal.hp_verlust=70', 'schwierigkeit.schwer.hp_verlust=70', 'schwierigkeit.ultra.hp_verlust=70',
  'schwierigkeit.normal.abbau=60', 'schwierigkeit.schwer.abbau=90', 'schwierigkeit.ultra.abbau=115'];
const PAKET_A = uniq(PAKET_U.concat(A_SETS));
def('A', 'R4', 'Paket A explizit = ALT + PAKET_A (liefert dieselben Zahlen wie E0 = Standard)', PAKET_A);
def('A115', 'R4', 'Alias von A (Name aus Runde 4)', PAKET_A);
def('A120', 'R4', 'Paket A mit schwierigkeit.ultra.abbau=120 (Stand des Auftrags Runde 4, vor der Abbau-Nachrechnung)', PAKET_A.concat(['schwierigkeit.ultra.abbau=120']));

/** sel: Liste/Komma-Text aus Experiment-Namen (E0,E1,E2,E2x,E3,E5), Varianten-Ids oder "alle". */
function variantsOf(sel) {
  const parts = Array.isArray(sel) ? sel : String(sel || 'alle').split(',').map(s => s.trim()).filter(Boolean);
  const out = [];
  const add = v => { if (!out.includes(v)) out.push(v); };
  parts.forEach(p => {
    if (p === 'alle') Object.values(VARIANTS).forEach(add);
    else if (VARIANTS[p]) add(VARIANTS[p]);
    else {
      const hits = Object.values(VARIANTS).filter(v => v.exp === p);
      if (!hits.length) throw new Error('Unbekannte Variante/Experiment: ' + p);
      hits.forEach(add);
    }
  });
  return out;
}

function exeHash(exe) {
  return crypto.createHash('sha256').update(fs.readFileSync(exe)).digest('hex').slice(0, 12);
}

/**
 * opts: { exe, id, sets, level ('alle'|'normal'|...), profile (Komma-Liste), runs, seed, rawDir, force, hash }
 * Rohdaten: <rawDir>/<id>.json.gz = { args, exeHash, ms, json }; wird bei gleichen Argumenten und gleicher exe wiederverwendet.
 * Fehler und Warnungen der exe brechen ab (z. B. unbekannter --set-Schluessel).
 */
function runVariant(opts) {
  const args = C.simArgs({ runs: opts.runs, seed: opts.seed, level: opts.level, profile: opts.profile, sets: opts.sets, agg: true, noTrace: true });
  const file = opts.rawDir ? path.join(opts.rawDir, opts.id + '.json.gz') : null;
  if (file && !opts.force && fs.existsSync(file)) {
    try {
      const c = JSON.parse(zlib.gunzipSync(fs.readFileSync(file)).toString('utf8'));
      if (JSON.stringify(c.args) === JSON.stringify(args) && c.exeHash === opts.hash) return { json: c.json, ms: c.ms, cached: true };
    } catch (e) { /* neu rechnen */ }
  }
  const r = C.runSim(opts.exe, args);
  const j = r.json;
  if ((j.errors && j.errors.length) || (j.warnings && j.warnings.length) || /Hinweis|Fehler/.test(r.stderr)) {
    throw new Error('exe meldet fuer ' + opts.id + ': errors=' + JSON.stringify(j.errors) + ' warnings=' + JSON.stringify(j.warnings) + ' stderr=' + r.stderr.trim());
  }
  if (file) {
    C.mkdirp(opts.rawDir);
    fs.writeFileSync(file, zlib.gzipSync(JSON.stringify({ args, exeHash: opts.hash, ms: r.ms, json: j }), { level: 9 }));
  }
  return { json: j, ms: r.ms, cached: false };
}

function sum(a) { return a.reduce((s, x) => s + x, 0); }
function colSum(m, c) { return m.reduce((s, row) => s + row[c], 0); }
function median(a) { return C.quantile(a, 0.5); }

/** Kennzahlen je Stufe (lvl 0-2) und Profil aus dem JSON einer Variante. */
function metrics(json, lvl, prof) {
  const o = json.byLevel[String(lvl)][prof];
  const s = o.summary, a = o.agg;
  const days = s.aliveDays;
  const m = { level: LEVELS[lvl], profile: prof, runs: s.runs, deaths: s.deaths, deathRate: s.deathRate, angels: s.angels, angelRate: s.angelRate };
  CAUSES.forEach((c, k) => { m['cause_' + c] = a.deathCause[k]; });
  m.deathStage = a.deathStage.slice(1).join('/');
  m.lifeMean = s.lifeDays;
  // Median der Lebensdauer (Tage): Todeszeiten einzeln, Engel mit exaktem Mittel
  const sumDeath = sum(a.deathTimes);
  const angelMean = a.angels > 0 ? (a.lifeMin / 1440 - sumDeath) / a.angels : null;
  const all = a.deathTimes.slice();
  for (let i = 0; i < a.angels; i++) all.push(angelMean);
  m.lifeMedian = median(all);
  m.angelLife = angelMean;
  m.minPerDay = s.minPerDay;
  m.looksPerDay = s.looksPerDay;
  const actsTot = sum(a.actStage.map(r => sum(r))) - colSum(a.actStage, 7);   // alle Aktionen ausser "Blick ohne Aktion"
  m.actionsPerDay = actsTot / days;
  ACTS.forEach((n, k) => { m['act_' + n] = colSum(a.actStage, k) / days; });
  CAUSES.forEach((c, k) => {
    m['def_' + c] = colSum(a.defMinStage, k) / days;
    m['strong_' + c] = colSum(a.defStrongMinStage, k) / days;
  });
  m.eventsPerDay = s.eventsPerDay;
  m.alonePerDay = s.alonePerDay;
  m.illnessPerLife = s.illnessPerLife;
  m.illnessTotal = sum(a.illnessStage);
  ['appeared', 'waits', 'expired', 'skipped'].forEach((n, k) => {
    m['poop_' + n + '_perDay'] = colSum(a.poopStage, k) / days;
    m['poop_' + n + '_perLife'] = colSum(a.poopStage, k) / s.runs;
  });
  m.morningNights = a.morning[0].length;
  m.morningNoLook = a.morningNoLook;
  ['hp', 'satt', 'fit', 'spass', 'hyg'].forEach((n, k) => { m['morning_' + n + '_med'] = a.morning[k].length ? median(a.morning[k]) : null; });
  m.morningDelay = s.morning.delay;
  m.aliveDays = days;
  return m;
}

function allMetrics(json) {
  const rows = [];
  (json.levels || []).forEach(l => (json.profiles || PROFILES).forEach(p => rows.push(metrics(json, l, p))));
  return rows;
}

module.exports = { LEVELS, PROFILES, CAUSES, ACTS, TARGET, PAKET_G, PAKET_U, PAKET_A, ALT, uniq, K0, VARIANTS, variantsOf, runVariant, metrics, allMetrics, exeHash, median, sum, plus };
