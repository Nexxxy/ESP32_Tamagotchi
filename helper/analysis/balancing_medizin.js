// E6 Nur-Medizin-Szenario ueber die Konsole von pflege_sim.exe (--console): ein Tier, um das sich niemand kuemmert ausser
// "alle 30 min Medizin, wenn moeglich".
//
//   node helper/analysis/balancing_medizin.js [--seeds 20] [--stufe normal] [--interval 30] [--sample 360] [--exe pfad]
//        [--tag balancing] [--out ordner] [--show 1]
//
// Szenarien (Spalten der Ausgabe):
//   Variante   Standard = Standardwerte der exe (= Paket A) | ALT = Werte vor dem Balancing | Paket G = ALT + Paket G | oder per
//              --bases Varianten-Ids (nur der Balance-Anteil; die profile.*-Regler (licht_morgen, nacht_licht) sind Kind-Profile und
//              wirken ohne Kind nicht und werden nicht gesetzt)
//   Pflege     "nur Medizin": nach jedem Schritt von `interval` Minuten `act medizin` (Fehler "nicht moeglich" wird mitgezaehlt),
//              sonst NICHTS (kein Fuettern, Spielen, Baden, Sauber machen, Licht, Betreuung, Blick).
//              "Medizin + Licht aus 18:00": zusaetzlich `act licht` je Tag im ersten Schritt, dessen letzte gerechnete Minute
//              ab schlaf.licht_aus_ab (18:00) liegt (bei Schritt 30 min und Start 15:00: Zustand 18:29). `act` wirkt in der
//              zuletzt gerechneten Minute der Konsole.
// Ablauf: start seed=<s> stufe=<stufe> (Startuhr 15:00), dann je Schritt `time run <interval>` und `act medizin`; Befehle als
// Skript auf stdin der exe, Antworten werden geparst. Mehrere Seeds (s = 1..N, direkter Startwert, nicht seedFor).
'use strict';

const fs = require('fs');
const path = require('path');
const cp = require('child_process');
const C = require('./common');
const B = require('./balancing');

const opt = C.parseArgs(process.argv.slice(2), {
  bases: { def: '' }, seeds: { def: 20, num: true }, stufe: { def: 'normal' }, interval: { def: 30, num: true }, sample: { def: 360, num: true },
  exe: { def: '' }, tag: { def: 'balancing' }, out: { def: '' }, show: { def: 1, num: true }
});
const t0 = Date.now();
const exe = C.findExe(opt.exe || undefined);
const hash = B.exeHash(exe);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
C.mkdirp(outDir);
const f = C.fmt;

// Seit Paket A sind die Standardwerte der exe = Paket A; die frueheren Standardwerte heissen ALT (balancing.js), Paket G ist ein Delta auf ALT.
const noProfile = sets => sets.filter(s => !s.startsWith('profile.'));   // profile.* wirken ueber die Konsole nicht (kein Kind)
const G_BAL = noProfile(B.ALT.concat(B.PAKET_G));
// Standard ohne --bases: Standard (Paket A), ALT, Paket G (auf ALT), Zusatz: Paket G mit medizin_modus=0, Zusatz: ALT mit medizin_modus=1
let VARS = [['Standard (Paket A)', []], ['ALT (vor dem Balancing)', noProfile(B.ALT)], ['Paket G (auf ALT)', G_BAL], ['Zusatz: Paket G mit medizin_modus=0', G_BAL.concat(['hp.medizin_modus=0'])],
  ['Zusatz: ALT mit medizin_modus=1', noProfile(B.ALT).concat(['hp.medizin_modus=1'])]];
// --bases Standard,ALT,A,R1,U_K0: stattdessen diese Basen (Varianten-Ids aus balancing.js, "Standard" = Standardwerte der exe = E0; profile.*-Sets entfallen)
if (opt.bases) VARS = opt.bases.split(',').map(b => [b, b === 'Standard' ? [] : noProfile(B.VARIANTS[b].sets)]);
const CARE = [['nur Medizin', false], ['Medizin + Licht aus 18:00', true]];
const START_MIN = 900;               // Startuhr 15:00 (PC-Vorgabe simulation.start_uhrzeit)
// schlaf.licht_aus_ab aus der Konfiguration der exe lesen (Standard 18:00)
const LICHT_AUS = C.runSim(exe, C.simArgs({ runs: 1, seed: 1, level: 'normal', profile: 'normal', noTrace: true })).json.config.schlaf.licht_aus_ab;
const maxSteps = Math.ceil(24600 / opt.interval) + 2;

