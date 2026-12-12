// Vergleichstabelle der Schultag-Laeufe (schultag.js): je Stufe eine Matrix Lebensstufe x Szenario (Zeilen) gegen Konfigurationen (Spalten),
// Zelle = HP-Minimum (Median ueber die Laeufe) und Tote/Laeufe.
//
//   node helper/analysis/schultag_vergleich.js --dir out/2026-12-12-j-schultag --names Standard,K70,K75 [--out datei.md]
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');

const opt = C.parseArgs(process.argv.slice(2), { dir: { def: '' }, names: { def: '' }, out: { def: '' } });
const dir = path.resolve(opt.dir);
const names = opt.names ? opt.names.split(',') : fs.readdirSync(dir).filter(n => /^schultag_.*\.json$/.test(n)).map(n => n.slice(9, -5));
const data = {};
names.forEach(n => { data[n] = JSON.parse(fs.readFileSync(path.join(dir, 'schultag_' + n.replace(/\W+/g, '_') + '.json'), 'utf8')); });
const STAGE = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
const f = C.fmt;
let md = '# Schultag-Vergleich: HP-Minimum (Median über die Läufe) und Tote/Läufe; "tot" = HP erreicht 0 vor 16:00\n\n';
['normal', 'schwer', 'ultra'].forEach(level => {
  md += '## Stufe ' + level + '\n\n';
  const rows = [];
  for (let s = 1; s <= 5; s++) {
    ['typisch', 'schwach', 'krank typisch', 'krank schwach'].forEach(sc => {
      const cells = names.map(n => {
        const l = data[n].levels[level];
        const cell = l && l.scen[s] && l.scen[s].find(c => c.scenario.name === sc);
        if (!cell) return '-';
        return (cell.dead ? 'TOT ' + cell.dead + '/' + cell.n : f(cell.hpMin.med, 1));
      });
      rows.push([STAGE[s], sc].concat(cells));
    });
  }
  md += C.mdTable(['Lebensstufe', 'Szenario'].concat(names), rows) + '\n';
});
const out = opt.out ? path.resolve(opt.out) : path.join(dir, 'schultag_vergleich.md');
fs.writeFileSync(out, md);
console.log(md);
console.log('-> ' + out);
