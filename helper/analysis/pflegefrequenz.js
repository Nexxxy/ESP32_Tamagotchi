// Pflege-Frequenz: wie oft muss sich das Kind pro Tag um das Tier kuemmern, je Spieler-Profil, Lebensstufe, Aktion/Anlass.
//
// Aufruf (aus dem Projekt-Root):
//   node helper/analysis/pflegefrequenz.js [--profile aktiv,normal,faul] [--runs 100] [--seed 1]
//        [--level normal|schwer|ultra|0|1|2] [--config pfad.yml] [--out ordner] [--tag thema]
// Standard: S.defaults() des Simulators (= sim-config.yml, wird verglichen), Seed/Laeufe aus der Konfiguration (1 / 100),
// Stufe Normal. Ergebnis: helper/analysis/out/<JJJJ-MM-TT>-<tag>/ (tables.md, raw_counts.csv, intervals.csv, ...).
//
// Methode: Simulator-Kern wird im Speicher mit Beobachtungs-Haken versehen (common.js, Datei bleibt unveraendert) und
// je Lauf ohne Trace gerechnet; Selbstpruefung: identische Kennzahlen wie der Original-Kern und Uebereinstimmung der
// Haken-Summen mit den Aggregaten des Simulators (Minuten je Aktion, Blicke, Bedarfe, Lebensminuten je Stufe).
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');

const args = C.parseArgs(process.argv.slice(2), {
  profile: { def: 'aktiv,normal,faul' }, runs: { def: null, num: true }, seed: { def: null, num: true },
  level: { def: 'normal' }, config: { def: null }, out: { def: null }, tag: { def: 'pflegefrequenz' }
});

const t0 = Date.now();
const orig = C.loadSim({ instrument: false });
const inst = C.loadSim({ instrument: true });
const S = inst.S;

const cfgInfo = C.loadConfig(S, args.config);
const cfg = cfgInfo.config;
const LV = { normal: 0, schwer: 1, ultra: 2 };
const level = args.level in LV ? LV[args.level] : Number(args.level);
if (!(level >= 0 && level <= 2)) throw new Error('--level: normal|schwer|ultra|0|1|2');
S.setPath(cfg, 'schwierigkeit.stufe', level);
const N = args.runs || S.getPath(cfg, 'simulation.laeufe');
const SEED = args.seed || S.getPath(cfg, 'simulation.seed');
const profiles = args.profile.split(',').map(s => s.trim()).filter(Boolean);
profiles.forEach(p => { if (S.PROFILE_KEYS.indexOf(p) < 0) throw new Error('Unbekanntes Profil: ' + p); });

// Vergleich Standard-Konfiguration mit sim-config.yml (nur Hinweis)
let ymlEqualsDefaults = null;
try { ymlEqualsDefaults = S.configToYaml(S.defaults()) === fs.readFileSync(C.SIM_YML, 'utf8'); } catch (e) { /* egal */ }

const today = new Date().toISOString().slice(0, 10);
const outDir = args.out || path.join(C.ROOT, 'helper', 'analysis', 'out', today + '-' + args.tag);
C.mkdirp(outDir);

const STAGES = [1, 2, 3, 4, 5];
const SL = S.STAGE_LABELS;                 // Ei, Baby, Kind, Jugend, Erwachsen, Alt
const CODE = { fuettern: 0, spielen: 1, baden: 2, sauber: 3, medizin: 4, licht: 5, betreuung: 6, drauf: 7, kuchen: 8 };

