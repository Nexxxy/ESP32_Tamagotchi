// Node-Tests fuer pflege_sim.html (ohne Abhaengigkeiten):
//   node tools/html-helper/pflege_sim.test.js                      Tests ausfuehren
//   node tools/html-helper/pflege_sim.test.js --yaml               Standard-YAML auf stdout
//   node tools/html-helper/pflege_sim.test.js --schema <datei>     anderes sim_schema.json
//
// Die Seite rechnet nicht selbst (Regeln, Laeufe, Kennzahlen, Hashes: C++, Tests in
// //tools/sim:test). Geprueft wird hier nur, was in JS bleibt: YAML lesen/schreiben,
// Schema uebernehmen (useSchema), normalize, Laden/Speichern und die Abbildung der
// Antworten von pflege_sim.exe (sim-client). Die DOM-freien Bloecke (<script id="yaml-core">,
// "sim-core", "sim-client") laufen in einem vm-Kontext; das Anwendungsskript wird nur auf
// Syntax geprueft. Das Schema kommt wie im Browser aus sim_schema.json, standardmaessig dem
// Bazel-Ergebnis bazel-bin/tools/sim/schema/sim_schema.json (bauen mit
// .\bz.ps1 build //tools/sim/schema:sim_schema_json).
'use strict';

const fs = require('fs');
const path = require('path');
const vm = require('vm');

const ROOT = path.resolve(__dirname, '..', '..');
const HTML = path.join(__dirname, 'pflege_sim.html');
const YML = path.join(__dirname, 'sim-config.yml');
const html = fs.readFileSync(HTML, 'utf8');

function arg(name) {
  const i = process.argv.indexOf(name);
  return i >= 0 ? process.argv[i + 1] : undefined;
}
const SCHEMA_FILE = path.resolve(arg('--schema') || path.join(ROOT, 'bazel-bin', 'tools', 'sim', 'schema', 'sim_schema.json'));
if (!fs.existsSync(SCHEMA_FILE)) {
  console.error('sim_schema.json fehlt: ' + SCHEMA_FILE + '\n' +
    'Bitte zuerst bauen: .\\bz.ps1 build //tools/sim/schema:sim_schema_json (oder --schema <datei> angeben).');
  process.exit(2);
}
const SCHEMA_JSON = JSON.parse(fs.readFileSync(SCHEMA_FILE, 'utf8'));

function block(id) {
  const re = id ? new RegExp('^<script id="' + id + '">\\n([\\s\\S]*?)^</script>', 'm') : /^<script>\n([\s\S]*?)^<\/script>/m;
  const m = re.exec(html);
  if (!m) throw new Error('Skriptblock nicht gefunden: ' + (id || 'Anwendung'));
  return m[1];
}
/** Frischer Kontext mit yaml-core, sim-core und sim-client; schema: gleich uebernehmen. */
function load(schema) {
  const ctx = vm.createContext({ console, Float32Array, Uint8Array });
  vm.runInContext(block('yaml-core'), ctx, { filename: 'yaml-core' });
  vm.runInContext(block('sim-core'), ctx, { filename: 'sim-core' });
  vm.runInContext(block('sim-client'), ctx, { filename: 'sim-client' });
  if (schema) ctx.PflegeSim.useSchema(JSON.parse(JSON.stringify(schema)));
  return { Y: ctx.MiniYaml, S: ctx.PflegeSim, C: ctx.SimClient };
}

const { Y, S, C } = load(SCHEMA_JSON);

if (process.argv.includes('--yaml')) {
  process.stdout.write(S.configToYaml(S.defaults()));
  process.exit(0);
}

let failed = 0, passed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('ok   ' + name); }
  catch (e) { failed++; console.log('FAIL ' + name + '\n     ' + (e && e.message || e)); }
}
// Werte aus dem vm-Kontext haben eigene Prototypen: Vergleich ueber JSON
function eq(a, b, msg) {
  const ja = JSON.stringify(a), jb = JSON.stringify(b);
  if (ja !== jb) throw new Error((msg || 'ungleich') + '\n     ist:  ' + String(ja).slice(0, 300) + '\n     soll: ' + String(jb).slice(0, 300));
}
function ok(c, msg) { if (!c) throw new Error(msg || 'Bedingung verletzt'); }
function throws(fn, re, msg) {
  let err = null;
  try { fn(); } catch (e) { err = e; }
  ok(err, (msg || 'keine Ausnahme') + ' (erwartet: ' + re + ')');
  ok(re.test(String(err && err.message)), (msg || 'falsche Meldung') + ': ' + (err && err.message));
}

test('Anwendungsskript ist syntaktisch gueltig', () => { new vm.Script(block(null), { filename: 'app' }); });

test('Keine Spielregeln mehr in der Seite (Rechnen nur in pflege_sim.exe)', () => {
  ['compile', 'runAll', 'createJob', 'simulateRun', 'summarize', 'quantile', 'seedFor', 'newAgg', 'LEVEL_DEF'].forEach(k =>
    ok(S[k] === undefined, 'PflegeSim.' + k + ' gibt es noch'));
  ['mulberry32', 'runCompiled', 'poopDue', 'function simulateRun', 'function createJob'].forEach(w =>
    ok(html.indexOf(w) < 0, '„' + w + '“ steht noch in pflege_sim.html'));
});

test('Ohne Schema: keine Parameter, defaults() nur mit Version, Laden ohne Werte', () => {
  const f = load(null);
  ok(!f.S.hasSchema(), 'hasSchema() ohne Schema');
  eq(f.S.SCHEMA.length, 0, 'Parameter ohne Schema');
  eq(f.S.PROFILE_KEYS.length, 0, 'Profile ohne Schema');
  eq(f.S.defaults(), { version: 1 }, 'defaults()');
  eq(f.S.LEVEL_ALL, 0, 'LEVEL_ALL ohne Schema');
});

