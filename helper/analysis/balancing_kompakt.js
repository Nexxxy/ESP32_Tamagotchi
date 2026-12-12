// Kompakt-Uebersicht je Variante (eine Zeile) aus metrics.csv der Balancing-Runde (+ optional trace_<x>.json).
//
//   node helper/analysis/balancing_kompakt.js --dir out/2026-12-11-balancing-r3 [--trace trace_R3.json] [--out datei.md]
//
// Spalten: Sterberate % Profil normal (N/S/U), Engel Profil aktiv (N/S/U, von Laeufen), Engel Profil normal, Sterberate % aktiv,
// Pflege-min/Tag aktiv und normal (je N/S/U), Blicke je Tag aktiv/normal (Stufe Normal), Krankheiten; mit --trace: Anteil HP < Schwelle
// (Profil normal, N/S/U) und Haeufchen beim ersten Blick (Profil normal, N/S/U).
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');

const opt = C.parseArgs(process.argv.slice(2), { dir: { def: '' }, trace: { def: '' }, out: { def: '' } });
if (!opt.dir) { console.error('--dir fehlt'); process.exit(1); }
const dir = path.isAbsolute(opt.dir) ? opt.dir : path.resolve(__dirname, opt.dir);
const f = C.fmt;
const num = s => Number(String(s).replace(',', '.'));
const rows = C.readCsv(path.join(dir, 'metrics.csv'));
const ids = [...new Set(rows.map(r => r.variante))];
const get = (id, l, p) => rows.find(r => r.variante === id && r.level === l && r.profile === p);
const three = (id, p, fn) => B.LEVELS.map(l => fn(get(id, l, p))).join(' / ');
let tr = null;
if (opt.trace) tr = JSON.parse(fs.readFileSync(path.join(dir, opt.trace), 'utf8'));
const trv = id => tr && tr.variants.find(v => v.id === id);

const head = ['Variante', 'Sterberate % normal N/S/U', 'Sterberate % aktiv N/S/U', 'Engel aktiv N/S/U (von ' + (rows[0] ? rows[0].runs : '?') + ')', 'Engel normal N/S/U',
  'Pflege-min/Tag aktiv N/S/U', 'Pflege-min/Tag normal N/S/U', 'Blicke/Tag aktiv / normal (Normal)', 'Krankheiten/Leben normal N/S/U'];
if (tr) head.push('HP<Schwelle % normal N/S/U', 'Häufchen 1. Blick normal N/S/U', 'Kontroll-Blicke/Nacht aktiv (Normal)');
const table = ids.map(id => {
  const r = [id, three(id, 'normal', x => f(num(x.deathRate), 1)), three(id, 'aktiv', x => f(num(x.deathRate), 1)), three(id, 'aktiv', x => x.angels), three(id, 'normal', x => x.angels),
    three(id, 'aktiv', x => f(num(x.minPerDay), 1)), three(id, 'normal', x => f(num(x.minPerDay), 1)),
    f(num(get(id, 'normal', 'aktiv').looksPerDay), 1) + ' / ' + f(num(get(id, 'normal', 'normal').looksPerDay), 1),
    three(id, 'normal', x => f(num(x.illnessPerLife), 2))];
  if (tr) {
    const v = trv(id);
    if (v) {
      const c = l => v.cells[l + '/normal'];
      r.push(B.LEVELS.map(l => f(100 * c(l).below[0] / c(l).minutes, 1)).join(' / ') + ' (<' + v.thr[0] + ')');
      r.push(B.LEVELS.map(l => c(l).days ? f(c(l).poopSum / c(l).days, 2) : '-').join(' / '));
      const n = v.cells['normal/aktiv'].night;
      r.push(n.nights ? f(n.looks / n.nights, 2) : '-');
    } else r.push('', '', '');
  }
  return r;
});
const md = '# Kompakt je Variante\n\n' + C.mdTable(head, table) + '\n';
if (opt.out) fs.writeFileSync(path.resolve(opt.out), md);
console.log(md);
