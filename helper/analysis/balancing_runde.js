// Balancing-Runde: Varianten (balancing.js) je Stufe x Profil. E0 = Standard (Standardwerte der exe = Paket A); die historischen
// Varianten E1 ... L_* sind Deltas auf ALT (Werte vor dem Balancing) und bleiben reproduzierbar.
//
//   node helper/analysis/balancing_runde.js [--exp alle|E0,E1,E2,E2x,E3,E5|<Varianten-Ids>] [--runs 300] [--seed 1]
//        [--out ordner] [--tag balancing] [--force] [--exe pfad]
//
// Je Variante ein Aufruf  pflege_sim.exe --runs N --seed S --level alle --agg --no-trace --set ...  (Register: balancing.js).
// Ausgabe unter helper/analysis/out/<Datum>-<tag>/ : raw/<id>.json.gz (Rohdaten), metrics.csv (alle Kennzahlen je Variante x
// Stufe x Profil), tables.md (Matrizen je Experiment), detail.md (lange Tabelle), params.json.
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');

const opt = C.parseArgs(process.argv.slice(2), {
  exp: { def: 'alle' }, runs: { def: 300, num: true }, seed: { def: 1, num: true }, out: { def: '' }, tag: { def: 'balancing' },
  force: { flag: true }, exe: { def: '' }
});
const t0 = Date.now();
const exe = C.findExe(opt.exe || undefined);
const hash = B.exeHash(exe);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
const rawDir = path.join(outDir, 'raw');
C.mkdirp(rawDir);
const variants = B.variantsOf(opt.exp);
console.log('exe ' + exe + ' (sha256 ' + hash + '), ' + variants.length + ' Varianten, Läufe ' + opt.runs + ', Seed ' + opt.seed + ' -> ' + outDir);

const results = {};   // id -> { rows, ms, cached }
variants.forEach(v => {
  const r = B.runVariant({ exe, id: v.id, sets: v.sets, level: 'alle', runs: opt.runs, seed: opt.seed, rawDir, force: opt.force, hash });
  results[v.id] = { rows: B.allMetrics(r.json), ms: r.ms, cached: r.cached, hashes: r.json.hashes, msSim: r.json.ms };
  console.log('  ' + v.id.padEnd(16) + (r.cached ? 'Cache ' : r.ms + ' ms ') + ' ' + v.label);
});

const row = (id, lvl, prof) => results[id].rows.find(r => r.level === lvl && r.profile === prof);
const f = C.fmt;
const COLS = [];
B.LEVELS.forEach(l => B.PROFILES.forEach(p => COLS.push([l, p])));
const HEAD = ['Variante'].concat(COLS.map(([l, p]) => l.slice(0, 1).toUpperCase() + l.slice(1) + ' ' + p));

function matrix(vs, cell) {
  return C.mdTable(HEAD, vs.map(v => [v.id + ' – ' + v.label].concat(COLS.map(([l, p]) => cell(row(v.id, l, p))))));
}

const GROUPS = [['E0', 'E0 Standard (Paket A) und ALT (Werte vor dem Balancing)'], ['E1', 'E1 Spiel-Sperre allein'], ['E2', 'E2 Einzelwirkung der Regeln (Ketten a-b-c, d-e-f, g)'], ['E2x', 'E2x Zusatz: Regeln einzeln auf Standard'],
  ['E3', 'E3 Paket G'], ['E3x', 'E3x Zusatz: Paket G mit medizin_modus=0'], ['E5', 'E5 Krankheit'],
  ['R2', 'R2 Runde 2: Basis R1 und Varianten'], ['R3', 'R3 Runde 3: Nutzer-Paket U (K0/K1) und Varianten'], ['R4', 'R4 Runde 4: Paket A']];