test('useSchema: uebernimmt Schema, Schluessel und Beschriftungen aus sim_schema.json', () => {
  const f = load(null);
  const keep = { weekdays: f.S.WEEKDAYS, profiles: f.S.PROFILE_KEYS, schema: f.S.SCHEMA, by: f.S.BY_PATH };
  const n = f.S.useSchema(JSON.parse(JSON.stringify(SCHEMA_JSON)));
  ok(f.S.hasSchema(), 'hasSchema()');
  eq(n, f.S.SCHEMA.length, 'Rueckgabe = Anzahl Parameter');
  eq(n, SCHEMA_JSON.groups.reduce((a, g) => a + (g.params || []).length, 0), 'Anzahl Parameter');
  // an Ort und Stelle gefuellt (die Anwendung haelt Verweise)
  ok(f.S.WEEKDAYS === keep.weekdays && f.S.PROFILE_KEYS === keep.profiles && f.S.SCHEMA === keep.schema && f.S.BY_PATH === keep.by,
    'Listen ersetzt statt gefuellt');
  eq(f.S.WEEKDAYS, SCHEMA_JSON.labels.weekdays, 'Wochentage');
  eq(f.S.PROFILE_KEYS, SCHEMA_JSON.profiles.keys, 'Profile');
  eq(f.S.LEVELS.map(l => [l.number, l.key, l.label, l.legacy]), SCHEMA_JSON.levels.list.map(l => [l.number, l.key, l.label, l.legacy]), 'Stufen');
  eq(f.S.LEVELS.map(l => l.key), ['leicht', 'normal', 'schwer', 'ultra'], 'Reihenfolge der Stufen');
  eq(f.S.LEVELS.map(l => l.number), [4, 0, 1, 2], 'Nummern der Stufen');
  eq(f.S.levelByNumber(4).label, 'Leicht', 'Stufe mit Nummer 4');
  ok(f.S.levelByNumber(3) === undefined && f.S.levelByNumber(5) === undefined, '„Alle“ und unbekannte Nummern sind keine Stufe');
  eq(f.S.LEVEL_ALL, SCHEMA_JSON.levels.all.number, 'LEVEL_ALL');
  eq(f.S.LEVEL_ALL, 3, 'LEVEL_ALL = 3');
  eq(f.S.BY_PATH['schwierigkeit.stufe'].order, [4, 0, 1, 2, 3], 'Anzeige: Leicht, Normal, Schwer, Ultra, Alle');
  eq(f.S.TRACE_LABELS.length, 11, 'Trace-Codes');
  eq(f.S.MORNING_LABELS, SCHEMA_JSON.labels.morning, 'Morgen-Werte');
  ok(typeof SCHEMA_JSON.labels.stage_help === 'string' && SCHEMA_JSON.labels.stage_help.length > 50, 'labels.stage_help fehlt');
  eq(f.S.configToYaml(f.S.defaults()), S.configToYaml(S.defaults()), 'Standard-YAML');
});

test('useSchema: unbrauchbares Schema abgelehnt, bisheriger Stand bleibt', () => {
  const f = load(SCHEMA_JSON);
  const before = JSON.stringify([f.S.SCHEMA, f.S.WEEKDAYS, f.S.PROFILE_KEYS, f.S.LEVELS, f.S.ORDER_CHAINS, f.S.WINDOW_RULES, f.S.LEVEL_ALL]);
  const bad = edit => { const js = JSON.parse(JSON.stringify(SCHEMA_JSON)); edit(js); return js; };
  throws(() => f.S.useSchema({}), /unbekanntes Format/, 'leeres Objekt');
  throws(() => f.S.useSchema(bad(js => { js.version = 2; })), /unbekanntes Format/, 'Version 2');
  throws(() => f.S.useSchema(bad(js => { js.labels.weekdays.pop(); })), /labels\.weekdays braucht 7/, 'Wochentage');
  throws(() => f.S.useSchema(bad(js => { delete js.labels.trace; })), /labels\.trace fehlt/, 'Trace-Beschriftungen');
  throws(() => f.S.useSchema(bad(js => { js.levels.list.pop(); })), /passt nicht zu den Stufen/, 'Stufen-Auswahl: eine Stufe fehlt');
  throws(() => f.S.useSchema(bad(js => { js.levels.list[0].label = 'X'; })), /passt nicht zu den Stufen/, 'Stufen-Auswahl: andere Beschriftung');
  throws(() => f.S.useSchema(bad(js => { delete js.levels.all; })), /levels\.all fehlt/, 'Stufe „Alle“ fehlt');
  throws(() => f.S.useSchema(bad(js => { delete js.levels.list[1].legacy; })), /levels\.list\.normal\.legacy/, 'alte Stufenfaktoren');
  throws(() => f.S.useSchema(bad(js => { delete js.profiles.info[js.profiles.keys[0]]; })), /profiles\.info/, 'Profil-Info');
  throws(() => f.S.useSchema(bad(js => { js.groups[1].params.push(JSON.parse(JSON.stringify(js.groups[0].params[0]))); })), /doppelt/, 'doppelter Pfad');
  throws(() => f.S.useSchema(bad(js => { js.groups[0].params[0].max = 'x'; })), /ohne Zahlen/, 'Bereich ohne Zahl');
  throws(() => f.S.useSchema(bad(js => { js.order_chains.push(['gibt.es.nicht']); })), /Ordnungskette/, 'Ordnungskette');
  throws(() => f.S.useSchema(bad(js => { js.window_rules.push({ path: 'x', from: 'y', to: 'z' }); })), /Zeitfenster/, 'Zeitfenster');
  eq(JSON.stringify([f.S.SCHEMA, f.S.WEEKDAYS, f.S.PROFILE_KEYS, f.S.LEVELS, f.S.ORDER_CHAINS, f.S.WINDOW_RULES, f.S.LEVEL_ALL]), before,
    'Stand nach Ablehnung veraendert');
});

test('Schema: eindeutige Pfade, Defaults im Bereich und auf Schrittweite, Label und Hilfe', () => {
  const seen = new Set();
  S.SCHEMA.forEach(e => {
    ok(!seen.has(e.path), 'doppelt: ' + e.path); seen.add(e.path);
    ok(e.label && e.help, e.path + ' ohne Label/Hilfe');
    if (e.type === 'text') return;
    ok(e.def >= e.min && e.def <= e.max, e.path + ' Default ausserhalb');
    ok(S.snap(e, e.def) === e.def, e.path + ' Default nicht auf Schrittweite');
  });
});

