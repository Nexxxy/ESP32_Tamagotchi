// Schultag-Szenario: Ueberlebt ein Tier 7:30-16:00 (8,5 h) ohne jede Aktion (keine Abgabe, kein Fuettern, kein Licht ...), aus dem ueblichen
// Morgenstand, in jeder Lebensstufe? Messung ueber die Konsole (pflege_sim.exe --console, minutenweise).
//
//   node helper/analysis/schultag.js [--name Standard] [--levels normal,schwer,ultra] [--set pfad=wert ...] [--variant A] [--alt]
//        [--probe 200] [--seeds 20] [--profile normal] [--zufall] [--morgen <Name>] [--tag j-schultag] [--force] [--exe pfad] [--out ordner]
// --morgen <Name>  Morgenstaende aus dem Cache der Konfiguration <Name> (morgen_<Name>_<stufe>.json, gleicher Ordner) statt neu zu ziehen: gleicher Startzustand fuer alle Konfigurationen.
//
// Morgenstand: Zustand nach der Minute 7:29 an Wochentagen (Mo-Fr) aus den Beispiel-Laeufen (traces.first) der Seeds 1..--probe, Profil --profile
// (Standard normal), Stufe = die gerechnete Stufe, je Lebensstufe (Baby ... Alt); gleiche --set-Liste wie das Szenario (Kandidaten wirken auf die Morgenstaende).
//   typisch   = Median von HP, Satt, Fit, Spass, Hyg; Haeufchen = Median (x,5 nach unten gerundet)
//   schwach   = 25-%-Quantil von HP, Satt, Fit, Spass, Hyg; Haeufchen = aufgerundetes 75-%-Quantil (die Werte werden einzeln gezogen, der gemeinsame
//               Zustand ist damit schlechter als ein typischer schwacher Morgen)
//   krank     = wie typisch/schwach, aber HP x (1 - hp.krankheit_verlust/100) (HP unter hp.krank_unter -> Tier krank)
// Ablauf je Szenario und Seed (Konsole): neues Leben, Stufe erreichen (frueher Stufen 1 h, Zielstufe 240 h), Abend Licht aus, 7:00 Licht an (Tier wach),
// nach 7:29 die Werte setzen, 510 x "time run 1" (7:30 bis 16:00). Haeufchen-Ziel: Mahlzeit am Vorabend, Seeds ab --seed-start werden durchprobiert, bis die
// Zahl stimmt (hoechstens 40 Versuche je Lauf). Zufallskrankheit aus (mit --zufall: Konfigurationswert wirkt waehrend des Schultags).
// Ausgabe: schultag_<name>.md/.json und morgen_<name>_<stufe>.json (Morgenstaende, Cache).
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');
const S = require('./szenario');
const { Con } = require('./simcon');

const opt = C.parseArgs(process.argv.slice(2), {
  name: { def: 'Standard' }, levels: { def: 'normal,schwer,ultra' }, set: { multi: true }, variant: { def: '' }, alt: { flag: true }, probe: { def: 200, num: true },
  seeds: { def: 20, num: true }, profile: { def: 'normal' }, zufall: { flag: true }, tag: { def: 'j-schultag' }, force: { flag: true }, exe: { def: '' }, out: { def: '' },
  stages: { def: '1,2,3,4,5' }, dauer: { def: 510, num: true }, morgen: { def: '' }
});
const exe = C.findExe(opt.exe || undefined);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
C.mkdirp(outDir);
const sets = (opt.variant ? B.VARIANTS[opt.variant].sets : opt.alt ? B.ALT : []).concat(opt.set);
const levels = opt.levels.split(',');
const stagesWanted = opt.stages.split(',').map(Number);
const STAGE_NAMES = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
const f = C.fmt;
const safe = opt.name.replace(/\W+/g, '_') + (opt.morgen ? '_m' + opt.morgen.replace(/\W+/g, '_') : '');
const CHECK = [8 * 60, 9 * 60, 10 * 60, 12 * 60, 14 * 60, 16 * 60];   // Uhrzeiten fuer HP-Verlauf

const roundHalfDown = x => Math.ceil(x - 0.5);

