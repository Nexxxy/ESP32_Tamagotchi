// Gemeinsame Bausteine fuer die Analysen unter helper/analysis/ (Node, nur Standardbibliothek).
//
//   loadSim({ instrument })  laedt den Pflege-Simulator (tools/html-helper/pflege_sim.html) in einen vm-Kontext
//                            und liefert { S, Y, htmlSha, instrumented }.
//                            instrument = true: Kopie des sim-core-Quelltexts IM SPEICHER mit Beobachtungs-Haken
//                            (A.h.*) an festen Stellen; die Datei selbst wird nie veraendert. Jeder Haken wird
//                            genau einmal ersetzt, sonst Abbruch (der Simulator wurde dann umgebaut).
//   loadConfig(S, Y, path)   Konfiguration aus YAML (mit Normalisierung) oder S.defaults()
//   parseArgs(argv, spec)    --name wert / --name=wert / --flag
//   Statistik: mean, quantile, fmt; Ausgabe: csvLine, mdTable, mkdirp
'use strict';

const fs = require('fs');
const path = require('path');
const vm = require('vm');
const crypto = require('crypto');

const ROOT = path.resolve(__dirname, '..', '..');
const SIM_HTML = path.join(ROOT, 'tools', 'html-helper', 'pflege_sim.html');
const SIM_YML = path.join(ROOT, 'tools', 'html-helper', 'sim-config.yml');

function block(html, id) {
  const re = new RegExp('^<script id="' + id + '">\\n([\\s\\S]*?)^</script>', 'm');
  const m = re.exec(html);
  if (!m) throw new Error('Skriptblock nicht gefunden: ' + id);
  return m[1];
}

/** Ersetzt `find` (genau ein Treffer) durch `repl(find)`. */
function patchOnce(src, find, repl, name) {
  const first = src.indexOf(find);
  if (first < 0 || src.indexOf(find, first + 1) >= 0) {
    throw new Error('Instrumentierung "' + name + '": Muster nicht genau einmal gefunden (Simulator umgebaut?)');
  }
  return src.slice(0, first) + repl + src.slice(first + find.length);
}

/**
 * Haken im sim-core (alle ueber A.h, nur wenn gesetzt). Gemeinsame Argumente "ctx": i, stage, mode, mod, schonWin, sec, we.
 *   A.h.spend(a, minutes, code, ctx)   Aktion des Kindes (code: 0-7 = ACTION_LABELS, 8 Kuchen)
 *   A.h.ev(name, ctx)                  'geweckt' | 'zufallskrank'
 *   A.h.poopDue(fed, mode, ctx)        Haeufchen-Uhr abgelaufen
 *   A.h.need(k, ctx)                   Bedarfs-Ereignis k (0-4, NEED_LABELS) beginnt
 *   A.h.def(defAct, ctx)               Mangel-Zustaende dieser Minute (5 Bool, CAUSE_LABELS)
 *   A.h.tick(ctx, lampOn)              jede lebende Minute ausserhalb des Eis (vor Moduswechsel der Minute)
 *   A.h.look(kind, ctx)                Blick des Kindes (0 normal, 1 Abgabe Betreuung, 2 Abend-Ritual)
 */
function instrumentSimCore(src) {
  const C = 'i, stage, mode, mod, schonWin, sec, we';
  src = patchOnce(src, 'A.kidAct[a] += minutes;',
    'A.kidAct[a] += minutes; if (A.h) A.h.spend(a, minutes, code === undefined ? a : code, ' + C + ');', 'spend');
  src = patchOnce(src, 'if (tr) tr.acts.push(i, 10);',
    'if (A.h) A.h.ev("geweckt", ' + C + '); if (tr) tr.acts.push(i, 10);', 'wake');
  src = patchOnce(src, 'if (tr) tr.acts.push(i, 9);',
    'if (A.h) A.h.ev("zufallskrank", ' + C + '); if (tr) tr.acts.push(i, 9);', 'zufallskrank');
  src = patchOnce(src, 'if (poopFed && mode !== 3) {',
    'if (A.h) A.h.poopDue(poopFed, mode, ' + C + '); if (poopFed && mode !== 3) {', 'poopDue');
  src = patchOnce(src, 'needOpen[k] = true; needStart[k] = i; needSi[k] = si;',
    'needOpen[k] = true; needStart[k] = i; needSi[k] = si; if (A.h) A.h.need(k, ' + C + ');', 'need');
  src = patchOnce(src, 'var anyDef = defAct[0]',
    'if (A.h) A.h.def(defAct, ' + C + '); var anyDef = defAct[0]', 'def');
  src = patchOnce(src, 'A.alive[si]++; A.aliveHour[hi]++; A.aliveStage[stage]++;',
    'A.alive[si]++; A.aliveHour[hi]++; A.aliveStage[stage]++; if (A.h) A.h.tick(' + C + ', lampOn);', 'tick');
  src = patchOnce(src, 'A.looks[si]++; A.looksStage[stage]++;',
    'A.looks[si]++; A.looksStage[stage]++; if (A.h) A.h.look(kind, ' + C + ');', 'look');
  return src;
}