test('YAML-Roundtrip: defaults -> yml -> parse -> normalize == defaults', () => {
  const text = S.configToYaml(S.defaults());
  const p = Y.parse(text);
  eq(p.errors, [], 'Parserfehler');
  const n = S.normalize(p.data);
  eq(n.warnings, [], 'Warnungen');
  eq(n.config, S.defaults());
  ok(!/\r/.test(text), 'CR im YAML');
  ok(/^version: 1(\s|$)/m.test(text), 'version: 1 fehlt');
  ok(text.indexOf('Dauer in Stunden, Faktoren in Prozent;') > 0, 'Erklaerung der Altersstufen (labels.stage_help) fehlt im YAML');
});

test('sim-config.yml im Repo == Serialisierung der Defaults', () => {
  const file = fs.readFileSync(YML, 'utf8');
  eq(file, S.configToYaml(S.defaults()), 'sim-config.yml veraltet (neu erzeugen mit --yaml)');
});

test('normalize: klemmen, runden, Uhrzeit, Ordnung, unbekannte Schluessel', () => {
  const r = S.configFromYaml([
    'version: 1',
    'simulation:',
    '  laeufe: 9999        # zu gross',
    '  start_uhrzeit: "7:40"',
    'schwierigkeit:',
    '  stufe: Ultra',
    '  schwer:',
    '    abbau: 112        # Schritt 5',
    'tagesabschnitte:',
    '  mittag_ab: "06:00"',
    'zeitaufwand:',
    '  fuettern: "2,5"',
    'quatsch: 1',
    'profile:',
    '  aktiv:',
    '    name: "Lisa"',
    '    extra: 3'
  ].join('\n'));
  eq(r.errors, []);
  eq(r.config.simulation.laeufe, 500);
  eq(r.config.schwierigkeit.schwer.abbau, 110);
  eq(r.config.schwierigkeit.stufe, 2, 'Stufe als Wort');
  eq(r.config.simulation.start_uhrzeit, 7 * 60 + 45);
  eq(r.config.zeitaufwand.fuettern, 2.5);
  eq(r.config.profile.aktiv.name, 'Lisa');
  ok(r.config.tagesabschnitte.mittag_ab >= r.config.tagesabschnitte.schule_ab, 'Ordnung nicht erzwungen');
  const w = r.warnings.join('\n');
  ok(/quatsch/.test(w) && /profile\.aktiv\.extra/.test(w), 'unbekannte Schluessel nicht gemeldet');
  ok(/geklemmt/.test(w) && /gerundet/.test(w), 'Klemmen/Runden nicht gemeldet');
});

test('normalize: "Unruhig ab" wird ins Schonzeit-Fenster geklemmt', () => {
  const at = t => S.configFromYaml('schlaf:\n  unruhig:\n    ab: "' + t + '"\n');
  eq(at('02:00').config.schlaf.unruhig.ab, 2 * 60, 'Wert im Fenster veraendert');
  eq(at('07:00').config.schlaf.unruhig.ab, 7 * 60, 'Fensterende (= aus) veraendert');
  const r12 = at('12:00'), r16 = at('16:00');
  eq(r12.config.schlaf.unruhig.ab, 7 * 60, '12:00 nicht auf 07:00 geklemmt');
  eq(r16.config.schlaf.unruhig.ab, 18 * 60, '16:00 nicht auf 18:00 geklemmt');
  ok(/schlaf\.unruhig\.ab.*geklemmt/.test(r16.warnings.join('\n')), 'Klemmen nicht gemeldet');
});

// Neue Schluessel (unruhige Nacht, allein gelassen, Stufenfaktoren, Haeufchen-Uhr, Haeufchen nach Mahlzeit)
// und alter Baby-Hunger
const NEW_PATHS = S.SCHEMA.map(e => e.path).filter(p =>
  /^schlaf\.unruhig\./.test(p) || /^allein\./.test(p) || /^alter\.[a-z]+\.(portion|haeufchen_alle|hygiene)$/.test(p) ||
  p === 'hygiene.haeufchen_streuung' || p === 'hygiene.haeufchen_nach_mahlzeit');
const STAGES = ['baby', 'kind', 'jugend', 'erwachsen', 'alt'];

test('Rueckwaertskompatibel: alte sim-config ohne neue Schluessel laedt mit Standardwerten', () => {
  eq(NEW_PATHS.length, 7 + 4 + 15 + 2, 'Anzahl neuer Schluessel');
  // alte Datei nachbauen: heutige Standard-YAML ohne die neuen Schluessel, Baby-Hunger 150
  const data = Y.parse(S.configToYaml(S.defaults())).data;
  delete data.schlaf.unruhig;
  delete data.allein;
  delete data.hygiene.haeufchen_streuung;
  delete data.hygiene.haeufchen_nach_mahlzeit;
  STAGES.forEach(k => { delete data.alter[k].portion; delete data.alter[k].haeufchen_alle; delete data.alter[k].hygiene; });
  data.alter.baby.hunger = 150;
  const text = Y.serialize(data, {});
  const r = S.configFromYaml(text);
  eq(r.errors, [], 'Fehler beim Laden');
  eq(r.warnings.length, 1, 'mehr als die Fehlend-Warnung: ' + r.warnings.join(' | '));
  ok(/28 Schlüssel fehlten/.test(r.warnings[0]), 'Fehlend-Warnung: ' + r.warnings[0]);
  const want = S.defaults();
  want.alter.baby.hunger = 150;
  eq(r.config, want);
  eq(S.normalize(Y.parse(text).data).missing.slice().sort(), NEW_PATHS.slice().sort(), 'fehlende Pfade');
});

