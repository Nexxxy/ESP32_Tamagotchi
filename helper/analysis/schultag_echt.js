// Schultag 7:30-16:00 ohne Aktion aus ECHTEN Morgenstaenden (Fragerunde K2).
//
//   node helper/analysis/schultag_echt.js --name K --set pfad=wert ... [--levels normal] [--probe 600] [--cap 0] [--workers 12]
//        [--alt-szen] [--reps 5] [--tag k2-echt] [--force] [--exe pfad] [--out ordner] [--variant A] [--alt]
//
// Ablauf je Stufe (--levels, Standard normal): Zustaende nach der Minute 7:29 an Wochentagen (Mo-Fr) aus den Beispiel-Leben (traces.first) der Seeds
// 1..--probe, Profil normal, Stufe = die gerechnete Stufe, mit der --set-Liste der Konfiguration (echt.js: sampleReal). --cap N: hoechstens N nicht kranke
// Zustaende je Lebensstufe (0 = alle). Jeder Zustand wird in der Konsole (echt.js: Worker) so weit moeglich nachgebaut (Haeufchen-Zahl, Liegezeit des
// aeltesten Haeufchens +-15 min, Betriebsart, Licht) und der Schultag 510 Minuten ohne Aktion gerechnet.
// Match-Stufe je Zustand: 0 = Zahl, Betriebsart, Licht und Liegezeit passen; 1 = Liegezeit weicht ab; 2 = Betriebsart/Licht weichen ab (stattdessen wach,
// Licht an), Zahl passt; 3 = auch die Haeufchen-Zahl weicht ab (wach, Licht an); fehlgeschlagen = nicht gerechnet.
// Kranke Morgen (krank-Flag im Trace) werden mitgerechnet, aber getrennt ausgewiesen und zaehlen nicht zum Ziel.
// --alt-szen: zusaetzlich die alten Szenarien typisch/schwach (Median / 25-%-Quantil je Wert aus denselben Zustaenden, wach, Licht an) mit Haeufchen 0 UND 1
// (statt gerundet), je --reps Konsolen-Laeufe.
// Ausgabe: <out>/echt_<name>_<stufe>.json (Zustaende + Ergebnisse), echt_<name>.md. Ergebnis des Zustandssatzes wird zwischengespeichert (--force: neu).
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');
const S = require('./szenario');
const E = require('./echt');
const { Con } = require('./simcon');

const opt = C.parseArgs(process.argv.slice(2), {
  name: { def: 'K' }, levels: { def: 'normal' }, set: { multi: true }, variant: { def: '' }, alt: { flag: true }, probe: { def: 600, num: true }, cap: { def: 0, num: true },
  workers: { def: 12, num: true }, 'alt-szen': { flag: true }, reps: { def: 5, num: true }, tag: { def: 'k2-echt' }, force: { flag: true }, exe: { def: '' }, out: { def: '' },
  budget: { def: 150, num: true }, 'seed-from': { def: 1, num: true }
});
const exe = C.findExe(opt.exe || undefined);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
C.mkdirp(outDir);
const sets = (opt.variant ? B.VARIANTS[opt.variant].sets : opt.alt ? B.ALT : []).concat(opt.set);
const safe = opt.name.replace(/\W+/g, '_');
const f = C.fmt;
const STAGE = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
const CAUSES = ['Verhungern', 'Müdigkeit', 'Langeweile', 'Häufchen', 'Schmutz'];
const clock = m => { const t = 7.5 + m / 60; const h = Math.floor(t); const mi = Math.round((t - h) * 60); return h + ':' + String(mi).padStart(2, '0'); };
const q = (xs, p) => xs.length ? C.quantile(xs, p) : NaN;

function counts(arr) { const o = {}; arr.forEach(x => { o[x] = (o[x] || 0) + 1; }); return o; }

function summarizeStage(items) {
  // items: [{row, res}], nur gerechnete (nicht failed)
  const ok = items.filter(x => !x.res.failed);
  const alive = ok.filter(x => x.res.death === null);
  const dead = ok.filter(x => x.res.death !== null);
  const hp = ok.map(x => x.res.hpMin);
  const causes = counts(dead.map(x => x.res.cause));
  return {
    n: ok.length, failed: items.length - ok.length, alive: alive.length, dead: dead.length,
    rate: ok.length ? 100 * alive.length / ok.length : NaN,
    hp5: q(hp, 0.05), hp25: q(hp, 0.25), hp50: q(hp, 0.5),
    causes, deathMin: dead.map(x => x.res.death),
    deathMed: dead.length ? q(dead.map(x => x.res.death), 0.5) : NaN
  };
}
const causeStr = c => Object.keys(c).sort().map(k => (CAUSES[k] || ('Code ' + k)) + ' ' + c[k]).join(', ') || '-';

