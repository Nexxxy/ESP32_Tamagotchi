// Node-Tests fuer pflege_sim.html (ohne Abhaengigkeiten):
//   node tools/html-helper/pflege_sim.test.js            Tests ausfuehren
//   node tools/html-helper/pflege_sim.test.js --yaml     Standard-YAML auf stdout
//
// Die DOM-freien Kerne (<script id="yaml-core">, <script id="sim-core">) werden
// aus dem HTML gelesen und in einem vm-Kontext ausgefuehrt; das Anwendungs-
// skript wird nur auf Syntax geprueft.
'use strict';

const fs = require('fs');
const path = require('path');
const vm = require('vm');

const HTML = path.join(__dirname, 'pflege_sim.html');
const YML = path.join(__dirname, 'sim-config.yml');
const html = fs.readFileSync(HTML, 'utf8');

function block(id) {
  const re = id ? new RegExp('^<script id="' + id + '">\\n([\\s\\S]*?)^</script>', 'm') : /^<script>\n([\s\S]*?)^<\/script>/m;
  const m = re.exec(html);
  if (!m) throw new Error('Skriptblock nicht gefunden: ' + (id || 'Anwendung'));
  return m[1];
}

const ctx = vm.createContext({ console });
vm.runInContext(block('yaml-core'), ctx, { filename: 'yaml-core' });
vm.runInContext(block('sim-core'), ctx, { filename: 'sim-core' });
const Y = ctx.MiniYaml;
const S = ctx.PflegeSim;

if (process.argv.includes('--yaml')) {
  process.stdout.write(S.configToYaml(S.defaults()));
  process.exit(0);
}

let failed = 0, passed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('ok   ' + name); }
  catch (e) { failed++; console.log('FAIL ' + name + '\n     ' + (e && e.message || e)); }
}
function eq(a, b, msg) {
  const ja = JSON.stringify(a), jb = JSON.stringify(b);
  if (ja !== jb) throw new Error((msg || 'ungleich') + '\n     ist:  ' + ja.slice(0, 300) + '\n     soll: ' + jb.slice(0, 300));
}
function ok(c, msg) { if (!c) throw new Error(msg || 'Bedingung verletzt'); }

test('Anwendungsskript ist syntaktisch gueltig', () => { new vm.Script(block(null), { filename: 'app' }); });