test('Rueckwaertskompatibel: alte sim-config ohne die Regler aus Runde G laedt mit Standardwerten (wie der C++-Test)', () => {
  const ROUND_G = ['hp.mittel_unter', 'hp.mittel_faktor', 'hp.medizin_modus', 'schlaf.schonzeit_spass_modus', 'schlaf.schonzeit_spass',
    'schlaf.haeufchen_nacht_max', 'schlaf.schonzeit_haeufchen', 'betreuung.min_dauer',
    'hp.mittel_erholung', 'aktionen.spielen_krank_spass', 'aktionen.spielen_krank_fitness',
    'betreuung.modus', 'betreuung.abbau'].concat(
    ['aktiv', 'normal', 'faul'].map(k => 'profile.' + k + '.verhalten.licht_morgen'),
    ['aktiv', 'normal', 'faul'].map(k => 'profile.' + k + '.verhalten.nacht_licht'));
  const data = Y.parse(S.configToYaml(S.defaults())).data;
  ROUND_G.forEach(p => {
    const parts = p.split('.');
    let o = data;
    parts.slice(0, -1).forEach(k => { o = o[k]; });
    ok(Object.prototype.hasOwnProperty.call(o, parts[parts.length - 1]), p + ' fehlt in der Standard-YAML');
    delete o[parts[parts.length - 1]];
  });
  const text = Y.serialize(data, {});
  const r = S.configFromYaml(text);
  eq(r.errors, [], 'Fehler beim Laden');
  eq(r.warnings.length, 1, 'mehr als die Fehlend-Warnung: ' + r.warnings.join(' | '));
  ok(/19 Schlüssel fehlten/.test(r.warnings[0]), 'Fehlend-Warnung: ' + r.warnings[0]);
  eq(r.config, S.defaults());
  eq(S.normalize(Y.parse(text).data).missing.slice().sort(), ROUND_G.slice().sort(), 'fehlende Pfade');
  // Standardwerte aus dem Balancing (Paket A): die Regler aus Runde G sind an
  eq([S.defaults().betreuung.modus, S.defaults().betreuung.abbau, S.defaults().profile.aktiv.verhalten.nacht_licht,
    S.defaults().profile.normal.verhalten.nacht_licht, S.defaults().profile.faul.verhalten.nacht_licht], [1, 50, 100, 100, 100],
    'Standardwerte: Betreuung sinkt langsam (Abbau 50 %), Kontroll-Blick 100 %');
  const d = S.defaults();
  eq([d.hp.mittel_unter, d.hp.medizin_modus, d.schlaf.haeufchen_nacht_max, d.schlaf.schonzeit_haeufchen, d.betreuung.min_dauer],
    [50, 0, 1, 1, 60], 'Standardwerte der Regler');
  eq([d.hp.mittel_erholung, d.aktionen.spielen_krank_spass, d.aktionen.spielen_krank_fitness], [1, 50, 50],
    'Standardwerte: Erholung laeuft weiter, ruhiges Spiel 50 %/50 %');
  eq([d.profile.aktiv.verhalten.licht_morgen, d.profile.normal.verhalten.licht_morgen, d.profile.faul.verhalten.licht_morgen],
    [100, 90, 50], 'Standardwerte: Licht an am Morgen');
});

test('Rueckwaertskompatibel: altes Haeufchen-Modell (haeufchen_nach, %-Faktor je Stufe) laedt, alte Schluessel ignoriert', () => {
  // alte Datei nachbauen: Standard-YAML mit den Schluesseln des Haeufchens je Mahlzeit statt der Haeufchen-Uhr
  const data = Y.parse(S.configToYaml(S.defaults())).data;
  delete data.hygiene.haeufchen_streuung;
  delete data.hygiene.haeufchen_nach_mahlzeit;
  data.hygiene.haeufchen_nach = 60;
  STAGES.forEach(k => { delete data.alter[k].haeufchen_alle; data.alter[k].haeufchen = k === 'baby' ? 50 : 100; });
  const r = S.configFromYaml(Y.serialize(data, {}));
  eq(r.errors, [], 'Fehler beim Laden');
  eq(r.config, S.defaults(), 'Konfiguration (neue Schluessel mit Standardwerten)');
  const w = r.warnings.join('\n');
  ok(/Unbekannter Schlüssel „hygiene\.haeufchen_nach“ – ignoriert/.test(w), 'haeufchen_nach nicht gemeldet: ' + w);
  STAGES.forEach(k => ok(w.indexOf('Unbekannter Schlüssel „alter.' + k + '.haeufchen“ – ignoriert') >= 0, k + ': %-Faktor nicht gemeldet'));
  ok(/7 Schlüssel fehlten/.test(w), 'Fehlend-Warnung: ' + w);
});

test('Migration: alte hygiene.haeufchen_kosten (Einmalkosten) ignoriert mit Hinweis, neue Schluessel Standard', () => {
  // alte Datei: Einmalkosten je Haeufchen statt Grenze und Schmutz je Haeufchen (wie der C++-Test)
  const data = Y.parse(S.configToYaml(S.defaults())).data;
  delete data.hygiene.haeufchen_max;
  delete data.hygiene.haeufchen_abbau;
  data.hygiene.haeufchen_kosten = 20;
  const r = S.configFromYaml(Y.serialize(data, {}));
  eq(r.errors, [], 'Fehler beim Laden');
  eq(r.config, S.defaults(), 'Konfiguration (neue Schluessel mit Standardwerten)');
  const hint = 'hygiene.haeufchen_kosten: alte Regel (einmaliger Hygiene-Verlust je Häufchen) – ignoriert; jetzt kostet jedes liegende ' +
    'Häufchen laufend Hygiene (hygiene.haeufchen_abbau: 10 Pkt./h). Beim Speichern entfällt der alte Schlüssel.';
  ok(r.warnings.indexOf(hint) >= 0, 'Hinweis fehlt: ' + r.warnings.join(' | '));
  ok(!r.warnings.some(w => w.indexOf('Unbekannter Schlüssel „hygiene.haeufchen_kosten“') >= 0), 'als unbekannt gemeldet');
  ok(r.warnings.length === 2 && /2 Schlüssel fehlten/.test(r.warnings.join('\n')), 'Fehlend-Warnung: ' + r.warnings.join(' | '));
  ok(S.configToYaml(r.config).indexOf('haeufchen_kosten') < 0, 'alter Schluessel wird wieder geschrieben');
  const b = S.configFromYaml('hygiene:\n  haeufchen_kosten: quatsch\n  haeufchen_abbau: 25\n');
  eq(b.config.hygiene.haeufchen_abbau, 25, 'haeufchen_abbau');
  ok(b.warnings.some(w => w.indexOf('hygiene.haeufchen_kosten: alte Regel') === 0 && w.indexOf('(hygiene.haeufchen_abbau: 25 Pkt./h)') > 0),
    'Hinweis mit gesetztem Wert: ' + b.warnings.join(' | '));
  ok(!b.warnings.some(w => /quatsch/.test(w)), 'alter Wert gemeldet');
});

