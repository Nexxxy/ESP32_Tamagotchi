// Abend-Luecke 18-21 Uhr: Ist ein Tier gefaehrdet, bei dem abends das Licht an bleibt und niemand mehr etwas tut? Die unruhige Nacht
// (gedaempfter Abbau/HP-Verlust, HP-Boden) beginnt erst um schlaf.unruhig.ab (21:00); davor gelten die vollen Tagesregeln.
//
//   node helper/analysis/abend.js [--name Standard] [--levels normal,schwer,ultra] [--set pfad=wert ...] [--variant A] [--probe 300] [--seeds 3]
//        [--hp-schwach 30] [--bis 07:00] [--tag j-abend] [--exe pfad]
//
// Abendstand: Zustand nach der Minute 17:59 (alle Tage) aus den Beispiel-Laeufen (traces.first) der Seeds 1..--probe, Profil normal, je Stufe/Lebensstufe.
//   typisch = Median von HP, Satt, Fit, Spass, Hyg (Haeufchen Median, x,5 nach unten)
//   schwach = HP = --hp-schwach (30), Satt/Fit/Spass/Hyg = 25-%-Quantil, Haeufchen = aufgerundetes 75-%-Quantil
//   "muede wach" = wie typisch bzw. schwach, aber Fit = --fit-muede (5); das Tier bleibt wach (nach 18 Uhr beginnt bei Licht an kein neues Nickerchen)
//   "im Nickerchen" = Tier schlaeft um 17:59 schon ein Nickerchen (Fitness vorher auf 20 gesetzt, 30 min Ruhe), Fit dann = --fit-muede; das Nickerchen endet ab
//   Fitness schlaf.nickerchen_bis (70) und reicht damit ueber 21:00 hinaus - nur dann wirkt schlaf.unruhig_nickerchen
// Ablauf (Konsole): Stufe erreichen (fruehere Stufen 1 h, Zielstufe 240 h), Vortag-Werte 100, 14:00 ggf. Mahlzeit fuer Haeufchen, nach 17:59 Werte setzen,
// Licht bleibt AN, keine Aktion, minutenweise "time run 1" bis --bis. Zufallskrankheit aus. Je Szenario zwei Laeufe: schlaf.unruhig_nickerchen 1 (Standard) und 0.
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');
const S = require('./szenario');
const { Con } = require('./simcon');