let md = '# Balancing-Runde E0-E3, E5\n\n';
md += 'Läufe je Profil und Stufe: ' + opt.runs + ', Seed ' + opt.seed + ', exe sha256 ' + hash + '. Zellen: Stufe + Profil (a = aktiv, n = normal, f = faul). Quelle: pflege_sim.exe --agg (exakt, alle Läufe).\n\n';
GROUPS.forEach(([g, title]) => {
  const vs = variants.filter(v => v.exp === g);
  if (!vs.length) return;
  md += '## ' + title + '\n\n';
  md += '### Sterberate %\n\n' + matrix(vs, r => f(r.deathRate, 1)) + '\n';
  md += '### Engel (Anzahl von ' + opt.runs + ')\n\n' + matrix(vs, r => r.angels) + '\n';
  md += '### Lebensdauer Tage: Mittel / Median\n\n' + matrix(vs, r => f(r.lifeMean, 1) + ' / ' + f(r.lifeMedian, 1)) + '\n';
  md += '### Pflege-Minuten je Tag (Summe der Blicke)\n\n' + matrix(vs, r => f(r.minPerDay, 1)) + '\n';
  md += '### Blicke je Tag\n\n' + matrix(vs, r => f(r.looksPerDay, 1)) + '\n';
  md += '### Aktionen je Tag (alle außer Blick ohne Aktion; Füttern/Kuchen, Spielrunden, Häufchen einzeln)\n\n' + matrix(vs, r => f(r.actionsPerDay, 1)) + '\n';
  md += '### Todesursachen (Anzahl Tode: Verhungern/Müdigkeit/Langeweile/Häufchen/Schmutz)\n\n' + matrix(vs, r => B.CAUSES.map(c => r['cause_' + c]).join('/')) + '\n';
  md += '### Mangel-Minuten je Lebenstag, gesamt (davon starke Zone): Verhungern/Müdigkeit/Langeweile/Häufchen/Schmutz\n\n' +
    matrix(vs, r => B.CAUSES.map(c => f(r['def_' + c], 0) + (c === 'Müdigkeit' || c === 'Häufchen' ? '' : '(' + f(r['strong_' + c], 0) + ')')).join('/')) + '\n';
  md += '### Häufchen je Lebenstag: erschienen/wartet/verfallen/übersprungen\n\n' +
    matrix(vs, r => ['appeared', 'waits', 'expired', 'skipped'].map(n => f(r['poop_' + n + '_perDay'], 2)).join('/')) + '\n';
  md += '### Zufallskrankheiten je Leben\n\n' + matrix(vs, r => f(r.illnessPerLife, 2)) + '\n';
  md += '### Morgen-Zustand beim ersten Blick nach unruhiger Nacht (Median HP/Satt/Fit/Spaß/Hyg; n Nächte)\n\n' +
    matrix(vs, r => r.morningNights ? ['hp', 'satt', 'fit', 'spass', 'hyg'].map(n => f(r['morning_' + n + '_med'], 0)).join('/') + ' (n=' + r.morningNights + ')' : 'n=0') + '\n';
});
fs.writeFileSync(path.join(outDir, 'tables.md'), md);