/** Standardfaktoren einer Stufe aus dem Schema (Abbau, HP-Verlust, Krankheit). */
function levelDef(k) {
  const d = {};
  ['abbau', 'hp_verlust', 'krankheit'].forEach(f => { d[f] = S.BY_PATH['schwierigkeit.' + k + '.' + f].def; });
  return d;
}

test('Schwierigkeit: Standardfaktoren je Stufe und Reglerbereiche', () => {
  // Standardwerte Fragerunde K
  eq(S.defaults().schwierigkeit, {
    stufe: 0,
    leicht: { abbau: 50, hp_verlust: 50, krankheit: 100, hp_boden: 10, tage_ohne_pflege: 2, werte_unter: 10 },
    normal: { abbau: 80, hp_verlust: 70, krankheit: 300 },
    schwer: { abbau: 120, hp_verlust: 85, krankheit: 300 },
    ultra: { abbau: 165, hp_verlust: 90, krankheit: 300 }
  });
  S.LEVELS.map(l => l.key).forEach(k => {
    const e = f => S.SCHEMA.find(x => x.path === 'schwierigkeit.' + k + '.' + f);
    eq([e('abbau').min, e('abbau').max, e('abbau').step], [50, 200, 5], k + ' abbau');
    eq([e('hp_verlust').min, e('hp_verlust').max, e('hp_verlust').step], [50, 300, 5], k + ' hp_verlust');
    eq([e('krankheit').min, e('krankheit').max, e('krankheit').step], [50, 300, 5], k + ' krankheit');
  });
  // 300 ist erlaubt, darueber wird geklemmt
  const r = S.configFromYaml('schwierigkeit:\n  ultra:\n    hp_verlust: 300\n    krankheit: 350\n');
  eq(r.config.schwierigkeit.ultra.hp_verlust, 300, '300 erlaubt');
  eq(r.config.schwierigkeit.ultra.krankheit, 300, '350 geklemmt');
  // eigene Faktoren von Leicht lassen die anderen Stufen unberuehrt
  const easy = S.configFromYaml('schwierigkeit:\n  leicht:\n    abbau: 150\n    hp_verlust: 200\n    krankheit: 250\n').config.schwierigkeit;
  eq(easy.leicht, { abbau: 150, hp_verlust: 200, krankheit: 250, hp_boden: 10, tage_ohne_pflege: 2, werte_unter: 10 }, 'Leicht gesetzt');
  eq([easy.normal, easy.schwer, easy.ultra], [S.defaults().schwierigkeit.normal, S.defaults().schwierigkeit.schwer, S.defaults().schwierigkeit.ultra],
    'andere Stufen unveraendert');
  // alte Datei ohne die Faktoren von Leicht: Standardwerte, gemeldet wie andere neue Schluessel
  const data = Y.parse(S.configToYaml(S.defaults())).data;
  ['abbau', 'hp_verlust', 'krankheit'].forEach(f => delete data.schwierigkeit.leicht[f]);
  const old = S.configFromYaml(Y.serialize(data, {}));
  eq(old.errors, [], 'alte Datei: Fehler');
  eq(old.config, S.defaults(), 'alte Datei: Standardwerte');
  ok(old.warnings.length === 1 && /3 Schlüssel fehlten/.test(old.warnings[0]), 'Fehlend-Warnung: ' + old.warnings.join(' | '));
});

