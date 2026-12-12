// Nachbearbeitung der Raster-Ergebnisse (balancing_raster.js): aus raster_<stufe>.csv je Basis
//   (a) Treffer mit Abbau moeglichst nahe 100 % je Stufe (Treffer = Sterberate Profil "normal" im Ziel +- tol),
//       zusaetzlich naechster Abbau zum Standard-Abbau der Stufe (aus raster_params.json des Raster-Ordners gelesen),
//   (b) Treffer-Kombination mit gleichem hp_verlust auf allen drei Stufen (Schnittmenge der hp_verlust-Werte der Treffer).
//
//   node helper/analysis/balancing_raster_extra.js --dirs out/2026-12-11-raster-r3-U_K0,out/...  [--tol 2] [--out datei.md]
// --dirs: Raster-Ordner (relativ zu helper/analysis oder absolut); je Ordner wird <ordner>/treffer_extra.md geschrieben,
// --out zusaetzlich eine gemeinsame Datei. Kennzahlen je Treffer: Sterberate a/n/f, Pflege-min a/n/f, Lebensdauer Mittel/Median a/n/f.
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');

const opt = C.parseArgs(process.argv.slice(2), { dirs: { def: '' }, tol: { def: 2, num: true }, out: { def: '' } });
if (!opt.dirs) { console.error('--dirs fehlt'); process.exit(1); }
const f = C.fmt;
const num = s => Number(String(s).replace(',', '.'));
const P3 = ['aktiv', 'normal', 'faul'];
// Standard-Abbau der Stufe: aus raster_params.json des Raster-Ordners (defAbbau bzw. bei aelteren Raster-Ordnern der mit "fine"
// markierte Abbau-Wert in spec); nichts hart verdrahtet.
function defAbbau(dir) {
  const file = path.join(dir, 'raster_params.json');
  if (!fs.existsSync(file)) throw new Error('raster_params.json fehlt in ' + dir + ' (Standard-Abbau nicht ermittelbar)');
  const p = JSON.parse(fs.readFileSync(file, 'utf8'));
  const o = {};
  B.LEVELS.forEach(L => {
    o[L] = p.defAbbau ? p.defAbbau[L] : (p.spec[L].abbau.find(a => a[1] === 'fine') || [])[0];
    if (o[L] === undefined) throw new Error('Standard-Abbau fuer ' + L + ' nicht ermittelbar in ' + dir);
  });
  return o;
}

function loadLevel(dir, L) {
  const file = path.join(dir, 'raster_' + L + '.csv');
  if (!fs.existsSync(file)) return null;
  return C.readCsv(file).map(r => {
    const o = { abbau: num(r.abbau), hp: num(r.hp_verlust), mf: num(r.mittel_faktor) };
    P3.forEach(p => {
      o['dr_' + p] = num(r[p + '_deathRate']); o['min_' + p] = num(r[p + '_minPerDay']); o['lm_' + p] = num(r[p + '_lifeMean']);
      o['lmed_' + p] = num(r[p + '_lifeMedian']); o['ang_' + p] = num(r[p + '_angels']);
    });
    return o;
  });
}
const cell = (h, k, d) => P3.map(p => f(h[k + '_' + p], d)).join(' / ');
function row(L, h) {
  return [L, h.abbau, h.hp, cell(h, 'dr', 1), cell(h, 'min', 1), cell(h, 'lm', 1) + ' | ' + cell(h, 'lmed', 1)];
}
const HEAD = ['Stufe', 'abbau', 'hp_verlust', 'Sterberate % a/n/f', 'Pflege-min/Tag a/n/f', 'Leben Mittel d a/n/f | Median d a/n/f'];

let all = '';
opt.dirs.split(',').forEach(d0 => {
  const dir = path.isAbsolute(d0) ? d0 : path.resolve(__dirname, d0);
  const name = path.basename(dir);
  let md = '## ' + name + '\n\n';
  const hits = {};
  B.LEVELS.forEach(L => {
    const rows = loadLevel(dir, L);
    if (!rows) return;
    hits[L] = rows.filter(r => Math.abs(r.dr_normal - B.TARGET[L]) <= opt.tol);
    md += '- ' + L + ': ' + hits[L].length + ' Treffer von ' + rows.length + ' Kombinationen (Ziel ' + B.TARGET[L] + ' % +- ' + opt.tol + ' Pkt. auf Profil normal)\n';
  });
  md += '\n### (a) Treffer mit Abbau am nächsten bei 100 % (alle Treffer mit minimalem Abstand; bei Gleichstand beide Seiten)\n\n';
  let rowsA = [];
  B.LEVELS.forEach(L => {
    const h = hits[L] || [];
    if (!h.length) { rowsA.push([L, '-', '-', 'kein Treffer', '', '']); return; }
    const dmin = Math.min(...h.map(x => Math.abs(x.abbau - 100)));
    h.filter(x => Math.abs(x.abbau - 100) === dmin).sort((a, b) => a.abbau - b.abbau || a.hp - b.hp).forEach(x => rowsA.push(row(L, x)));
  });
  md += C.mdTable(HEAD, rowsA) + '\n';
  const DEFAB = defAbbau(dir);
  md += '### (a2) Zusatz: Treffer mit Abbau am nächsten beim Standard-Abbau der Stufe (Normal ' + DEFAB.normal + ', Schwer ' + DEFAB.schwer + ', Ultra ' + DEFAB.ultra + '; aus raster_params.json)\n\n';
  rowsA = [];
  B.LEVELS.forEach(L => {
    const h = hits[L] || [];
    if (!h.length) { rowsA.push([L, '-', '-', 'kein Treffer', '', '']); return; }
    const dmin = Math.min(...h.map(x => Math.abs(x.abbau - DEFAB[L])));
    h.filter(x => Math.abs(x.abbau - DEFAB[L]) === dmin).sort((a, b) => a.abbau - b.abbau || a.hp - b.hp).forEach(x => rowsA.push(row(L, x)));
  });
  md += C.mdTable(HEAD, rowsA) + '\n';
  md += '### (b) Gleicher hp_verlust auf allen drei Stufen (alle Treffer-Kombinationen je gemeinsamem hp_verlust)\n\n';
  const sets = B.LEVELS.map(L => new Set((hits[L] || []).map(x => x.hp)));
  const common = [...sets[0]].filter(v => sets.every(s => s.has(v))).sort((a, b) => a - b);
  if (!common.length) md += 'Kein hp_verlust-Wert, der auf allen drei Stufen ein Treffer ist (Treffer-hp_verlust Normal: ' + [...sets[0]].sort((a, b) => a - b).join(',') +
    '; Schwer: ' + [...sets[1]].sort((a, b) => a - b).join(',') + '; Ultra: ' + [...sets[2]].sort((a, b) => a - b).join(',') + ').\n\n';
  else {
    const rowsB = [];
    common.forEach(v => B.LEVELS.forEach(L => hits[L].filter(x => x.hp === v).sort((a, b) => a.abbau - b.abbau).forEach(x => rowsB.push(row(L, x)))));
    md += 'Gemeinsame hp_verlust-Werte: ' + common.join(', ') + '\n\n' + C.mdTable(HEAD, rowsB) + '\n';
  }
  fs.writeFileSync(path.join(dir, 'treffer_extra.md'), md);
  all += md;
});
if (opt.out) fs.writeFileSync(path.resolve(opt.out), '# Raster-Nachbearbeitung\n\n' + all);
console.log(all);
