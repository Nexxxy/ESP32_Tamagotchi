// Bestaetigungsrechnung mit grosser Stichprobe (Runde 4): eine Variante ueber mehrere Seeds, gepoolt, mit 95-%-Intervall und Seed-Streuung;
// optional Abbau-Nachrechnung je Stufe.
//
//   node helper/analysis/balancing_bestaetigung.js --base A [--seeds 1,2,3,4,5] [--runs 500] [--tag balancing-r4]
//        [--sweep schwer,ultra] [--range 15] [--step 5] [--force] [--exe pfad] [--out ordner]
//
// Ablauf: je Seed ein Aufruf  pflege_sim.exe --runs N --seed S --level alle --agg --no-trace --set <Basis> .
// Pool: Sterberate = Summe Tode / Summe Laeufe (Wilson-95-%-Intervall); Streuung = Min/Max und Standardabweichung (n-1) der Seed-Raten;
//   Lebensdauer Mittel = laufgewichtet, Median aus allen Todeszeiten + Engel mit exaktem Mittel; Pflege-min/Blicke je Tag gewichtet mit
//   aliveDays; Krankheiten je Leben gewichtet mit Laeufen; Todesursachen und Engel Summen.
// --sweep: Stufen (normal,schwer,ultra), fuer die der Abbau (schwierigkeit.<stufe>.abbau) um den Wert der Basis +- --range in --step
//   Schritten nachgerechnet wird (hp_verlust bleibt wie in der Basis); gleiche Seeds/Laeufe, nur diese Stufe (--level <stufe>).
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');

const opt = C.parseArgs(process.argv.slice(2), {
  base: { def: 'A' }, seeds: { def: '1,2,3,4,5' }, runs: { def: 500, num: true }, tag: { def: 'balancing-r4' }, sweep: { def: '' },
  range: { def: 15, num: true }, step: { def: 5, num: true }, force: { flag: true }, exe: { def: '' }, out: { def: '' }
});
const t0 = Date.now();
const exe = C.findExe(opt.exe || undefined);
const hash = B.exeHash(exe);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
const rawDir = path.join(outDir, 'raw');
C.mkdirp(rawDir);
const seeds = opt.seeds.split(',').map(Number);
const v0 = B.VARIANTS[opt.base];
if (!v0) throw new Error('Unbekannte Basis ' + opt.base);
const f = C.fmt;

function wilson(k, n) {
  const z = 1.959964, p = k / n, d = 1 + z * z / n;
  const c = (p + z * z / (2 * n)) / d, h = z * Math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / d;
  return [100 * (c - h), 100 * (c + h)];
}
const sd = a => { const m = C.mean(a); return a.length > 1 ? Math.sqrt(a.reduce((s, x) => s + (x - m) * (x - m), 0) / (a.length - 1)) : 0; };

/** jsons: ein JSON je Seed; lvl = Stufen-Index 0-2. */
function pool(jsons, lvl, prof) {
  const os = jsons.map(j => j.byLevel[String(lvl)][prof]);
  const runs = B.sum(os.map(o => o.summary.runs)), deaths = B.sum(os.map(o => o.summary.deaths)), angels = B.sum(os.map(o => o.summary.angels));
  const w = (fn, wt) => B.sum(os.map(o => fn(o) * wt(o))) / B.sum(os.map(wt));
  const times = [].concat(...os.map(o => o.agg.deathTimes));
  const angLife = [];
  os.forEach(o => {
    const a = o.agg;
    if (a.angels > 0) { const m = (a.lifeMin / 1440 - B.sum(a.deathTimes)) / a.angels; for (let i = 0; i < a.angels; i++) angLife.push(m); }
  });
  const all = times.concat(angLife);
  const causes = B.CAUSES.map((c, k) => B.sum(os.map(o => o.agg.deathCause[k])));
  const rates = os.map(o => 100 * o.summary.deaths / o.summary.runs);
  const ci = wilson(deaths, runs);
  const actsPerDay = B.sum(os.map(o => (B.sum(o.agg.actStage.map(r => B.sum(r))) - o.agg.actStage.reduce((s, r) => s + r[7], 0)))) / B.sum(os.map(o => o.summary.aliveDays));
  return {
    runs, deaths, angels, rate: 100 * deaths / runs, ci, rates, rateSd: sd(rates), rateMin: Math.min(...rates), rateMax: Math.max(...rates),
    lifeMean: w(o => o.summary.lifeDays, o => o.summary.runs), lifeMedian: B.median(all),
    minPerDay: w(o => o.summary.minPerDay, o => o.summary.aliveDays), looksPerDay: w(o => o.summary.looksPerDay, o => o.summary.aliveDays),
    actionsPerDay: actsPerDay, illnessPerLife: w(o => o.summary.illnessPerLife, o => o.summary.runs), causes
  };
}

