// Szenario-Bausteine fuer Konsolen-Auswertungen (Schultag, Abend-Luecke): Zustaende aus echten Laeufen ziehen und ein Tier ueber die
// Konsole (pflege_sim.exe --console, Protokoll: src/core/console/PROTOCOL.md) in einen vorgegebenen Zustand versetzen.
//
//   sampleStates(exe, sets, level, profile, n, minuteOfDay, opts)   Zustaende (nach der Minute <minuteOfDay>) aus den Beispiel-Laeufen
//                              (traces.first) der Seeds 1..n (je Aufruf --runs 10, Lauf 0): Liste { seed, stage, dow, mode, lamp, krank, hp, satt, fit,
//                              spass, hyg, h }; opts.weekdays = nur Mo-Fr (startDow 0 = Montag)
//   summarize(rows)            je Lebensstufe 1-5: n, Median, 25-%- und 75-%-Quantil je Wert, Haeufigkeit je Modus, Anteil Licht an, krank
//   prepare(con, spec)         neues Leben in der Konsole bis zum Szenariozeitpunkt, siehe Kommentar dort
//   stepTo(con, h, m)          Konsole bis zur Uhrzeit h:m vorspulen
//
// Konsolen-Leben: die Stufen vor der Zielstufe werden auf 1 h gekuerzt, die Zielstufe auf 240 h verlaengert (bleibt waehrend des Szenarios
// konstant); Zufallskrankheit ist aus (hp.krankheit_chance 0) ausser spec.zufall. Das Test-Kind gibt es in der Konsole nicht: ohne Befehl keine Aktion.
'use strict';

const C = require('./common');
const { mod: modOf } = require('./simcon');

const STAGE_KEYS = ['baby', 'kind', 'jugend', 'erwachsen', 'alt'];   // Stufe 1-5

function sampleStates(exe, sets, level, profile, n, minuteOfDay, opts) {
  opts = opts || {};
  const rows = [];
  for (let s = 1; s <= n; s++) {
    const r = C.runSim(exe, C.simArgs({ runs: 10, seed: s, level, profile, sets })).json;
    const lv = Object.keys(r.byLevel)[0];
    const t = r.byLevel[lv][profile].traces.first;
    for (let i = 1; i < t.len; i++) {
      const abs = t.startMin + i;
      if (abs % 1440 !== minuteOfDay) continue;
      const dow = (t.startDow + Math.floor(abs / 1440)) % 7;
      if (opts.weekdays && dow > 4) continue;
      const stage = t.ends.findIndex(e => i < e);
      if (stage < 1) continue;
      const st = t.state[i];
      let h = 0;
      for (let k = 0; k < t.poops.length; k += 2) if (t.poops[k] <= i && i < t.poops[k + 1]) h++;
      rows.push({ seed: s, stage, dow, mode: st & 7, lamp: (st >> 3) & 1, krank: (st >> 4) & 1, hp: t.hp[i], satt: t.satt[i], fit: t.fit[i], spass: t.spass[i], hyg: t.hyg[i], h });
    }
  }
  return rows;
}

const VALS = ['hp', 'satt', 'fit', 'spass', 'hyg', 'h'];
function summarize(rows) {
  const out = {};
  for (let stage = 1; stage <= 5; stage++) {
    const a = rows.filter(r => r.stage === stage);
    if (!a.length) continue;
    const o = { n: a.length, q25: {}, med: {}, q75: {}, mode: [0, 1, 2, 3].map(m => a.filter(r => r.mode === m).length), lamp: a.filter(r => r.lamp).length, krank: a.filter(r => r.krank).length };
    VALS.forEach(v => { const xs = a.map(r => r[v]); o.q25[v] = C.quantile(xs, 0.25); o.med[v] = C.quantile(xs, 0.5); o.q75[v] = C.quantile(xs, 0.75); });
    out[stage] = o;
  }
  return out;
}

