// Basis-Auswertung einer Konfiguration (Standardwerte oder --set-Liste): je Stufe x Profil Tod %, Pflege-min/Tag, Todesursachen,
// Lebensstufe beim Tod und Tageszeit des Todes (Stundenhistogramm). Mehrere Seeds gepoolt (je Seed ein exe-Aufruf).
//
//   node helper/analysis/basis.js [--seeds 1,2,3,4] [--runs 500] [--set pfad=wert ...] [--label Standard] [--tag j-basis]
//        [--levels normal,schwer,ultra] [--alt] [--force] [--exe pfad] [--out ordner]
//   --alt   Basis = ALT (Werte vor dem Balancing, balancing.js) statt Standardwerte; --set gewinnt immer.
//   --variant <id>   Basis = Variante aus balancing.js (z. B. A = Paket A ohne Fragerunde J).
//
// Ausgabe (helper/analysis/out/<Datum>-<tag>/): basis.md (Tabellen), basis.json (Rohzahlen), raw/ (gzip-Cache der exe-Laeufe).
// Definition Tageszeit des Todes: Stunde = floor(((start_uhrzeit + Todesminute) mod 1440) / 60) (Todesminute = Minuten seit Eistart).
// Lebensstufe beim Tod und Tageszeit sind getrennte Randverteilungen (das Aggregat der exe hat sie nicht gemeinsam).
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');
const P = require('./pool');

const opt = C.parseArgs(process.argv.slice(2), {
  seeds: { def: '1,2,3,4' }, runs: { def: 500, num: true }, set: { multi: true }, label: { def: 'Standard' }, tag: { def: 'j-basis' },
  levels: { def: 'normal,schwer,ultra' }, alt: { flag: true }, variant: { def: '' }, force: { flag: true }, exe: { def: '' }, out: { def: '' }
});
const t0 = Date.now();
const exe = C.findExe(opt.exe || undefined);
const hash = B.exeHash(exe);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
const rawDir = path.join(outDir, 'raw');
C.mkdirp(rawDir);
const seeds = opt.seeds.split(',').map(Number);
const sets = (opt.variant ? B.VARIANTS[opt.variant].sets : opt.alt ? B.ALT : []).concat(opt.set);
const f = C.fmt;
const STAGES = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
const levels = opt.levels.split(',');

const jsons = P.runSeeds({ exe, hash, id: 'basis_' + opt.label.replace(/\W+/g, '_'), sets, level: 'alle', runs: opt.runs, seeds, rawDir, force: opt.force });
const warn = jsons.map(j => (j.warnings || []).length + (j.errors || []).length).reduce((a, b) => a + b, 0);
const res = { label: opt.label, sets, seeds, runsPerSeed: opt.runs, exe: hash, startUhr: jsons[0].config.simulation.start_uhrzeit, cells: {} };
let md = '# Basis ' + opt.label + '\n\nexe sha256 ' + hash + '; Seeds ' + seeds.join(',') + ' x ' + opt.runs + ' Läufe = ' + (seeds.length * opt.runs) + ' Leben je Stufe und Profil; Warnungen/Fehler der exe: ' + warn + '.\n\n`--set`: ' + (sets.length ? sets.join(' ') : '(keine, Standardwerte der exe)') + '\n\n';
B.LEVELS.forEach((L, lvl) => { if (levels.includes(L)) B.PROFILES.forEach(p => { res.cells[L + '/' + p] = P.pool(jsons, lvl, p); }); });

md += '## Tod und Pflegezeit\n\n';
md += C.mdTable(['Stufe', 'Profil', 'Leben', 'Tode', 'Tod %', '95-%-Intervall', 'Seed-Raten % ' + seeds.join('/'), 'Engel', 'Leben Mittel d', 'Pflege-min/Tag', 'Aktionen/Tag', 'Krankheiten/Leben'],
  Object.entries(res.cells).map(([k, c]) => { const [L, p] = k.split('/'); return [L, p, c.runs, c.deaths, f(c.rate, 2), f(c.ci[0], 1) + '–' + f(c.ci[1], 1), c.rates.map(r => f(r, 1)).join('/'), c.angels, f(c.lifeMean, 2), f(c.minPerDay, 1), f(c.actionsPerDay, 1), f(c.illnessPerLife, 2)]; })) + '\n';
md += '## Pflege-min/Tag je Lebensstufe\n\n';
md += C.mdTable(['Stufe', 'Profil'].concat(STAGES), Object.entries(res.cells).map(([k, c]) => k.split('/').concat(c.minPerDayStage.map(v => f(v, 1))))) + '\n';
md += '## Todesursachen (Anzahl Tode)\n\n';
md += C.mdTable(['Stufe', 'Profil', 'Tode'].concat(B.CAUSES), Object.entries(res.cells).map(([k, c]) => k.split('/').concat([c.deaths], c.causes))) + '\n';
md += '## Lebensstufe beim Tod (Anzahl Tode)\n\n';
md += C.mdTable(['Stufe', 'Profil', 'Tode'].concat(STAGES), Object.entries(res.cells).map(([k, c]) => k.split('/').concat([c.deaths], c.deathStage.slice(1)))) + '\n';
md += '## Uhrzeit des Todes (Stundenhistogramm, Anzahl Tode je Stunde 0-23, Startuhrzeit ' + res.startUhr + ' min = ' + Math.floor(res.startUhr / 60) + ':00)\n\n';
const hh = []; for (let h = 0; h < 24; h++) hh.push(String(h));
md += C.mdTable(['Stufe', 'Profil', 'Tode'].concat(hh), Object.entries(res.cells).map(([k, c]) => k.split('/').concat([c.deaths], c.deathHour))) + '\n';
fs.writeFileSync(path.join(outDir, 'basis_' + opt.label.replace(/\W+/g, '_') + '.md'), md);
fs.writeFileSync(path.join(outDir, 'basis_' + opt.label.replace(/\W+/g, '_') + '.json'), JSON.stringify(res, null, 1));
console.log(md);
console.log('fertig in ' + (Date.now() - t0) + ' ms -> ' + outDir);
