// Pflege-Frequenz: wie oft muss sich das Kind pro Tag um das Tier kuemmern, je Spieler-Profil, Lebensstufe, Aktion/Anlass.
//
// Aufruf (aus dem Projekt-Root; vorher .\bz.ps1 build //tools/sim:pflege_sim):
//   node helper/analysis/pflegefrequenz.js [--profile aktiv,normal,faul] [--runs 100] [--seed 1] [--level normal|schwer|ultra|0|1|2]
//        [--config pfad.yml] [--set pfad=wert]... [--source agg|trace|both] [--lives N] [--exe pfad] [--out ordner] [--tag thema]
//
// Quellen (beide aus pflege_sim.exe, Standard: both):
//   agg    EIN Aufruf mit --agg: Rohdaten-Aggregat ueber alle Laeufe (exakt, alle N Laeufe des Seeds). Enthaelt je Stufe nur
//          Lebensminuten, Blicke, Bedarfe (Summe), Pflegeminuten (Summe) und Wach-Kennzahlen; je Aktion nur Minuten ueber alle
//          Stufen. Anzahl je Aktion = Minuten / Zeitaufwand (abgeleitet), nicht je Stufe.
//   trace  N Aufrufe (Seed, Seed+1, ... Seed+lives-1) mit je 10 Laeufen; verwendet wird der Beispiel-Lauf (Lauf 0) jedes
//          Aufrufs und daraus pro Minute alles rekonstruiert (pflegetrace.js). Das sind ANDERE Leben als die N Laeufe des
//          Seeds (die exe liefert Minuten-Reihen nur fuer Lauf 0 und den ersten Todes-Lauf, Seed ist auf 1-9999 und Laeufe
//          auf mind. 10 geklemmt). --lives 1 = exakt Lauf 0 von --seed.
// Ergebnis: helper/analysis/out/<JJJJ-MM-TT>-<tag>/ (tables.md, raw_counts.csv, intervals.csv, denominators.csv, agg_stage.csv,
// agg_total.csv, params.json).
'use strict';

const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const C = require('./common');
const T = require('./pflegetrace');

const args = C.parseArgs(process.argv.slice(2), {
  profile: { def: 'aktiv,normal,faul' }, runs: { def: null, num: true }, seed: { def: null, num: true }, level: { def: 'normal' },
  config: { def: null }, set: { multi: true }, source: { def: 'both' }, lives: { def: null, num: true }, exe: { def: null },
  out: { def: null }, tag: { def: 'pflegefrequenz' }
});
if (['agg', 'trace', 'both'].indexOf(args.source) < 0) throw new Error('--source: agg|trace|both');
const LV = { normal: 0, schwer: 1, ultra: 2 };
const levelArg = args.level in LV ? LV[args.level] : Number(args.level);
if (!(levelArg >= 0 && levelArg <= 2)) throw new Error('--level: normal|schwer|ultra|0|1|2');

const t0 = Date.now();
const exe = C.findExe(args.exe);
const exeBuf = fs.readFileSync(exe);
const exeSha = crypto.createHash('sha256').update(exeBuf).digest('hex').slice(0, 12);
const profiles = args.profile.split(',').map(s => s.trim()).filter(Boolean);
const base = { config: args.config, runs: args.runs, seed: args.seed, level: levelArg, profile: profiles.join(','), sets: args.set };

// ---- 1. Aggregat (alle Laeufe) -------------------------------------------------------------------------------------
const main = C.runSim(exe, C.simArgs(Object.assign({}, base, { agg: true, noTrace: true })));
const J = main.json;
if (J.errors.length) throw new Error('Fehler der exe: ' + J.errors.join(' | '));
J.warnings.forEach(w => console.error('Hinweis der exe: ' + w));
const cfg = J.config;
T.setConfig(cfg);   // Schwellen in den Zeilenbezeichnungen aus der Konfiguration der exe
const N = cfg.simulation.laeufe, SEED = cfg.simulation.seed;
const LEVEL = cfg.schwierigkeit.stufe;
const LEVEL_LABELS = ['Normal', 'Schwer', 'Ultra'];
console.error('Aggregat: ' + N + ' Läufe je Profil, ' + main.ms + ' ms (exe ' + exe + ', sha ' + exeSha + ')');
const byProfile = {};
profiles.forEach(pk => { byProfile[pk] = J.byLevel[String(LEVEL)][pk]; });