/** Alle Werte auf 100 (Vorbereitung: das unversorgte Tier soll nicht vor dem Szenario sterben). */
async function refill(con) {
  for (const k of ['hp', 'satt', 'fit', 'spass', 'hyg']) await con.must('set ' + k + ' 100');
}

/** Konsole bis Uhrzeit h:m (naechstes Auftreten, 0 min wenn schon dort); mit refill alle 60 min Werte auf 100 (nicht in der Minute vor dem Ziel). */
async function stepTo(con, h, m, refillAll) {
  const t = await con.must('time');
  let n = ((h * 60 + m) - modOf(t) + 1440) % 1440;
  if (!n) return con.must('get');
  let d;
  while (n > 0) {
    const k = refillAll ? Math.min(60, n) : n;
    d = await con.must('time run ' + k);
    n -= k;
    if (refillAll && n > 0) await refill(con);
  }
  return d;
}

/**
 * spec = { stage 1-5, level, seed, phase: 'morgen' | 'abend', haeufchen (Zahl), zufall (bool: Zufallskrankheit nach der Vorbereitung wieder auf den Konfigurationswert) }
 * 'morgen': Start 17:00, Stufe erreichen, 20:00 ggf. Mahlzeit (Haeufchen), 21:00 Licht aus, 7:00 Licht an, Ende nach der Minute 7:29.
 * 'abend':  (spec.nap: Tier im Nickerchen um 17:59, d.napOk) Start 17:00, Stufe erreichen, am Folgetag 14:00 ggf. Mahlzeit (Haeufchen), Ende nach der Minute 17:59; Licht bleibt an.
 * Rueckgabe: Statuszeile am Ende (haeufchen = tatsaechliche Zahl); Haeufchen-Ziel nicht erreichbar -> Statuszeile mit .haeufchenOk = false.
 * Der Aufrufer setzt danach die Werte (set hp/satt/...) und rechnet das Szenario.
 */
async function prepare(con, spec) {
  const idx = spec.stage - 1;
  const chance = (await con.must('get hp.krankheit_chance'))['hp.krankheit_chance'];
  await con.must('set hp.krankheit_chance 0');
  for (let i = 0; i < 5; i++) await con.must('set alter.' + STAGE_KEYS[i] + '.dauer ' + (i < idx ? 1 : 240));
  await con.must('start seed=' + spec.seed + ' stufe=' + spec.level + ' uhr=17:00');
  for (let k = 0; k <= idx; k++) await con.must('time run until stufe');
  await refill(con);
  const feed = async () => {
    if (!spec.haeufchen) return;
    await con.must('set satt 30');
    await con.must('act fuettern');
  };
  let d;
  if (spec.phase === 'morgen') {
    await stepTo(con, 20, 0, true);
    await feed();
    await stepTo(con, 21, 0, true);
    await con.must('act licht');
    await stepTo(con, 7, 0, true);
    await con.must('act licht_an');
    d = await stepTo(con, 7, 29);
  } else {
    // Folgetag: die Stufe ist am Vorabend erreicht; bis 14:00 des naechsten Tages laufen lassen
    const t = await con.must('time');
    if (modOf(t) >= 14 * 60) await stepTo(con, 0, 0, true);   // Mitternacht ueberschreiten
    await stepTo(con, 14, 0, true);
    await feed();
    if (spec.nap) {
      // Tier ins Nickerchen schicken: Fitness unter schlaf.nickerchen_unter, 30 min Ruhe; das Nickerchen laeuft ueber 17:59 hinaus weiter
      await stepTo(con, 17, 29, true);
      await con.must('set fit 20');
      d = await stepTo(con, 17, 59);
      d.napOk = d.modus === 2;
    } else d = await stepTo(con, 17, 59, true);
  }
  if (spec.zufall) await con.must('set hp.krankheit_chance ' + chance);
  d.haeufchenOk = (d.haeufchen === (spec.haeufchen || 0));
  return d;
}

module.exports = { STAGE_KEYS, sampleStates, summarize, stepTo, prepare, refill, VALS };