function scenarios(sum, krankVerlust) {
  const out = [];
  const mk = (name, q, hpFactor, h) => ({ name, hp: q.hp * hpFactor, satt: q.satt, fit: q.fit, spass: q.spass, hyg: q.hyg, h });
  out.push(mk('typisch', sum.med, 1, roundHalfDown(sum.med.h)));
  out.push(mk('schwach', sum.q25, 1, Math.ceil(sum.q75.h)));
  out.push(mk('krank typisch', sum.med, 1 - krankVerlust / 100, roundHalfDown(sum.med.h)));
  out.push(mk('krank schwach', sum.q25, 1 - krankVerlust / 100, Math.ceil(sum.q75.h)));
  return out;
}

async function runOne(level, stage, sc, replicate) {
  for (let attempt = 0; attempt < 40; attempt++) {
    const seed = replicate * 100 + attempt + 1;
    const con = new Con(exe, { sets });
    try {
      let d;
      try { d = await S.prepare(con, { stage, level, seed, phase: 'morgen', haeufchen: sc.h, zufall: opt.zufall }); } catch (e) { if (/tot/.test(e.message)) continue; throw e; }
      if (!d.haeufchenOk) continue;
      const pre = { modus: d.modus, hp: d.hp, satt: d.satt, fit: d.fit, spass: d.spass, hyg: d.hyg, krank: d.krank };
      for (const k of ['hp', 'satt', 'fit', 'spass', 'hyg']) await con.must('set ' + k + ' ' + sc[k].toFixed(2));
      let st = await con.must('get');
      const start = { hp: st.hp, krank: st.krank, modus: st.modus, haeufchen: st.haeufchen, kann: st.kann };
      const r = { seed, attempts: attempt + 1, start, hpMin: st.hp, hpMinAt: 0, min: { satt: st.satt, fit: st.fit, spass: st.spass, hyg: st.hyg }, modeMin: [0, 0, 0, 0, 0], death: null, cause: null, check: {}, preModus: pre.modus };
      const base = 7 * 60 + 30;
      for (let t = 1; t <= opt.dauer; t++) {
        st = await con.cmd('time run 1');
        if (!st.ok) { r.error = st.raw; break; }
        if (st.hp < r.hpMin) { r.hpMin = st.hp; r.hpMinAt = t; }
        ['satt', 'fit', 'spass', 'hyg'].forEach(k => { if (st[k] < r.min[k]) r.min[k] = st[k]; });
        r.modeMin[st.modus]++;
        if (CHECK.includes(base + t)) r.check[base + t] = st.hp;
        if (st.tot) { r.death = t; r.cause = st.ursache; r.hpMin = Math.min(r.hpMin, st.hp); break; }
      }
      r.end = { hp: st.hp, satt: st.satt, fit: st.fit, spass: st.spass, hyg: st.hyg, krank: st.krank, haeufchen: st.haeufchen, modus: st.modus };
      return r;
    } finally { await con.close(); }
  }
  return { failed: true };
}