const today = new Date().toISOString().slice(0, 10);
const outDir = args.out || path.join(C.ROOT, 'helper', 'analysis', 'out', today + '-' + args.tag);
C.mkdirp(outDir);
const f = C.fmt;
const STAGES = T.STAGES, SL = T.STAGE_LABELS;
const PNAME = pk => cfg.profile[pk].name;

// ---- 2. Trace-Lebensläufe -----------------------------------------------------------------------------------------
let traceAcc = null, lives = 0, traceMs = 0;
const lifeInfo = {};
if (args.source !== 'agg') {
  lives = args.lives || N;
  if (SEED + lives - 1 > 9999) throw new Error('Seed + Lebenszahl überschreitet 9999 (Klemmung der exe): --seed/--lives anpassen');
  traceAcc = {}; profiles.forEach(pk => { traceAcc[pk] = T.newAcc(); lifeInfo[pk] = { lives: 0, died: 0, aliveMinutes: 0 }; });
  const tt = Date.now();
  for (let k = 0; k < lives; k++) {
    const r = C.runSim(exe, C.simArgs(Object.assign({}, base, { runs: 10, seed: SEED + k })));
    if (r.json.errors.length) throw new Error('Fehler der exe (Seed ' + (SEED + k) + '): ' + r.json.errors.join(' | '));
    profiles.forEach(pk => {
      const tr = r.json.byLevel[String(LEVEL)][pk].traces.first;
      const info = T.analyseLife(tr, r.json.config, traceAcc[pk]);
      lifeInfo[pk].lives++; if (info.died) lifeInfo[pk].died++; lifeInfo[pk].aliveMinutes += info.aliveMinutes;
    });
    if ((k + 1) % 10 === 0 || k + 1 === lives) console.error('Trace-Läufe: ' + (k + 1) + '/' + lives + ', ' + ((Date.now() - tt) / 1000).toFixed(1) + ' s');
  }
  traceMs = Date.now() - tt;
}

// ---- 3. Aggregat-Tabellen (exakt) ---------------------------------------------------------------------------------
const Z = cfg.zeitaufwand;
const ACT = [  // Index in kidAct, Bezeichnung, Zeitaufwand je Aktion, enthaltene Zeilen
  ['Füttern gesamt (Fisch + Kuchen)', Z.fuettern], ['Spielen (je Runde)', Z.spielen], ['Baden', Z.baden], ['Sauber machen (je Häufchen)', Z.sauber],
  ['Medizin', Z.medizin], ['Licht', Z.licht], ['Betreuung (abgeben + abholen)', Z.betreuung], ['Nur draufschauen', Z.draufschauen]
];
const NEED = ['Hunger', 'Langeweile', 'Hygiene', 'Häufchen-Phase', 'Krank'];
const aggStage = {}, aggTotal = {};
profiles.forEach(pk => {
  const P = byProfile[pk], A = P.agg, S = P.summary;
  const reached = {}, complete = {}, deaths = {};
  let alive = A.runs;
  STAGES.forEach(s => { reached[s] = alive; deaths[s] = A.deathStage[s]; alive -= A.deathStage[s]; complete[s] = alive; });
  aggStage[pk] = STAGES.map(s => {
    const days = A.aliveStage[s] / 1440;
    return {
      stufe: SL[s], reached: reached[s], complete: complete[s], deaths: deaths[s], days, mins: A.aliveStage[s],
      looks: A.looksStage[s], events: A.eventsStage[s], kid: A.kidStage[s],
      looksPD: days ? A.looksStage[s] / days : null, eventsPD: days ? A.eventsStage[s] / days : null, kidPD: days ? A.kidStage[s] / days : null,
      awakeH: S.stages[s - 1].awakeHoursPerDay, actEvery: S.stages[s - 1].actEvery, needEvery: S.stages[s - 1].needEvery,
      dayMin: A.dayMinStage[s], dayAct: A.dayActStage[s], dayEv: A.dayEvStage[s]
    };
  });
  const days = A.alive.reduce((x, y) => x + y, 0) / 1440;
  aggTotal[pk] = {
    runs: A.runs, deaths: A.deaths, angels: A.angels, lifeDays: S.lifeDays, aliveDays: days, illness: A.illness,
    acts: ACT.map((a, k) => ({ name: a[0], cost: a[1], minutes: A.kidAct[k], minPD: A.kidAct[k] / days, count: a[1] > 0 ? A.kidAct[k] / a[1] : null, countPD: a[1] > 0 ? A.kidAct[k] / a[1] / days : null })),
    needs: NEED.map((n, k) => ({ name: n, count: A.eventsKind[k], perDay: A.eventsKind[k] / days })),
    looks: A.looks.reduce((x, y) => x + y, 0), events: A.events.reduce((x, y) => x + y, 0), kidMinutes: A.kidAct.reduce((x, y) => x + y, 0),
    aloneMin: A.aloneMin, lightNights: A.lightNights
  };
});

