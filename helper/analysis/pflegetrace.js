// Pflege-Frequenz aus den Beispiel-Laeufen (traces) von pflege_sim.exe.
//
// Ersatz fuer die fruehere Instrumentierung des JS-Kerns (Haken A.h.*). Die exe liefert je Profil nur EINEN Beispiel-Lauf
// mit Minuten-Reihen (traces.first = Lauf 0 des Seeds; traces.death = erster Todes-Lauf). Daraus werden die Ereignisse
// je Minute rekonstruiert:
//
//   exakt aus dem Trace:   Aktionen (acts: Minute/Code), Geweckt, Zufallskrankheit, Haeufchen (poops), Blicke
//                          (verschiedene Minuten mit Aktion), Bedarf Haeufchen-Phase, Bedarf Krank, Mangel Haeufchen,
//                          Schlaf-Beginn und Betriebsart-Minuten (aus state), Schonzeit/Kindnacht/Wochenende (aus Config)
//   Naeherung (Endwerte):  Bedarf Hunger/Langeweile/Hygiene und Mangel Verhungern/Muede/Langeweile/Dreckig. Der Trace
//                          speichert die Werte am Minutenende (nach den Kind-Aktionen), der Simulator wertet sie vor den
//                          Kind-Aktionen derselben Minute aus: Beginnt ein Bedarf in einer Minute, in der das Kind sofort
//                          handelt, fehlt er im Trace.
//   nicht ableitbar:       Haeufchen-Uhr abgelaufen ohne Haeufchen (keine Mahlzeit / in Betreuung)
//
// Zeilen-Schluessel und Definitionen wie im frueheren pflegefrequenz.js (JS-Haken), damit Ausgaben vergleichbar bleiben.
'use strict';