async function scenarioRun(level, stage, sc, replicate) {
  for (let attempt = 0; attempt < 40; attempt++) {
    const seed = replicate * 100 + attempt + 1;
    const con = new Con(exe, { sets });
    try {
      let d;
      try { d = await S.prepare(con, { stage, level, seed, phase: 'morgen', haeufchen: sc.h, zufall: false }); } catch (e) { if (/tot/.test(e.message)) continue; throw e; }
      if (!d.haeufchenOk) continue;
      for (const k of ['hp', 'satt', 'fit', 'spass', 'hyg']) await con.must('set ' + k + ' ' + sc[k].toFixed(2));
      let st = await con.must('get');
      const r = { seed, hpMin: st.hp, death: null, cause: null, modus0: d.modus, licht0: d.licht };
      for (let t = 1; t <= 510; t++) {
        st = await con.cmd('time run 1');
        if (!st.ok) { r.error = st.raw; break; }
        if (st.hp < r.hpMin) r.hpMin = st.hp;
        if (st.tot) { r.death = t; r.cause = st.ursache; r.hpMin = Math.min(r.hpMin, st.hp); break; }
      }
      return r;
    } finally { await con.close(); }
  }
  return { failed: true };
}

async function pool(tasks, n) {
  const out = new Array(tasks.length); let next = 0;
  await Promise.all(Array.from({ length: n }, async () => { for (;;) { const i = next++; if (i >= tasks.length) break; out[i] = await tasks[i](); } }));
  return out;
}