function runSeeds(id, sets, level) {
  return seeds.map(s => B.runVariant({ exe, id: id + '_s' + s, sets, level, runs: opt.runs, seed: s, rawDir, force: opt.force, hash }));
}

console.log('exe ' + hash + ', Basis ' + opt.base + ', Seeds ' + seeds + ', Läufe je Seed ' + opt.runs);
const base = runSeeds(opt.base, v0.sets, 'alle');
console.log('  Basis: ' + base.map(r => (r.cached ? 'Cache' : r.ms + ' ms')).join(', '));
const jb = base.map(r => r.json);
const warn = jb.map(j => (j.warnings || []).length + (j.errors || []).length).reduce((a, b) => a + b, 0);
const res = { base: opt.base, sets: v0.sets, seeds, runsPerSeed: opt.runs, exe: hash, cells: {}, sweep: {}, hashes: jb.map(j => j.hashes) };
let md = '# Bestätigung ' + opt.base + ': ' + seeds.length + ' Seeds (' + seeds.join(',') + ') x ' + opt.runs + ' Läufe = ' + (seeds.length * opt.runs) + ' Leben je Stufe und Profil\n\nexe sha256 ' + hash +
  '. Warnungen/Fehler der exe: ' + warn + '.\n\n';
md += '`--set`-Liste: ' + v0.sets.join(' ') + '\n\n';
const T = B.TARGET;
B.LEVELS.forEach((L, lvl) => {
  const rows = B.PROFILES.map(p => { const c = pool(jb, lvl, p); res.cells[L + '/' + p] = c; return [p, c]; });
  md += '## ' + L + ' (Ziel Profil normal ' + T[L] + ' %)\n\n';
  md += C.mdTable(['Profil', 'Leben', 'Tode', 'Sterberate %', '95-%-Intervall', 'Seed-Raten % (' + seeds.join('/') + ')', 'Seed-SD Pkt.', 'Min–Max Pkt.', 'Engel', 'Leben Mittel d', 'Leben Median d', 'Pflege-min/Tag', 'Blicke/Tag', 'Aktionen/Tag', 'Krankheiten/Leben', 'Tod V/M/L/H/S'],
    rows.map(([p, c]) => [p, c.runs, c.deaths, f(c.rate, 2), f(c.ci[0], 1) + '–' + f(c.ci[1], 1), c.rates.map(r => f(r, 1)).join('/'), f(c.rateSd, 2), f(c.rateMin, 1) + '–' + f(c.rateMax, 1),
      c.angels, f(c.lifeMean, 2), f(c.lifeMedian, 2), f(c.minPerDay, 1), f(c.looksPerDay, 1), f(c.actionsPerDay, 1), f(c.illnessPerLife, 2), c.causes.join('/')])) + '\n';
  const n = res.cells[L + '/normal'];
  md += 'Abstand Profil normal zum Ziel: ' + f(n.rate - T[L], 2) + ' Pkt. (' + (Math.abs(n.rate - T[L]) > 2 ? 'mehr als 2 Pkt. daneben' : 'innerhalb 2 Pkt.') + '); Ziel im 95-%-Intervall: ' + (T[L] >= n.ci[0] && T[L] <= n.ci[1] ? 'ja' : 'nein') + '.\n\n';
});