// Zeilen: [schluessel, Gruppe, Bezeichnung, interner Name / Zuordnung im Simulator]
const ROWS = [
  ['fuettern', 'Aktion', 'Füttern Fisch/Knochen (je Portion)', 'spend(0), Code 0 „Füttern“; Satt +40 × Portion-Faktor der Stufe'],
  ['kuchen', 'Aktion', 'Kuchen (Ersatz fürs Spielen)', 'spend(0, …, Code 8) „Kuchen“; zählt in kidAct[0] mit Füttern'],
  ['fuettern_ges', 'Aktion', 'Füttern gesamt (Fisch + Kuchen)', 'kidAct[0] des Simulators'],
  ['spielen', 'Aktion', 'Spielen (je Runde)', 'spend(1), Code 1 „Spielen“; max. Runden je Blick laut Profil'],
  ['baden', 'Aktion', 'Baden', 'spend(2), Code 2 „Baden“'],
  ['sauber', 'Aktion', 'Sauber machen (je Häufchen)', 'spend(3), Code 3 „Sauber machen“; eine Aktion je weggeräumtem Häufchen'],
  ['medizin', 'Aktion', 'Medizin', 'spend(4), Code 4 „Medizin“'],
  ['licht', 'Aktion', 'Licht aus', 'spend(5), Code 5 „Licht“; Licht an gibt es als Kind-Aktion nicht (Lampe geht ab „Taghell ab“ automatisch an)'],
  ['betr_abgabe', 'Aktion', 'Betreuung: abgeben', 'spend(6) mit mode=3 (look(1)), Code 6 „Betreuung“'],
  ['betr_abholen', 'Aktion', 'Betreuung: abholen', 'spend(6) beim Verlassen mode 3, Code 6 „Betreuung“'],
  ['drauf', 'Aktion', 'Nur draufschauen (Blick ohne Aktion)', 'spend(7), Code 7 „Draufschauen“ (nur wenn der Blick sonst nichts kostet)'],
  ['blicke', 'Aktion', 'Blicke insgesamt (Besuche beim Tier)', 'look(): A.looks (normal + Abgabe + Abend-Ritual)'],
  ['geweckt', 'Aktion', 'Tier geweckt (Folge von Pflege bei Schlaf)', 'wake(), Trace-Code 10 „Geweckt“'],
  ['sum_alle', 'Summe', 'Summe Eingriffe (alle Aktionen außer Draufschauen)', 'Codes 0,8,1,2,3,4,5,6'],
  ['sum_kern', 'Summe', 'Summe Kernpflege (ohne Licht und Betreuung)', 'Codes 0,8,1,2,3,4'],
  ['sum_mit_drauf', 'Summe', 'Summe inkl. Draufschauen (= Minuten-Summe des Simulators)', 'Codes 0-8 (ohne Geweckt)'],
  ['n_haeufchen', 'Anlass', 'Häufchen erscheint', 'poops.push (Häufchen-Uhr abgelaufen, mind. 1 Mahlzeit seit letztem, nicht in Betreuung)'],
  ['n_haeufchen_aus', 'Anlass', 'Häufchen-Uhr abgelaufen, aber kein Häufchen (keine Mahlzeit)', 'poopFed=false bei Ablauf der Uhr'],
  ['n_haeufchen_betr', 'Anlass', 'Häufchen-Uhr abgelaufen in Betreuung (kein Häufchen)', 'poopFed=true, mode=3'],
  ['n_hunger', 'Anlass', 'Bedarf Hunger (Satt unter 50 beginnt)', 'needStep(0), Bedarfs-Ereignis „Hunger“'],
  ['n_langeweile', 'Anlass', 'Bedarf Langeweile (Spaß unter 60 beginnt)', 'needStep(1), „Langeweile“'],
  ['n_hygiene', 'Anlass', 'Bedarf Hygiene/dreckig (Hygiene unter 80 beginnt)', 'needStep(2), „Hygiene“'],
  ['n_haeufchen_phase', 'Anlass', 'Bedarf Häufchen (erstes Häufchen einer Phase liegt)', 'needStep(3), „Häufchen“; weitere Häufchen während offener Phase zählen nicht neu'],
  ['n_krank', 'Anlass', 'Bedarf Krank (krank ohne Heil-Buff beginnt)', 'needStep(4), „Krank“'],
  ['sum_bedarf', 'Summe', 'Summe Bedarfs-Ereignisse (Hunger+Langeweile+Hygiene+Häufchen-Phase+Krank)', '= eventsPerDay des Simulators'],
  ['n_zufallskrank', 'Anlass', 'Zufallskrankheit (HP-Schlag)', 'Trace-Code 9 „Zufallskrankheit“'],
  ['m_verhungern', 'Mangel', 'Mangel Verhungern (Satt unter 10 beginnt)', 'defAct[0] steigende Flanke (HP-Verlust-Ursache)'],
  ['m_muede', 'Mangel', 'Mangel Müdigkeit (Fitness unter 10 beginnt)', 'defAct[1]'],
  ['m_langeweile', 'Mangel', 'Mangel Langeweile (Spaß unter 10 beginnt)', 'defAct[2]'],
  ['m_haeufchen', 'Mangel', 'Mangel Häufchen (liegt ≥ 60 min)', 'defAct[3]'],
  ['m_dreckig', 'Mangel', 'Mangel Schmutz (Hygiene unter 20 beginnt)', 'defAct[4]'],
  ['s_nickerchen', 'Schlaf', 'Nickerchen beginnt (Tier müde, Fitness unter 40)', 'mode 0->2'],
  ['s_nachtschlaf', 'Schlaf', 'Nachtschlaf beginnt (Licht aus + Schonzeit)', 'mode ->1']
];
const KEYS = ROWS.map(r => r[0]);
const LABEL = {}; ROWS.forEach(r => { LABEL[r[0]] = r[2]; });
const SUMS = {
  sum_alle: ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin', 'licht', 'betr_abgabe', 'betr_abholen'],
  sum_kern: ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin'],
  sum_mit_drauf: ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin', 'licht', 'betr_abgabe', 'betr_abholen', 'drauf'],
  fuettern_ges: ['fuettern', 'kuchen'],
  sum_bedarf: ['n_hunger', 'n_langeweile', 'n_hygiene', 'n_haeufchen_phase', 'n_krank']
};
const SUM_OF = {};   // Einzelschluessel -> Summen, in die er eingeht
Object.keys(SUMS).forEach(s => SUMS[s].forEach(k => { (SUM_OF[k] = SUM_OF[k] || []).push(s); }));
const NEED_KEY = ['n_hunger', 'n_langeweile', 'n_hygiene', 'n_haeufchen_phase', 'n_krank'];
const DEF_KEY = ['m_verhungern', 'm_muede', 'm_langeweile', 'm_haeufchen', 'm_dreckig'];

