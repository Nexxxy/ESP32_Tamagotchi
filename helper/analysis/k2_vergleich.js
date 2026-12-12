// Kompakte Vergleichstabellen der Fragerunde K2 aus echt_<name>_summary.json (schultag_echt.js) und basis_<name>.json (basis.js).
//
//   node helper/analysis/k2_vergleich.js --dir helper/analysis/out/2026-12-12-k2-echt --names K,K_H190,K_H180 [--basis-dir <ordner>] [--level normal] [--out datei.md]
// Tabelle 1: Ueberleben % (n) je Lebensstufe, nicht kranke echte Morgen, Ziel >= 75 % / >= 90 %.
// Tabelle 2: HP-Minimum 5/25/50 %-Quantil je Lebensstufe.
// Tabelle 3 (mit --basis-dir): Tod % je Stufe (Profil normal) mit 95-%-Intervall, Pflege-min/Tag Profil normal je Stufe.
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');

const opt = C.parseArgs(process.argv.slice(2), { dir: { def: '' }, names: { def: 'K' }, 'basis-dir': { def: '' }, level: { def: 'normal' }, out: { def: '' } });
const dir = path.resolve(opt.dir);
const bdir = opt['basis-dir'] ? path.resolve(opt['basis-dir']) : '';
const names = opt.names.split(',');
const f = C.fmt;
const STAGE = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
// Name "A=B": Schultag-Ergebnis aus echt_A, Basis aus basis_B (z. B. K_H120=K_H120_N80, wenn nur der Abbau Schwer/Ultra abweicht)
const basisNames = names.map(n => (n.includes('=') ? n.split('=')[1] : n));
const data = names.map(n => ({ n, e: JSON.parse(fs.readFileSync(path.join(dir, 'echt_' + n.split('=')[0].replace(/\W+/g, '_') + '_summary.json'), 'utf8')) }));
let md = '# K2 Vergleich (Stufe ' + opt.level + ')\n\n';
md += '## Überleben % der nicht kranken echten Morgen (n) je Lebensstufe\n\n' + C.mdTable(['Konfiguration'].concat(STAGE, ['Ziel ≥ 75 %', '≥ 90 %']),
  data.map(({ n, e }) => { const L = e.levels[opt.level]; return [n].concat([1, 2, 3, 4, 5].map(s => f(L.goal[s].rate, 1) + ' (' + L.goal[s].n + ')'), [L.goalOk ? 'ja' : 'NEIN', L.goal90 ? 'ja' : 'nein']); })) + '\n';
md += '## HP-Minimum 5 / 25 / 50 %-Quantil\n\n' + C.mdTable(['Konfiguration'].concat(STAGE),
  data.map(({ n, e }) => { const L = e.levels[opt.level]; return [n].concat([1, 2, 3, 4, 5].map(s => f(L.goal[s].hp5, 1) + ' / ' + f(L.goal[s].hp25, 1) + ' / ' + f(L.goal[s].hp50, 1))); })) + '\n';
if (data.some(({ e }) => e.levels[opt.level].alt)) {
  // alte Szenarien: HP-Minimum (Median) und Tote/Laeufe je Lebensstufe x typisch/schwach x Haeufchen
  const cols = [['typisch', 0], ['typisch', 1], ['schwach', 0], ['schwach', 1]];
  for (let s = 1; s <= 5; s++) {
    md += '## Alte Szenarien ' + STAGE[s - 1] + ': HP-Minimum Median (Tote/Läufe)\n\n' + C.mdTable(['Konfiguration'].concat(cols.map(c => c[0] + ' H' + c[1])),
      data.filter(({ e }) => e.levels[opt.level].alt).map(({ n, e }) => [n].concat(cols.map(([nm, h]) => {
        const z = e.levels[opt.level].alt.find(a => a.stage === s && a.sc.name === nm && a.sc.h === h);
        if (!z) return '-';
        const hp = z.runs.map(r => r.hpMin).sort((a, b) => a - b);
        return f(hp[Math.floor((hp.length - 1) / 2)], 1) + ' (' + z.runs.filter(r => r.death !== null).length + '/' + z.runs.length + ')';
      })))) + '\n';
  }
}
if (bdir) {
  const bs = basisNames.map(n => { const p = path.join(bdir, 'basis_' + n.replace(/\W+/g, '_') + '.json'); return fs.existsSync(p) ? JSON.parse(fs.readFileSync(p, 'utf8')) : null; });
  const cell = (b, L, p) => b && b.cells[L + '/' + p];
  md += '## Tod % Profil normal (Normal / Schwer / Ultra) und Pflege-min/Tag Profil normal\n\n' + C.mdTable(['Konfiguration', 'Leben je Stufe', 'Tod % N / S / U', '95-%-Intervall N / S / U', 'Pflege-min/Tag N / S / U'],
    names.map((n, i) => { const b = bs[i]; if (!b) return [n, '-', '-', '-', '-']; const cs = ['normal', 'schwer', 'ultra'].map(L => cell(b, L, 'normal'));
      return [n, cs[0].runs, cs.map(c => f(c.rate, 2)).join(' / '), cs.map(c => f(c.ci[0], 1) + '–' + f(c.ci[1], 1)).join(' / '), cs.map(c => f(c.minPerDay, 1)).join(' / ')]; })) + '\n';
}
if (opt.out) fs.writeFileSync(path.resolve(opt.out), md);
console.log(md);