function parseKv(line) {
  const o = {};
  line.replace(/^> ok\s*/, '').split(/\s+/).forEach(w => { const i = w.indexOf('='); if (i > 0) o[w.slice(0, i)] = w.slice(i + 1); });
  return o;
}

function life(sets, licht, seed) {
  const cmds = [];
  sets.forEach(s => { const i = s.indexOf('='); cmds.push('set ' + s.slice(0, i) + ' ' + s.slice(i + 1)); });
  cmds.push('start seed=' + seed + ' stufe=' + opt.stufe);
  const plan = [];   // je Schritt: { licht: bool }
  for (let k = 1; k <= maxSteps; k++) {
    cmds.push('time run ' + opt.interval);
    // Uhr der zuletzt gerechneten Minute (min = k*interval - 1): Licht aus beim ersten Schritt, dessen Zustand ab licht_aus_ab liegt
    const clock = (START_MIN + k * opt.interval - 1) % 1440;
    const doLicht = licht && clock >= LICHT_AUS && clock < LICHT_AUS + opt.interval;
    cmds.push('act medizin');
    if (doLicht) cmds.push('act licht');
    plan.push(doLicht);
  }
  const r = cp.spawnSync(exe, ['--console'], { input: cmds.join('\n') + '\n', encoding: 'utf8', maxBuffer: 256 * 1024 * 1024 });
  if (r.status !== 0) throw new Error('exe Exit ' + r.status + ' ' + r.stderr);
  const lines = r.stdout.split(/\r?\n/).filter(l => l.startsWith('> '));
  let p = 0;
  // Antworten: je set eine, dann start, dann je Schritt time run, act medizin, [act licht]
  for (let i = 0; i < sets.length; i++) { if (!lines[p].startsWith('> ok')) throw new Error('set fehlgeschlagen: ' + lines[p]); p++; }
  if (!lines[p].startsWith('> ok')) throw new Error('start fehlgeschlagen: ' + lines[p]);
  const steps = [];
  let medOk = 0, medErr = 0, lichtOk = 0, lichtErr = 0, last = parseKv(lines[p]);
  p++;
  const errs = {};
  for (let k = 0; k < maxSteps; k++) {
    const tr = lines[p++];
    if (!tr.startsWith('> ok')) throw new Error('time run: ' + tr);
    let st = parseKv(tr);
    if (st.tot === '1' || st.stop === 'ende') { steps.push(st); last = st; break; }   // Tod bzw. Lebensende: kein Medizin-Versuch mehr
    const am = lines[p++];
    if (am.startsWith('> ok')) { medOk++; st = Object.assign({}, st, parseKv(am)); } else { medErr++; const why = am.replace(/^> err act: medizin: /, ''); errs[why] = (errs[why] || 0) + 1; }
    if (plan[k]) { const al = lines[p++]; if (al.startsWith('> ok')) { lichtOk++; st = Object.assign({}, st, parseKv(al)); } else lichtErr++; }
    steps.push(st);
    last = st;
    if (st.tot === '1' || tr.includes('stop=ende')) break;
  }
  return { steps, medOk, medErr, lichtOk, lichtErr, errs, last, cmds: cmds.length };
}

