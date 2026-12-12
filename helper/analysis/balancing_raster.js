// E4 "Auf Ziele stellen": Raster ueber schwierigkeit.<stufe>.hp_verlust (und abbau) ausgehend von Paket G, je Stufe einzeln.
//
//   node helper/analysis/balancing_raster.js [--levels normal,schwer,ultra] [--mf 25,15,40] [--runs 300] [--seed 1] [--tol 2]
//        [--base G|E0|G0] [--ext] [--fine 5] [--coarse 10] [--tag balancing] [--out ordner] [--force] [--exe pfad]
// --grid wide   Raster Runde 2: je Stufe hp_verlust 50-220 x abbau 50-140; --base <Varianten-Id> (R1, R1kid, ...); --mf base = Faktor der Basis.
// --ext   zusaetzlich hp_verlust 50-(Obergrenze) und abbau 50-90 (Schema-Untergrenze 50); ohne --ext nur der angeforderte Bereich.
// --base  G = ALT + Paket G, E0 = Standard (Standardwerte der exe = Paket A; dann gilt --mf nicht), G0 = ALT + Paket G mit
//         hp.medizin_modus=0 (Zusatz); oder eine Varianten-Id aus balancing.js (A, U_K0, R1, ALT, ...).
// "Standard-Abbau" der Stufe (DEFAB) wird aus der Konfiguration gelesen, die die exe mit den Basis-Sets ausgibt (nicht hart verdrahtet;
// steht auch in raster_params.json als defAbbau).
//
// Raster (Standard; --fine = Schritt bei Standard-Abbau, --coarse = Schritt bei den uebrigen Abbau-Werten):
//   normal  hp_verlust 70-130; abbau nur der Standard-Abbau (nicht variiert)
//   schwer  hp_verlust 100-220; Standard-Abbau (Schritt fine) sowie 100/110/120/130 (Schritt coarse)
//   ultra   hp_verlust 120-280; Standard-Abbau (Schritt fine) sowie 100/110/120/130/140 (Schritt coarse)
// Ziel = Sterberate des Profils "normal" (Normal 5 %, Schwer 25 %, Ultra 46 %) +- tol Prozentpunkte.
// Ausgabe: raster_<stufe>.csv (alle Zeilen, alle Profile), raster_<stufe>_pivot.md, treffer.md (Treffer + aktiv/faul), raw_raster/*.json.gz
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');

