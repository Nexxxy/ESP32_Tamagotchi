// Nachbearbeitung der Raster-Ordner von raster_ziel.js: Pivot (Zeilen hp_verlust, Spalten abbau, Zelle = Tod % Profil normal) und Treffer-Listen
// je Ziel (5 / 25 / 46 %) mit Tod aktiv/faul und Pflege-min.
//
//   node helper/analysis/raster_pivot.js --dir out/2026-12-12-j-raster-b [--tol 2] [--targets 5,25,46] [--out datei.md]
//   Liest alle raster_*.csv des Ordners (je Zeile level, hp_verlust, abbau; gleiche Zellen mehrerer Dateien werden zusammengefuehrt).
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');

const opt = C.parseArgs(process.argv.slice(2), { dir: { def: '' }, tol: { def: 2, num: true }, targets: { def: '5,25,46' }, out: { def: '' } });
const dir = path.resolve(opt.dir);
const files = fs.readdirSync(dir).filter(n => /^raster_.*\.csv$/.test(n));
const num = s => Number(String(s).replace(',', '.'));
const cells = new Map();
files.forEach(n => C.readCsv(path.join(dir, n)).forEach(r => {
  const key = r.hp_verlust + '/' + r.abbau;
  cells.set(key, { hv: Number(r.hp_verlust), ab: Number(r.abbau), n: Number(r.leben), level: r.level,
    a: num(r.aktiv_tod_pct), p: num(r.normal_tod_pct), pLo: num(r.normal_ci_lo), pHi: num(r.normal_ci_hi), f: num(r.faul_tod_pct), minA: num(r.aktiv_pflege_min), minN: num(r.normal_pflege_min), minF: num(r.faul_pflege_min), life: num(r.normal_leben_mittel_d) });
}));
const all = [...cells.values()];
const hvs = [...new Set(all.map(c => c.hv))].sort((a, b) => a - b);
const abs = [...new Set(all.map(c => c.ab))].sort((a, b) => a - b);
const targets = opt.targets.split(',').map(Number);
const f = C.fmt;
let md = '# Pivot Tod % Profil normal (' + all.length + ' Zellen, je ' + all[0].n + ' Leben; Ordner ' + path.basename(dir) + ')\n\nFett = innerhalb ' + opt.tol + ' Pkt. eines Ziels (' + targets.join('/') + ' %).\n\n';
md += C.mdTable(['hp_verlust \\ abbau'].concat(abs.map(String)), hvs.map(h => [h].concat(abs.map(a => {
  const c = cells.get(h + '/' + a);
  if (!c) return '';
  const hit = targets.some(t => Math.abs(c.p - t) <= opt.tol);
  return hit ? '**' + f(c.p, 1) + '**' : f(c.p, 1);
})))) + '\n';
targets.forEach(t => {
  const hits = all.filter(c => Math.abs(c.p - t) <= opt.tol).sort((x, y) => x.hv - y.hv || x.ab - y.ab);
  md += '## Treffer Ziel ' + t + ' % (+- ' + opt.tol + '): ' + hits.length + ' Zellen\n\n';
  md += C.mdTable(['hp_verlust', 'abbau', 'Leben', 'Tod % normal (95-%-Intervall)', 'Abstand Pkt.', 'Tod % aktiv', 'Tod % faul', 'Pflege-min aktiv/normal/faul', 'Leben Mittel d normal'],
    hits.map(c => [c.hv, c.ab, c.n, f(c.p, 2) + ' (' + f(c.pLo, 1) + '–' + f(c.pHi, 1) + ')', f(c.p - t, 2), f(c.a, 2), f(c.f, 1), [c.minA, c.minN, c.minF].map(v => f(v, 1)).join('/'), f(c.life, 2)])) + '\n';
});
const outFile = opt.out ? path.resolve(opt.out) : path.join(dir, 'pivot.md');
fs.writeFileSync(outFile, md);
console.log(md);
console.log('-> ' + outFile);
