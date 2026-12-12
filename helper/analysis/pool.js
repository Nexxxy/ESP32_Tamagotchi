// Mehrere Seeds zusammenfassen (Node, nur Standardbibliothek): Sterberate mit Wilson-Intervall, Pflegezeit, Todesursachen,
// Todesstufe, Tageszeit des Todes. Aufbauend auf balancing.js (runVariant liest/schreibt den Rohdaten-Zwischenspeicher).
//
//   pool(jsons, lvl, prof)     jsons = Liste der exe-JSONs (je Seed ein Aufruf mit --agg), lvl 0-2, prof aktiv|normal|faul
//   runSeeds(opts)             opts = { exe, hash, id, sets, level, runs, seeds, rawDir, force } -> Liste JSONs (Cache gzip)
//   wilson(k, n)               95-%-Intervall in % [lo, hi]
//
// Tageszeit des Todes: Todesminute = deathTimes * 1440 (Minuten seit Start), Uhrzeit = (simulation.start_uhrzeit + Minute) mod 1440.
'use strict';

const B = require('./balancing');

function wilson(k, n) {
  if (!n) return [NaN, NaN];
  const z = 1.959964, p = k / n, d = 1 + z * z / n;
  const c = (p + z * z / (2 * n)) / d, h = z * Math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / d;
  return [100 * (c - h), 100 * (c + h)];
}
const mean = a => a.reduce((s, x) => s + x, 0) / a.length;
const sd = a => { const m = mean(a); return a.length > 1 ? Math.sqrt(a.reduce((s, x) => s + (x - m) * (x - m), 0) / (a.length - 1)) : 0; };

function pool(jsons, lvl, prof) {
  const os = jsons.map(j => j.byLevel[String(lvl)][prof]);
  const startMin = jsons[0].config.simulation.start_uhrzeit;
  const runs = B.sum(os.map(o => o.summary.runs)), deaths = B.sum(os.map(o => o.summary.deaths)), angels = B.sum(os.map(o => o.summary.angels));
  const w = (fn, wt) => B.sum(os.map(o => fn(o) * wt(o))) / B.sum(os.map(wt));
  const times = [].concat(...os.map(o => o.agg.deathTimes));
  const angLife = [];
  os.forEach(o => {
    const a = o.agg;
    if (a.angels > 0) { const m = (a.lifeMin / 1440 - B.sum(a.deathTimes)) / a.angels; for (let i = 0; i < a.angels; i++) angLife.push(m); }
  });
  const hour = new Array(24).fill(0);
  times.forEach(t => { const m = (startMin + Math.round(t * 1440)) % 1440; hour[Math.floor(m / 60)]++; });
  const sum6 = key => [0, 1, 2, 3, 4, 5].map(k => B.sum(os.map(o => o.agg[key][k])));
  const rates = os.map(o => 100 * o.summary.deaths / o.summary.runs);
  const aliveDays = B.sum(os.map(o => o.summary.aliveDays));
  const actsPerDay = B.sum(os.map(o => B.sum(o.agg.actStage.map(r => B.sum(r))) - o.agg.actStage.reduce((s, r) => s + r[7], 0))) / aliveDays;
  return {
    runs, deaths, angels, rate: 100 * deaths / runs, ci: wilson(deaths, runs), rates, rateSd: sd(rates), rateMin: Math.min(...rates), rateMax: Math.max(...rates),
    lifeMean: w(o => o.summary.lifeDays, o => o.summary.runs), lifeMedian: B.median(times.concat(angLife)),
    minPerDay: w(o => o.summary.minPerDay, o => o.summary.aliveDays), looksPerDay: w(o => o.summary.looksPerDay, o => o.summary.aliveDays),
    actionsPerDay: actsPerDay, illnessPerLife: w(o => o.summary.illnessPerLife, o => o.summary.runs),
    causes: [0, 1, 2, 3, 4].map(k => B.sum(os.map(o => o.agg.deathCause[k]))),   // Verhungern, Müdigkeit, Langeweile, Häufchen, Schmutz
    deathStage: sum6('deathStage'),   // Index 1-5 = Baby ... Alt
    deathHour: hour, aliveDays,
    aliveStage: sum6('aliveStage'),
    def: [0, 1, 2, 3, 4].map(c => [0, 1, 2, 3, 4, 5].map(s => B.sum(os.map(o => o.agg.defMinStage[s][c])))),
    defStrong: [0, 1, 2, 3, 4].map(c => [0, 1, 2, 3, 4, 5].map(s => B.sum(os.map(o => o.agg.defStrongMinStage[s][c])))),
    mode: [0, 1, 2, 3, 4].map(m => [0, 1, 2, 3, 4, 5].map(s => B.sum(os.map(o => o.agg.modeStage[s][m])))),   // wach, Nachtschlaf, Nickerchen, Betreuung, Ei
    minPerDayStage: [1, 2, 3, 4, 5].map(s => B.sum(os.map(o => o.summary.stages[s - 1].minPerDay * o.summary.stages[s - 1].days)) / B.sum(os.map(o => o.summary.stages[s - 1].days)))
  };
}

/** Je Seed ein exe-Aufruf (Cache), Ergebnis = Liste der JSONs. */
function runSeeds(o) {
  return o.seeds.map(s => B.runVariant({ exe: o.exe, id: o.id + '_s' + s, sets: o.sets, level: o.level || 'alle', profile: o.profile, runs: o.runs, seed: s, rawDir: o.rawDir, force: o.force, hash: o.hash }).json);
}

module.exports = { wilson, sd, mean, pool, runSeeds };
