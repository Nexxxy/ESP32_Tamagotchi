// Bestaetigungs-Tabellen der Fragerunde K2 fuer eine Konfiguration aus basis_<name>.json (basis.js) und j3_<name>.json (j3_spass.js).
//
//   node helper/analysis/k2_bestaetigung.js --basis-dir out/2026-12-12-k2-bestaetigung --name K_H140_N85 [--j3-dir out/2026-12-12-k2-j3] [--trieb 150] [--out datei.md]
// Inhalt: Tod % (Wilson-95-%-Intervall) je Stufe x Profil, Pflege-min/Tag gesamt und je Lebensstufe, Todesursachen, Lebensstufe beim Tod, Tode 21-7 Uhr
// (Stunden 21-23 und 0-6 des Stundenhistogramms, Anteil an den Toden), Jugend-Langeweile (Anteil Lebenszeit im Mangel / in der starken Zone) aus j3_spass.js.
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');

const opt = C.parseArgs(process.argv.slice(2), { 'basis-dir': { def: '' }, name: { def: 'K' }, 'j3-dir': { def: '' }, trieb: { def: '150' }, out: { def: '' } });
const f = C.fmt;
const safe = opt.name.replace(/\W+/g, '_');
const b = JSON.parse(fs.readFileSync(path.join(path.resolve(opt['basis-dir']), 'basis_' + safe + '.json'), 'utf8'));
const ST = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
let md = '# Bestätigung ' + opt.name + '\n\nSeeds ' + b.seeds.join(',') + ' x ' + b.runsPerSeed + ' = ' + (b.seeds.length * b.runsPerSeed) + ' Leben je Stufe und Profil; exe ' + b.exe + '\n\n`--set`: ' + b.sets.join(' ') + '\n\n';
const cells = Object.entries(b.cells);
md += '## Tod und Pflege\n\n' + C.mdTable(['Stufe', 'Profil', 'Leben', 'Tode', 'Tod %', '95-%-Intervall', 'Seed-Raten % (Min–Max)', 'Engel', 'Pflege-min/Tag', 'Krankheiten/Leben'],
  cells.map(([k, c]) => { const [L, p] = k.split('/'); return [L, p, c.runs, c.deaths, f(c.rate, 2), f(c.ci[0], 1) + '–' + f(c.ci[1], 1), f(Math.min(...c.rates), 1) + '–' + f(Math.max(...c.rates), 1), c.angels, f(c.minPerDay, 1), f(c.illnessPerLife, 2)]; })) + '\n';
md += '## Pflege-min/Tag je Lebensstufe\n\n' + C.mdTable(['Stufe', 'Profil'].concat(ST), cells.map(([k, c]) => k.split('/').concat(c.minPerDayStage.map(v => f(v, 1))))) + '\n';
md += '## Todesursachen (Anzahl Tode)\n\n' + C.mdTable(['Stufe', 'Profil', 'Tode'].concat(B.CAUSES), cells.map(([k, c]) => k.split('/').concat([c.deaths], c.causes))) + '\n';
md += '## Lebensstufe beim Tod (Anzahl Tode)\n\n' + C.mdTable(['Stufe', 'Profil', 'Tode'].concat(ST), cells.map(([k, c]) => k.split('/').concat([c.deaths], c.deathStage.slice(1)))) + '\n';
const night = c => { let n = 0; for (let h = 0; h < 24; h++) if (h >= 21 || h < 7) n += c.deathHour[h]; return n; };
md += '## Tode zwischen 21 und 7 Uhr (Uhrzeit = Startuhrzeit + Todesminute)\n\n' + C.mdTable(['Stufe', 'Profil', 'Tode', 'davon 21-7 Uhr', 'Anteil %'],
  cells.map(([k, c]) => k.split('/').concat([c.deaths, night(c), c.deaths ? f(100 * night(c) / c.deaths, 1) : '-']))) + '\n';
if (opt['j3-dir']) {
  const j = JSON.parse(fs.readFileSync(path.join(path.resolve(opt['j3-dir']), 'j3_' + safe + '.json'), 'utf8'));
  const rows = [];
  for (const [k, v] of Object.entries(j.res)) {
    const [L, t, p] = k.split('/');
    if (t !== opt.trieb) continue;
    const c = v.pool;
    const pct = (a, d) => d > 0 ? 100 * a / d : NaN;
    rows.push([L, p, 'Jugend', f(pct(c.def[2][3], c.aliveStage[3]), 1), f(pct(c.defStrong[2][3], c.aliveStage[3]), 1), f(pct(c.mode[2][3], c.aliveStage[3]), 1), f(pct(c.mode[1][3], c.aliveStage[3]), 1), v.spass7 && v.spass7[3] ? f(v.spass7[3].med, 1) + ' (' + v.spass7[3].n + ')' : '-']);
  }
  md += '## Jugend-Langeweile (Spieltrieb Jugend ' + opt.trieb + ' %; Anteil der Lebenszeit der Jugend)\n\n' + C.mdTable(['Stufe', 'Profil', 'Lebensstufe', 'Langeweile-Mangel %', 'davon starke Zone %', 'Nickerchen %', 'Nachtschlaf %', 'Spaß 7:00 Median (n)'], rows) + '\n';
}
if (opt.out) fs.writeFileSync(path.resolve(opt.out), md);
console.log(md);