// ---- 4. Ausgabe ---------------------------------------------------------------------------------------------------
function rateCell(count, days) {
  if (!days) return '–';
  if (count === 0) return '0';
  const r = count / days, x = 24 / r;
  return f(r, r < 1 ? 2 : 1) + '/Tag (alle ' + f(x, x >= 100 ? 0 : 1) + ' h)';
}
const rowLabel = k => T.LABEL[k] + (T.SOURCE[k] === 'N' ? ' (Näherung)' : '');
const GROUPS = ['Aktion', 'Summe', 'Anlass', 'Mangel', 'Schlaf'];
const GROUP_TITLE = { Aktion: 'Spieler-Aktionen', Summe: 'Summen', Anlass: 'Anlässe / Bedarfe', Mangel: 'Mängel (HP-Verlust-Ursachen)', Schlaf: 'Schlaf des Tieres' };

let md = '# Pflege-Frequenz – Tabellen (pflege_sim.exe)\n\n';
md += 'Parameter: Läufe je Profil ' + N + ', Seed ' + SEED + ', Schwierigkeit ' + LEVEL_LABELS[LEVEL] + ', Konfiguration ' + (args.config || 'Standardwerte der exe') +
  (args.set.length ? ' + ' + args.set.join(', ') : '') + ', exe sha256 ' + exeSha + ', Summary-Hash ' + J.hashes[String(LEVEL)] + ', Startzeit ' +
  String(Math.floor(cfg.simulation.start_uhrzeit / 60)).padStart(2, '0') + ':' + String(cfg.simulation.start_uhrzeit % 60).padStart(2, '0') + ' Wochentag ' +
  ['Mo', 'Di', 'Mi', 'Do', 'Fr', 'Sa', 'So'][cfg.simulation.start_wochentag] + '.\n\n';