function newCell() { return { n: 0, schon: 0, kn: 0, we: 0, min: 0, gaps: [], runRates: [], pts: 0 }; }
function newStageAcc() {
  const o = { runsReached: 0, runsComplete: 0, mins: 0, schonMin: 0, knMin: 0, weMin: 0, modeMin: [0, 0, 0, 0, 0], keys: {} };
  KEYS.forEach(k => { o.keys[k] = newCell(); });
  return o;
}

function analyseProfile(pk) {
  const K = S.compile(cfg, pk);
  const A = S.newAgg();
  const acc = {}; STAGES.forEach(s => { acc[s] = newStageAcc(); });
  let run = null;   // Lauf-Zustand

  function begin() {
    run = { ev: {}, mins: {}, lastMode: 0, prevDef: [false, false, false, false, false] };
    STAGES.forEach(s => { run.ev[s] = {}; run.mins[s] = 0; });
  }
  function rec1(key, minutes, st, i, mod, schonWin, sec, we) {
    const c = acc[st].keys[key];
    c.n++; if (schonWin) c.schon++; if (sec === 0) c.kn++; if (we) c.we++;
    c.min += minutes;
    (run.ev[st][key] = run.ev[st][key] || []).push(i);
  }
  function rec(key, minutes, st, i, mod, schonWin, sec, we) {
    rec1(key, minutes, st, i, mod, schonWin, sec, we);
    const sums = SUM_OF[key];
    if (sums) sums.forEach(s => rec1(s, minutes, st, i, mod, schonWin, sec, we));
  }
  function end() {
    STAGES.forEach(s => {
      const m = run.mins[s];
      if (m > 0) acc[s].runsReached++;
      if (m >= K.stageDur[s]) acc[s].runsComplete++;
      KEYS.forEach(k => {
        const list = run.ev[s][k] || [];
        const c = acc[s].keys[k];
        let prev = null;
        list.forEach(t => { if (prev === null || t !== prev) c.pts++; if (prev !== null && t !== prev) c.gaps.push(t - prev); prev = t; });
        if (m >= 360) c.runRates.push(list.length / (m / 1440));
      });
    });
  }

  const h = {
    spend(a, minutes, code, i, st, mode, mod, schonWin, sec, we) {
      if (st < 1) return;
      let key;
      if (code === 0) key = 'fuettern'; else if (code === 8) key = 'kuchen'; else if (code === 1) key = 'spielen';
      else if (code === 2) key = 'baden'; else if (code === 3) key = 'sauber'; else if (code === 4) key = 'medizin';
      else if (code === 5) key = 'licht'; else if (code === 6) key = mode === 3 ? 'betr_abgabe' : 'betr_abholen';
      else if (code === 7) key = 'drauf'; else throw new Error('Unbekannter Aktionscode ' + code);
      rec(key, minutes, st, i, mod, schonWin, sec, we);
    },
    ev(name, i, st, mode, mod, schonWin, sec, we) {
      rec(name === 'geweckt' ? 'geweckt' : 'n_zufallskrank', 0, st, i, mod, schonWin, sec, we);
    },
    need(k, i, st, mode, mod, schonWin, sec, we) { rec(NEED_KEY[k], 0, st, i, mod, schonWin, sec, we); },
    def(defAct, i, st, mode, mod, schonWin, sec, we) {
      for (let k = 0; k < 5; k++) {
        if (defAct[k] && !run.prevDef[k]) rec(DEF_KEY[k], 0, st, i, mod, schonWin, sec, we);
        run.prevDef[k] = !!defAct[k];
      }
    },
    tick(i, st, mode, mod, schonWin, sec, we, lampOn) {
      const a = acc[st];
      a.mins++; run.mins[st]++;
      if (schonWin) a.schonMin++;
      if (sec === 0) a.knMin++;
      if (we) a.weMin++;
      a.modeMin[mode]++;
      if (mode !== run.lastMode) {
        if (mode === 1) rec('s_nachtschlaf', 0, st, i, mod, schonWin, sec, we);
        else if (mode === 2) rec('s_nickerchen', 0, st, i, mod, schonWin, sec, we);
        run.lastMode = mode;
      }
    },
    look(kind, i, st, mode, mod, schonWin, sec, we) { rec('blicke', 0, st, i, mod, schonWin, sec, we); }
  };
  // poopDue: (fed, mode) vor dem ctx
  h.poopDue = function (fed, mode, i, st, mode2, mod, schonWin, sec, we) {
    const key = !fed ? 'n_haeufchen_aus' : (mode === 3 ? 'n_haeufchen_betr' : 'n_haeufchen');
    rec(key, 0, st, i, mod, schonWin, sec, we);
  };
  A.h = h;
  for (let r = 0; r < N; r++) {
    begin();
    S.runCompiled(K, S.seedFor(SEED, r), A, false);
    end();
  }
  A.h = null;

  // Referenz mit Original-Kern (ohne Haken)
  // (mit Trace: zaehlt zusaetzlich die Aktionscodes und Haeufchen je Stufe aus dem Beispiel-Lauf-Trace des Simulators)
  const Ko = orig.S.compile(cfg, pk), Ao = orig.S.newAgg();
  const trCnt = {}; STAGES.forEach(s => { trCnt[s] = { acts: {}, poops: 0 }; });
  for (let r = 0; r < N; r++) {
    const res = orig.S.runCompiled(Ko, orig.S.seedFor(SEED, r), Ao, true);
    const tr = res.trace;
    const stageAt = idx => { for (let s = 0; s < tr.ends.length; s++) if (idx < tr.ends[s]) return s; return 5; };
    for (let q = 0; q < tr.acts.length; q += 2) {
      const st = stageAt(tr.acts[q]);
      if (st < 1) continue;
      const code = tr.acts[q + 1];
      trCnt[st].acts[code] = (trCnt[st].acts[code] || 0) + 1;
    }
    for (let q = 0; q < tr.poops.length; q += 2) trCnt[stageAt(tr.poops[q])].poops++;
  }
  const sumInst = S.summarize(A), sumOrig = orig.S.summarize(Ao);
  const identical = JSON.stringify(sumInst) === JSON.stringify(sumOrig);

  // Selbstpruefung der Haken gegen die Simulator-Aggregate
  const checks = [];
  function chk(name, got, want) { checks.push({ name, got, want, ok: Math.abs(got - want) < 1e-6 }); }
  let aliveH = 0, looksH = 0, evH = 0, minH = 0;
  STAGES.forEach(s => {
    chk('Lebensminuten ' + SL[s], acc[s].mins, A.aliveStage[s]);
    chk('Blicke ' + SL[s], acc[s].keys.blicke.n, A.looksStage[s]);
    chk('Bedarfs-Ereignisse ' + SL[s], acc[s].keys.sum_bedarf.n, A.eventsStage[s]);
    minH += acc[s].keys.sum_mit_drauf.min;
  });
  chk('Aktionsminuten gesamt', minH, A.kidAct.reduce((x, y) => x + y, 0));
  const fz = STAGES.reduce((x, s) => x + acc[s].keys.fuettern_ges.min, 0);
  chk('Minuten Füttern (inkl. Kuchen)', fz, A.kidAct[0]);
  chk('Zufallskrankheiten', STAGES.reduce((x, s) => x + acc[s].keys.n_zufallskrank.n, 0), A.illness);
  // Anzahl je Aktionscode und Stufe gegen den Trace des Original-Kerns
  const byCode = { 0: ['fuettern'], 1: ['spielen'], 2: ['baden'], 3: ['sauber'], 4: ['medizin'], 5: ['licht'], 6: ['betr_abgabe', 'betr_abholen'],
    7: ['drauf'], 8: ['kuchen'], 9: ['n_zufallskrank'], 10: ['geweckt'] };
  STAGES.forEach(s => {
    Object.keys(byCode).forEach(code => {
      chk('Trace-Aktionen Code ' + code + ' ' + SL[s], byCode[code].reduce((x, k) => x + acc[s].keys[k].n, 0), trCnt[s].acts[code] || 0);
    });
    chk('Trace-Häufchen ' + SL[s], acc[s].keys.n_haeufchen.n, trCnt[s].poops);
  });
  return { pk, acc, A, summary: sumInst, identicalToOriginal: identical, checks, K };
}

