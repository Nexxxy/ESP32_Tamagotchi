// Schultag-Ergebnisse (schultag_<name>.json) je Lebensstufe x Szenario mit Start-Haeufchen, Toten, HP-Minimum, Todesuhrzeit (Median) und Todesursachen.
//
//   node helper/analysis/schultag_ursachen.js --dir helper/analysis/out/2026-12-12-k-schultag --names Standard,K,K_mStandard [--levels normal] [--out datei.md]
// Todesuhrzeit = 7:30 + Todesminute (wie schultag.js). Ursache = Code der exe (st.ursache, 0 Verhungern, 1 Muedigkeit, 2 Langeweile, 3 Haeufchen, 4 Schmutz) je Tod, gezaehlt. Zellen: H = Start-Haeufchen, HP0 = Start-HP, Tote/Laeufe, HP-Minimum (Median), Todesuhrzeit (Median), Ursachen.
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');

const opt = C.parseArgs(process.argv.slice(2), { dir: { def: '' }, names: { def: 'Standard' }, levels: { def: 'normal' }, out: { def: '' } });
const dir = path.resolve(opt.dir);
const names = opt.names.split(',');
const STAGE = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
const f = C.fmt;
const CAUSES = ['Verhungern', 'Müdigkeit', 'Langeweile', 'Häufchen', 'Schmutz'];
const clock = m => { const t = 7.5 + m / 60; const h = Math.floor(t); const mi = Math.round((t - h) * 60); return h + ':' + String(mi).padStart(2, '0'); };
let md = '# Schultag: Start-Haeufchen, Tote, HP-Minimum, Todesuhrzeit, Ursache\n\nOrdner ' + dir + '\n\n';
for (const L of opt.levels.split(',')) {
  md += '## Stufe ' + L + '\n\n';
  const rows = [];
  const data = names.map(n => JSON.parse(fs.readFileSync(path.join(dir, 'schultag_' + n + '.json'), 'utf8')));
  for (let s = 1; s <= 5; s++) {
    const scNames = data[0].levels[L].scen[s].map(c => c.scenario.name);
    scNames.forEach((sn, i) => {
      const row = [STAGE[s], sn];
      data.forEach(d => {
        const c = d.levels[L].scen[s][i];
        const dead = c.deathMin.length;
        const causes = {}; c.causes.forEach(x => { causes[x] = (causes[x] || 0) + 1; });
        row.push('H' + c.scenario.h + ' HP0=' + f(c.scenario.hp, 1) + ' / ' + dead + '/' + c.n + ' tot / HPmin ' + f(c.hpMin.med, 1) + ' / ' +
          (dead ? clock(C.quantile(c.deathMin, 0.5)) + ' Uhr / ' + Object.entries(causes).map(([k, v]) => (CAUSES[k] || ('Code ' + k)) + ' ' + v).join(', ') : '-'));
      });
      rows.push(row);
    });
  }
  md += C.mdTable(['Lebensstufe', 'Szenario'].concat(names), rows) + '\n';
}
if (opt.out) fs.writeFileSync(path.resolve(opt.out), md);
console.log(md);