function loadSim(opts) {
  opts = opts || {};
  const raw = fs.readFileSync(SIM_HTML, 'utf8');
  const html = raw.replace(/\r\n/g, '\n');
  const ctx = vm.createContext({ console });
  vm.runInContext(block(html, 'yaml-core'), ctx, { filename: 'yaml-core' });
  let core = block(html, 'sim-core');
  if (opts.instrument) core = instrumentSimCore(core);
  vm.runInContext(core, ctx, { filename: opts.instrument ? 'sim-core-instrumentiert' : 'sim-core' });
  return {
    S: ctx.PflegeSim, Y: ctx.MiniYaml, instrumented: !!opts.instrument,
    htmlSha: crypto.createHash('sha256').update(raw).digest('hex').slice(0, 12)
  };
}

/** cfgPath: null = Standardwerte des Simulators (S.defaults()); sonst YAML-Datei (normalisiert). */
function loadConfig(S, cfgPath) {
  if (!cfgPath) return { config: S.defaults(), warnings: [], source: 'S.defaults()' };
  const r = S.configFromYaml(fs.readFileSync(cfgPath, 'utf8'));
  if (r.errors.length) throw new Error('Konfigurationsfehler: ' + r.errors.join(' | '));
  return { config: r.config, warnings: r.warnings, source: cfgPath };
}

function parseArgs(argv, spec) {
  const out = {};
  Object.keys(spec).forEach(k => { out[k] = spec[k].def; });
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (!a.startsWith('--')) throw new Error('Unerwartetes Argument: ' + a);
    let k = a.slice(2), v;
    const eq = k.indexOf('=');
    if (eq >= 0) { v = k.slice(eq + 1); k = k.slice(0, eq); }
    if (!spec[k]) throw new Error('Unbekannte Option: --' + k);
    if (spec[k].flag) out[k] = true;
    else { if (v === undefined) v = argv[++i]; out[k] = spec[k].num ? Number(v) : v; }
  }
  return out;
}

function mean(a) { return a.length ? a.reduce((s, x) => s + x, 0) / a.length : null; }
function quantile(a, q) {
  if (!a.length) return null;
  const b = a.slice().sort((x, y) => x - y);
  const p = (b.length - 1) * q, lo = Math.floor(p), hi = Math.ceil(p);
  return b[lo] + (b[hi] - b[lo]) * (p - lo);
}
/** Zahl mit d Nachkommastellen, deutsches Komma; null/NaN -> "-". */
function fmt(v, d) {
  if (v === null || v === undefined || !isFinite(v)) return '-';
  return v.toFixed(d === undefined ? 1 : d).replace('.', ',');
}
function csvLine(cells) {
  return cells.map(c => {
    if (c === null || c === undefined) return '';
    const s = typeof c === 'number' ? String(c) : String(c);
    return /[;"\n]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s;
  }).join(';');
}
function mdTable(head, rows) {
  const esc = s => String(s).replace(/\|/g, '/');
  return ['| ' + head.map(esc).join(' | ') + ' |', '|' + head.map(() => '---').join('|') + '|']
    .concat(rows.map(r => '| ' + r.map(esc).join(' | ') + ' |')).join('\n') + '\n';
}
function mkdirp(p) { fs.mkdirSync(p, { recursive: true }); }

module.exports = {
  ROOT, SIM_HTML, SIM_YML, loadSim, loadConfig, parseArgs, mean, quantile, fmt, csvLine, mdTable, mkdirp
};
