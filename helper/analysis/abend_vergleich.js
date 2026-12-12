// Vergleichstabelle der Abend-Luecke-Laeufe (abend.js): je Stufe Zeilen Lebensstufe x Szenario, Spalten Konfigurationen; Zelle =
// "HP 21:00 / HP 23:00" (Median) fuer unruhig_nickerchen 1 bzw. 0, bei Tod "tot hh:mm".
//
//   node helper/analysis/abend_vergleich.js --dir out/2026-12-12-j-abend --names Standard,K80,K85 [--out datei.md]
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');

const opt = C.parseArgs(process.argv.slice(2), { dir: { def: '' }, names: { def: 'Standard' }, out: { def: '' } });
const dir = path.resolve(opt.dir);
const names = opt.names.split(',');
const data = {};
names.forEach(n => { data[n] = JSON.parse(fs.readFileSync(path.join(dir, 'abend_' + n.replace(/\W+/g, '_') + '.json'), 'utf8')); });
const STAGE = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
const f = C.fmt;
const hhmm = min => { const m = Math.round(18 * 60 + min); return Math.floor(m / 60) % 24 + ':' + String(m % 60).padStart(2, '0'); };
function cellText(c) {
  if (!c) return '-';
  const dead = c.runs.filter(r => r.death !== null);
  if (dead.length === c.n) return 'tot ' + hhmm(C.quantile(dead.map(r => r.death), 0.5));
  const q = k => C.quantile(c.runs.map(r => r.check[k] !== undefined ? r.check[k] : 0), 0.5);
  return f(q(21 * 60), 0) + ' / ' + f(q(23 * 60), 0) + (dead.length ? ' (' + dead.length + '/' + c.n + ' tot)' : '');
}
let md = '# Abend-Lücke: HP um 21:00 / 23:00 (Median), "tot hh:mm" = alle Läufe tot (Median-Todeszeit); je Zelle zwei Werte: unruhig_nickerchen 1 ¦ 0\n\n';
['normal', 'schwer', 'ultra'].forEach(level => {
  md += '## Stufe ' + level + '\n\n';
  const rows = [];
  for (let s = 1; s <= 5; s++) {
    const scn = [];
    names.forEach(n => (data[n].levels[level].cells.filter(c => c.stage === s)).forEach(c => { if (!scn.includes(c.scenario.name)) scn.push(c.scenario.name); }));
    scn.forEach(sc => {
      rows.push([STAGE[s], sc].concat(names.map(n => {
        const cell = data[n].levels[level].cells.find(c => c.stage === s && c.scenario.name === sc);
        return cell ? cellText(cell.cellRes[1]) + '  ¦  ' + cellText(cell.cellRes[0]) : '-';
      })));
    });
  }
  md += C.mdTable(['Lebensstufe', 'Szenario'].concat(names), rows) + '\n';
});
const out = opt.out ? path.resolve(opt.out) : path.join(dir, 'abend_vergleich.md');
fs.writeFileSync(out, md);
console.log(md);
console.log('-> ' + out);