const opt = C.parseArgs(process.argv.slice(2), {
  name: { def: 'Standard' }, levels: { def: 'normal,schwer,ultra' }, set: { multi: true }, variant: { def: '' }, probe: { def: 300, num: true }, seeds: { def: 3, num: true },
  'hp-schwach': { def: 30, num: true }, 'fit-muede': { def: 5, num: true }, bis: { def: '07:00' }, tag: { def: 'j-abend' }, exe: { def: '' }, out: { def: '' }, stages: { def: '1,2,3,4,5' }
});
const exe = C.findExe(opt.exe || undefined);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
C.mkdirp(outDir);
const base = (opt.variant ? B.VARIANTS[opt.variant].sets : []).concat(opt.set);
const levels = opt.levels.split(',');
const stagesWanted = opt.stages.split(',').map(Number);
const STAGE_NAMES = ['', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
const f = C.fmt;
const safe = opt.name.replace(/\W+/g, '_');
const [bh, bm] = opt.bis.split(':').map(Number);
const DUR = ((bh * 60 + bm) - 18 * 60 + 1440) % 1440;   // Minuten ab 18:00
const CHECK = [19 * 60, 20 * 60, 21 * 60, 22 * 60, 23 * 60, 24 * 60 + 7 * 60].filter(c => c - 18 * 60 <= DUR + 1);
const roundHalfDown = x => Math.ceil(x - 0.5);

async function runOne(level, stage, sc, unr, replicate) {
  for (let attempt = 0; attempt < 40; attempt++) {
    const seed = replicate * 100 + attempt + 1;
    const con = new Con(exe, { sets: base.concat(['schlaf.unruhig_nickerchen=' + unr]) });
    try {
      let d;
      try { d = await S.prepare(con, { stage, level, seed, phase: 'abend', haeufchen: sc.h, nap: sc.nap }); } catch (e) { if (/tot/.test(e.message)) continue; throw e; }
      if (!d.haeufchenOk || (sc.nap && !d.napOk)) continue;
      for (const k of ['hp', 'satt', 'fit', 'spass', 'hyg']) await con.must('set ' + k + ' ' + sc[k].toFixed(2));
      let st = await con.must('get');
      const r = { seed, hpMin: st.hp, hpMinAt: 0, check: {}, modeAt: {}, nap21_23: 0, death: null, cause: null, startModus: st.modus, startLicht: st.licht };
      for (let t = 1; t <= DUR; t++) {
        st = await con.cmd('time run 1');
        if (!st.ok) { r.error = st.raw; break; }
        if (st.hp < r.hpMin) { r.hpMin = st.hp; r.hpMinAt = t; }
        const abs = 18 * 60 + t;
        if (CHECK.includes(abs)) { r.check[abs] = st.hp; r.modeAt[abs] = st.modus; }
        if (abs >= 21 * 60 && abs < 23 * 60 && st.modus === 2) r.nap21_23++;
        if (st.tot) { r.death = t; r.cause = st.ursache; r.hpMin = Math.min(r.hpMin, st.hp); break; }
      }
      r.end = { hp: st.hp, satt: st.satt, fit: st.fit, spass: st.spass, hyg: st.hyg, krank: st.krank, modus: st.modus, haeufchen: st.haeufchen };
      return r;
    } finally { await con.close(); }
  }
  return { failed: true };
}

(async () => {
  const t0 = Date.now();
  const res = { name: opt.name, sets: base, exe, levels: {} };
  let md = '# Abend-Lücke 18:00 bis ' + opt.bis + ', Licht an, keine Aktion: ' + opt.name + '\n\nexe ' + B.exeHash(exe) + '; Abendstand aus ' + opt.probe + ' Beispiel-Leben (Seeds 1-' + opt.probe + ', Profil normal, alle Tage, nach 17:59); ' + opt.seeds +
    ' Konsolen-Läufe je Zelle; Zufallskrankheit aus; schwacher Stand HP ' + opt['hp-schwach'] + '. `--set`: ' + (base.length ? base.join(' ') : '(Standardwerte der exe)') + '\n\n';
  for (const level of levels) {
    const rows = S.sampleStates(exe, base, level, 'normal', opt.probe, 1079, {});
    fs.writeFileSync(path.join(outDir, 'abend_' + safe + '_' + level + '_stand.json'), JSON.stringify(rows));
    const summ = S.summarize(rows);
    md += '## Stufe ' + level + '\n\n### Abendstand nach 17:59 (' + rows.length + ' Zustände)\n\n';
    md += C.mdTable(['Lebensstufe', 'n', 'HP med (25 %)', 'Satt med (25 %)', 'Fit med (25 %)', 'Spaß med (25 %)', 'Hyg med (25 %)', 'Häufchen med (75 %)', 'krank n', 'Modus wach/Nachtschlaf/Nickerchen', 'Licht an'],
      Object.keys(summ).map(k => { const o = summ[k]; const q = v => f(o.med[v], 1) + ' (' + f(o.q25[v], 1) + ')'; return [STAGE_NAMES[k], o.n, q('hp'), q('satt'), q('fit'), q('spass'), q('hyg'), f(o.med.h, 1) + ' (' + f(o.q75.h, 1) + ')', o.krank, o.mode.slice(0, 3).join('/'), o.lamp]; })) + '\n';
    const table = [];
    res.levels[level] = { stand: summ, cells: [] };
    for (const stage of stagesWanted) {
      const sm = summ[stage];
      if (!sm) continue;
      const mk = (name, base, hp, fit, nap) => ({ name, hp, satt: base.satt, fit, spass: base.spass, hyg: base.hyg, h: base === sm.med ? roundHalfDown(sm.med.h) : Math.ceil(sm.q75.h), nap });
      const hs = opt['hp-schwach'], fm = opt['fit-muede'];
      const scs = [
        mk('typisch', sm.med, sm.med.hp, sm.med.fit, false),
        mk('typisch, müde (Fit ' + fm + ') wach', sm.med, sm.med.hp, fm, false),
        mk('typisch, im Nickerchen (Fit ' + fm + ')', sm.med, sm.med.hp, fm, true),
        mk('schwach (HP ' + hs + ')', sm.q25, hs, sm.q25.fit, false),
        mk('schwach (HP ' + hs + '), müde (Fit ' + fm + ') wach', sm.q25, hs, fm, false),
        mk('schwach (HP ' + hs + '), im Nickerchen (Fit ' + fm + ')', sm.q25, hs, fm, true)
      ];
      for (const sc of scs) {
        const cellRes = {};
        for (const unr of [1, 0]) {
          const runs = [];
          for (let r = 0; r < opt.seeds; r++) runs.push(await runOne(level, stage, sc, unr, r));
          const ok = runs.filter(r => !r.failed);
          cellRes[unr] = { n: ok.length, failed: runs.length - ok.length, dead: ok.filter(r => r.death !== null).length, runs: ok };
        }
        res.levels[level].cells.push({ stage, scenario: sc, cellRes });
        for (const unr of [1, 0]) {
          const c = cellRes[unr];
          const med = fn => C.quantile(c.runs.map(fn), 0.5);
          const chk = CHECK.map(t => { const v = c.runs.filter(r => r.check[t] !== undefined).map(r => r.check[t]); return v.length ? f(C.quantile(v, 0.5), 0) : '†'; });
          table.push([STAGE_NAMES[stage], sc.name, [sc.hp, sc.satt, sc.fit, sc.spass, sc.hyg].map(v => f(v, 1)).join('/') + ' H' + sc.h, unr, c.n + (c.failed ? ' (+' + c.failed + ' ohne Treffer)' : ''), c.dead,
            chk.join(' / '), f(med(r => r.hpMin), 1), c.dead ? f(med(r => r.death !== null ? 18 + r.death / 60 : NaN), 1) + ' Uhr' : '-', f(med(r => r.nap21_23), 0)]);
        }
      }
      console.log(level + ' ' + STAGE_NAMES[stage] + ' fertig (' + (Date.now() - t0) + ' ms)');
    }
    md += '### HP-Verlauf (Median über die Läufe; † = vor diesem Zeitpunkt tot)\n\n';
    md += C.mdTable(['Lebensstufe', 'Szenario', 'Start HP/Satt/Fit/Spaß/Hyg', 'unruhig_nickerchen', 'Läufe', 'Tote', 'HP ' + CHECK.map(t => (Math.floor(t / 60) % 24) + ':00').join(' / '), 'HP-Minimum', 'Tod (Median)', 'Min im Nickerchen 21-23'], table) + '\n';
  }
  fs.writeFileSync(path.join(outDir, 'abend_' + safe + '.md'), md);
  fs.writeFileSync(path.join(outDir, 'abend_' + safe + '.json'), JSON.stringify(res));
  console.log(md);
  console.log('fertig in ' + (Date.now() - t0) + ' ms');
})().catch(e => { console.error(e); process.exit(1); });
