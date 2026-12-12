// Raster ueber schwierigkeit.<stufe>.abbau (und optional hp_verlust) auf die Ziel-Sterberaten 5/25/46 % (Profil normal), je Zelle mehrere Seeds
// gepoolt. Basis = Standardwerte der exe (oder --variant / --alt / --set).
//
//   node helper/analysis/raster_ziel.js --levels normal --abbau 60-100 [--hp 70] [--seeds 1,2,3,4] [--runs 500] [--tol 2] [--tag j-raster]
//        [--variant A] [--alt] [--set pfad=wert ...] [--force] [--exe pfad] [--out ordner]
//   --abbau  Bereich "von-bis" (Schritt 5, Schema-Schritt) oder Komma-Liste; --hp ebenso ("70" oder "70-100" oder "70,80"); Schritt 5.
//   Ausgabe: raster_<stufe>_<hp-Text>.csv (alle Profile), raster_<stufe>_<hp-Text>.md (Tabelle + Treffer); je Zelle Leben = Seeds x Laeufe.
//   Treffer = Sterberate Profil normal innerhalb Ziel +- tol Prozentpunkte (Normal 5, Schwer 25, Ultra 46).
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');
const P = require('./pool');

const opt = C.parseArgs(process.argv.slice(2), {
  levels: { def: 'normal,schwer,ultra' }, abbau: { def: '' }, hp: { def: '70' }, seeds: { def: '1,2,3,4' }, runs: { def: 500, num: true }, tol: { def: 2, num: true },
  tag: { def: 'j-raster' }, variant: { def: '' }, alt: { flag: true }, set: { multi: true }, force: { flag: true }, exe: { def: '' }, out: { def: '' }
});
const t0 = Date.now();
const exe = C.findExe(opt.exe || undefined);
const hash = B.exeHash(exe);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
const rawDir = path.join(outDir, 'raw');
C.mkdirp(rawDir);
const seeds = opt.seeds.split(',').map(Number);
const base = (opt.variant ? B.VARIANTS[opt.variant].sets : opt.alt ? B.ALT : []).concat(opt.set);
const f = C.fmt;
const DEF_RANGE = { normal: '60-100', schwer: '90-160', ultra: '115-200' };

function list(txt) {
  if (txt.includes(',')) return txt.split(',').map(Number);
  const m = /^(\d+)-(\d+)$/.exec(txt);
  if (!m) return [Number(txt)];
  const out = [];
  for (let v = Number(m[1]); v <= Number(m[2]); v += 5) out.push(v);
  return out;
}
const hps = list(opt.hp);
const hpTxt = hps.length === 1 ? 'h' + hps[0] : 'h' + hps[0] + '-' + hps[hps.length - 1];
const levels = opt.levels.split(',');
console.log('exe ' + hash + ', Basis ' + (opt.variant || (opt.alt ? 'ALT' : 'Standard')) + ', Stufen ' + levels + ', hp_verlust ' + hps + ', Seeds ' + seeds + ' x ' + opt.runs);

levels.forEach(L => {
  const lvl = B.LEVELS.indexOf(L);
  const abs = list(opt.abbau || DEF_RANGE[L]);
  const rows = [];
  hps.forEach(hv => abs.forEach(ab => {
    const sets = base.concat(['schwierigkeit.' + L + '.hp_verlust=' + hv, 'schwierigkeit.' + L + '.abbau=' + ab]);
    const jsons = P.runSeeds({ exe, hash, id: 'r_' + L + '_h' + hv + '_a' + ab, sets, level: L, runs: opt.runs, seeds, rawDir, force: opt.force });
    const warn = jsons.map(j => (j.warnings || []).length + (j.errors || []).length).reduce((a, b) => a + b, 0);
    if (warn) throw new Error('Warnungen/Fehler der exe bei ' + L + ' h' + hv + ' a' + ab);
    const cell = { hv, ab };
    B.PROFILES.forEach(p => { cell[p] = P.pool(jsons, lvl, p); });
    rows.push(cell);
  }));
  const target = B.TARGET[L];
  // CSV
  const head = ['level', 'hp_verlust', 'abbau', 'leben'];
  B.PROFILES.forEach(p => ['tod_pct', 'ci_lo', 'ci_hi', 'engel', 'pflege_min', 'leben_mittel_d', 'krankheiten'].forEach(c => head.push(p + '_' + c)));
  B.PROFILES.forEach(p => B.CAUSES.forEach(c => head.push(p + '_ursache_' + c)));
  const csv = [C.csvLine(head)].concat(rows.map(r => C.csvLine([L, r.hv, r.ab, r.normal.runs].concat(
    B.PROFILES.reduce((a, p) => a.concat([r[p].rate, r[p].ci[0], r[p].ci[1], r[p].angels, r[p].minPerDay, r[p].lifeMean, r[p].illnessPerLife].map(x => typeof x === 'number' ? String(x).replace('.', ',') : x)), []),
    B.PROFILES.reduce((a, p) => a.concat(r[p].causes), []))))).join('\n') + '\n';
  fs.writeFileSync(path.join(outDir, 'raster_' + L + '_' + hpTxt + '.csv'), csv);
  // Markdown
  let md = '# Raster ' + L + ', hp_verlust ' + hps.join('/') + ', Basis ' + (opt.variant || (opt.alt ? 'ALT' : 'Standard')) + '\n\nexe ' + hash + '; Seeds ' + seeds.join(',') + ' x ' + opt.runs + ' = ' + (seeds.length * opt.runs) +
    ' Leben je Zelle und Profil; Ziel Profil normal ' + target + ' % +- ' + opt.tol + ' Pkt. (fett = Treffer).\n\n`--set` Basis: ' + (base.length ? base.join(' ') : '(keine)') + '\n\n';
  md += C.mdTable(['hp_verlust', 'abbau', 'Leben', 'Tod % aktiv', 'Tod % normal (95-%-Intervall)', 'Tod % faul', 'Pflege-min aktiv/normal/faul', 'Engel normal', 'Ursachen normal V/M/L/H/S', 'Leben Mittel d normal', 'Treffer'],
    rows.map(r => {
      const hit = Math.abs(r.normal.rate - target) <= opt.tol;
      const b = s => hit ? '**' + s + '**' : s;
      return [r.hv, r.ab, r.normal.runs, f(r.aktiv.rate, 2), b(f(r.normal.rate, 2)) + ' (' + f(r.normal.ci[0], 1) + '–' + f(r.normal.ci[1], 1) + ')', f(r.faul.rate, 1),
        B.PROFILES.map(p => f(r[p].minPerDay, 1)).join('/'), r.normal.angels, r.normal.causes.join('/'), f(r.normal.lifeMean, 2), hit ? 'ja' : ''];
    })) + '\n';
  fs.writeFileSync(path.join(outDir, 'raster_' + L + '_' + hpTxt + '.md'), md);
  console.log(md);
});
console.log('fertig in ' + (Date.now() - t0) + ' ms -> ' + outDir);