(async () => {
  const t0 = Date.now();
  const hash = B.exeHash(exe);
  let md = '# Schultag aus echten Morgenständen: ' + opt.name + '\n\nexe ' + hash + '; Morgenstände = Zustand nach 7:29 an Mo-Fr aus den Beispiel-Leben (traces.first) der Seeds ' + opt['seed-from'] + '-' + (opt['seed-from'] + opt.probe - 1) + ', Profil normal; `--set`: ' + (sets.length ? sets.join(' ') : '(Standardwerte der exe)') + '\n\n';
  const all = { name: opt.name, sets, exe: hash, probe: opt.probe, levels: {} };
  for (const level of opt.levels.split(',')) {
    const cache = path.join(outDir, 'echt_' + safe + '_' + level + '.json');
    let data;
    if (!opt.force && fs.existsSync(cache)) data = JSON.parse(fs.readFileSync(cache, 'utf8'));
    else {
      const tS = Date.now();
      const rowsAll = E.sampleReal(exe, sets, level, 'normal', opt.probe, opt['seed-from']);
      const rows = opt.cap ? E.pickSample(rowsAll, opt.cap) : rowsAll;
      console.error(level + ': ' + rowsAll.length + ' Zustände gezogen (' + (Date.now() - tS) + ' ms), rechne ' + rows.length);
      const res = await E.runAll(exe, sets, rows, { workers: opt.workers, level, budget: opt.budget });
      data = { level, rowsAll: rowsAll.length, items: rows.map((row, i) => ({ row, res: res[i] })), ms: Date.now() - tS };
      fs.writeFileSync(cache, JSON.stringify(data));
    }
    all.levels[level] = { ms: data.ms };
    console.error(level + ': Schultag-Läufe fertig (' + data.ms + ' ms)');
    md += '## Stufe ' + level + '\n\n';
    const byStage = s => data.items.filter(x => x.row.stage === s);
    // A: Morgenstände und Nachbau
    let rowsA = [];
    for (let s = 1; s <= 5; s++) {
      const it = byStage(s); const nk = it.filter(x => !x.row.krank); const kr = it.filter(x => x.row.krank);
      const lv = counts(it.map(x => x.res.failed ? 'F' : x.res.level));
      const modeTarget = counts(nk.map(x => 'm' + x.row.mode + 'l' + x.row.lamp));
      rowsA.push([STAGE[s], it.length, nk.length, kr.length, [0, 1, 2, 3, 'F'].map(k => lv[k] || 0).join(' / '),
        Object.keys(modeTarget).sort().map(k => k + ':' + modeTarget[k]).join(' '), counts(nk.map(x => x.row.h)), '' ]);
    }
    md += '### Morgenstände (alle, kranke getrennt) und Nachbau in der Konsole\n\n' +
      C.mdTable(['Lebensstufe', 'Zustände', 'nicht krank', 'krank', 'Match-Stufe 0 / 1 / 2 / 3 / fehlgeschlagen', 'Betriebsart m (0 wach, 1 Nachtschlaf, 2 Nickerchen) / Licht l (nicht krank)', 'Häufchen-Zahl (nicht krank)'],
        rowsA.map(r => { r[6] = Object.entries(r[6]).map(([k, v]) => 'H' + k + ':' + v).join(' '); return r.slice(0, 7); })) + '\n';
    // B: Ergebnis
    const rowsB = []; const rowsC = []; const rowsK = []; const rowsH = []; const goal = {};
    for (let s = 1; s <= 5; s++) {
      const nk = byStage(s).filter(x => !x.row.krank); const kr = byStage(s).filter(x => x.row.krank);
      const a = summarizeStage(nk); const k = summarizeStage(kr);
      goal[s] = a;
      rowsB.push([STAGE[s], a.n + (a.failed ? ' (+' + a.failed + ' fehlgeschl.)' : ''), a.alive, f(a.rate, 1), a.rate >= 75 ? 'ja' : 'NEIN', a.rate >= 90 ? 'ja' : 'nein', f(a.hp5, 1) + ' / ' + f(a.hp25, 1) + ' / ' + f(a.hp50, 1)]);
      const hours = counts(a.deathMin.map(m => Math.floor(7.5 + m / 60)));
      rowsC.push([STAGE[s], a.dead, causeStr(a.causes), a.dead ? clock(a.deathMed) : '-', a.dead ? clock(q(a.deathMin, 0.1)) + ' - ' + clock(q(a.deathMin, 0.9)) : '-',
        Array.from({ length: 10 }, (_, i) => 7 + i).map(h => (hours[h] || 0)).join('/')]);
      rowsK.push([STAGE[s], k.n, k.alive, f(k.rate, 1), f(k.hp5, 1) + ' / ' + f(k.hp25, 1) + ' / ' + f(k.hp50, 1), causeStr(k.causes)]);
      [0, 1, 2].forEach(h => {
        const sub = nk.filter(x => (h === 2 ? x.row.h >= 2 : x.row.h === h)); if (!sub.length) return;
        const z = summarizeStage(sub); rowsH.push([STAGE[s], h === 2 ? 'H2+' : 'H' + h, z.n, f(z.rate, 1), f(z.hp50, 1)]);
      });
      ['wach/Licht an', 'Nachtschlaf/Licht aus', 'Nickerchen', 'sonstige'].forEach((nm, i) => {
        const sub = nk.filter(x => i === 0 ? x.row.mode === 0 && x.row.lamp === 1 : i === 1 ? x.row.mode === 1 && x.row.lamp === 0 : i === 2 ? x.row.mode === 2 : !((x.row.mode === 0 && x.row.lamp === 1) || (x.row.mode === 1 && x.row.lamp === 0) || x.row.mode === 2));
        if (!sub.length) return; const z = summarizeStage(sub); rowsH.push([STAGE[s], nm, z.n, f(z.rate, 1), f(z.hp50, 1)]);
      });
    }
    md += '### Ergebnis (nicht kranke Morgen; Ziel: Überleben ≥ 75 % in jeder Lebensstufe)\n\n' +
      C.mdTable(['Lebensstufe', 'n', 'erreichen 16:00', 'Überleben %', '≥ 75 %', '≥ 90 %', 'HP-Minimum 5 / 25 / 50 %-Quantil'], rowsB) + '\n';
    const goalOk = [1, 2, 3, 4, 5].every(s => goal[s].rate >= 75), goal90 = [1, 2, 3, 4, 5].every(s => goal[s].rate >= 90);
    md += '**Ziel (≥ 75 % in allen 5 Lebensstufen): ' + (goalOk ? 'erfüllt' : 'NICHT erfüllt') + '; ≥ 90 % in allen: ' + (goal90 ? 'ja' : 'nein') + '**\n\n';
    md += '### Todesursachen und -uhrzeiten (nicht kranke Morgen)\n\n' +
      C.mdTable(['Lebensstufe', 'Tote', 'Ursachen', 'Todesuhrzeit Median', '10 % - 90 %', 'Tote je Stunde 7/8/…/16'], rowsC) + '\n';
    md += '### Überleben nach Häufchen-Zahl und Betriebsart des Morgens (nicht krank)\n\n' + C.mdTable(['Lebensstufe', 'Gruppe', 'n', 'Überleben %', 'HP-Minimum Median'], rowsH) + '\n';
    md += '### Kranke Morgen (zählen nicht zum Ziel)\n\n' + C.mdTable(['Lebensstufe', 'n', 'erreichen 16:00', 'Überleben %', 'HP-Minimum 5/25/50', 'Ursachen'], rowsK) + '\n';
    all.levels[level].goal = Object.fromEntries([1, 2, 3, 4, 5].map(s => [s, { n: goal[s].n, alive: goal[s].alive, rate: goal[s].rate, hp5: goal[s].hp5, hp25: goal[s].hp25, hp50: goal[s].hp50, causes: goal[s].causes, deathMed: goal[s].deathMed }]));
    all.levels[level].goalOk = goalOk; all.levels[level].goal90 = goal90;

    if (opt['alt-szen']) {
      const summ = S.summarize(data.items.map(x => x.row));
      const tasks = []; const meta = [];
      for (let s = 1; s <= 5; s++) {
        if (!summ[s]) continue;
        for (const [nm, src] of [['typisch', summ[s].med], ['schwach', summ[s].q25]]) {
          for (const h of [0, 1]) {
            const sc = { name: nm, hp: src.hp, satt: src.satt, fit: src.fit, spass: src.spass, hyg: src.hyg, h };
            meta.push({ s, sc });
            const runs = [];
            for (let r = 0; r < opt.reps; r++) runs.push(() => scenarioRun(level, s, sc, r));
            tasks.push(...runs.map(fn => fn));
          }
        }
      }
      console.error(level + ': alte Szenarien, ' + tasks.length + ' Läufe');
      const resAll = await pool(tasks, opt.workers);
      const rowsS = []; const store = [];
      meta.forEach((m, i) => {
        const rr = resAll.slice(i * opt.reps, (i + 1) * opt.reps).filter(x => !x.failed);
        const dead = rr.filter(x => x.death !== null);
        const hp = rr.map(x => x.hpMin);
        rowsS.push([STAGE[m.s], m.sc.name, 'H' + m.sc.h, [m.sc.hp, m.sc.satt, m.sc.fit, m.sc.spass, m.sc.hyg].map(v => f(v, 1)).join('/'), rr.length, dead.length + '/' + rr.length,
          f(q(hp, 0), 1) + ' / ' + f(q(hp, 0.5), 1) + ' / ' + f(q(hp, 1), 1), dead.length ? clock(q(dead.map(x => x.death), 0.5)) : '-', causeStr(counts(dead.map(x => x.cause)))]);
        store.push({ stage: m.s, sc: m.sc, runs: rr });
      });
      md += '### Alte Szenarien typisch/schwach mit Häufchen 0 und 1 (wach, Licht an; Werte = Median bzw. 25-%-Quantil je Wert aus allen ' + data.items.length + ' Morgenständen inkl. kranker; Läufe ' + opt.reps + ' je Zelle)\n\n' +
        C.mdTable(['Lebensstufe', 'Szenario', 'Häufchen', 'Start HP/Satt/Fit/Spaß/Hyg', 'Läufe', 'Tote', 'HP-Min min / med / max', 'Todesuhrzeit', 'Ursachen'], rowsS) + '\n';
      all.levels[level].alt = store;
    }
  }
  fs.writeFileSync(path.join(outDir, 'echt_' + safe + '.md'), md);
  fs.writeFileSync(path.join(outDir, 'echt_' + safe + '_summary.json'), JSON.stringify(all));
  console.log(md);
  console.log('fertig in ' + (Date.now() - t0) + ' ms -> ' + path.join(outDir, 'echt_' + safe + '.md'));
})().catch(e => { console.error(e); process.exit(1); });