test('Migration: alte simulation.schwierigkeit -> Stufe (100/110/125/117) mit Hinweis', () => {
  // alte Datei nachbauen: heutige Standard-YAML ohne Gruppe schwierigkeit, dafuer simulation.schwierigkeit
  const old = pct => {
    const data = Y.parse(S.configToYaml(S.defaults())).data;
    delete data.schwierigkeit;
    data.simulation.schwierigkeit = pct;
    return Y.serialize(data, {});
  };
  [[100, 0, 'Normal'], [110, 1, 'Schwer'], [125, 2, 'Ultra'], [117, 1, 'Schwer'], [150, 2, 'Ultra'], [104, 0, 'Normal']].forEach(([pct, stufe, name]) => {
    const r = S.configFromYaml(old(pct));
    eq(r.errors, [], pct + ': Fehler');
    eq(r.config.schwierigkeit.stufe, stufe, pct + ': Stufe');
    eq(r.warnings.length, 1, pct + ': genau ein Hinweis erwartet: ' + r.warnings.join(' | '));
    const w = r.warnings[0];
    ok(!/Unbekannter Schlüssel/.test(w), pct + ': als unbekannt gemeldet');
    ok(w.indexOf('simulation.schwierigkeit: ' + pct + ' %') === 0 && w.indexOf('Stufe ' + name) > 0, pct + ': Hinweis ' + w);
    ok(/nächstliegende/.test(w) === ![100, 110, 125].includes(pct), pct + ': „nächstliegende“ falsch: ' + w);
    // uebernommen werden die Standardwerte der Zielstufe (nicht der alte Faktor), der Hinweis nennt sie
    const d = levelDef(S.levelByNumber(stufe).key);
    ok(w.indexOf('deren Standardwerten Abbau ' + d.abbau + ' %, HP-Verlust ' + d.hp_verlust + ' %, Krankheit ' + d.krankheit + ' %') > 0,
      pct + ': Faktoren im Hinweis: ' + w);
    const want = S.defaults(); want.schwierigkeit.stufe = stufe;
    eq(r.config, want, pct + ': Konfiguration');
    ok(!/^\s+schwierigkeit:\s*\d/m.test(S.configToYaml(r.config)), pct + ': alter Schluessel wird wieder geschrieben');
  });
  // in der Datei gesetzte Faktoren der Zielstufe bleiben; der Hinweis nennt die tatsaechlich geltenden
  const part = S.configFromYaml('simulation:\n  schwierigkeit: 110\nschwierigkeit:\n  schwer:\n    hp_verlust: 120\n');
  eq(part.config.schwierigkeit.stufe, 1, 'teilweise gesetzt: Stufe');
  // Abbau und Krankheit: Standardwerte (Schwer 120/85/300)
  eq(part.config.schwierigkeit.schwer, { abbau: 120, hp_verlust: 120, krankheit: 300 }, 'teilweise gesetzt: Faktoren');
  ok(part.warnings.some(w => w.indexOf('mit den Faktoren Abbau 120 %, HP-Verlust 120 %, Krankheit 300 %') > 0),
    'teilweise gesetzt: Hinweis ' + part.warnings.join(' | '));
  // neue Stufe hat Vorrang; alter Schluessel nur als Hinweis
  const both = S.configFromYaml('simulation:\n  schwierigkeit: 125\nschwierigkeit:\n  stufe: schwer\n');
  eq(both.config.schwierigkeit.stufe, 1, 'Vorrang schwierigkeit.stufe');
  ok(both.warnings.some(w => /simulation\.schwierigkeit.*ignoriert/.test(w)), 'Hinweis bei beiden Schluesseln');
  ok(!both.warnings.some(w => /Unbekannter/.test(w)), 'als unbekannt gemeldet');
  // ungueltiger alter Wert
  const bad = S.configFromYaml('simulation:\n  schwierigkeit: hoch\n');
  eq(bad.config.schwierigkeit.stufe, 0, 'ungueltig -> Standard');
  ok(bad.warnings.some(w => /ungültiger Wert/.test(w)), 'ungueltiger Wert nicht gemeldet');
  // Stufe als Wort, Zahl und ausserhalb
  eq(S.configFromYaml('schwierigkeit:\n  stufe: "ultra"\n').config.schwierigkeit.stufe, 2, 'Wort ultra');
  eq(S.configFromYaml('schwierigkeit:\n  stufe: 1\n').config.schwierigkeit.stufe, 1, 'Zahl 1');
  eq(S.configFromYaml('schwierigkeit:\n  stufe: leicht\n').config.schwierigkeit.stufe, 4, 'Wort leicht');
  eq(S.configFromYaml('schwierigkeit:\n  stufe: 4\n').config.schwierigkeit.stufe, 4, 'Zahl 4');
  const out = S.configFromYaml('schwierigkeit:\n  stufe: 5\n');
  eq(out.config.schwierigkeit.stufe, 4, 'Stufe 5 geklemmt');
  ok(out.warnings.some(w => /^schwierigkeit\.stufe: 5 liegt außerhalb 0 \(Normal\)–4 \(Leicht\) – geklemmt auf 4 \(Leicht\)\.$/.test(w)),
    'Klemmen nicht gemeldet: ' + out.warnings.join(' | '));
});

