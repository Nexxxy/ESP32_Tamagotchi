// Echte Morgenstaende (7:29, Mo-Fr) aus Beispiel-Leben und Schultag-Lauf ueber die Konsole (Fragerunde K2).
//
//   sampleReal(exe, sets, level, profile, nSeeds)   Zustaende nach der Minute 7:29 an Wochentagen aus traces.first der Seeds 1..nSeeds:
//        { seed, stage, dow, mode, lamp, krank, hp, satt, fit, spass, hyg, h (Haeufchen), age (Liegezeit des aeltesten Haeufchens, Minuten, so wie die
//          Spiellogik zaehlt: Minuten ausserhalb des Schonzeit-Nachtschlafs), ageRaw (Minuten seit Erscheinen) }
//   pickSample(rows, cap)      je Lebensstufe hoechstens cap nicht kranke Zustaende (gleichmaessig ueber die Liste verteilt) + alle kranken
//   Worker                     ein Konsolen-Prozess; run(row) bereitet das Tier moeglichst wie den echten Morgen vor und rechnet den Schultag
//
// Was die Konsole setzen kann: hp, satt, fit, spass, hyg (nach dem Vorbereiten, 7:29), Haeufchen-ZAHL und -ALTER nur indirekt (Mahlzeit zu gewuerfelter
// Zeit, Versuche mit anderem Seed bis Zahl, Betriebsart, Licht und Liegezeit passen), Betriebsart/Licht ueber den Ablauf (Licht an um 7:00 / nicht /
// wecken). NICHT setzbar: unruhige Nacht (unruhig), allein-Uhr, Heil-Buff, Haeufchen-Uhr, Zufallszahl-Strom, Wochentag.
'use strict';

const C = require('./common');
const { Con } = require('./simcon');

const STAGE_KEYS = ['baby', 'kind', 'jugend', 'erwachsen', 'alt'];
const SCH_AB = 1080, SCH_BIS = 420;

function inSchonzeit(mod) { return mod >= SCH_AB || mod < SCH_BIS; }

function sampleReal(exe, sets, level, profile, nSeeds, from) {
  const rows = [];
  from = from || 1;
  for (let s = from; s < from + nSeeds; s++) {
    const r = C.runSim(exe, C.simArgs({ runs: 10, seed: s, level, profile, sets })).json;
    const lv = Object.keys(r.byLevel)[0];
    const t = r.byLevel[lv][profile].traces.first;
    for (let i = 1; i < t.len; i++) {
      const abs = t.startMin + i;
      if (abs % 1440 !== 449) continue;
      const dow = (t.startDow + Math.floor(abs / 1440)) % 7;
      if (dow > 4) continue;
      const stage = t.ends.findIndex(e => i < e);
      if (stage < 1) continue;
      const st = t.state[i];
      let h = 0, oldest = -1;
      for (let k = 0; k < t.poops.length; k += 2) if (t.poops[k] <= i && i < t.poops[k + 1]) { h++; if (oldest < 0 || t.poops[k] < oldest) oldest = t.poops[k]; }
      let age = 0, ageRaw = 0;
      if (h) {
        ageRaw = i - oldest;
        for (let j = oldest + 1; j <= i; j++) {
          const prot = (t.state[j] & 7) === 1 && inSchonzeit((t.startMin + j) % 1440);
          if (!prot) age++;
        }
      }
      rows.push({ seed: s, stage, dow, mode: st & 7, lamp: (st >> 3) & 1, krank: (st >> 4) & 1, hp: t.hp[i], satt: t.satt[i], fit: t.fit[i], spass: t.spass[i], hyg: t.hyg[i], h, age, ageRaw });
    }
  }
  return rows;
}

function pickSample(rows, cap) {
  const out = [];
  for (let stage = 1; stage <= 5; stage++) {
    const a = rows.filter(r => r.stage === stage && !r.krank);
    if (a.length <= cap) out.push(...a);
    else for (let k = 0; k < cap; k++) out.push(a[Math.floor((k + 0.5) * a.length / cap)]);
    out.push(...rows.filter(r => r.stage === stage && r.krank));
  }
  return out;
}

function parseEvt(lines) {
  const out = [];
  for (const l of lines) {
    const m = /^#evt (-?\d+) (\S+)(?: (\S+))?/.exec(l);
    if (m) out.push({ min: +m[1], name: m[2], val: m[3] });
  }
  return out;
}