const results = [];
let md = '# E6 Nur-Medizin-Szenario (Konsole)\n\n';
md += 'exe sha256 ' + hash + ', Stufe ' + opt.stufe + ', Startuhr 15:00, Schritt ' + opt.interval + ' min, Seeds 1..' + opt.seeds + ' (direkter Startwert). Definitionen siehe Kopf von balancing_medizin.js.\n\n';
const summaryRows = [];
const curves = [];
VARS.forEach(([vn, sets]) => CARE.forEach(([cn, licht]) => {
  const lives = [];
  for (let s = 1; s <= opt.seeds; s++) lives.push(Object.assign({ seed: s }, life(sets, licht, s)));
  const days = lives.map(l => Number(l.last.min) / 1440);
  const causes = [0, 0, 0, 0, 0], angels = lives.filter(l => l.last.tot !== '1').length;
  lives.forEach(l => { if (l.last.tot === '1') causes[Number(l.last.ursache)]++; });
  const stages = lives.map(l => l.last.stufe);
  results.push({ variant: vn, care: cn, lives });
  summaryRows.push([vn, cn, opt.seeds, f(C.mean(days), 2), f(B.median(days), 2), f(Math.min.apply(null, days), 2), f(Math.max.apply(null, days), 2),
    angels, causes.join('/'), f(C.mean(lives.map(l => l.medOk)), 1), f(C.mean(lives.map(l => l.medErr)), 1), f(C.mean(lives.map(l => l.lichtOk)), 1),
    [1, 2, 3, 4, 5].map(st => lives.filter(l => Number(l.last.stufe) === st).length).join('/')]);
  // Verlauf Seed 1..show: Wert je `sample` Minuten (erster Schritt mit min >= Vielfachem), plus Endstand
  for (let s = 0; s < Math.min(opt.show, lives.length); s++) {
    const l = lives[s];
    const rows = [];
    let nextT = 0;
    l.steps.forEach((st, i) => {
      const m = Number(st.min);
      if (m >= nextT || i === l.steps.length - 1) {
        if (m >= nextT) nextT = Math.floor(m / opt.sample) * opt.sample + opt.sample;
        rows.push([f(m / 60, 1), f(m / 1440, 2), st.stufe, st.modus, f(Number(st.hp), 1), f(Number(st.satt), 1), f(Number(st.fit), 1), f(Number(st.spass), 1), f(Number(st.hyg), 1), st.krank, st.haeufchen, st.tot === '1' ? 'Tod (Ursache ' + B.CAUSES[Number(st.ursache)] + ')' : '']);
      }
    });
    curves.push({ variant: vn, care: cn, seed: l.seed, rows });
  }
}));

md += '## Lebensdauer und Ausgang je Szenario (' + opt.seeds + ' Leben)\n\n';
md += C.mdTable(['Variante', 'Pflege', 'Leben', 'Tage Mittel', 'Tage Median', 'Tage min', 'Tage max', 'Engel', 'Tode V/M/L/H/S', 'Medizin gegeben je Leben', 'Medizin nicht möglich je Leben', 'Licht aus je Leben', 'Leben endet in Stufe 1/2/3/4/5'], summaryRows) + '\n';
md += '## Verlauf (Seed 1, ein Wert je ' + opt.sample / 60 + ' h; Stufe 0 Ei, 1 Baby ..; Modus 0 wach, 1 Nachtschlaf, 2 Nickerchen, 3 Betreuung)\n\n';
curves.forEach(c => {
  md += '### ' + c.variant + ' / ' + c.care + ' / Seed ' + c.seed + '\n\n';
  md += C.mdTable(['Stunde', 'Tag', 'Stufe', 'Modus', 'HP', 'Satt', 'Fit', 'Spaß', 'Hyg', 'krank', 'Häufchen', 'Ende'], c.rows) + '\n';
});
md += '## Fehlerantworten von act medizin (Summe über alle Leben des Szenarios)\n\n';
md += C.mdTable(['Variante', 'Pflege', 'Antwort', 'Anzahl'], [].concat(...results.map(r => {
  const e = {};
  r.lives.forEach(l => Object.keys(l.errs).forEach(k => { e[k] = (e[k] || 0) + l.errs[k]; }));
  return Object.keys(e).map(k => [r.variant, r.care, k, e[k]]);
}))) + '\n';
fs.writeFileSync(path.join(outDir, 'e6_medizin.md'), md);
fs.writeFileSync(path.join(outDir, 'e6_medizin.json'), JSON.stringify({ script: 'helper/analysis/balancing_medizin.js', exeSha256: hash, options: opt, paketGBalance: G_BAL,
  results: results.map(r => ({ variant: r.variant, care: r.care, lives: r.lives.map(l => ({ seed: l.seed, days: Number(l.last.min) / 1440, end: l.last, medOk: l.medOk, medErr: l.medErr, lichtOk: l.lichtOk, lichtErr: l.lichtErr, errs: l.errs, steps: l.steps.length })) })),
  curves }, null, 1));
console.log(md);
console.log('fertig in ' + (Date.now() - t0) + ' ms -> ' + outDir);