// Teil A: exakt aus dem Aggregat
md += '# Teil A – exakt aus dem Rohdaten-Aggregat (alle ' + N + ' Läufe des Seeds)\n\n';
md += 'Je Stufe liefert die exe nur: Lebensminuten, Blicke, Bedarfs-Ereignisse (Summe), Pflegeminuten (Summe, inkl. Draufschauen) und die Wach-Kennzahlen. Anzahl je Aktion und Stufe ist im Aggregat nicht enthalten.\n\n';
profiles.forEach(pk => {
  const a = aggStage[pk], g = aggTotal[pk];
  md += '## Profil ' + PNAME(pk) + '\n\n';
  md += 'Tod/Engel: ' + g.deaths + ' Tode, ' + g.angels + ' Engel von ' + g.runs + ' Läufen; mittlere Lebensdauer ' + f(g.lifeDays, 1) + ' Tage.\n\n';
  md += '### ' + PNAME(pk) + ' – je Stufe\n\n';
  md += C.mdTable(['Kennzahl'].concat(STAGES.map((s, k) => SL[s])), [
    ['Läufe, die die Stufe erreichen (abgeleitet: Läufe − Tode früherer Stufen)'].concat(a.map(x => x.reached)),
    ['Läufe, die die Stufe komplett durchlaufen (abgeleitet)'].concat(a.map(x => x.complete)),
    ['Tode in der Stufe'].concat(a.map(x => x.deaths)),
    ['Gepoolte Zeit [Tage]'].concat(a.map(x => f(x.days, 2))),
    ['Ø Tage je erreichendem Lauf (abgeleitet)'].concat(a.map(x => x.reached ? f(x.days / x.reached, 2) : '–')),
    ['Blicke pro Tag'].concat(a.map(x => rateCell(x.looks, x.days))),
    ['Bedarfs-Ereignisse pro Tag (Hunger+Langeweile+Hygiene+Häufchen-Phase+Krank)'].concat(a.map(x => rateCell(x.events, x.days))),
    ['Pflegezeit inkl. Draufschauen [min/Tag]'].concat(a.map(x => f(x.kidPD, 1))),
    ['Wach-Zeit am Tag [h/Tag]'].concat(a.map(x => f(x.awakeH, 1))),
    ['Takt Aktionen in Wach-Zeit am Tag [min]'].concat(a.map(x => f(x.actEvery, 0))),
    ['Takt Bedarfe in Wach-Zeit am Tag [min]'].concat(a.map(x => f(x.needEvery, 0)))
  ]) + '\n';
  md += '### ' + PNAME(pk) + ' – über alle Stufen (Anzahl = Minuten / Zeitaufwand der Aktion, abgeleitet)\n\n';
  md += 'Lebenszeit gepoolt: ' + f(g.aliveDays, 2) + ' Tage.\n\n';
  md += C.mdTable(['Aktion', 'Zeitaufwand [min]', 'Minuten gesamt', 'Minuten/Tag', 'Anzahl gesamt (abgeleitet)', 'Anzahl/Tag (abgeleitet)'],
    g.acts.map(x => [x.name, f(x.cost, 2), f(x.minutes, 1), f(x.minPD, 2), x.count === null ? '–' : f(x.count, 1), x.countPD === null ? '–' : f(x.countPD, 3)])) + '\n';
  md += C.mdTable(['Bedarfs-Ereignis', 'Anzahl gesamt', 'pro Tag'], g.needs.map(x => [x.name, f(x.count, 0), f(x.perDay, 3)]).concat(
    [['Zufallskrankheiten (HP-Schlag)', f(g.illness, 0), f(g.illness / g.aliveDays, 3)], ['Blicke gesamt', f(g.looks, 0), f(g.looks / g.aliveDays, 3)]])) + '\n';
});