// ----------------------------------------------------------------------------------------------------------------
const results = {};
profiles.forEach(pk => {
  const t = Date.now();
  results[pk] = analyseProfile(pk);
  console.error('Profil ' + pk + ': ' + N + ' Läufe, ' + ((Date.now() - t) / 1000).toFixed(1) + ' s, identisch zum Original-Kern: ' +
    results[pk].identicalToOriginal + ', Selbstprüfung ok: ' + results[pk].checks.every(c => c.ok));
});

// ---- Ausgabe ---------------------------------------------------------------------------------------------------
const f = C.fmt;
function rateCell(count, days) {
  if (!days) return '–';
  if (count === 0) return '0';
  const r = count / days, x = 24 / r;
  return f(r, r < 1 ? 2 : 1) + '/Tag (alle ' + f(x, x >= 100 ? 0 : 1) + ' h)';
}
function stageHead(r, s) {
  const a = r.acc[s];
  return SL[s] + ' (n=' + a.runsReached + ', ' + f(a.mins / 1440, 1) + ' Tage)';
}
const GROUPS = ['Aktion', 'Summe', 'Anlass', 'Mangel', 'Schlaf'];
const GROUP_TITLE = { Aktion: 'Spieler-Aktionen', Summe: 'Summen', Anlass: 'Anlässe / Bedarfe', Mangel: 'Mängel (HP-Verlust-Ursachen)', Schlaf: 'Schlaf des Tieres' };

