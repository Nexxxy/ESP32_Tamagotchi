// J3 "Spaß in der Jugend": je Konfiguration und Spieltrieb-Wert der Jugend (alter.jugend.spieltrieb) und Profil (aktiv, normal, faul):
// Tod %, Pflege-min/Tag (gesamt und je Lebensstufe), je Lebensstufe der Anteil der Lebenszeit mit Langeweile-Mangel (davon starke Zone), der Anteil
// im Nickerchen (und im Nachtschlaf) und der Median von Spaß um 7:00 (aus den Beispiel-Laeufen, alle Tage).
//
//   node helper/analysis/j3_spass.js --name Standard [--set pfad=wert ...] [--trieb 200,180,150] [--profile aktiv,normal] [--seeds 1,2,3,4] [--runs 500]
//        [--probe 200] [--tag j3] [--force] [--exe pfad]
//   --trieb  Spieltrieb Jugend in % (Schema-Schritt 10: 175 wird von der exe auf 180 gerundet und bricht hier ab; Werte auf 10er-Raster angeben).
// Definitionen (aus dem exakten Aggregat --agg, alle Laeufe): Mangel-Anteil = defMinStage[Langeweile] / aliveStage (Zone stark + mittel; zaehlt auch in
// Betreuung und Schonzeit-Schlaf), starke Zone = defStrongMinStage[Langeweile] / aliveStage, Nickerchen = modeStage[2] / aliveStage.
// Spass um 7:00: Median ueber alle Tage der Beispiel-Leben (Seeds 1..--probe, Lauf 0, Profil, Stufe), Zustand nach der Minute 7:00.
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');
const P = require('./pool');
const S = require('./szenario');

const opt = C.parseArgs(process.argv.slice(2), {
  name: { def: 'Standard' }, set: { multi: true }, trieb: { def: '200,180,150' }, profile: { def: 'aktiv,normal' }, seeds: { def: '1,2,3,4' }, runs: { def: 500, num: true },
  probe: { def: 200, num: true }, tag: { def: 'j3' }, force: { flag: true }, exe: { def: '' }, out: { def: '' }, levels: { def: 'normal,schwer,ultra' }
});
const t0 = Date.now();
const exe = C.findExe(opt.exe || undefined);
const hash = B.exeHash(exe);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
const rawDir = path.join(outDir, 'raw');
C.mkdirp(rawDir);
const seeds = opt.seeds.split(',').map(Number);
const tr = opt.trieb.split(',').map(Number);
const profs = opt.profile.split(',');
const levels = opt.levels.split(',');
const f = C.fmt;
const STAGES = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
const pct = (a, b) => b > 0 ? 100 * a / b : NaN;
const safe = opt.name.replace(/\W+/g, '_');

let md = '# J3 Spaß in der Jugend: ' + opt.name + '\n\nexe ' + hash + '; Seeds ' + seeds.join(',') + ' x ' + opt.runs + ' Läufe; Spaß um 7:00 aus ' + opt.probe + ' Beispiel-Leben je Zelle (alle Tage). `--set`: ' + (opt.set.length ? opt.set.join(' ') : '(Standardwerte der exe)') + '\n\n';
const res = {};
for (const L of levels) {
  const lvl = B.LEVELS.indexOf(L);
  for (const t of tr) {
    const sets = opt.set.concat(['alter.jugend.spieltrieb=' + t]);
    const jsons = P.runSeeds({ exe, hash, id: 'j3_' + safe + '_' + L + '_t' + t, sets, level: L, runs: opt.runs, seeds, rawDir, force: opt.force });
    const warn = jsons.map(j => (j.warnings || []).length + (j.errors || []).length).reduce((a, b) => a + b, 0);
    if (warn) throw new Error('Warnungen/Fehler der exe: ' + L + ' trieb ' + t);
    for (const p of profs) {
      const c = P.pool(jsons, lvl, p);
      const sp = S.sampleStates(exe, sets, L, p, opt.probe, 420, {});
      const sum = S.summarize(sp);
      res[L + '/' + t + '/' + p] = { pool: c, spass7: Object.fromEntries(Object.keys(sum).map(k => [k, { n: sum[k].n, med: sum[k].med.spass, q25: sum[k].q25.spass }])) };
      console.log('  ' + opt.name + ' ' + L + ' trieb ' + t + ' ' + p + ' (' + (Date.now() - t0) + ' ms)');
      md += '## ' + L + ', Spieltrieb Jugend ' + t + ' %, Profil ' + p + '\n\n';
      md += 'Leben ' + c.runs + ', Tode ' + c.deaths + ' (**' + f(c.rate, 2) + ' %**, 95-%-Intervall ' + f(c.ci[0], 1) + '–' + f(c.ci[1], 1) + '), Pflege **' + f(c.minPerDay, 1) + ' min/Tag**, Ursachen V/M/L/H/S ' + c.causes.join('/') + ', Tod je Stufe ' + c.deathStage.slice(1).join('/') + '\n\n';
      md += C.mdTable(['Lebensstufe', 'Lebenszeit min', 'Langeweile-Mangel % Lebenszeit', 'davon starke Zone % Lebenszeit', 'Nickerchen % Lebenszeit', 'Nachtschlaf % Lebenszeit', 'Pflege-min/Tag', 'Spaß 7:00 Median (25 %)', 'n Spaß 7:00'],
        [1, 2, 3, 4, 5].map(s => [STAGES[s - 1], f(c.aliveStage[s], 0), f(pct(c.def[2][s], c.aliveStage[s]), 1), f(pct(c.defStrong[2][s], c.aliveStage[s]), 1), f(pct(c.mode[2][s], c.aliveStage[s]), 1), f(pct(c.mode[1][s], c.aliveStage[s]), 1),
          f(c.minPerDayStage[s - 1], 1), sum[s] ? f(sum[s].med.spass, 1) + ' (' + f(sum[s].q25.spass, 1) + ')' : '-', sum[s] ? sum[s].n : 0])) + '\n';
    }
  }
}
fs.writeFileSync(path.join(outDir, 'j3_' + safe + '.md'), md);
fs.writeFileSync(path.join(outDir, 'j3_' + safe + '.json'), JSON.stringify({ name: opt.name, sets: opt.set, seeds, runs: opt.runs, probe: opt.probe, exe: hash, res }, null, 1));
console.log('fertig in ' + (Date.now() - t0) + ' ms -> ' + outDir);