const STAGES = [1, 2, 3, 4, 5];
const STAGE_LABELS = ['Ei', 'Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
const CODE_KEY = { 0: 'fuettern', 1: 'spielen', 2: 'baden', 3: 'sauber', 4: 'medizin', 5: 'licht', 7: 'drauf', 8: 'kuchen' };

// [Schluessel, Gruppe, Bezeichnung, Zuordnung, Quelle]; Quelle: E exakt (Trace), N Naeherung (Trace-Endwerte), X nicht ableitbar
const ROWS = [
  ['fuettern', 'Aktion', 'Füttern Fisch/Knochen (je Portion)', 'acts Code 0 „Füttern“; Satt +40 × Portion-Faktor der Stufe', 'E'],
  ['kuchen', 'Aktion', 'Kuchen (Ersatz fürs Spielen)', 'acts Code 8 „Kuchen“; zählt in kidAct[0] mit Füttern', 'E'],
  ['fuettern_ges', 'Aktion', 'Füttern gesamt (Fisch + Kuchen)', 'Codes 0 + 8 (kidAct[0])', 'E'],
  ['spielen', 'Aktion', 'Spielen (je Runde)', 'acts Code 1 „Spielen“; max. Runden je Blick laut Profil', 'E'],
  ['baden', 'Aktion', 'Baden', 'acts Code 2 „Baden“', 'E'],
  ['sauber', 'Aktion', 'Sauber machen (je Häufchen)', 'acts Code 3 „Sauber machen“; eine Aktion je weggeräumtem Häufchen', 'E'],
  ['medizin', 'Aktion', 'Medizin', 'acts Code 4 „Medizin“', 'E'],
  ['licht', 'Aktion', 'Licht', 'acts Code 5 „Licht“ (Licht an oder aus: Morgen-Ritual, Kontroll-Blick in der Nacht mit anschließendem Licht aus, Abend-Ritual; Code 5 unterscheidet nicht)', 'E'],
  ['betr_abgabe', 'Aktion', 'Betreuung: abgeben', 'acts Code 6, state der Minute = Betreuung (3)', 'E'],
  ['betr_abholen', 'Aktion', 'Betreuung: abholen', 'acts Code 6, state der Minute ≠ Betreuung', 'E'],
  ['drauf', 'Aktion', 'Nur draufschauen (Blick ohne Aktion)', 'acts Code 7 „Draufschauen“ (nur wenn der Blick sonst nichts kostet)', 'E'],
  ['blicke', 'Aktion', 'Blicke insgesamt (Besuche beim Tier)', 'verschiedene Minuten mit mind. einer Aktion Code 0-8 (ein Blick je Minute; Blick in Betreuung ohne Pflege hat keine Aktion und zählt auch im Simulator nicht)', 'E'],
  ['geweckt', 'Aktion', 'Tier geweckt (Folge von Pflege bei Schlaf)', 'acts Code 10 „Geweckt“', 'E'],
  ['sum_alle', 'Summe', 'Summe Eingriffe (alle Aktionen außer Draufschauen)', 'Codes 0,8,1,2,3,4,5,6', 'E'],
  ['sum_kern', 'Summe', 'Summe Kernpflege (ohne Licht und Betreuung)', 'Codes 0,8,1,2,3,4', 'E'],
  ['sum_mit_drauf', 'Summe', 'Summe inkl. Draufschauen (= Minuten-Summe des Simulators)', 'Codes 0-8 (ohne Geweckt)', 'E'],
  ['n_haeufchen', 'Anlass', 'Häufchen erscheint', 'poops: Beginn je Häufchen', 'E'],
  ['n_haeufchen_aus', 'Anlass', 'Häufchen-Uhr abgelaufen, aber kein Häufchen (keine Mahlzeit)', 'NICHT im Trace (Zustand poopFed der Spiellogik)', 'X'],
  ['n_haeufchen_betr', 'Anlass', 'Häufchen-Uhr abgelaufen in Betreuung (kein Häufchen)', 'NICHT im Trace (poopDue in Betreuung)', 'X'],
  ['n_hunger', 'Anlass', 'Bedarf Hunger (Satt unter {bedarf_satt} beginnt)', 'satt am Minutenende < auswertung.bedarf_satt, steigende Flanke', 'N'],
  ['n_langeweile', 'Anlass', 'Bedarf Langeweile (Spaß unter {bedarf_spass} beginnt)', 'spass am Minutenende < auswertung.bedarf_spass, steigende Flanke', 'N'],
  ['n_hygiene', 'Anlass', 'Bedarf Hygiene/dreckig (Hygiene unter {bedarf_hygiene} beginnt)', 'hyg am Minutenende < auswertung.bedarf_hygiene, steigende Flanke', 'N'],
  ['n_haeufchen_phase', 'Anlass', 'Bedarf Häufchen (erstes Häufchen einer Phase liegt)', 'poops: mind. ein Häufchen liegt (Beginn bis Entfernung einschl.), steigende Flanke', 'E'],
  ['n_krank', 'Anlass', 'Bedarf Krank (krank ohne Heil-Buff beginnt)', 'state krank und (kein Buff oder Medizin in dieser Minute), steigende Flanke', 'E'],
  ['sum_bedarf', 'Summe', 'Summe Bedarfs-Ereignisse (Hunger+Langeweile+Hygiene+Häufchen-Phase+Krank)', '= eventsPerDay des Simulators (hier mit Näherung bei Hunger/Langeweile/Hygiene)', 'N'],
  ['n_zufallskrank', 'Anlass', 'Zufallskrankheit (HP-Schlag)', 'acts Code 9 „Zufallskrankheit“', 'E'],
  ['m_verhungern', 'Mangel', 'Mangel Verhungern (Satt unter {verhungern_unter} beginnt)', 'satt < hp.verhungern_unter (Minutenende), steigende Flanke', 'N'],
  ['m_muede', 'Mangel', 'Mangel Müdigkeit (Fitness unter {muede_unter} beginnt)', 'fit < hp.muede_unter (Minutenende), steigende Flanke', 'N'],
  ['m_langeweile', 'Mangel', 'Mangel Langeweile (Spaß unter {langeweile_unter} beginnt)', 'spass < hp.langeweile_unter (Minutenende), steigende Flanke', 'N'],
  ['m_haeufchen', 'Mangel', 'Mangel Häufchen (liegt ≥ {haeufchen_toleranz} min)', 'ältestes liegendes Häufchen ≥ hygiene.haeufchen_toleranz min alt, steigende Flanke', 'E'],
  ['m_dreckig', 'Mangel', 'Mangel Schmutz (Hygiene unter {dreckig_unter} beginnt)', 'hyg < hygiene.dreckig_unter (Minutenende), steigende Flanke', 'N'],
  ['s_nickerchen', 'Schlaf', 'Nickerchen beginnt (Tier müde, Fitness unter {nickerchen_unter})', 'Betriebsart (state der Vorminute) wechselt auf Nickerchen', 'E'],
  ['s_nachtschlaf', 'Schlaf', 'Nachtschlaf beginnt (Licht aus + Schonzeit)', 'Betriebsart (state der Vorminute) wechselt auf Nachtschlaf', 'E']
];
const KEYS = ROWS.map(r => r[0]);
// Bezeichnungen enthalten Platzhalter {schluessel} fuer Schwellen aus der Konfiguration; setConfig(cfg) setzt die Werte der exe ein
// (ROWS[i][2] und LABEL werden an Ort und Stelle aktualisiert). Vor dem Aufruf steht "Schwelle" statt der Zahl.
const TEMPLATE = {}; ROWS.forEach(r => { TEMPLATE[r[0]] = r[2]; });
const LABEL = {};
function setConfig(cfg) {
  const v = {
    bedarf_satt: cfg.auswertung.bedarf_satt, bedarf_spass: cfg.auswertung.bedarf_spass, bedarf_hygiene: cfg.auswertung.bedarf_hygiene,
    verhungern_unter: cfg.hp.verhungern_unter, muede_unter: cfg.hp.muede_unter, langeweile_unter: cfg.hp.langeweile_unter,
    dreckig_unter: cfg.hygiene.dreckig_unter, haeufchen_toleranz: cfg.hygiene.haeufchen_toleranz, nickerchen_unter: cfg.schlaf.nickerchen_unter
  };
  ROWS.forEach(r => {
    r[2] = TEMPLATE[r[0]].replace(/\{(\w+)\}/g, (m, k) => (cfg && v[k] !== undefined ? v[k] : 'Schwelle'));
    LABEL[r[0]] = r[2];
  });
}
ROWS.forEach(r => { r[2] = TEMPLATE[r[0]].replace(/\{(\w+)\}/g, 'Schwelle'); LABEL[r[0]] = r[2]; });
const SOURCE = {}; ROWS.forEach(r => { SOURCE[r[0]] = r[4]; });
const SUMS = {
  sum_alle: ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin', 'licht', 'betr_abgabe', 'betr_abholen'],
  sum_kern: ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin'],
  sum_mit_drauf: ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin', 'licht', 'betr_abgabe', 'betr_abholen', 'drauf'],
  fuettern_ges: ['fuettern', 'kuchen'],
  sum_bedarf: ['n_hunger', 'n_langeweile', 'n_hygiene', 'n_haeufchen_phase', 'n_krank']
};
const SUM_OF = {};
Object.keys(SUMS).forEach(s => SUMS[s].forEach(k => { (SUM_OF[k] = SUM_OF[k] || []).push(s); }));

function newCell() { return { n: 0, schon: 0, kn: 0, we: 0, min: 0, gaps: [], runRates: [], pts: 0 }; }
function newStageAcc() {
  const o = { runsReached: 0, runsComplete: 0, mins: 0, schonMin: 0, knMin: 0, weMin: 0, modeMin: [0, 0, 0, 0, 0], keys: {} };
  KEYS.forEach(k => { o.keys[k] = newCell(); });
  return o;
}
function newAcc() { const a = {}; STAGES.forEach(s => { a[s] = newStageAcc(); }); return a; }

function inWindow(m, a, b) {
  if (a === b) return false;
  return a < b ? (m >= a && m < b) : (m >= a || m < b);
}

/**
 * Rechnet einen Beispiel-Lauf (Trace-Objekt aus der JSON-Ausgabe) in den Akkumulator `acc` (newAcc) ein.
 * cfg = config aus der JSON-Ausgabe der exe.
 */
function analyseLife(t, cfg, acc) {
  const Z = cfg.zeitaufwand;
  const COST = { 0: Z.fuettern, 1: Z.spielen, 2: Z.baden, 3: Z.sauber, 4: Z.medizin, 5: Z.licht, 6: Z.betreuung, 7: Z.draufschauen, 8: Z.fuettern };
  const nSatt = cfg.auswertung.bedarf_satt, nSpass = cfg.auswertung.bedarf_spass, nHyg = cfg.auswertung.bedarf_hygiene;
  const uHunger = cfg.hp.verhungern_unter, uMuede = cfg.hp.muede_unter, uLw = cfg.hp.langeweile_unter;
  const uDreck = cfg.hygiene.dreckig_unter, poopTol = cfg.hygiene.haeufchen_toleranz;
  const schonAb = cfg.schlaf.schonzeit_ab, schonBis = cfg.schlaf.schonzeit_bis;
  const tb = cfg.tagesabschnitte;
  const len = t.len, ends = t.ends, startMin = t.startMin, startDow = t.startDow;
  const died = t.end === 'tod';
  const lastNeed = died ? len - 2 : len - 1;   // im Todes-Minute laufen die Bedarfs-Ereignisse nicht mehr

  const stageAt = i => { for (let s = 0; s < ends.length; s++) if (i < ends[s]) return s; return 5; };
  const ctxAt = i => {
    const abs = startMin + i, mod = abs % 1440, day = (abs - mod) / 1440, dow = (startDow + day) % 7;
    return { mod, we: dow >= 5 ? 1 : 0, schon: inWindow(mod, schonAb, schonBis) ? 1 : 0, kn: (mod < tb.morgen_ab || mod >= tb.nacht_ab) ? 1 : 0 };
  };

  const run = { ev: {}, mins: {} };
  STAGES.forEach(s => { run.ev[s] = {}; run.mins[s] = 0; });
  const events = [];   // { i, key, minutes }; Reihenfolge je Minute: Aktionen, dann Rest
  const add = (i, key, minutes) => events.push({ i, key, minutes: minutes || 0, ord: events.length });

  // Aktionen je Minute
  const medAt = new Set(), actMin = new Set();
  const abgabeMin = [];
  for (let q = 0; q < t.acts.length; q += 2) {
    const i = t.acts[q], code = t.acts[q + 1];
    if (code === 9) { add(i, 'n_zufallskrank'); continue; }
    if (code === 10) { add(i, 'geweckt'); continue; }
    if (code >= 0 && code <= 8) actMin.add(i);
    if (code === 4) medAt.add(i);
    let key;
    if (code === 6) {
      if ((t.state[i] & 7) === 3) { key = 'betr_abgabe'; abgabeMin.push(i); } else key = 'betr_abholen';
    } else key = CODE_KEY[code];
    if (!key) throw new Error('Unbekannter Aktionscode ' + code);
    add(i, key, COST[code]);
  }
  actMin.forEach(i => add(i, 'blicke'));

  // Haeufchen: Beginn, liegend je Minute (Beginn bis Entfernung einschliesslich)
  const poops = [];
  for (let q = 0; q < t.poops.length; q += 2) poops.push({ s: t.poops[q], e: t.poops[q + 1] });
  poops.sort((a, b) => a.s - b.s);
  poops.forEach(p => add(p.s, 'n_haeufchen'));

  // Minuten-Schleife (lebende Minuten): Bedarfe, Maengel, Schlaf, Betriebsart
  const startStage = ends[0];
  let lastMode = 0, pi = 0;
  const needOpen = [false, false, false, false, false], defPrev = [false, false, false, false, false];
  const active = [];     // liegende Haeufchen dieser Minute, nach Beginn sortiert (aeltestes zuerst)
  const tickInfo = [];   // je lebender Minute: { i, st, mode, c }
  for (let i = startStage; i < len; i++) {
    const st = stageAt(i);
    if (st < 1) continue;
    const c = ctxAt(i);
    // Betriebsart zu Minutenbeginn: Stand am Ende der Vorminute; Ei = wach (wie die fruehere JS-Auswertung; das Ende der
    // Betreuung nach betreuung.max_dauer zaehlt erst ab der Folgeminute als wach)
    let mode = i > 0 ? (t.state[i - 1] & 7) : 0;
    if (mode === 4) mode = 0;
    tickInfo.push({ i, st, mode, c });
    // liegende Haeufchen dieser Minute (Beginn <= i <= Entfernung)
    while (pi < poops.length && poops[pi].s <= i) active.push(poops[pi++]);
    for (let k = active.length - 1; k >= 0; k--) if (active[k].e < i) active.splice(k, 1);
    // Maengel (Schritt 4, vor den Kind-Aktionen; auch in der Todes-Minute)
    const def = [t.satt[i] < uHunger, t.fit[i] < uMuede, t.spass[i] < uLw, active.length > 0 && i - active[0].s >= poopTol, t.hyg[i] < uDreck];
    const DEF_KEY = ['m_verhungern', 'm_muede', 'm_langeweile', 'm_haeufchen', 'm_dreckig'];
    for (let k = 0; k < 5; k++) { if (def[k] && !defPrev[k]) add(i, DEF_KEY[k]); defPrev[k] = def[k]; }
    // Bedarfs-Ereignisse (Schritt 7)
    if (i <= lastNeed) {
      const sick = (t.state[i] & 16) !== 0, buff = (t.state[i] & 32) !== 0;
      const cond = [t.satt[i] < nSatt, t.spass[i] < nSpass, t.hyg[i] < nHyg, active.length > 0, sick && (!buff || medAt.has(i))];
      const NEED_KEY = ['n_hunger', 'n_langeweile', 'n_hygiene', 'n_haeufchen_phase', 'n_krank'];
      for (let k = 0; k < 5; k++) { if (cond[k] && !needOpen[k]) add(i, NEED_KEY[k]); needOpen[k] = cond[k]; }
    }
    if (mode !== lastMode) {
      if (mode === 1) add(i, 's_nachtschlaf'); else if (mode === 2) add(i, 's_nickerchen');
      lastMode = mode;
    }
  }

  // Ereignisse in Zeitreihenfolge einrechnen
  events.sort((a, b) => a.i - b.i || a.ord - b.ord);
  function rec1(key, minutes, st, i, c) {
    const cell = acc[st].keys[key];
    cell.n++; if (c.schon) cell.schon++; if (c.kn) cell.kn++; if (c.we) cell.we++;
    cell.min += minutes;
    (run.ev[st][key] = run.ev[st][key] || []).push(i);
  }
  events.forEach(e => {
    const st = stageAt(e.i);
    if (st < 1) return;
    const c = ctxAt(e.i);
    rec1(e.key, e.minutes, st, e.i, c);
    (SUM_OF[e.key] || []).forEach(s => rec1(s, e.minutes, st, e.i, c));
  });
  tickInfo.forEach(x => {
    const a = acc[x.st];
    a.mins++; run.mins[x.st]++;
    if (x.c.schon) a.schonMin++;
    if (x.c.kn) a.knMin++;
    if (x.c.we) a.weMin++;
    a.modeMin[x.mode]++;
  });
  // Lauf-Ende: Laeufe, Zeitpunkte, Abstaende, Lauf-Raten
  STAGES.forEach(s => {
    const m = run.mins[s];
    if (m > 0) acc[s].runsReached++;
    if (m >= ends[s] - ends[s - 1]) acc[s].runsComplete++;
    KEYS.forEach(k => {
      const list = run.ev[s][k] || [];
      const cell = acc[s].keys[k];
      let prev = null;
      list.forEach(tm => { if (prev === null || tm !== prev) cell.pts++; if (prev !== null && tm !== prev) cell.gaps.push(tm - prev); prev = tm; });
      if (m >= 360) cell.runRates.push(list.length / (m / 1440));
    });
  });
  return { died, aliveMinutes: tickInfo.length };
}

module.exports = { STAGES, STAGE_LABELS, ROWS, KEYS, LABEL, SOURCE, SUMS, newAcc, analyseLife, setConfig };