// Teil B: Trace-Stichprobe
if (traceAcc) {
  md += '# Teil B – aus Beispiel-Läufen rekonstruiert (' + lives + ' Leben je Profil, Seeds ' + SEED + '–' + (SEED + lives - 1) + ', jeweils Lauf 0)\n\n';
  md += 'ACHTUNG: Das sind andere Leben als die ' + N + ' Läufe des Seeds ' + SEED + ' in Teil A (die exe liefert Minuten-Reihen nur für Lauf 0); Abweichungen zu Teil A sind Stichprobenstreuung. Zeilen mit „(Näherung)“: aus Minutenend-Werten abgeleitet, siehe pflegetrace.js; „n/a“: im Trace nicht enthalten.\n\n';
  md += 'Zelle = Anzahl pro Tag (24 h Spielzeit, gepoolt: Summe der Ereignisse / Summe der in der Stufe verbrachten Tage aller Leben, die die Stufe erreichen); in Klammern 24 h / Anzahl.\n\n';
  profiles.forEach(pk => {
    const acc = traceAcc[pk], P = PNAME(pk);
    const head = s => SL[s] + ' (n=' + acc[s].runsReached + ', ' + f(acc[s].mins / 1440, 1) + ' Tage)';
    md += '## Profil ' + P + ' (Trace)\n\n';
    md += 'Leben: ' + lifeInfo[pk].lives + ', davon Tod: ' + lifeInfo[pk].died + '. Leben, die die Stufe erreichen / komplett durchlaufen: ' +
      STAGES.map(s => SL[s] + ' ' + acc[s].runsReached + '/' + acc[s].runsComplete).join(', ') + '.\n\n';
    md += '### ' + P + ' – Anzahl pro Tag (alle X h)\n\n';
    const rows = [];
    GROUPS.forEach(g => {
      rows.push(['**' + GROUP_TITLE[g] + '**'].concat(STAGES.map(() => '')));
      T.ROWS.filter(x => x[1] === g).forEach(x => {
        rows.push([rowLabel(x[0])].concat(STAGES.map(s => T.SOURCE[x[0]] === 'X' ? 'n/a' : rateCell(acc[s].keys[x[0]].n, acc[s].mins / 1440))));
      });
    });
    md += C.mdTable(['Zeile'].concat(STAGES.map(head)), rows) + '\n';
    md += '### ' + P + ' – tatsächlicher Abstand zwischen zwei Ereignissen derselben Art innerhalb der Stufe (Stunden)\n\n';
    md += 'Zelle: Ø / Median / Min–Max (n Abstände). Mehrere Ereignisse in derselben Minute zählen als ein Zeitpunkt.\n\n';
    md += C.mdTable(['Zeile'].concat(STAGES.map(s => SL[s])), T.ROWS.map(x => [rowLabel(x[0])].concat(STAGES.map(s => {
      if (T.SOURCE[x[0]] === 'X') return 'n/a';
      const c = acc[s].keys[x[0]], g = c.gaps;
      if (!g.length) return c.n ? '(nur 1 Zeitpunkt)' : '–';
      const hrs = g.map(v => v / 60);
      return f(C.mean(hrs), 1) + ' / ' + f(C.quantile(hrs, 0.5), 1) + ' / ' + f(Math.min.apply(null, hrs), 1) + '–' + f(Math.max.apply(null, hrs), 1) + ' (n=' + g.length + ')';
    })))) + '\n';
    md += '### ' + P + ' – Pflegezeit (Minuten pro Tag, Zeitaufwand laut Konfiguration)\n\n';
    md += C.mdTable(['Zeile (min/Tag)'].concat(STAGES.map(s => SL[s])),
      ['fuettern', 'kuchen', 'spielen', 'baden', 'sauber', 'medizin', 'licht', 'betr_abgabe', 'betr_abholen', 'drauf', 'sum_alle', 'sum_mit_drauf']
        .map(k => [T.LABEL[k]].concat(STAGES.map(s => f(acc[s].keys[k].min / (acc[s].mins / 1440), 1))))) + '\n';
    md += '### ' + P + ' – Verteilung Schonzeit (' + Math.floor(cfg.schlaf.schonzeit_ab / 60) + ':' + String(cfg.schlaf.schonzeit_ab % 60).padStart(2, '0') + '–' +
      Math.floor(cfg.schlaf.schonzeit_bis / 60) + ':' + String(cfg.schlaf.schonzeit_bis % 60).padStart(2, '0') + ') vs. außerhalb\n\n';
    md += 'Zelle: Anzahl/Tag in der Schonzeit | Anzahl/Tag außerhalb | Anteil der Ereignisse in der Schonzeit. Zeitanteil der Schonzeit an der Stufenzeit: ' +
      STAGES.map(s => SL[s] + ' ' + f(100 * acc[s].schonMin / acc[s].mins, 1) + ' %').join(', ') + '.\n\n';
    md += C.mdTable(['Zeile'].concat(STAGES.map(s => SL[s])), T.ROWS.filter(x => x[0] !== 'drauf' && x[0] !== 'blicke' && T.SOURCE[x[0]] !== 'X').map(x =>
      [rowLabel(x[0])].concat(STAGES.map(s => {
        const c = acc[s].keys[x[0]], d = acc[s].mins / 1440;
        if (!c.n) return '0 | 0 | –';
        return f(c.schon / d, 2) + ' | ' + f((c.n - c.schon) / d, 2) + ' | ' + f(100 * c.schon / c.n, 0) + ' %';
      })))) + '\n';
    md += '### ' + P + ' – Zeitbasis je Stufe (Trace)\n\n';
    md += C.mdTable(['Kennzahl'].concat(STAGES.map(s => SL[s])), [
      ['Leben, die die Stufe erreichen'].concat(STAGES.map(s => acc[s].runsReached)),
      ['Leben, die die Stufe komplett durchlaufen'].concat(STAGES.map(s => acc[s].runsComplete)),
      ['Tatsächlich verbrachte Zeit, gepoolt [Tage]'].concat(STAGES.map(s => f(acc[s].mins / 1440, 2))),
      ['Zeit wach / Nachtschlaf / Nickerchen / Betreuung [% der Stufenzeit]'].concat(STAGES.map(s => [0, 1, 2, 3].map(q => f(100 * acc[s].modeMin[q] / acc[s].mins, 0)).join(' / '))),
      ['Anteil Werktage (Mo–Fr) an der Stufenzeit [%]'].concat(STAGES.map(s => f(100 * (1 - acc[s].weMin / acc[s].mins), 0)))
    ]) + '\n';
  });
}
md += '## Zuordnung der Zeilen (Teil B)\n\n';
md += C.mdTable(['Zeile', 'Gruppe', 'Definition im Trace', 'Quelle (E exakt, N Näherung, X nicht ableitbar)'], T.ROWS.map(x => [x[2], x[1], x[3], x[4]]));
fs.writeFileSync(path.join(outDir, 'tables.md'), md);