let md = '';
md += '# Pflege-Frequenz – Tabellen\n\n';
md += 'Parameter: Läufe je Profil ' + N + ', Seed ' + SEED + ', Schwierigkeit ' + S.LEVEL_LABELS[level] + ', Konfiguration ' + cfgInfo.source +
  (ymlEqualsDefaults === null ? '' : ' (sim-config.yml == Standardwerte: ' + ymlEqualsDefaults + ')') + ', Simulator-Datei sha256 ' + inst.htmlSha +
  ', Startzeit ' + S.hhmm(S.getPath(cfg, 'simulation.start_uhrzeit')) + ' Wochentag ' + S.WEEKDAYS[S.getPath(cfg, 'simulation.start_wochentag')] + '.\n\n';
md += 'Zelle = Anzahl pro Tag (24 h Spielzeit, gepoolt: Summe der Ereignisse / Summe der in der Stufe verbrachten Tage aller Läufe, die die Stufe erreichen); in Klammern 24 h / Anzahl.\n\n';

profiles.forEach(pk => {
  const r = results[pk];
  const P = S.PROFILE_INFO[pk].name;
  md += '## Profil ' + P + '\n\n';
  md += 'Tod/Engel: ' + r.summary.deaths + ' Tode, ' + r.summary.angels + ' Engel von ' + r.summary.runs + ' Läufen; mittlere Lebensdauer ' + f(r.summary.lifeDays, 1) +
    ' Tage. Läufe, die die Stufe erreichen / komplett durchlaufen: ' +
    STAGES.map(s => SL[s] + ' ' + r.acc[s].runsReached + '/' + r.acc[s].runsComplete).join(', ') + '.\n\n';
  // Tabelle 1: Anzahl/Tag
  md += '### ' + P + ' – Anzahl pro Tag (alle X h)\n\n';
  const rows = [];
  GROUPS.forEach(g => {
    rows.push(['**' + GROUP_TITLE[g] + '**'].concat(STAGES.map(() => '')));
    ROWS.filter(x => x[1] === g).forEach(x => {
      rows.push([x[2]].concat(STAGES.map(s => rateCell(r.acc[s].keys[x[0]].n, r.acc[s].mins / 1440))));
    });
  });
  md += C.mdTable(['Zeile'].concat(STAGES.map(s => stageHead(r, s))), rows) + '\n';
  // Tabelle 2: Abstaende
  md += '### ' + P + ' – tatsächlicher Abstand zwischen zwei Ereignissen derselben Art innerhalb der Stufe (Stunden)\n\n';
  md += 'Zelle: Ø / Median / Min–Max (n Abstände). Abstände zwischen verschiedenen Minuten mit mind. einem Ereignis; mehrere Ereignisse in derselben Minute (z. B. zwei Portionen Füttern, zwei Spielrunden, mehrere Häufchen weggeräumt) zählen als ein Zeitpunkt.\n\n';
  const irows = [];
  ROWS.forEach(x => {
    irows.push([x[2]].concat(STAGES.map(s => {
      const g = r.acc[s].keys[x[0]].gaps;
      if (!g.length) return r.acc[s].keys[x[0]].n ? '(nur 1 Zeitpunkt)' : '–';
      const hrs = g.map(v => v / 60);
      return f(C.mean(hrs), 1) + ' / ' + f(C.quantile(hrs, 0.5), 1) + ' / ' + f(Math.min.apply(null, hrs), 1) + '–' + f(Math.max.apply(null, hrs), 1) + ' (n=' + g.length + ')';
    })));
  });
  md += C.mdTable(['Zeile'].concat(STAGES.map(s => SL[s])), irows) + '\n';
  // Zeitpunkte (verschiedene Minuten mit mind. einem Ereignis) je Tag
  md += '### ' + P + ' – Zeitpunkte pro Tag (verschiedene Minuten mit mindestens einem Ereignis der Zeile; Basis der Abstände)\n\n';
  md += C.mdTable(['Zeile'].concat(STAGES.map(s => SL[s])), ROWS.map(x => [x[2]].concat(STAGES.map(s => {
    const c = r.acc[s].keys[x[0]], d = r.acc[s].mins / 1440;
    return d ? f(c.pts / d, c.pts / d < 1 ? 2 : 1) : '–';
  })))) + '\n';
  // Tabelle 3: Minuten je Tag
  md += '### ' + P + ' – Pflegezeit (Minuten pro Tag, Zeitaufwand laut Konfiguration)\n\n';
  const mrows = [];
  ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin', 'licht', 'betr_abgabe', 'betr_abholen', 'drauf', 'sum_alle', 'sum_mit_drauf'].forEach(k => {
    mrows.push([LABEL[k]].concat(STAGES.map(s => f(r.acc[s].keys[k].min / (r.acc[s].mins / 1440), 1))));
  });
  md += C.mdTable(['Zeile (min/Tag)'].concat(STAGES.map(s => SL[s])), mrows) + '\n';
  // Tabelle 4: Schonzeit vs ausserhalb
  md += '### ' + P + ' – Verteilung Schonzeit (' + S.hhmm(S.getPath(cfg, 'schlaf.schonzeit_ab')) + '–' + S.hhmm(S.getPath(cfg, 'schlaf.schonzeit_bis')) + ') vs. außerhalb\n\n';
  md += 'Zelle: Anzahl/Tag in der Schonzeit | Anzahl/Tag außerhalb | Anteil der Ereignisse in der Schonzeit. Zeitanteil der Schonzeit an der Stufenzeit: ' +
    STAGES.map(s => SL[s] + ' ' + f(100 * r.acc[s].schonMin / r.acc[s].mins, 1) + ' %').join(', ') + '.\n\n';
  const nrows = [];
  ROWS.forEach(x => {
    if (x[0] === 'drauf' || x[0] === 'blicke' || GROUPS.indexOf(x[1]) < 0) return;
    nrows.push([x[2]].concat(STAGES.map(s => {
      const c = r.acc[s].keys[x[0]], d = r.acc[s].mins / 1440;
      if (!c.n) return '0 | 0 | –';
      return f(c.schon / d, 2) + ' | ' + f((c.n - c.schon) / d, 2) + ' | ' + f(100 * c.schon / c.n, 0) + ' %';
    })));
  });
  md += C.mdTable(['Zeile'].concat(STAGES.map(s => SL[s])), nrows) + '\n';
  // Tabelle 5: Takt/Wachzeit des Simulators
  md += '### ' + P + ' – Zeitbasis und Kennzahlen des Simulators je Stufe\n\n';
  const trows = [
    ['Läufe, die die Stufe erreichen'].concat(STAGES.map(s => r.acc[s].runsReached)),
    ['Läufe, die die Stufe komplett durchlaufen'].concat(STAGES.map(s => r.acc[s].runsComplete)),
    ['Konfigurierte Dauer [h]'].concat(STAGES.map(s => f(r.K.stageDur[s] / 60, 0))),
    ['Tatsächlich verbrachte Zeit, gepoolt [Tage]'].concat(STAGES.map(s => f(r.acc[s].mins / 1440, 2))),
    ['Ø Tage je erreichendem Lauf'].concat(STAGES.map(s => r.acc[s].runsReached ? f(r.acc[s].mins / 1440 / r.acc[s].runsReached, 2) : '–')),
    ['Zeit wach / Nachtschlaf / Nickerchen / Betreuung [% der Stufenzeit]'].concat(STAGES.map(s => {
      const m = r.acc[s].modeMin, t = r.acc[s].mins;
      return [0, 1, 2, 3].map(q => f(100 * m[q] / t, 0)).join(' / ');
    })),
    ['Anteil Werktage (Mo–Fr) an der Stufenzeit [%]'].concat(STAGES.map(s => f(100 * (1 - r.acc[s].weMin / r.acc[s].mins), 0))),
    ['Simulator „Wach-Zeit am Tag“ [h/Tag]'].concat(STAGES.map(s => f(r.summary.stages[s - 1].awakeHoursPerDay, 1))),
    ['Simulator Takt Aktionen in Wach-Zeit am Tag [min]'].concat(STAGES.map(s => f(r.summary.stages[s - 1].actEvery, 0))),
    ['Simulator Takt Bedarfe in Wach-Zeit am Tag [min]'].concat(STAGES.map(s => f(r.summary.stages[s - 1].needEvery, 0))),
    ['Simulator minPerDay (alle Aktionen inkl. Draufschauen)'].concat(STAGES.map(s => f(r.summary.stages[s - 1].minPerDay, 1))),
    ['Simulator eventsPerDay (Bedarfe)'].concat(STAGES.map(s => f(r.summary.stages[s - 1].eventsPerDay, 2))),
    ['Simulator looksPerDay (Blicke)'].concat(STAGES.map(s => f(r.summary.stages[s - 1].looksPerDay, 2)))
  ];
  md += C.mdTable(['Kennzahl'].concat(STAGES.map(s => SL[s])), trows) + '\n';
  // Selbstpruefung
  md += '### ' + P + ' – Selbstprüfung\n\n';
  md += 'Instrumentierter Kern liefert identische Kennzahlen (summarize) wie der Original-Kern: **' + r.identicalToOriginal + '**. Haken-Summen == Simulator-Aggregate: **' +
    r.checks.every(c => c.ok) + '** (' + r.checks.length + ' Prüfungen' + (r.checks.every(c => c.ok) ? '' : '; Abweichungen: ' + r.checks.filter(c => !c.ok).map(c => c.name + ' ' + c.got + ' != ' + c.want).join('; ')) + ').\n\n';
});