// kompakt.md: je Kennzahl eine Matrix ueber ALLE Varianten (Zeile = Variante-Id)
const compact = [
  ['Sterberate %', r => f(r.deathRate, 1)], ['Lebensdauer Tage Mittel / Median', r => f(r.lifeMean, 1) + ' / ' + f(r.lifeMedian, 1)],
  ['Pflege-Minuten je Tag', r => f(r.minPerDay, 1)], ['Blicke je Tag', r => f(r.looksPerDay, 1)], ['Aktionen je Tag', r => f(r.actionsPerDay, 1)],
  ['Todesursachen V/M/L/H/S', r => B.CAUSES.map(c => r['cause_' + c]).join('/')], ['Zufallskrankheiten je Leben', r => f(r.illnessPerLife, 2)],
  ['Mangel-Minuten je Lebenstag gesamt V/M/L/H/S', r => B.CAUSES.map(c => f(r['def_' + c], 0)).join('/')],
  ['davon starke Zone V/L/S', r => ['Verhungern', 'Langeweile', 'Schmutz'].map(c => f(r['strong_' + c], 0)).join('/')],
  ['Häufchen je Lebenstag erschienen/wartet/verfallen/übersprungen', r => ['appeared', 'waits', 'expired', 'skipped'].map(n => f(r['poop_' + n + '_perDay'], 2)).join('/')],
  ['Morgen (unruhige Nacht): n Nächte; Median HP/Satt/Fit/Spaß/Hyg', r => r.morningNights ? r.morningNights + '; ' + ['hp', 'satt', 'fit', 'spass', 'hyg'].map(n => f(r['morning_' + n + '_med'], 0)).join('/') : '0']
];
const HEAD2 = ['Variante'].concat(COLS.map(([l, p]) => l.slice(0, 1).toUpperCase() + l.slice(1) + ' ' + p));
fs.writeFileSync(path.join(outDir, 'kompakt.md'), '# Kompakt: je Kennzahl alle Varianten\n\nLäufe ' + opt.runs + ', Seed ' + opt.seed + '\n\n' + compact.map(([t, fn]) =>
  '## ' + t + '\n\n' + C.mdTable(HEAD2, variants.map(v => [v.id].concat(COLS.map(([l, p]) => fn(row(v.id, l, p)))))) ).join('\n'));

// lange Tabelle + CSV
const flat = [];
variants.forEach(v => results[v.id].rows.forEach(r => flat.push(Object.assign({ variante: v.id, exp: v.exp, sets: v.sets.join(' ') }, r))));
const keys = Object.keys(flat[0]);
fs.writeFileSync(path.join(outDir, 'metrics.csv'), [C.csvLine(keys)].concat(flat.map(r => C.csvLine(keys.map(k => typeof r[k] === 'number' ? String(r[k]).replace('.', ',') : r[k])))).join('\n') + '\n');
const LONG = ['variante', 'level', 'profile', 'deathRate', 'angels', 'lifeMean', 'lifeMedian', 'minPerDay', 'looksPerDay', 'actionsPerDay', 'illnessPerLife'];
let dl = '# Detail je Variante x Stufe x Profil\n\n';
dl += C.mdTable(LONG.concat(['Todesursachen V/M/L/H/S', 'Mangel min/Tag gesamt V/M/L/H/S', 'davon stark V/L/S', 'Häufchen erschienen/wartet/verfallen/übersprungen je Tag', 'Morgen n', 'Morgen Median HP/Satt/Fit/Spaß/Hyg']),
  flat.map(r => LONG.map(k => typeof r[k] === 'number' ? f(r[k], k === 'angels' ? 0 : k === 'deathRate' || k.endsWith('Day') || k === 'lifeMean' || k === 'lifeMedian' ? 1 : 2) : r[k]).concat([
    B.CAUSES.map(c => r['cause_' + c]).join('/'),
    B.CAUSES.map(c => f(r['def_' + c], 0)).join('/'),
    ['Verhungern', 'Langeweile', 'Schmutz'].map(c => f(r['strong_' + c], 0)).join('/'),
    ['appeared', 'waits', 'expired', 'skipped'].map(n => f(r['poop_' + n + '_perDay'], 2)).join('/'),
    r.morningNights,
    r.morningNights ? ['hp', 'satt', 'fit', 'spass', 'hyg'].map(n => f(r['morning_' + n + '_med'], 0)).join('/') : '-'])));
fs.writeFileSync(path.join(outDir, 'detail.md'), dl);

fs.writeFileSync(path.join(outDir, 'params.json'), JSON.stringify({
  script: 'helper/analysis/balancing_runde.js', date, exe, exeSha256: hash, runs: opt.runs, seed: opt.seed, level: 'alle',
  variants: variants.map(v => ({ id: v.id, exp: v.exp, label: v.label, sets: v.sets, ms: results[v.id].ms, cached: results[v.id].cached, hashes: results[v.id].hashes })),
  totalMs: Date.now() - t0
}, null, 1));
console.log('fertig in ' + (Date.now() - t0) + ' ms -> ' + outDir);
