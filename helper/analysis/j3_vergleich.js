// Kompakte Tabellen aus den j3_<name>.json (j3_spass.js): (1) je Konfiguration/Stufe/Profil/Spieltrieb Tod %, Pflege-min und die Jugend-Kennzahlen,
// (2) je Lebensstufe Langeweile-Mangel/starke Zone/Nickerchen/Spaß 7:00 bei Spieltrieb 200 (Standard).
//
//   node helper/analysis/j3_vergleich.js --dir out/2026-12-12-j3 --names Standard,K80,K85 [--out datei.md]
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');

const opt = C.parseArgs(process.argv.slice(2), { dir: { def: '' }, names: { def: 'Standard' }, out: { def: '' } });
const dir = path.resolve(opt.dir);
const names = opt.names.split(',');
const data = {};
names.forEach(n => { data[n] = JSON.parse(fs.readFileSync(path.join(dir, 'j3_' + n.replace(/\W+/g, '_') + '.json'), 'utf8')); });
const f = C.fmt;
const pct = (a, b) => b > 0 ? 100 * a / b : NaN;
const ST = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
let md = '# J3 Vergleich\n\n';
md += '## 1. Tod und Pflegezeit je Spieltrieb Jugend (Jugend = Stufe 3: Anteil Lebenszeit)\n\n';
const rows = [];
names.forEach(n => Object.keys(data[n].res).forEach(k => {
  const [L, t, p] = k.split('/');
  const c = data[n].res[k].pool, sp = data[n].res[k].spass7['3'];
  rows.push([n, L, p, t, c.runs, f(c.rate, 2), f(c.ci[0], 1) + '–' + f(c.ci[1], 1), f(c.minPerDay, 1), f(c.minPerDayStage[2], 1), c.deathStage[3] + '/' + c.deaths,
    f(pct(c.def[2][3], c.aliveStage[3]), 1), f(pct(c.defStrong[2][3], c.aliveStage[3]), 1), f(pct(c.mode[2][3], c.aliveStage[3]), 1), sp ? f(sp.med, 1) + ' (' + f(sp.q25, 1) + ')' : '-']);
}));
md += C.mdTable(['Konfig', 'Stufe', 'Profil', 'Spieltrieb Jugend %', 'Leben', 'Tod %', '95-%-Intervall', 'Pflege-min/Tag gesamt', 'Pflege-min/Tag in Jugend', 'Tode in Jugend / alle Tode', 'Jugend: Langeweile-Mangel %', 'davon stark %', 'Nickerchen %', 'Spaß 7:00 Median (25 %)'], rows) + '\n';
md += '## 2. Alle Lebensstufen (Spieltrieb Jugend 200 %): Anteil Lebenszeit\n\n';
const rows2 = [];
names.forEach(n => Object.keys(data[n].res).filter(k => k.split('/')[1] === '200').forEach(k => {
  const [L, t, p] = k.split('/');
  const c = data[n].res[k].pool;
  [1, 2, 3, 4, 5].forEach(s => { const sp = data[n].res[k].spass7[String(s)]; rows2.push([n, L, p, ST[s - 1], f(c.aliveStage[s], 0), f(pct(c.def[2][s], c.aliveStage[s]), 1), f(pct(c.defStrong[2][s], c.aliveStage[s]), 1), f(pct(c.mode[2][s], c.aliveStage[s]), 1), f(pct(c.mode[1][s], c.aliveStage[s]), 1), sp ? f(sp.med, 1) + ' (' + f(sp.q25, 1) + ') n=' + sp.n : '-']); });
}));
md += C.mdTable(['Konfig', 'Stufe', 'Profil', 'Lebensstufe', 'Lebenszeit min', 'Langeweile-Mangel %', 'davon stark %', 'Nickerchen %', 'Nachtschlaf %', 'Spaß 7:00 Median (25 %)'], rows2) + '\n';
const out = opt.out ? path.resolve(opt.out) : path.join(dir, 'j3_vergleich.md');
fs.writeFileSync(out, md);
console.log(md);
console.log('-> ' + out);