// kleiner deterministischer Zufall (mulberry32)
function rng(seed) {
  let a = seed >>> 0;
  return () => { a = (a + 0x6D2B79F5) >>> 0; let t = a; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
}

const clock = m => (1020 + m) % 1440;   // Start 17:00

class Worker {
  constructor(exe, sets, opts) {
    this.exe = exe; this.sets = sets; this.opts = Object.assign({ budget: 150, tolAge: 15, dauer: 510, level: 'normal' }, opts || {});
    this.con = new Con(exe, { sets });
    this.ready = false;
  }
  async init() {
    await this.con.must('evt on');
    await this.con.must('set hp.krankheit_chance 0');
    this.ready = true;
  }
  async close() { await this.con.close(); }

  async refill() { for (const k of ['hp', 'satt', 'fit', 'spass', 'hyg']) await this.con.must('set ' + k + ' 100'); }

  /** bis Minute target rechnen (stuendlich auffuellen, nicht vor dem letzten Stueck); sammelt Ereignisse. */
  async runTo(st, target, ev) {
    let d = st;
    while (d.min < target) {
      const k = Math.min(60, target - d.min);
      d = await this.con.must('time run ' + k);
      if (d.tot) throw new Error('tot');
      ev.push(...parseEvt(d._evt));
      if (d.min < target) await this.refill();
    }
    return d;
  }

  /** Ein Vorbereitungsversuch. Rueckgabe { d (Status 7:29), age, ok-Felder }. */
  async attempt(row, seed, plan) {
    const con = this.con;
    const idx = row.stage - 1;
    for (let i = 0; i < 5; i++) await con.must('set alter.' + STAGE_KEYS[i] + '.dauer ' + (i < idx ? 1 : 240));
    let d = await con.must('start seed=' + seed + ' stufe=' + this.opts.level + ' uhr=17:00');
    const ev = [];
    for (let k = 0; k <= idx; k++) { d = await con.must('time run until stufe'); }
    await this.refill();
    // Haeufchen aus der Vorlaufzeit wegraeumen
    for (let g = 0; g < 8; g++) {
      d = await con.must('get');
      if (!d.haeufchen) break;
      await con.must('act sauber');
    }
    await this.refill();
    d = await con.must('get');
    const reach = d.min;
    // Licht aus um 21:00 (fruehestens 30 min nach Erreichen der Stufe), Morgen 7:29 danach
    const base = reach + 30;
    const L = base + ((1260 - clock(base) + 1440) % 1440);
    const E = L + 629;
    const T7 = E - 29;
    const r = rng(plan.rseed);
    const feeds = [];
    for (let k = 0; k < row.h; k++) feeds.push(Math.floor(reach + 5 + r() * Math.max(1, L - 5 - (reach + 5))));
    if (row.h === 1 && plan.zielF) {
      // Ein wartendes Haeufchen erscheint 30 min nach der Mahlzeit: Mahlzeit so legen, dass das Haeufchen die Zielliegezeit hat
      const jit = Math.round((r() - 0.5) * 8);
      const f = row.age >= 31 ? L - row.age - 1 : E - row.age - 30;
      feeds[0] = Math.max(reach + 2, Math.min(E - 31, f + jit));
    }
    feeds.sort((a, b) => a - b);
    const sched = feeds.map(m => ({ m, a: 'feed' }));
    sched.push({ m: L, a: 'licht' }, { m: T7, a: 'morgen' });
    if (plan.target === 'nap') sched.push({ m: T7 + 6, a: 'napfit' });
    sched.sort((x, y) => x.m - y.m);
    for (const s of sched) {
      d = await this.runTo(d, s.m, ev);
      if (s.a === 'feed') { await con.must('set satt 30'); d = await con.cmd('act fuettern'); }
      else if (s.a === 'licht') d = await con.must('act licht');
      else if (s.a === 'napfit') await con.must('set fit ' + plan.napFit);
      else {
        const tgt = plan.target;   // 'wach_an' | 'schlaf_aus' | 'wach_aus' | 'nap'
        if (tgt === 'wach_an' || tgt === 'nap') d = await con.must('act licht_an');
        else if (tgt === 'wach_aus') d = await con.cmd('act wecken');
        // schlaf_aus: nichts
      }
    }
    // bis 7:29 (kein Auffuellen im letzten Stueck)
    d = await this.runTo(d, E, ev);
    // Alter des aeltesten Haeufchens (Minuten ausserhalb Schonzeit-Nachtschlaf); Ereignisse: Erscheinen und Betriebsart-Wechsel
    let age = 0;
    const appear = ev.filter(e => e.name === 'haeufchen' && e.min > reach).map(e => e.min);
    if (d.haeufchen && appear.length) {
      const modes = ev.filter(e => e.name === 'zustand').map(e => ({ min: e.min, mode: (parseInt(e.val, 16) >> 3) & 7 }));
      // Betriebsart je Minute: Anfangsmodus unbekannt (wach), Aenderungen aus den Zustandsworten
      const modeAt = m => { let cur = 0; for (const x of modes) { if (x.min <= m) cur = x.mode; else break; } return cur; };
      const a0 = appear[0];
      for (let j = a0 + 1; j <= E; j++) if (!(modeAt(j) === 1 && inSchonzeit(clock(j)))) age++;
    }
    return { d, age };
  }

  level(row, res) {
    const d = res.d;
    const cnt = d.haeufchen === row.h;
    const mo = d.modus === row.mode && d.licht === row.lamp;
    const ageOk = row.h === 0 || Math.abs(res.age - row.age) <= this.opts.tolAge;
    if (cnt && mo && ageOk) return 0;
    if (cnt && mo) return 1;
    if (cnt && d.modus === 0 && d.licht === 1) return 2;
    if (d.modus === 0 && d.licht === 1) return 3;
    return 4;
  }

  planFor(row, a) {
    let target = 'wach_an';
    if (row.mode === 1 && row.lamp === 0) target = 'schlaf_aus';
    else if (row.mode === 0 && row.lamp === 0) target = 'wach_aus';
    else if (row.mode === 2 && row.lamp === 1) target = 'nap';
    const rseed = (row.seed * 7919 + row.stage * 104729 + Math.round(row.hp * 100) * 13 + a * 1299709) >>> 0;
    // Konsolen-Seed 1..9999 reicht fuer Variation
    const seed = 1 + (rseed % 9990);
    return { target, rseed, seed, zielF: a % 4 !== 3, napFit: Math.max(0, Math.min(100, row.fit - 8)) };
  }

  /** Zustand moeglichst wie row herstellen und den Schultag rechnen. */
  async run(row) {
    const best = { level: 99, a: -1 };
    let att = 0;
    for (let a = 0; a < this.opts.budget; a++) {
      att++;
      const plan = this.planFor(row, a);
      let res;
      try { res = await this.attempt(row, plan.seed, plan); } catch (e) { if (e.message === 'tot') continue; throw e; }
      const lv = this.level(row, res);
      if (lv < best.level) { best.level = lv; best.a = a; best.res = res; }
      if (lv === 0) break;
    }
    if (best.level >= 4) return { failed: true, attempts: att, row };
    // Wiederholen, falls der beste Versuch nicht der letzte war
    let res = best.res;
    if (best.a !== att - 1) { const plan = this.planFor(row, best.a); res = await this.attempt(row, plan.seed, plan); }
    const con = this.con;
    const pre = res.d;
    const achieved = { modus: pre.modus, licht: pre.licht, h: pre.haeufchen, age: res.age };
    for (const k of ['hp', 'satt', 'fit', 'spass', 'hyg']) await con.must('set ' + k + ' ' + row[k].toFixed(2));
    let st = await con.must('get');
    const r = { level: best.level, attempts: att, achieved, startKrank: st.krank, hpMin: st.hp, hpMinAt: 0, death: null, cause: null, modeMin: [0, 0, 0, 0, 0], end: null };
    for (let t = 1; t <= this.opts.dauer; t++) {
      st = await con.cmd('time run 1');
      if (!st.ok) { r.error = st.raw; break; }
      if (st.hp < r.hpMin) { r.hpMin = st.hp; r.hpMinAt = t; }
      r.modeMin[st.modus]++;
      if (st.tot) { r.death = t; r.cause = st.ursache; r.hpMin = Math.min(r.hpMin, st.hp); break; }
    }
    r.end = { hp: st.hp, satt: st.satt, fit: st.fit, spass: st.spass, hyg: st.hyg, h: st.haeufchen, modus: st.modus };
    return r;
  }
}

/** Mehrere Zustaende parallel (n Worker) abarbeiten; Fortschritt auf stderr. */
async function runAll(exe, sets, rows, opts) {
  opts = Object.assign({ workers: 12 }, opts || {});
  const results = new Array(rows.length);
  let next = 0, done = 0;
  const t0 = Date.now();
  const workers = [];
  for (let w = 0; w < opts.workers; w++) {
    workers.push((async () => {
      const wk = new Worker(exe, sets, opts);
      await wk.init();
      try {
        for (;;) {
          const i = next++;
          if (i >= rows.length) break;
          results[i] = await wk.run(rows[i]);
          done++;
          if (done % 100 === 0) console.error('  ' + done + '/' + rows.length + ' (' + Math.round((Date.now() - t0) / 1000) + ' s)');
        }
      } finally { await wk.close(); }
    })());
  }
  await Promise.all(workers);
  return results;
}

module.exports = { sampleReal, pickSample, Worker, runAll, parseEvt, inSchonzeit };