test('Stufe „Alle“ (3): laden als Zahl und Wort, speichern, Schema', () => {
  eq(S.LEVEL_ALL, 3);
  const e = S.BY_PATH['schwierigkeit.stufe'];
  eq([e.min, e.max, e.def], [0, 4, 0], 'Bereich und Standard Normal');
  eq(e.choices, ['Normal', 'Schwer', 'Ultra', 'Alle', 'Leicht'], 'fuenf Moeglichkeiten (nach Nummer)');
  ['3', '"alle"', 'Alle', 'ALLE'].forEach(raw => {
    const r = S.configFromYaml('schwierigkeit:\n  stufe: ' + raw + '\n');
    eq(r.config.schwierigkeit.stufe, 3, raw);
    ok(!r.warnings.some(w => /schwierigkeit\.stufe/.test(w)), raw + ': Warnung ' + r.warnings.join(' | '));
  });
  const c = S.defaults(); c.schwierigkeit.stufe = 3;
  const text = S.configToYaml(c);
  ok(/^  stufe: 3 +# Stufe \(0 = Normal, 1 = Schwer, 2 = Ultra, 3 = Alle, 4 = Leicht\)$/m.test(text), 'gespeicherte Zeile');
  const back = S.configFromYaml(text);
  eq(back.warnings, [], 'Warnungen beim Wiederladen');
  eq(back.config, c, 'Roundtrip');
  // die Migration der alten Einstellung bildet weiterhin nur auf 0-2 ab
  eq(S.configFromYaml('simulation:\n  schwierigkeit: 400\n').config.schwierigkeit.stufe, 2, 'Migration nie auf Alle');
});

test('Uhrzeiten: Zahl als H.MM, ungueltige Stunden/Minuten, Minuten seit Mitternacht', () => {
  const t = raw => {
    const r = S.configFromYaml('tagesabschnitte:\n  morgen_ab: ' + raw + '\n');
    return { v: S.hhmm(r.config.tagesabschnitte.morgen_ab), w: r.warnings.filter(x => /morgen_ab/.test(x)).join(' | ') };
  };
  let x = t('6.30');
  eq(x.v, '06:30', '6.30'); ok(/Zahl 6\.3 als Uhrzeit 06:30 gelesen/.test(x.w), '6.30 ohne Hinweis: ' + x.w);
  x = t('7');
  eq(x.v, '07:00', '7'); ok(/als Uhrzeit 07:00 gelesen/.test(x.w), '7 ohne Hinweis: ' + x.w);
  x = t('6.15');
  eq(x.v, '06:15', '6.15');
  x = t('"6,3"');
  eq(x.v, '06:30', '"6,3"'); ok(/als Uhrzeit 06:30/.test(x.w), '"6,3" ohne Hinweis: ' + x.w);
  x = t('"6.30"');
  eq([x.v, x.w], ['06:30', ''], '"6.30" (gequotet, wie bisher ohne Hinweis)');
  x = t('"07:15"');
  eq([x.v, x.w], ['07:15', ''], '"07:15"');
  x = t('390');
  eq(x.v, '06:30', '390 Minuten'); ok(/Minuten seit Mitternacht/.test(x.w), '390 ohne Hinweis: ' + x.w);
  // ungueltig: Default + Warnung
  [['"7:75"', 'Minute'], ['"24:00"', 'Stunde'], ['6.75', 'Minute'], ['25.30', 'Stunde'], ['6.305', 'Nachkommastellen'], ['-1', null], ['abc', null]].forEach(([raw, why]) => {
    const y = t(raw);
    eq(y.v, '06:30', raw + ': nicht Standard');
    ok(/Standard 06:30 verwendet/.test(y.w), raw + ': keine Warnung: ' + y.w);
    if (why) ok(/keine gültige Uhrzeit/.test(y.w) && y.w.indexOf(why) >= 0, raw + ': Grund fehlt: ' + y.w);
  });
  // Schonzeit-Ende als Zahl: 7.00 -> 07:00 (frueher 00:00)
  eq(S.hhmm(S.configFromYaml('schlaf:\n  schonzeit_bis: 7.00\n').config.schlaf.schonzeit_bis), '07:00', 'schonzeit_bis 7.00');
});

test('Parser/normalize: leere Werte, verbotene Schluessel, version als Text', () => {
  let r = S.configFromYaml('simulation:\n  seed:\n  laeufe: 20\n');
  eq(r.config.simulation.seed, 1, 'seed leer -> Standard');
  ok(r.warnings.some(w => w === 'simulation.seed: kein Wert – Standard 1 verwendet.'), 'seed leer: ' + r.warnings.join(' | '));
  ok(!r.warnings.some(w => /object Object/.test(w)), '[object Object] in Warnung');
  r = S.configFromYaml('simulation:\n  seed: ""\n');
  ok(r.warnings.some(w => w === 'simulation.seed: kein Wert – Standard 1 verwendet.'), 'seed "": ' + r.warnings.join(' | '));
  r = S.configFromYaml('simulation:\n  seed: ~\n');
  ok(r.warnings.some(w => w === 'simulation.seed: kein Wert – Standard 1 verwendet.'), 'seed ~: ' + r.warnings.join(' | '));
  r = S.configFromYaml('simulation:\n  seed:\n    x: 1\n');
  ok(r.warnings.some(w => /^simulation\.seed: Abschnitt statt Wert/.test(w)), 'seed als Abschnitt: ' + r.warnings.join(' | '));
  r = S.configFromYaml('simulation:\n  schwierigkeit:\n');
  ok(r.warnings.some(w => /^simulation\.schwierigkeit .*: kein Wert – ignoriert/.test(w)), 'alte Schwierigkeit leer: ' + r.warnings.join(' | '));
  // __proto__ / constructor / prototype: ignoriert mit Warnung, Prototyp unberuehrt
  const p = Y.parse('__proto__:\n  simulation:\n    seed: 42\nconstructor: 3\na:\n  prototype:\n    b: 1\n  c: 2\nversion: 1\n');
  eq(p.errors, [], 'Fehler');
  eq(p.warnings.map(w => w.line), [1, 4, 6], 'Warnzeilen');
  ok(p.warnings.every(w => /nicht erlaubt – ignoriert/.test(w.msg)), 'Warntext: ' + JSON.stringify(p.warnings));
  // Prototyp = Object.prototype des vm-Kontexts (kein „simulation“ ueber __proto__ untergeschoben)
  const proto = Object.getPrototypeOf(p.data);
  ok(proto !== null && Object.getPrototypeOf(proto) === null && p.data.simulation === undefined, 'Prototyp veraendert');
  eq(Object.keys(p.data), ['a', 'version'], 'Schluessel');
  eq(p.data.a, { c: 2 }, 'Unterschluessel');
  ok(({}).simulation === undefined, 'Object.prototype veraendert');
  r = S.configFromYaml('__proto__:\n  simulation:\n    seed: 42\nversion: 1\n');
  eq(r.config.simulation.seed, 1, '__proto__ hat Seed gesetzt');
  ok(r.warnings.some(w => /^Zeile 1: Schlüssel „__proto__“ ist nicht erlaubt/.test(w)), '__proto__ nicht gemeldet: ' + r.warnings.join(' | '));
  // version: "1" ist gleichwertig zu 1; andere Versionen mit verstaendlichem Hinweis
  ok(!S.configFromYaml('version: "1"\nsimulation:\n  seed: 3\n').warnings.some(w => /^version/.test(w)), 'version "1" gemeldet');
  ok(S.configFromYaml('version: 2\n').warnings.some(w => w === 'version: Version „2“ unbekannt – gelesen als Version 1.'), 'version 2');
  ok(S.configFromYaml('version:\nsimulation:\n  seed: 3\n').warnings.some(w => w === 'version: kein Wert – gelesen als Version 1.'), 'version leer');
});

test('YAML-Parser: Kommentare, Quotes, Fehler bei Listen/Tabs', () => {
  const p = Y.parse('a:\n  b: "x # kein Kommentar" # Kommentar\n  c: \'it\'\'s\'\n  d: -1.5\n  e: true\n');
  eq(p.data, { a: { b: 'x # kein Kommentar', c: "it's", d: -1.5, e: true } });
  ok(Y.parse('a:\n  - 1\n').errors.length === 1, 'Liste nicht gemeldet');
  ok(Y.parse('a:\n\tb: 1\n').errors.length === 1, 'Tab nicht gemeldet');
  // '' in einfach gequoteten Strings: kein Kommentar-Anfang danach, Kommentar dahinter wird entfernt
  const q = Y.parse("a: 'it''s # kein Kommentar' # Kommentar\nb: 'x''' # k\nc: '''' # k\n");
  eq(q.errors, [], 'Fehler bei \'\'');
  eq(q.data, { a: "it's # kein Kommentar", b: "x'", c: "'" });
  eq(Y.stripComment("'a''b # c' # d"), "'a''b # c' ", 'stripComment');
});

test('Tagesabschnitte (Anzeige): sectionOf/sectionBounds nach den Standardwerten', () => {
  const tb = S.sectionBounds(S.defaults());
  eq(tb.length, 6, 'sechs Grenzen');
  for (let i = 1; i < 6; i++) ok(tb[i] > tb[i - 1], 'Grenzen nicht aufsteigend: ' + tb.join(','));
  eq(S.sectionOf(tb[0] - 1, tb), 0, 'vor Morgen = Nacht');
  for (let i = 0; i < 5; i++) eq(S.sectionOf(tb[i], tb), i + 1, 'Beginn Abschnitt ' + (i + 1));
  eq(S.sectionOf(tb[5], tb), 0, 'ab Nacht = Nacht');
});

/* ---------- sim-client: Anfrage und Antwort von pflege_sim.exe ---------- */

test('sim-client: Anfrage mit YAML-Text, Job und Beispiel-Laeufen', () => {
  const text = S.configToYaml(S.defaults());
  eq(C.request(text, 'p1'), { config: text, job: 'p1', trace: true });
});

test('sim-client: Trace-Reihen als Float32Array/Uint8Array, uebrige Felder unveraendert', () => {
  eq(C.trace(null), null, 'ohne Trace');
  const t = C.trace({ len: 2, startMin: 5, satt: [1.5, 2], fit: [3, 4], spass: [5, 6], hyg: [7, 8], hp: [9, 10], state: [0, 65], acts: [1, 0], end: 'tod' });
  ['satt', 'fit', 'spass', 'hyg', 'hp'].forEach(k => ok(t[k].constructor.name === 'Float32Array', k + ' kein Float32Array'));
  ok(t.state.constructor.name === 'Uint8Array', 'state kein Uint8Array');
  eq(Array.from(t.satt), [1.5, 2], 'satt');
  eq(Array.from(t.state), [0, 65], 'state');
  eq([t.len, t.startMin, t.acts, t.end], [2, 5, [1, 0], 'tod'], 'uebrige Felder');
  const e = C.trace({ len: 0 });
  eq([e.hp.length, e.state.length], [0, 0], 'fehlende Reihen = leer');
});

test('sim-client: Antwort -> byLevel je Stufe und Profil, Vergleich, Hashes, Fehler', () => {
  const tr = { len: 1, satt: [1], fit: [1], spass: [1], hyg: [1], hp: [1], state: [0] };
  const json = {
    format: 'pflege_sim', version: 1, levels: [0, 2], ms: 12, warnings: ['w'], config: { version: 1 },
    hashes: { 0: 'aaaa', 2: 'bbbb' }, comparison: { levels: [] },
    byLevel: {
      0: { aktiv: { summary: { runs: 1 }, traces: { first: tr, death: null, deathRun: 3 } } },
      2: { aktiv: { summary: { runs: 2 }, traces: {}, agg: { x: 1 } } }
    }
  };
  const r = C.results(json);
  eq(r.levels, [0, 2], 'Stufen');
  eq(r.byLevel[0].aktiv.summary, { runs: 1 }, 'Kennzahlen Stufe 0');
  eq(r.byLevel[0].aktiv.traces.deathRun, 3, 'Todes-Lauf');
  ok(r.byLevel[0].aktiv.traces.first.hp.constructor.name === 'Float32Array', 'Beispiel-Lauf nicht umgewandelt');
  eq(r.byLevel[0].aktiv.traces.death, null, 'ohne Todes-Lauf');
  eq(r.byLevel[2].aktiv.traces.deathRun, -1, 'deathRun fehlt -> -1');
  eq(r.byLevel[2].aktiv.agg, { x: 1 }, 'Aggregat durchgereicht');
  eq([r.hashes, r.comparison, r.config, r.warnings, r.ms], [{ 0: 'aaaa', 2: 'bbbb' }, { levels: [] }, { version: 1 }, ['w'], 12], 'Kopfdaten');
  eq(C.results({ format: 'pflege_sim', version: 1, levels: [], byLevel: {} }).comparison, null, 'ohne Vergleich: null');
  throws(() => C.results({ format: 'x', version: 1 }), /Unerwartete Antwort/, 'fremdes Format');
  throws(() => C.results(null), /Unerwartete Antwort/, 'leere Antwort');
  throws(() => C.results({ format: 'pflege_sim', version: 1, errors: ['a', 'b'] }), /^a\nb$/, 'Fehler der exe');
  throws(() => C.results({ format: 'pflege_sim', version: 1, levels: [1], byLevel: {} }), /Stufe 1 fehlt/, 'Stufe fehlt');
});

test('sim-client: „Alle“ mit vier Stufen in der Reihenfolge Leicht, Normal, Schwer, Ultra', () => {
  const lv = n => ({ aktiv: { summary: { runs: n }, traces: {} } });
  const r = C.results({
    format: 'pflege_sim', version: 1, levels: [4, 0, 1, 2], byLevel: { 0: lv(10), 1: lv(11), 2: lv(12), 4: lv(14) }
  });
  eq(r.levels, [4, 0, 1, 2], 'Reihenfolge der Antwort bleibt');
  eq(r.levels.map(l => r.byLevel[l].aktiv.summary.runs), [14, 10, 11, 12], 'Kennzahlen je Stufe');
});

test('sim-client: Fehlermeldungen (keine Verbindung, 404, 422, 500)', () => {
  let e = C.errorInfo(0, null, new Error('Failed to fetch'));
  eq(e.title, 'Server nicht erreichbar');
  ok(/pflege_sim\.ps1/.test(e.text), 'Startanleitung fehlt');
  eq(e.list, ['Failed to fetch'], 'Netzwerkfehler');
  eq(C.errorInfo(0, null, null).list, [], 'ohne Ausnahme');
  e = C.errorInfo(404, null);
  eq([e.title, e.list], ['Server ohne Rechen-Funktion', []], '404');
  e = C.errorInfo(422, { error: 'abgelehnt', result: { errors: ['Zeile 3: Tab'] } });
  eq([e.title, e.list], ['Konfiguration fehlerhaft', ['Zeile 3: Tab']], '422 mit Fehlern der exe');
  eq(C.errorInfo(422, { error: 'abgelehnt' }).list, ['abgelehnt'], '422 ohne Liste');
  e = C.errorInfo(500, { error: 'abgestuerzt', exit: 255, stderr: 'a\n\nb\n' });
  eq(e.title, 'Simulation fehlgeschlagen');
  ok(e.text.indexOf('abgestuerzt (HTTP 500, Exit-Code 255)') === 0, 'Text: ' + e.text);
  eq(e.list, ['a', 'b'], 'stderr-Zeilen');
});

console.log('\n' + passed + ' ok, ' + failed + ' fehlgeschlagen');
process.exit(failed ? 1 : 0);