const opt = C.parseArgs(process.argv.slice(2), {
  levels: { def: 'normal,schwer,ultra' }, mf: { def: '25,15,40' }, runs: { def: 300, num: true }, seed: { def: 1, num: true },
  tol: { def: 2, num: true }, base: { def: 'G' }, fine: { def: 5, num: true }, coarse: { def: 10, num: true },
  out: { def: '' }, tag: { def: 'balancing' }, force: { flag: true }, exe: { def: '' }, ext: { flag: true }, grid: { def: '' }
});
const t0 = Date.now();
const exe = C.findExe(opt.exe || undefined);
const hash = B.exeHash(exe);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
const rawDir = path.join(outDir, 'raw_raster');
C.mkdirp(rawDir);
const f = C.fmt;
// --base: G = Paket G | E0 = Standardwerte | G0 = Paket G mit hp.medizin_modus=0 (Zusatz)
// --base kann auch eine Varianten-Id aus balancing.js sein (z. B. R1, R1kid); --mf base = hp.mittel_faktor der Basis nicht ueberschreiben
// Paket G / G0 sind Deltas auf ALT (Werte vor dem Balancing); E0 = Standard (Standardwerte der exe = Paket A), dann keine Sets.
const base = opt.base === 'E0' ? [] : opt.base === 'G0' ? B.ALT.concat(B.PAKET_G, ['hp.medizin_modus=0']) : B.VARIANTS[opt.base] ? B.VARIANTS[opt.base].sets : B.ALT.concat(B.PAKET_G);
// Standard-Abbau je Stufe = Wert der Konfiguration, die die exe mit den Basis-Sets ausgibt (config.schwierigkeit.<stufe>.abbau); nichts hart verdrahtet.
const DEFAB = (() => {
  const j = C.runSim(exe, C.simArgs({ runs: 1, seed: 1, level: 'alle', profile: 'normal', sets: base })).json;
  const o = {};
  B.LEVELS.forEach(L => { o[L] = j.config.schwierigkeit[L].abbau; });
  return o;
})();
const baseMf = (() => { const m = base.filter(s => s.startsWith('hp.mittel_faktor=')).pop(); return m ? Number(m.split('=')[1]) : 25; })();
// req = angeforderter Bereich (hp_verlust und abbau); alles darunter bis zur Schema-Untergrenze 50 ist Erweiterung (--ext), Spalte "req" im CSV
const EXT_ABBAU = [50, 60, 70, 80, 90];
const OTHER = { normal: [], schwer: [100, 110, 120, 130], ultra: [100, 110, 120, 130, 140] };   // weitere Abbau-Werte des Standard-Rasters (ausser dem Standard-Abbau)
const HPREQ = { normal: [70, 130], schwer: [100, 220], ultra: [120, 280] }, HPMAX = { normal: 130, schwer: 220, ultra: 280 };
const SPEC = {};
B.LEVELS.forEach(L => {
  const oth = OTHER[L].filter(a => a !== DEFAB[L]);
  SPEC[L] = { req: { hp: HPREQ[L], abbau: [DEFAB[L]].concat(oth) }, hp: [50, HPMAX[L]], abbau: [[DEFAB[L], 'fine']].concat(oth.map(a => [a, 'coarse']), EXT_ABBAU.filter(a => a !== DEFAB[L] && !oth.includes(a)).map(a => [a, 'coarse'])) };
});
// --grid wide: je Stufe hp_verlust 50-220 und abbau 50-140 (Schritt coarse, beim Standard-Abbau der Stufe Schritt fine); "req" = ganzes Raster
if (opt.grid === 'wide') {
  Object.keys(SPEC).forEach(L => {
    const abs = [50, 60, 70, 80, 90, 100, 110, 120, 130, 140].filter(a => a !== DEFAB[L]);
    SPEC[L] = { req: { hp: [50, 220], abbau: abs.concat([DEFAB[L]]) }, hp: [50, 220], abbau: [[DEFAB[L], 'fine']].concat(abs.map(a => [a, 'coarse'])) };
  });
} else if (!opt.ext) Object.values(SPEC).forEach(s => { s.hp = s.req.hp.slice(); s.abbau = s.abbau.filter(([a]) => s.req.abbau.includes(a)); });
const levels = opt.levels.split(',');
const mfs = opt.mf === 'base' ? [baseMf] : opt.mf.split(',').map(Number);   // mf = Wert fuer die Anzeige; bei "base" wird nichts ueberschrieben
console.log('exe ' + hash + ', Basis ' + opt.base + ', Stufen ' + levels + ', mittel_faktor ' + mfs + ', Läufe ' + opt.runs + ', Seed ' + opt.seed);

const all = {};   // level -> rows
let nRuns = 0, nCached = 0, simMs = 0;
levels.forEach(L => {
  const spec = SPEC[L], lvl = B.LEVELS.indexOf(L);
  const rows = all[L] = [];
  mfs.forEach(mf => spec.abbau.forEach(([ab, grain]) => {
    const step = grain === 'fine' ? opt.fine : opt.coarse;
    for (let hv = spec.hp[0]; hv <= spec.hp[1]; hv += step) {
      const sets = base.concat(opt.base === 'E0' || opt.mf === 'base' ? [] : ['hp.mittel_faktor=' + mf], ['schwierigkeit.' + L + '.hp_verlust=' + hv, 'schwierigkeit.' + L + '.abbau=' + ab]);
      const id = L + '_mf' + mf + '_a' + ab + '_h' + hv;
      const r = B.runVariant({ exe, id, sets, level: L, runs: opt.runs, seed: opt.seed, rawDir, force: opt.force, hash });
      nRuns++; if (r.cached) nCached++; else simMs += r.ms;
      const q = spec.req;
      const row = { level: L, mf, abbau: ab, hp_verlust: hv, req: hv >= q.hp[0] && hv <= q.hp[1] && q.abbau.includes(ab) ? 1 : 0 };
      B.PROFILES.forEach(p => { row[p] = B.metrics(r.json, lvl, p); });
      rows.push(row);
    }
  }));
  console.log('  ' + L + ': ' + rows.length + ' Kombinationen (bisher ' + (Date.now() - t0) + ' ms)');
});

// CSV je Stufe
const COLS = ['deathRate', 'angels', 'lifeMean', 'lifeMedian', 'minPerDay', 'looksPerDay', 'actionsPerDay', 'illnessPerLife'];
levels.forEach(L => {
  const head = ['level', 'mittel_faktor', 'abbau', 'hp_verlust', 'req'];
  B.PROFILES.forEach(p => COLS.forEach(c => head.push(p + '_' + c)));
  B.PROFILES.forEach(p => B.CAUSES.forEach(c => head.push(p + '_tod_' + c)));
  const lines = [C.csvLine(head)];
  all[L].forEach(r => {
    const cells = [r.level, r.mf, r.abbau, r.hp_verlust, r.req];
    B.PROFILES.forEach(p => COLS.forEach(c => cells.push(String(r[p][c]).replace('.', ','))));
    B.PROFILES.forEach(p => B.CAUSES.forEach(c => cells.push(r[p]['cause_' + c])));
    lines.push(C.csvLine(cells));
  });
  fs.writeFileSync(path.join(outDir, 'raster_' + L + '.csv'), lines.join('\n') + '\n');
});