// Zuordnung
md += '## Zuordnung der Zeilen zu Simulator-Namen\n\n';
md += C.mdTable(['Zeile', 'Gruppe', 'Simulator / Definition'], ROWS.map(x => [x[2], x[1], x[3]]));
fs.writeFileSync(path.join(outDir, 'tables.md'), md);

// CSV
const hdr = ['profil', 'stufe', 'schluessel', 'bezeichnung', 'gruppe', 'laeufe_erreicht', 'laeufe_komplett', 'tage', 'anzahl', 'pro_tag', 'alle_h',
  'anzahl_schonzeit', 'anzahl_ausserhalb_schonzeit', 'anzahl_kindnacht_20_0630', 'anzahl_wochenende', 'anzahl_werktag', 'tage_schonzeit', 'tage_werktag', 'tage_wochenende',
  'minuten', 'min_pro_tag', 'lauf_rate_p10', 'lauf_rate_median', 'lauf_rate_p90', 'lauf_rate_n', 'zeitpunkte', 'zeitpunkte_pro_tag'];
let csv = C.csvLine(hdr) + '\n';
let icsv = C.csvLine(['profil', 'stufe', 'schluessel', 'bezeichnung', 'n_abstaende', 'mittel_h', 'median_h', 'min_h', 'max_h', 'p10_h', 'p90_h']) + '\n';
let dcsv = C.csvLine(['profil', 'stufe', 'laeufe_erreicht', 'laeufe_komplett', 'minuten', 'tage', 'min_schonzeit', 'min_kindnacht', 'min_wochenende', 'min_wach', 'min_nachtschlaf', 'min_nickerchen', 'min_betreuung']) + '\n';
profiles.forEach(pk => {
  const r = results[pk];
  STAGES.forEach(s => {
    const a = r.acc[s], d = a.mins / 1440;
    dcsv += C.csvLine([pk, SL[s], a.runsReached, a.runsComplete, a.mins, d.toFixed(4), a.schonMin, a.knMin, a.weMin, a.modeMin[0], a.modeMin[1], a.modeMin[2], a.modeMin[3]]) + '\n';
    ROWS.forEach(x => {
      const k = x[0], c = a.keys[k];
      const rr = c.runRates;
      csv += C.csvLine([pk, SL[s], k, x[2], x[1], a.runsReached, a.runsComplete, d.toFixed(4), c.n, d ? (c.n / d).toFixed(4) : '', c.n ? (24 / (c.n / d)).toFixed(3) : '',
        c.schon, c.n - c.schon, c.kn, c.we, c.n - c.we, (a.schonMin / 1440).toFixed(4), ((a.mins - a.weMin) / 1440).toFixed(4), (a.weMin / 1440).toFixed(4),
        c.min, d ? (c.min / d).toFixed(3) : '',
        rr.length ? C.quantile(rr, 0.1).toFixed(3) : '', rr.length ? C.quantile(rr, 0.5).toFixed(3) : '', rr.length ? C.quantile(rr, 0.9).toFixed(3) : '', rr.length, c.pts, d ? (c.pts / d).toFixed(4) : '']) + '\n';
      const g = c.gaps.map(v => v / 60);
      icsv += C.csvLine([pk, SL[s], k, x[2], g.length, g.length ? C.mean(g).toFixed(3) : '', g.length ? C.quantile(g, 0.5).toFixed(3) : '',
        g.length ? Math.min.apply(null, g).toFixed(3) : '', g.length ? Math.max.apply(null, g).toFixed(3) : '', g.length ? C.quantile(g, 0.1).toFixed(3) : '', g.length ? C.quantile(g, 0.9).toFixed(3) : '']) + '\n';
    });
  });
});
fs.writeFileSync(path.join(outDir, 'raw_counts.csv'), csv);
fs.writeFileSync(path.join(outDir, 'intervals.csv'), icsv);
fs.writeFileSync(path.join(outDir, 'denominators.csv'), dcsv);
fs.writeFileSync(path.join(outDir, 'params.json'), JSON.stringify({
  runs: N, seed: SEED, level: S.LEVEL_LABELS[level], profiles, config: cfgInfo.source, configWarnings: cfgInfo.warnings,
  ymlEqualsDefaults, simHtmlSha: inst.htmlSha, configHash: S.configHash(cfg), seconds: (Date.now() - t0) / 1000,
  selfcheck: profiles.reduce((o, pk) => { o[pk] = { identicalToOriginal: results[pk].identicalToOriginal, checks: results[pk].checks }; return o; }, {})
}, null, 2));
console.error('Fertig in ' + ((Date.now() - t0) / 1000).toFixed(1) + ' s -> ' + outDir);
console.log(outDir);