test('Schema: eindeutige Pfade, Defaults im Bereich und auf Schrittweite', () => {
  const seen = new Set();
  S.SCHEMA.forEach(e => {
    ok(!seen.has(e.path), 'doppelt: ' + e.path); seen.add(e.path);
    if (e.type === 'text') return;
    ok(e.def >= e.min && e.def <= e.max, e.path + ' Default ausserhalb');
    ok(S.snap(e, e.def) === e.def, e.path + ' Default nicht auf Schrittweite');
    ok(e.label && e.help, e.path + ' ohne Label/Hilfe');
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

// Neue Schluessel (unruhige Nacht, allein gelassen, Stufenfaktoren) und alter Baby-Hunger
const NEW_PATHS = S.SCHEMA.map(e => e.path).filter(p =>
  /^schlaf\.unruhig\./.test(p) || /^allein\./.test(p) || /^alter\.[a-z]+\.(portion|haeufchen|hygiene)$/.test(p));
const STAGES = ['baby', 'kind', 'jugend', 'erwachsen', 'alt'];

test('Rueckwaertskompatibel: alte sim-config ohne neue Schluessel laedt mit Standardwerten', () => {
  eq(NEW_PATHS.length, 7 + 4 + 15, 'Anzahl neuer Schluessel');
  // alte Datei nachbauen: heutige Standard-YAML ohne die neuen Schluessel, Baby-Hunger 150
  const data = Y.parse(S.configToYaml(S.defaults())).data;
  delete data.schlaf.unruhig;
  delete data.allein;
  STAGES.forEach(k => { delete data.alter[k].portion; delete data.alter[k].haeufchen; delete data.alter[k].hygiene; });
  data.alter.baby.hunger = 150;
  const text = Y.serialize(data, {});
  const r = S.configFromYaml(text);
  eq(r.errors, [], 'Fehler beim Laden');
  eq(r.warnings.length, 1, 'mehr als die Fehlend-Warnung: ' + r.warnings.join(' | '));
  ok(/26 Schlüssel fehlten/.test(r.warnings[0]), 'Fehlend-Warnung: ' + r.warnings[0]);
  const want = S.defaults();
  want.alter.baby.hunger = 150;
  eq(r.config, want);
  eq(S.normalize(Y.parse(text).data).missing.slice().sort(), NEW_PATHS.slice().sort(), 'fehlende Pfade');
  const small = S.clone(r.config);
  small.simulation.laeufe = 10;
  ok(S.runAll(small).normal.summary.runs === 10, 'Simulation mit alter Konfiguration');
});

/**
 * Neutrale Werte: unruhige Nacht und allein wie die alte Regel, Stufenfaktoren 100, Baby-Hunger 150, HP-Verluste 5/3/3/3/3,
 * Schwierigkeit Normal mit 100/100/100 (= alte simulation.schwierigkeit 100).
 */
function neutralCfg() {
  const c = S.defaults();
  S.setPath(c, 'schwierigkeit.stufe', 0);
  ['abbau', 'hp_verlust', 'krankheit'].forEach(f => S.setPath(c, 'schwierigkeit.normal.' + f, 100));
  S.setPath(c, 'hp.verlust_hunger', 5);
  ['muede', 'langeweile', 'haeufchen', 'dreckig'].forEach(k => S.setPath(c, 'hp.verlust_' + k, 3));
  ['satt', 'spass', 'hygiene', 'fitness', 'hp_verlust'].forEach(k => S.setPath(c, 'schlaf.unruhig.' + k, 100));
  S.setPath(c, 'schlaf.unruhig.hp_boden', 0);
  S.setPath(c, 'allein.hp_verlust', 100);
  S.setPath(c, 'allein.hp_boden', 0);
  STAGES.forEach(k => ['portion', 'haeufchen', 'hygiene'].forEach(f => S.setPath(c, 'alter.' + k + '.' + f, 100)));
  S.setPath(c, 'alter.baby.hunger', 150);
  return c;
}

test('Neutrale Werte reproduzieren die alten Kennzahlen exakt (Seed 1, 100 Laeufe)', () => {
  const c = neutralCfg();
  eq(c.simulation.seed, 1); eq(c.simulation.laeufe, 100);
  const r = S.runAll(c);
  // Fingerabdruck des Modells vor unruhiger Nacht, allein gelassen und den neuen Stufenfaktoren
  const OLD = {
    aktiv: { deaths: 0, lifeDays: 17.0158, minPerDay: 62.2312, eventsPerDay: 12.1947, looksPerDay: 46.7271 },
    normal: { deaths: 80, lifeDays: 7.8323, minPerDay: 35.3795, eventsPerDay: 10.0881, looksPerDay: 15.3177 },
    faul: { deaths: 100, lifeDays: 1.5957, minPerDay: 8.8607, eventsPerDay: 4.7704, looksPerDay: 4.3971 }
  };
  S.PROFILE_KEYS.forEach(pk => {
    const s = r[pk].summary;
    const got = { deaths: s.deaths };
    ['lifeDays', 'minPerDay', 'eventsPerDay', 'looksPerDay'].forEach(k => { got[k] = +s[k].toFixed(4); });
    eq(got, OLD[pk], pk);
  });
  eq(summaryHash(r), '406affd2', 'Hash aller Kennzahlen (alter Code, simulation.schwierigkeit 100)');
});

/** Hash ueber alle Kennzahlen aller Profile (exakter Vergleich mit dem alten Code). */
function summaryHash(r) {
  const full = {};
  S.PROFILE_KEYS.forEach(pk => { full[pk] = r[pk].summary; });
  return S.hashText(JSON.stringify(full));
}

test('Schwierigkeit: Schwer 110/110/110 und Ultra 125/125/125 == alter Code mit simulation.schwierigkeit 110 bzw. 125', () => {
  // Referenz: alter Code (ein Faktor "diff" auf Abbau, Haeufchen-Hygiene, HP-Verluste, Krankheit), neutrale Werte, Seed 1, 100 Laeufe
  const REF = {
    schwer: {
      pct: 110, hash: 'b70d47c3',
      fp: {
        aktiv: { deaths: 0, lifeDays: 17.0158, minPerDay: 63.4076, eventsPerDay: 12.8671, looksPerDay: 46.6212 },
        normal: { deaths: 79, lifeDays: 7.7846, minPerDay: 36.6466, eventsPerDay: 10.4359, looksPerDay: 15.5277 },
        faul: { deaths: 100, lifeDays: 1.3167, minPerDay: 8.501, eventsPerDay: 5.0553, looksPerDay: 4.2793 }
      }
    },
    ultra: { pct: 125, hash: '1867d4d0', fp: null }
  };
  Object.keys(REF).forEach(k => {
    const c = neutralCfg(), ref = REF[k];
    S.setPath(c, 'schwierigkeit.stufe', S.LEVEL_KEYS.indexOf(k));
    ['abbau', 'hp_verlust', 'krankheit'].forEach(f => S.setPath(c, 'schwierigkeit.' + k + '.' + f, ref.pct));
    const r = S.runAll(c);
    if (ref.fp) S.PROFILE_KEYS.forEach(pk => {
      const s = r[pk].summary, got = { deaths: s.deaths };
      ['lifeDays', 'minPerDay', 'eventsPerDay', 'looksPerDay'].forEach(x => { got[x] = +s[x].toFixed(4); });
      eq(got, ref.fp[pk], k + ' ' + pk);
    });
    eq(summaryHash(r), ref.hash, k + ': Hash aller Kennzahlen');
  });
});

test('Schwierigkeit: Faktoren der gewaehlten Stufe wirken getrennt, andere Stufen nicht', () => {
  const c = S.defaults();
  S.setPath(c, 'schwierigkeit.stufe', 1);
  S.setPath(c, 'schwierigkeit.schwer.abbau', 150);
  S.setPath(c, 'schwierigkeit.schwer.hp_verlust', 80);
  S.setPath(c, 'schwierigkeit.schwer.krankheit', 200);
  ['normal', 'ultra'].forEach(k => ['abbau', 'hp_verlust', 'krankheit'].forEach(f => S.setPath(c, 'schwierigkeit.' + k + '.' + f, 50)));
  const K = S.compile(c, 'normal'), K0 = S.compile(S.defaults(), 'normal');
  const near = (a, b, what) => ok(Math.abs(a - b) < 1e-12, what + ': ' + a + ' statt ' + b);
  near(K.rSatt, 1.5 / c.abbau.satt, 'Satt-Abbau');
  near(K.rFit, 1.5 / c.abbau.fitness, 'Fitness-Abbau');
  near(K.rSpass, 1.5 / c.abbau.spass, 'Spass-Abbau');
  near(K.rHyg, 1.5 / c.abbau.hygiene, 'Hygiene-Abbau');
  near(K.poopCost, 1.5 * c.hygiene.haeufchen_kosten, 'Haeufchen-Hygiene');
  near(K.loss[0], 0.8 * c.hp.verlust_hunger / 60, 'HP-Verlust Hunger');
  near(K.loss[4], 0.8 * c.hp.verlust_dreckig / 60, 'HP-Verlust Schmutz');
  for (let s = 1; s <= 5; s++) near(K.krankP[s], 2 * K0.krankP[s], 'Krankheit Stufe ' + s);
  // unberuehrt: Kuchen-HP, Wecken, Aktionswirkungen, Erholung
  ['kuchenHp', 'weckFit', 'fishSatt', 'playSpass', 'playCost', 'sauberHyg', 'badenHyg', 'heal', 'medHp'].forEach(x => eq(K[x], K0[x], x));
  // ohne Stufe in der Konfiguration (Standard Normal) gelten die Normal-Faktoren
  eq(S.compile(S.defaults(), 'normal').rSatt, 1 / c.abbau.satt, 'Normal 100 %');
});

test('Schwierigkeit: Standardfaktoren je Stufe und Reglerbereiche', () => {
  eq(S.defaults().schwierigkeit, {
    stufe: 0,
    normal: { abbau: 100, hp_verlust: 100, krankheit: 100 },
    schwer: { abbau: 110, hp_verlust: 165, krankheit: 200 },
    ultra: { abbau: 115, hp_verlust: 200, krankheit: 200 }
  });
  S.LEVEL_KEYS.forEach(k => {
    const e = f => S.SCHEMA.find(x => x.path === 'schwierigkeit.' + k + '.' + f);
    eq([e('abbau').min, e('abbau').max, e('abbau').step], [50, 200, 5], k + ' abbau');
    eq([e('hp_verlust').min, e('hp_verlust').max, e('hp_verlust').step], [50, 300, 5], k + ' hp_verlust');
    eq([e('krankheit').min, e('krankheit').max, e('krankheit').step], [50, 300, 5], k + ' krankheit');
  });
  // 300 ist erlaubt, darueber wird geklemmt
  const r = S.configFromYaml('schwierigkeit:\n  ultra:\n    hp_verlust: 300\n    krankheit: 350\n');
  eq(r.config.schwierigkeit.ultra.hp_verlust, 300, '300 erlaubt');
  eq(r.config.schwierigkeit.ultra.krankheit, 300, '350 geklemmt');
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
    const d = S.LEVEL_DEF[S.LEVEL_KEYS[stufe]];
    ok(w.indexOf('deren Standardwerten Abbau ' + d.abbau + ' %, HP-Verlust ' + d.hp_verlust + ' %, Krankheit ' + d.krankheit + ' %') > 0,
      pct + ': Faktoren im Hinweis: ' + w);
    const want = S.defaults(); want.schwierigkeit.stufe = stufe;
    eq(r.config, want, pct + ': Konfiguration');
    ok(!/^\s+schwierigkeit:\s*\d/m.test(S.configToYaml(r.config)), pct + ': alter Schluessel wird wieder geschrieben');
  });
  // in der Datei gesetzte Faktoren der Zielstufe bleiben; der Hinweis nennt die tatsaechlich geltenden
  const part = S.configFromYaml('simulation:\n  schwierigkeit: 110\nschwierigkeit:\n  schwer:\n    hp_verlust: 120\n');
  eq(part.config.schwierigkeit.stufe, 1, 'teilweise gesetzt: Stufe');
  eq(part.config.schwierigkeit.schwer, { abbau: 110, hp_verlust: 120, krankheit: 200 }, 'teilweise gesetzt: Faktoren');
  ok(part.warnings.some(w => w.indexOf('mit den Faktoren Abbau 110 %, HP-Verlust 120 %, Krankheit 200 %') > 0),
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
  const out = S.configFromYaml('schwierigkeit:\n  stufe: 4\n');
  eq(out.config.schwierigkeit.stufe, 3, 'Stufe 4 geklemmt');
  ok(out.warnings.some(w => /^schwierigkeit\.stufe: 4 liegt außerhalb 0 \(Normal\)–3 \(Alle\) – geklemmt auf 3 \(Alle\)\.$/.test(w)), 'Klemmen nicht gemeldet: ' + out.warnings.join(' | '));
});

test('Stufe „Alle“ (3): laden als Zahl und Wort, speichern, Schema', () => {
  eq(S.LEVEL_ALL, 3);
  const e = S.BY_PATH['schwierigkeit.stufe'];
  eq([e.min, e.max, e.def], [0, 3, 0], 'Bereich und Standard Normal');
  eq(e.choices, ['Normal', 'Schwer', 'Ultra', 'Alle'], 'vier Moeglichkeiten');
  ['3', '"alle"', 'Alle', 'ALLE'].forEach(raw => {
    const r = S.configFromYaml('schwierigkeit:\n  stufe: ' + raw + '\n');
    eq(r.config.schwierigkeit.stufe, 3, raw);
    ok(!r.warnings.some(w => /schwierigkeit\.stufe/.test(w)), raw + ': Warnung ' + r.warnings.join(' | '));
  });
  const c = S.defaults(); c.schwierigkeit.stufe = 3;
  const text = S.configToYaml(c);
  ok(/^  stufe: 3 +# Stufe \(0 = Normal, 1 = Schwer, 2 = Ultra, 3 = Alle\)$/m.test(text), 'gespeicherte Zeile');
  const back = S.configFromYaml(text);
  eq(back.warnings, [], 'Warnungen beim Wiederladen');
  eq(back.config, c, 'Roundtrip');
  // die Migration der alten Einstellung bildet weiterhin nur auf 0-2 ab
  eq(S.configFromYaml('simulation:\n  schwierigkeit: 400\n').config.schwierigkeit.stufe, 2, 'Migration nie auf Alle');
  // Einzelrechnung mit „Alle“ (ohne Job) nimmt die Normal-Faktoren
  const K = S.compile(c, 'normal'), K0 = S.compile(S.defaults(), 'normal');
  eq([K.rSatt, K.poopCost, K.loss[0], K.krankP[1]], [K0.rSatt, K0.poopCost, K0.loss[0], K0.krankP[1]], 'compile mit Alle = Normal');
});

test('Job mit Stufe „Alle“: je Stufe exakt == Einzellauf der Stufe (inkl. Beispiel-Laeufe), Haeppchen', () => {
  const c = S.defaults();
  c.simulation.laeufe = 20;
  c.schwierigkeit.stufe = 3;
  const job = S.createJob(c);
  eq(job.total, 20 * 3 * 3, 'Fortschritt deckt alle Stufen ab');
  eq(job.levels, [0, 1, 2], 'Stufen');
  let guard = 0, steps = 0;
  while (!job.step(0) && guard++ < 1e6) steps++;
  eq(job.done, job.total, 'done != total');
  ok(steps >= 100, 'Haeppchen: zu wenige Schritte ' + steps);
  const cmp = job.comparison();
  eq(cmp.levels.map(l => l.stufe), [0, 1, 2], 'Reihenfolge der Stufen');
  eq(cmp.levels[0].factors, { abbau: 100, hp_verlust: 100, krankheit: 100 }, 'Faktoren Normal');
  eq(cmp.levels[1].factors, { abbau: 110, hp_verlust: 165, krankheit: 200 }, 'Faktoren Schwer');
  eq(cmp.levels[2].factors, { abbau: 115, hp_verlust: 200, krankheit: 200 }, 'Faktoren Ultra');
  [0, 1, 2].forEach(i => {
    const ci = S.clone(c); ci.schwierigkeit.stufe = i;
    const single = S.runAll(ci), res = job.result(i);
    S.PROFILE_KEYS.forEach(pk => {
      const what = 'Stufe ' + i + ' ' + pk;
      eq(res[pk].summary, single[pk].summary, what);
      eq(cmp.levels[i].profiles[pk], single[pk].summary, what + ' (Vergleich)');
      ok(res[pk].traces.first && res[pk].traces.first.len > 0, what + ': Beispiel-Lauf fehlt');
      eq(res[pk].traces.deathRun, single[pk].traces.deathRun, what + ': Todes-Lauf');
      eq(res[pk].traces.first, single[pk].traces.first, what + ': Beispiel-Lauf');
      eq(res[pk].traces.death, single[pk].traces.death, what + ': Todes-Beispiel');
    });
    eq(summaryHash(res), summaryHash(single), 'Stufe ' + i + ': Hash');
  });
  eq(summaryHash(job.result()), summaryHash(job.result(0)), 'result() ohne Stufe = Normal');
  // runAll mit Alle: Ergebnis der Stufe Normal
  eq(summaryHash(S.runAll(c)), summaryHash(job.result(0)), 'runAll mit Alle');
  // eine Stufe: kein Vergleich, nur diese Stufe
  const c1 = S.clone(c); c1.schwierigkeit.stufe = 1;
  const j1 = S.createJob(c1);
  ok(j1.comparison() === null, 'eine Stufe: comparison() == null');
  eq(j1.total, 20 * 3, 'eine Stufe: total');
  eq(j1.levels, [1], 'eine Stufe: levels');
});

/** Alle zusammenhaengenden Abschnitte, in denen das Zustandsbit gesetzt ist: [start, ende) */
function segments(tr, bit) {
  const out = [];
  for (let j = 0; j < tr.len; j++) {
    if (!(tr.state[j] & bit)) continue;
    const s = j;
    while (j < tr.len && (tr.state[j] & bit)) j++;
    out.push([s, j]);
  }
  return out;
}
/** HP faellt in den Abschnitten nie unter min(HP beim Eintritt, Boden); liefert [Abschnitte, davon Boden erreicht]. */
function checkFloor(tr, bit, boden, what) {
  let n = 0, hit = 0;
  segments(tr, bit).forEach(([s, e]) => {
    ok(s > 0, what + ' ab Minute 0');
    const floor = Math.min(tr.hp[s - 1], boden);   // HP beim Eintritt = Stand am Ende der Minute davor
    let lo = Infinity;
    for (let j = s; j < e; j++) {
      if (tr.hp[j] < floor - 1e-3) throw new Error(what + ': HP ' + tr.hp[j] + ' < Boden ' + floor + ' (Minute ' + j + ', Eintritt ' + s + ')');
      lo = Math.min(lo, tr.hp[j]);
    }
    n++;
    if (floor > 0 && lo <= floor + 0.01) hit++;
  });
  return [n, hit];
}
/** Stress-Konfiguration fuer die Boden-Tests: keine Zufallskrankheit, Kuchen kostet kein HP. */
function stressCfg(edits) {
  const c = S.defaults();
  S.setPath(c, 'hp.krankheit_chance', 0);
  S.setPath(c, 'aktionen.kuchen_hp', 0);
  Object.keys(edits).forEach(p => S.setPath(c, p, edits[p]));
  return c;
}

test('Unruhige Nacht: HP faellt nie unter min(HP beim Eintritt, Boden 40)', () => {
  const c = stressCfg({ 'schlaf.unruhig.hp_boden': 40, 'schlaf.unruhig.hp_verlust': 200, 'schlaf.unruhig.satt': 200, 'schlaf.unruhig.spass': 200, 'schlaf.unruhig.hygiene': 200 });
  let n = 0, hit = 0;
  ['normal', 'faul'].forEach(pk => {
    for (let r = 0; r < 40; r++) {
      const tr = S.simulateRun(c, pk, S.seedFor(1, r), { trace: true }).trace;
      const [a, b] = checkFloor(tr, 64, 40, pk + ' Lauf ' + r);
      n += a; hit += b;
      for (let j = 0; j < tr.len; j++) {
        if ((tr.state[j] & 64) && (tr.state[j] & 7) !== 0) throw new Error('unruhige Nacht, aber Tier nicht wach (Minute ' + j + ')');
      }
    }
  });
  console.log('     ' + n + ' unruhige Naechte, davon ' + hit + ' mit HP am Boden');
  ok(n >= 10 && hit >= 1, 'Test ohne Aussagekraft: ' + n + ' Naechte, ' + hit + ' am Boden');
});

test('Allein gelassen: HP-Boden 30, Tagesbudget, Blick beendet den Schutz', () => {
  const c = stressCfg({ 'allein.hp_boden': 30, 'allein.hp_verlust': 200 });
  const ab = c.allein.ab, max = c.allein.max_pro_tag;
  let n = 0, hit = 0;
  ['normal', 'faul'].forEach(pk => {
    for (let r = 0; r < 40; r++) {
      const tr = S.simulateRun(c, pk, S.seedFor(1, r), { trace: true }).trace;
      const [a, b] = checkFloor(tr, 128, 30, pk + ' Lauf ' + r);
      n += a; hit += b;
      const perDay = {};
      for (let j = 0; j < tr.len; j++) {
        const st = tr.state[j];
        if (!(st & 128)) continue;
        // Zustand im Trace = Ende der Minute (Abgabe in die Betreuung kommt nach der Allein-Pruefung):
        // in Betreuung sicher nur, wenn schon die Minute davor in Betreuung endete
        ok(!((st & 7) === 3 && (tr.state[j - 1] & 7) === 3), 'allein in der Betreuung (Minute ' + j + ')');
        ok(!(st & 64), 'allein in der unruhigen Nacht (Minute ' + j + ')');
        const d = Math.floor((tr.startMin + j) / 1440);
        perDay[d] = (perDay[d] || 0) + 1;
      }
      Object.keys(perDay).forEach(d => ok(perDay[d] <= max, 'Tag ' + d + ': ' + perDay[d] + ' min allein > ' + max));
      for (let k = 0; k < tr.acts.length; k += 2) {
        const t = tr.acts[k], code = tr.acts[k + 1];
        if (code > 8) continue;                    // Zufallskrankheit, Geweckt: kein Blick
        for (let j = t + 1; j < Math.min(tr.len, t + ab); j++) {
          if (tr.state[j] & 128) throw new Error('allein ' + (j - t) + ' min nach Blick (Minute ' + j + ')');
        }
      }
    }
  });
  console.log('     ' + n + ' Allein-Phasen, davon ' + hit + ' mit HP am Boden');
  ok(n >= 10 && hit >= 1, 'Test ohne Aussagekraft: ' + n + ' Phasen, ' + hit + ' am Boden');
});

test('Erster Blick nach unruhiger Nacht: Werte vor den Aktionen, Naechte ohne Blick nicht im Mittel', () => {
  // keine Zufallskrankheit: HP aendert sich in der Blick-Minute vor den Aktionen hoechstens um eine Minute Verlust
  const c = stressCfg({});
  const morgenAb = c.tagesabschnitte.morgen_ab, poopCost = S.compile(c, 'normal').poopCost;
  let caps = 0, noLook = 0, raised = 0, handoff = 0;
  ['normal', 'faul'].forEach(pk => {
    for (let r = 0; r < 40; r++) {
      const A = S.newAgg();
      const tr = S.simulateRun(c, pk, S.seedFor(1, r), { trace: true, agg: A }).trace;
      const what = pk + ' Lauf ' + r;
      const looks = [];   // Minuten mit Aktion eines Blicks (Codes 0-8)
      for (let k = 0; k < tr.acts.length; k += 2) if (tr.acts[k + 1] <= 8) looks.push(tr.acts[k]);
      const delays = [];
      tr.nights.forEach(n => {
        eq((tr.startMin + n) % 1440, morgenAb, what + ': Nacht nicht bei "Morgen ab"');
        ok(tr.state[n - 1] & 64, what + ': Nacht ohne unruhige Vorminute (Minute ' + n + ')');
      });
      for (let q = 0; q < tr.morning.length; q += 6) {
        const t = tr.morning[q], cap = tr.morning.slice(q + 1, q + 6);
        // zugehoerige Nacht: letzte "Morgen ab"-Minute davor; dazwischen kein Blick
        const n = tr.nights.filter(x => x <= t).pop();
        ok(n !== undefined, what + ': Erfassung ohne Nacht (Minute ' + t + ')');
        ok(!looks.some(x => x >= n && x < t), what + ': Blick zwischen "Morgen ab" und Erfassung (Minute ' + t + ')');
        ok(looks.includes(t), what + ': Erfassung ohne Blick-Aktion (Minute ' + t + ')');
        delays.push(t - n);
        // Zustand vor den Aktionen = Ende der Vorminute plus hoechstens eine Minute Abbau/Verlust (Hygiene: plus Haeufchen)
        const before = [tr.hp[t - 1], tr.satt[t - 1], tr.fit[t - 1], tr.spass[t - 1], tr.hyg[t - 1]];
        [0, 1, 2, 3].forEach(k => ok(Math.abs(cap[k] - before[k]) <= 1, what + ': ' + S.MORNING_LABELS[k] + ' ' + cap[k] + ' statt ~' + before[k] + ' (Minute ' + t + ')'));
        ok(cap[4] <= before[4] + 1 && cap[4] >= before[4] - poopCost - 1, what + ': Hygiene ' + cap[4] + ' statt ~' + before[4]);
        // nach den Aktionen (Trace-Stand der Blick-Minute) ist Satt bzw. Spass oft hoeher: Beleg fuer "vorher"
        if (tr.satt[t] > cap[1] + 5 || tr.spass[t] > cap[3] + 5) raised++;
        for (let k = 0; k < tr.acts.length; k += 2) if (tr.acts[k] === t && tr.acts[k + 1] === 6) handoff++;
      }
      const nCap = tr.morning.length / 6;
      eq(A.morning.map(a => a.slice()), [0, 1, 2, 3, 4].map(k => { const o = []; for (let q = 0; q < tr.morning.length; q += 6) o.push(tr.morning[q + 1 + k]); return o; }), what + ': Aggregat != Trace');
      eq(A.morningDelay, delays, what + ': Verzoegerung');
      eq(A.morningNoLook, tr.nights.length - nCap, what + ': Naechte ohne Blick');
      const s = S.summarize(A);
      eq(s.morning.nights, nCap, what + ': erfasste Naechte');
      if (!nCap) ok(s.morning.mean.every(v => v === null) && s.morning.delay === null, what + ': Mittel ohne erfasste Nacht');
      caps += nCap; noLook += A.morningNoLook;
    }
  });
  console.log('     ' + caps + ' erfasste Naechte (' + raised + ' mit Aktion danach, ' + handoff + ' davon Betreuung), ' + noLook + ' ohne Blick');
  ok(caps >= 10 && raised >= 1 && noLook >= 1, 'Test ohne Aussagekraft: ' + caps + ' erfasst, ' + raised + ' mit Aktion, ' + noLook + ' ohne Blick');
});

test('Erster Blick nach unruhiger Nacht: Naechte mit Nachtschlaf in der Schonzeit zaehlen nicht (Taghell 06:00)', () => {
  // Taghell vor "Morgen ab": das Tier wacht nach dem Nachtschlaf noch in der unruhigen Phase auf
  const c = S.defaults();
  S.setPath(c, 'schlaf.taghell_ab', 6 * 60);
  const K = S.compile(c, 'normal'), schonAb = c.schlaf.schonzeit_ab;
  let counted = 0, sleptLn = 0;
  S.PROFILE_KEYS.forEach(pk => {
    for (let r = 0; r < 30; r++) {
      const tr = S.simulateRun(c, pk, S.seedFor(1, r), { trace: true }).trace;
      const what = pk + ' Lauf ' + r;
      /** Nachtschlaf (Stand am Minutenende) in der Schonzeit seit dem letzten Schonzeit-Beginn vor Minute n */
      const slept = n => {
        let s = n;
        while (s > 0 && (tr.startMin + s) % 1440 !== schonAb) s--;
        for (let j = s; j < n; j++) if ((tr.state[j] & 7) === 1 && K.schon[(tr.startMin + j) % 1440] === 1) return true;
        return false;
      };
      tr.nights.forEach(n => {
        ok(!slept(n), what + ': Nacht mit Nachtschlaf erfasst (Minute ' + n + ')');
        counted++;
      });
      // Gegenprobe: unruhig wach bei "Morgen ab" nach Nachtschlaf (frueher faelschlich erfasst)
      for (let j = 1; j < tr.len; j++) {
        if ((tr.startMin + j) % 1440 === c.tagesabschnitte.morgen_ab && (tr.state[j] & 64) && slept(j)) {
          sleptLn++;
          ok(!tr.nights.includes(j), what + ': Schlafnacht in nights (Minute ' + j + ')');
        }
      }
    }
  });
  console.log('     ' + counted + ' erfasste Naechte, ' + sleptLn + ' Schlafnaechte mit unruhigem Morgen nicht erfasst');
  ok(sleptLn >= 10, 'Test ohne Aussagekraft: ' + sleptLn + ' Schlafnaechte');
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
  // Standard-YAML schreibt "HH:MM" und laedt ohne Hinweise (Roundtrip-Test oben)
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
  eq(Object.getPrototypeOf(p.data), Object.prototype, 'Prototyp veraendert');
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

const cfgSmall = S.defaults();
cfgSmall.simulation.laeufe = 20;

test('Determinismus: gleicher Seed -> gleiche Ergebnisse', () => {
  const a = S.runAll(cfgSmall), b = S.runAll(cfgSmall);
  S.PROFILE_KEYS.forEach(pk => eq(a[pk].summary, b[pk].summary, pk));
  const c2 = JSON.parse(JSON.stringify(cfgSmall));
  c2.simulation.seed = 2;
  const c = S.runAll(c2);
  ok(S.PROFILE_KEYS.some(pk => JSON.stringify(a[pk].summary) !== JSON.stringify(c[pk].summary)), 'anderer Seed aendert nichts');
});

test('Haeppchen-Job == Gesamtlauf', () => {
  const job = S.createJob(cfgSmall);
  let guard = 0;
  while (!job.step(0) && guard++ < 1e6) { /* je Aufruf mindestens ein Lauf */ }
  const a = job.result(), b = S.runAll(cfgSmall);
  S.PROFILE_KEYS.forEach(pk => eq(a[pk].summary, b[pk].summary, pk));
});

let def = null;
test('Plausibilitaet mit Standardwerten', () => {
  const t0 = Date.now();
  def = S.runAll(S.defaults());
  const ms = Date.now() - t0;
  const s = {};
  S.PROFILE_KEYS.forEach(pk => { s[pk] = def[pk].summary; });
  console.log('     ' + S.defaults().simulation.laeufe + ' Laeufe x 3 Profile in ' + ms + ' ms');
  S.PROFILE_KEYS.forEach(pk => {
    const x = s[pk];
    console.log('     ' + pk.padEnd(7) + ' Tod ' + x.deathRate.toFixed(0).padStart(3) + ' %  Engel ' + x.angelRate.toFixed(0).padStart(3) +
      ' %  Leben ' + x.lifeDays.toFixed(1).padStart(4) + ' d  ' + x.minPerDay.toFixed(1).padStart(5) + ' min/Tag  ' +
      x.looksPerDay.toFixed(1).padStart(5) + ' Blicke/Tag  ' + x.eventsPerDay.toFixed(1).padStart(5) + ' Bedarfe/Tag  Tod nachts bei Licht ' +
      x.deathLightNightRate.toFixed(0) + ' %');
    const m = x.morning, f0 = v => v === null ? '-' : v.toFixed(0);
    const t = m.delay === null ? '-' : S.hhmm(S.sectionBounds(S.defaults())[0] + m.delay);
    console.log('             allein ' + x.alonePerDay.toFixed(0) + ' min/Tag;  erster Blick nach unruhiger Nacht: ' + m.perLife.toFixed(2) +
      ' Naechte/Leben (' + m.nights + ', ohne Blick ' + m.noLook + ', Ø ' + t + ')  ' +
      S.MORNING_LABELS.map((l, i) => l + ' ' + f0(m.mean[i]) + ' (10 % ' + f0(m.q10[i]) + ')').join(', '));
    console.log('             Takt: ' + x.stages.map((st, i) => S.STAGE_LABELS[i + 1] + ' Aktion/' + f0(st.actEvery) + ' Bedarf/' + f0(st.needEvery)).join('  '));
  });
  ok(s.aktiv.deathRate <= 2, 'Aktiv stirbt zu oft');
  ok(s.normal.deathRate < s.faul.deathRate, 'Normal stirbt nicht seltener als Faul');
  ok(s.faul.deathRate >= 90, 'Faul stirbt zu selten');
  ['aktiv', 'normal'].forEach(pk => ok(s[pk].minPerDay >= 15 && s[pk].minPerDay <= 120, pk + ' Minuten/Tag ausserhalb 15-120'));
  ok(s.faul.minPerDay > 0, 'Faul ohne Zeitaufwand');
  S.PROFILE_KEYS.forEach(pk => {
    const m = s[pk].morning;
    ok(m.mean.every(v => m.nights ? v >= 0 && v <= 100 : v === null), pk + ' Morgen-Werte ausserhalb 0-100');
    ok(s[pk].alonePerDay >= 0 && s[pk].alonePerDay <= def[pk].summary.aliveDays * 1440, pk + ' Minuten allein');
  });
  ok(s.normal.morning.nights > 0, 'keine unruhige Nacht bei Normal');
  ok(s.aktiv.stages[0].actEvery > 0 && s.aktiv.stages[0].needEvery > 0, 'Takt fuer Aktiv/Baby fehlt');
  ok(ms < 15000, 'zu langsam: ' + ms + ' ms');
});

test('Beispiel-Laeufe vorhanden und konsistent', () => {
  S.PROFILE_KEYS.forEach(pk => {
    const tr = def[pk].traces.first;
    ok(tr && tr.len > 0 && tr.hp.length >= tr.len, pk + ' ohne Trace');
    for (let i = 0; i < tr.len; i++) {
      for (const k of ['hp', 'satt', 'fit', 'spass', 'hyg']) {
        const v = tr[k][i];
        if (!(v >= 0 && v <= 100.0001)) throw new Error(pk + ' ' + k + '[' + i + '] = ' + v);
      }
    }
    if (def[pk].traces.death) ok(def[pk].traces.death.end === 'tod', pk + ' Todes-Lauf endet nicht mit Tod');
  });
});

console.log('\n' + passed + ' ok, ' + failed + ' fehlgeschlagen');
process.exit(failed ? 1 : 0);