if (opt.sweep) {
  md += '# Abbau-Nachrechnung (hp_verlust unverändert, gleiche Seeds/Läufe)\n\n';
  opt.sweep.split(',').forEach(L => {
    const lvl = B.LEVELS.indexOf(L);
    if (lvl < 0) throw new Error('Unbekannte Stufe ' + L);
    const key = 'schwierigkeit.' + L + '.abbau=';
    const cen = Number(v0.sets.filter(s => s.startsWith(key)).pop().split('=')[1]);
    const rowsS = [];
    for (let v = cen - opt.range; v <= cen + opt.range; v += opt.step) {
      const sets = v0.sets.concat([key + v]);
      const r = runSeeds(opt.base + '_' + L + '_abbau' + v, sets, L);
      const jj = r.map(x => x.json);
      const warnS = jj.map(j => (j.warnings || []).length + (j.errors || []).length).reduce((a, b) => a + b, 0);
      if (warnS) throw new Error('Warnungen bei ' + L + ' abbau ' + v);
      const out = {};
      B.PROFILES.forEach(p => { out[p] = pool(jj, lvl, p); });
      (res.sweep[L] = res.sweep[L] || {})[v] = out;
      console.log('  Sweep ' + L + ' abbau ' + v + ' ' + r.map(x => x.ms).join('/') + ' ms');
      rowsS.push([v, out]);
    }
    md += '## ' + L + ' (Ziel ' + T[L] + ' %, Basis-Abbau ' + cen + ')\n\n';
    md += C.mdTable(['abbau', 'Sterberate % a', 'Sterberate % normal (95-%-Intervall)', 'Abstand zum Ziel Pkt.', 'Seed-Raten normal %', 'Seed-SD Pkt.', 'Sterberate % f', 'Engel a/n/f', 'Pflege-min a/n/f', 'Leben Mittel d a/n/f', 'Leben Median d a/n/f', 'Krankheiten/Leben n', 'Tod normal V/M/L/H/S'],
      rowsS.map(([v, o]) => [v, f(o.aktiv.rate, 2), f(o.normal.rate, 2) + ' (' + f(o.normal.ci[0], 1) + '–' + f(o.normal.ci[1], 1) + ')', f(o.normal.rate - T[L], 2), o.normal.rates.map(r => f(r, 1)).join('/'), f(o.normal.rateSd, 2),
        f(o.faul.rate, 2), B.PROFILES.map(p => o[p].angels).join('/'), B.PROFILES.map(p => f(o[p].minPerDay, 1)).join('/'), B.PROFILES.map(p => f(o[p].lifeMean, 2)).join('/'),
        B.PROFILES.map(p => f(o[p].lifeMedian, 2)).join('/'), f(o.normal.illnessPerLife, 2), o.normal.causes.join('/')])) + '\n';
    const best = rowsS.reduce((b, r) => Math.abs(r[1].normal.rate - T[L]) < Math.abs(b[1].normal.rate - T[L]) ? r : b);
    md += 'Abbau mit kleinstem Abstand zum Ziel: ' + best[0] + ' (Sterberate normal ' + f(best[1].normal.rate, 2) + ' %, Abstand ' + f(best[1].normal.rate - T[L], 2) + ' Pkt.)\n\n';
  });
}
fs.writeFileSync(path.join(outDir, 'bestaetigung.md'), md);
fs.writeFileSync(path.join(outDir, 'bestaetigung.json'), JSON.stringify(res, null, 1));
console.log(md);
console.log('fertig in ' + (Date.now() - t0) + ' ms -> ' + outDir);