// CSV (Teil B im Format des frueheren pflegefrequenz.js)
if (traceAcc) {
  const hdr = ['profil', 'stufe', 'schluessel', 'bezeichnung', 'gruppe', 'laeufe_erreicht', 'laeufe_komplett', 'tage', 'anzahl', 'pro_tag', 'alle_h',
    'anzahl_schonzeit', 'anzahl_ausserhalb_schonzeit', 'anzahl_kindnacht_20_0630', 'anzahl_wochenende', 'anzahl_werktag', 'tage_schonzeit', 'tage_werktag', 'tage_wochenende',
    'minuten', 'min_pro_tag', 'lauf_rate_p10', 'lauf_rate_median', 'lauf_rate_p90', 'lauf_rate_n', 'zeitpunkte', 'zeitpunkte_pro_tag', 'quelle'];
  let csv = C.csvLine(hdr) + '\n';
  let icsv = C.csvLine(['profil', 'stufe', 'schluessel', 'bezeichnung', 'n_abstaende', 'mittel_h', 'median_h', 'min_h', 'max_h', 'p10_h', 'p90_h']) + '\n';
  let dcsv = C.csvLine(['profil', 'stufe', 'laeufe_erreicht', 'laeufe_komplett', 'minuten', 'tage', 'min_schonzeit', 'min_kindnacht', 'min_wochenende', 'min_wach', 'min_nachtschlaf', 'min_nickerchen', 'min_betreuung']) + '\n';
  profiles.forEach(pk => {
    STAGES.forEach(s => {
      const a = traceAcc[pk][s], d = a.mins / 1440;
      dcsv += C.csvLine([pk, SL[s], a.runsReached, a.runsComplete, a.mins, d.toFixed(4), a.schonMin, a.knMin, a.weMin, a.modeMin[0], a.modeMin[1], a.modeMin[2], a.modeMin[3]]) + '\n';
      T.ROWS.forEach(x => {
        const k = x[0], c = a.keys[k], rr = c.runRates;
        csv += C.csvLine([pk, SL[s], k, x[2], x[1], a.runsReached, a.runsComplete, d.toFixed(4), c.n, d ? (c.n / d).toFixed(4) : '', c.n ? (24 / (c.n / d)).toFixed(3) : '',
          c.schon, c.n - c.schon, c.kn, c.we, c.n - c.we, (a.schonMin / 1440).toFixed(4), ((a.mins - a.weMin) / 1440).toFixed(4), (a.weMin / 1440).toFixed(4),
          c.min, d ? (c.min / d).toFixed(3) : '',
          rr.length ? C.quantile(rr, 0.1).toFixed(3) : '', rr.length ? C.quantile(rr, 0.5).toFixed(3) : '', rr.length ? C.quantile(rr, 0.9).toFixed(3) : '', rr.length, c.pts, d ? (c.pts / d).toFixed(4) : '', x[4]]) + '\n';
        const g = c.gaps.map(v => v / 60);
        icsv += C.csvLine([pk, SL[s], k, x[2], g.length, g.length ? C.mean(g).toFixed(3) : '', g.length ? C.quantile(g, 0.5).toFixed(3) : '',
          g.length ? Math.min.apply(null, g).toFixed(3) : '', g.length ? Math.max.apply(null, g).toFixed(3) : '', g.length ? C.quantile(g, 0.1).toFixed(3) : '', g.length ? C.quantile(g, 0.9).toFixed(3) : '']) + '\n';
      });
    });
  });
  fs.writeFileSync(path.join(outDir, 'raw_counts.csv'), csv);
  fs.writeFileSync(path.join(outDir, 'intervals.csv'), icsv);
  fs.writeFileSync(path.join(outDir, 'denominators.csv'), dcsv);
}
// CSV Teil A
let scsv = C.csvLine(['profil', 'stufe', 'laeufe_erreicht', 'laeufe_komplett', 'tode_in_stufe', 'minuten', 'tage', 'blicke', 'blicke_pro_tag', 'bedarfe', 'bedarfe_pro_tag',
  'pflegeminuten', 'pflegemin_pro_tag', 'wach_h_pro_tag', 'takt_aktion_min', 'takt_bedarf_min', 'wach_minuten', 'aktionen_wach', 'bedarfe_wach']) + '\n';