// Pivot je Stufe und mittel_faktor: Zeilen hp_verlust, Spalten abbau, Zelle = Sterberate Profil normal (a/n/f dahinter in Datei raster_*.csv)
let piv = '# Raster E4: Sterberate % je Profil (aktiv / normal / faul)\n\nBasis ' + opt.base + ', Läufe ' + opt.runs + ', Seed ' + opt.seed + '. Treffer = Profil normal innerhalb Ziel +- ' + opt.tol + ' Pkt. (fett).\n\n';
levels.forEach(L => {
  mfs.forEach(mf => {
    const rows = all[L].filter(r => r.mf === mf);
    const abs = [...new Set(rows.map(r => r.abbau))];
    const hvs = [...new Set(rows.map(r => r.hp_verlust))].sort((a, b) => a - b);
    piv += '## ' + L + ', mittel_faktor ' + mf + ' (Ziel normal ' + B.TARGET[L] + ' %)\n\n';
    piv += C.mdTable(['hp_verlust'].concat(abs.map(a => 'abbau ' + a)), hvs.map(h => [h].concat(abs.map(a => {
      const r = rows.find(x => x.abbau === a && x.hp_verlust === h);
      if (!r) return '';
      const s = [r.aktiv, r.normal, r.faul].map(m => f(m.deathRate, 1)).join(' / ');
      return Math.abs(r.normal.deathRate - B.TARGET[L]) <= opt.tol ? '**' + s + '**' : s;
    })))) + '\n';
  });
});
fs.writeFileSync(path.join(outDir, 'raster_pivot.md'), piv);

// Treffer
let hit = '# E4 Treffer: Profil normal innerhalb Ziel +- ' + opt.tol + ' Pkt.\n\nBasis ' + opt.base + ', Läufe ' + opt.runs + ', Seed ' + opt.seed + '. Zellen je Profil aktiv / normal / faul.\n\n';
let nHit = 0;
const HH = ['mittel_faktor', 'abbau', 'hp_verlust', 'angefordert', 'Sterberate % a/n/f', 'Engel a/n/f', 'Leben Mittel d a/n/f', 'Leben Median d a/n/f', 'Pflege-min/Tag a/n/f', 'Aktionen/Tag a/n/f', 'Todesursachen normal V/M/L/H/S', 'Todesursachen faul V/M/L/H/S', 'Krankheiten/Leben a/n/f'];
levels.forEach(L => {
  const rows = all[L].filter(r => Math.abs(r.normal.deathRate - B.TARGET[L]) <= opt.tol);
  nHit += rows.length;
  hit += '## ' + L + ' (Ziel ' + B.TARGET[L] + ' %): ' + rows.length + ' Treffer von ' + all[L].length + ' Kombinationen\n\n';
  const tri = (r, fn) => [r.aktiv, r.normal, r.faul].map(fn).join(' / ');
  hit += C.mdTable(HH, rows.map(r => [r.mf, r.abbau, r.hp_verlust, r.req ? 'ja' : 'Erweiterung', tri(r, m => f(m.deathRate, 1)), tri(r, m => m.angels), tri(r, m => f(m.lifeMean, 1)), tri(r, m => f(m.lifeMedian, 1)),
    tri(r, m => f(m.minPerDay, 1)), tri(r, m => f(m.actionsPerDay, 1)), B.CAUSES.map(c => r.normal['cause_' + c]).join('/'), B.CAUSES.map(c => r.faul['cause_' + c]).join('/'),
    tri(r, m => f(m.illnessPerLife, 2))])) + '\n';
});
fs.writeFileSync(path.join(outDir, 'treffer.md'), hit);
fs.writeFileSync(path.join(outDir, 'raster_params.json'), JSON.stringify({ script: 'helper/analysis/balancing_raster.js', date, exe, exeSha256: hash, options: opt, baseSets: base, defAbbau: DEFAB, nRuns, nCached, simMs, totalMs: Date.now() - t0, spec: SPEC }, null, 1));
console.log('Treffer gesamt ' + nHit + ', ' + nRuns + ' Läufe (' + nCached + ' aus Cache), Rechenzeit der exe ' + simMs + ' ms, gesamt ' + (Date.now() - t0) + ' ms -> ' + outDir);