(async () => {
  const t0 = Date.now();
  const res = { name: opt.name, sets, exe, zufall: opt.zufall, probe: opt.probe, seeds: opt.seeds, profile: opt.profile, levels: {} };
  let md = '# Schultag 7:30-16:00 ohne Aktion: ' + opt.name + '\n\nexe ' + B.exeHash(exe) + '; Morgenstand aus ' + opt.probe + ' Beispiel-Leben (Seeds 1-' + opt.probe + ', Profil ' + opt.profile + ', Mo-Fr, nach 7:29); je Szenario ' + opt.seeds +
    ' Konsolen-Läufe (Häufchen-Uhr des Tieres unterschiedlich); Zufallskrankheit ' + (opt.zufall ? 'an' : 'aus') + '. `--set`: ' + (sets.length ? sets.join(' ') : '(Standardwerte der exe)') + '\n\n';
  for (const level of levels) {
    const cache = path.join(outDir, 'morgen_' + (opt.morgen ? opt.morgen.replace(/\W+/g, '_') : safe) + '_' + level + '.json');
    let rows;
    if (opt.morgen && !fs.existsSync(cache)) throw new Error('Morgenstaende fehlen: ' + cache);
    if ((opt.morgen || !opt.force) && fs.existsSync(cache)) rows = JSON.parse(fs.readFileSync(cache, 'utf8'));
    else { rows = S.sampleStates(exe, sets, level, opt.profile, opt.probe, 449, { weekdays: true }); fs.writeFileSync(cache, JSON.stringify(rows)); }
    const summ = S.summarize(rows);
    const kv = C.runSim(exe, C.simArgs({ runs: 10, seed: 1, level, profile: opt.profile, sets, noTrace: true })).json.config.hp.krankheit_verlust;
    const lres = res.levels[level] = { morgen: summ, scen: {} };
    md += '## Stufe ' + level + '\n\n### Morgenstand nach 7:29 (Mo-Fr, ' + rows.length + ' Zustände)\n\n';
    md += C.mdTable(['Lebensstufe', 'n', 'HP med (25 %)', 'Satt med (25 %)', 'Fit med (25 %)', 'Spaß med (25 %)', 'Hyg med (25 %)', 'Häufchen med (75 %)', 'krank n', 'Modus wach/Nachtschlaf/Nickerchen', 'Licht an'],
      Object.keys(summ).map(k => { const o = summ[k]; const q = v => f(o.med[v], 1) + ' (' + f(o.q25[v], 1) + ')'; return [STAGE_NAMES[k], o.n, q('hp'), q('satt'), q('fit'), q('spass'), q('hyg'), f(o.med.h, 1) + ' (' + f(o.q75.h, 1) + ')', o.krank, o.mode.slice(0, 3).join('/'), o.lamp]; })) + '\n';
    const table = [];
    for (const stage of stagesWanted) {
      if (!summ[stage]) continue;
      for (const sc of scenarios(summ[stage], kv)) {
        const runs = [];
        for (let r = 0; r < opt.seeds; r++) runs.push(await runOne(level, stage, sc, r));
        const ok = runs.filter(r => !r.failed);
        const dead = ok.filter(r => r.death !== null);
        const hpMins = ok.map(r => r.hpMin);
        const cell = { stage, scenario: sc, n: ok.length, failed: runs.length - ok.length, dead: dead.length, hpMin: { min: Math.min(...hpMins), med: C.quantile(hpMins, 0.5), max: Math.max(...hpMins) },
          hpEnd: C.quantile(ok.map(r => r.end.hp), 0.5), deathMin: dead.map(r => r.death), causes: dead.map(r => r.cause), runs };
        (lres.scen[stage] = lres.scen[stage] || []).push(cell);
        const mm = ok.map(r => r.end);
        const med = k => C.quantile(mm.map(x => x[k]), 0.5);
        const chk = CHECK.map(c => C.quantile(ok.filter(r => r.check[c] !== undefined).map(r => r.check[c]), 0.5));
        table.push([STAGE_NAMES[stage], sc.name, [sc.hp, sc.satt, sc.fit, sc.spass, sc.hyg].map(v => f(v, 1)).join('/') + ' H' + sc.h, ok.length + (cell.failed ? ' (+' + cell.failed + ' ohne Treffer)' : ''), dead.length + ' (' + f(100 * dead.length / ok.length, 0) + ' %)',
          f(cell.hpMin.min, 1) + ' / ' + f(cell.hpMin.med, 1) + ' / ' + f(cell.hpMin.max, 1), dead.length ? 'Min ' + C.fmt(C.quantile(cell.deathMin, 0.5) / 60 + 7.5, 1) + ' Uhr (Median)' : '-',
          chk.map(v => f(v, 0)).join('/'), [med('hp'), med('satt'), med('fit'), med('spass'), med('hyg')].map(v => f(v, 0)).join('/'), f(ok.reduce((s, r) => s + r.modeMin[1] + r.modeMin[2], 0) / ok.length, 0)]);
      }
    }
    md += '### Ergebnis (Start-Werte HP/Satt/Fit/Spaß/Hyg und Häufchen; HP-Minimum min/median/max über die Läufe)\n\n';
    md += C.mdTable(['Lebensstufe', 'Szenario', 'Start HP/Satt/Fit/Spaß/Hyg', 'Läufe', 'Tote (bis 16:00)', 'HP-Minimum min / med / max', 'Tod', 'HP-Median 8/9/10/12/14/16 Uhr', 'Median Ende HP/Satt/Fit/Spaß/Hyg', 'Min. Schlaf (Nacht+Nickerchen)'], table) + '\n';
    console.log('Stufe ' + level + ' fertig (' + (Date.now() - t0) + ' ms)');
  }
  const mdFile = path.join(outDir, 'schultag_' + safe + '.md');
  fs.writeFileSync(mdFile, md);
  fs.writeFileSync(path.join(outDir, 'schultag_' + safe + '.json'), JSON.stringify(res));
  console.log(md);
  console.log('fertig in ' + (Date.now() - t0) + ' ms -> ' + mdFile);
})().catch(e => { console.error(e); process.exit(1); });