let tcsv = C.csvLine(['profil', 'kennzahl', 'zeitaufwand', 'minuten_gesamt', 'minuten_pro_tag', 'anzahl_gesamt', 'anzahl_pro_tag']) + '\n';
profiles.forEach(pk => {
  aggStage[pk].forEach(x => {
    scsv += C.csvLine([pk, x.stufe, x.reached, x.complete, x.deaths, x.mins, x.days.toFixed(4), x.looks, x.looksPD === null ? '' : x.looksPD.toFixed(4), x.events,
      x.eventsPD === null ? '' : x.eventsPD.toFixed(4), x.kid, x.kidPD === null ? '' : x.kidPD.toFixed(4), x.awakeH === null ? '' : x.awakeH.toFixed(4),
      x.actEvery === null ? '' : x.actEvery.toFixed(4), x.needEvery === null ? '' : x.needEvery.toFixed(4), x.dayMin, x.dayAct, x.dayEv]) + '\n';
  });
  aggTotal[pk].acts.forEach(x => {
    tcsv += C.csvLine([pk, x.name, x.cost, x.minutes, x.minPD.toFixed(4), x.count === null ? '' : x.count.toFixed(2), x.countPD === null ? '' : x.countPD.toFixed(4)]) + '\n';
  });
  aggTotal[pk].needs.forEach(x => { tcsv += C.csvLine([pk, 'Bedarf ' + x.name, '', '', '', x.count, x.perDay.toFixed(4)]) + '\n'; });
  tcsv += C.csvLine([pk, 'Zufallskrankheiten', '', '', '', aggTotal[pk].illness, (aggTotal[pk].illness / aggTotal[pk].aliveDays).toFixed(4)]) + '\n';
});
fs.writeFileSync(path.join(outDir, 'agg_stage.csv'), scsv);
fs.writeFileSync(path.join(outDir, 'agg_total.csv'), tcsv);
fs.writeFileSync(path.join(outDir, 'params.json'), JSON.stringify({
  source: args.source, runs: N, seed: SEED, level: LEVEL_LABELS[LEVEL], profiles, config: args.config || 'Standardwerte der exe', sets: args.set,
  configWarnings: J.warnings, exe, exeSha, summaryHash: J.hashes, lives, liveSeeds: traceAcc ? [SEED, SEED + lives - 1] : null, lifeInfo,
  msAgg: main.ms, msTrace: traceMs, seconds: (Date.now() - t0) / 1000
}, null, 2));
console.error('Fertig in ' + ((Date.now() - t0) / 1000).toFixed(1) + ' s -> ' + outDir);
console.log(outDir);
