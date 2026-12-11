// Gemeinsame Bausteine fuer die Analysen unter helper/analysis/ (Node, nur Standardbibliothek).
//
// Der Pflege-Simulator ist seit S6 das C++-Programm pflege_sim.exe (tools/sim). Die Analysen rufen es als Prozess auf
// und werten sein JSON aus; der JS-Kern in pflege_sim.html wird nicht mehr geladen.
//
//   findExe(explicit)            Pfad zu pflege_sim.exe: --exe > Umgebungsvariable PFLEGE_SIM_EXE > Cache
//                                (helper/analysis/out/.exe-path) > "bz cquery" + "bz info execution_root"
//   runSim(exe, args)            ruft pflege_sim.exe mit "--json -" auf und liefert { json, stderr, ms }
//   simArgs(opts)                Kommandozeile fuer pflege_sim.exe aus { config, runs, seed, level, profile, sets }
//   parseArgs(argv, spec)        --name wert / --name=wert / --flag (spec[k].multi: mehrfach -> Liste)
//   Statistik: mean, quantile, fmt; Ausgabe: csvLine, mdTable, mkdirp, readCsv
'use strict';

const fs = require('fs');
const path = require('path');
const cp = require('child_process');

const ROOT = path.resolve(__dirname, '..', '..');
const SIM_YML = path.join(ROOT, 'tools', 'html-helper', 'sim-config.yml');
const EXE_CACHE = path.join(__dirname, 'out', '.exe-path');   // out/ ist git-ignoriert
const EXE_TARGET = '//tools/sim:pflege_sim';

function viaBazel() {
  const bz = path.join(ROOT, 'bz.ps1');
  let lastErr = '';
  for (const shell of ['pwsh', 'powershell']) {
    const run = args => cp.spawnSync(shell, ['-NoProfile', '-File', bz].concat(args), { cwd: ROOT, encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'] });
    const q = run(['cquery', '--output=files', EXE_TARGET]);
    if (q.error) { lastErr = String(q.error); continue; }
    const rel = (q.stdout || '').split(/\r?\n/).map(s => s.trim()).filter(s => /pflege_sim\.exe$/.test(s))[0];
    const i = run(['info', 'execution_root']);
    const root = (i.stdout || '').split(/\r?\n/).map(s => s.trim()).filter(Boolean).pop();
    if (rel && root) return path.resolve(root, rel);
    lastErr = (q.stderr || '') + (i.stderr || '');
  }
  throw new Error('pflege_sim.exe nicht gefunden. Erst bauen: .\\bz.ps1 build ' + EXE_TARGET + ' (' + lastErr.trim().slice(0, 300) + ')');
}

function findExe(explicit) {
  const cand = explicit || process.env.PFLEGE_SIM_EXE;
  if (cand) {
    if (!fs.existsSync(cand)) throw new Error('pflege_sim.exe nicht gefunden: ' + cand);
    return path.resolve(cand);
  }
  try {
    const c = fs.readFileSync(EXE_CACHE, 'utf8').trim();
    if (c && fs.existsSync(c)) return c;
  } catch (e) { /* kein Cache */ }
  const p = viaBazel();
  if (!fs.existsSync(p)) throw new Error('pflege_sim.exe fehlt: ' + p + ' - erst bauen: .\\bz.ps1 build ' + EXE_TARGET);
  fs.mkdirSync(path.dirname(EXE_CACHE), { recursive: true });
  fs.writeFileSync(EXE_CACHE, p);
  return p;
}

/** opts: { config, runs, seed, level, profile (Komma-Liste), sets (Liste "pfad=wert"), agg (bool), noTrace (bool) } */
function simArgs(opts) {
  const a = [];
  if (opts.config) a.push('--config', opts.config);
  if (opts.runs !== undefined && opts.runs !== null) a.push('--runs', String(opts.runs));
  if (opts.seed !== undefined && opts.seed !== null) a.push('--seed', String(opts.seed));
  if (opts.level !== undefined && opts.level !== null) a.push('--level', String(opts.level));
  if (opts.profile) a.push('--profile', opts.profile);
  (opts.sets || []).forEach(s => a.push('--set', s));
  if (opts.agg) a.push('--agg');
  if (opts.noTrace) a.push('--no-trace');
  return a;
}

function runSim(exe, args) {
  const t = Date.now();
  const r = cp.spawnSync(exe, args.concat(['--json', '-', '--quiet']), { cwd: ROOT, encoding: 'utf8', maxBuffer: 2 * 1024 * 1024 * 1024, stdio: ['ignore', 'pipe', 'pipe'] });
  if (r.error) throw new Error('pflege_sim.exe nicht startbar: ' + r.error);
  if (r.status !== 0) {
    throw new Error('pflege_sim.exe Exit-Code ' + r.status + (r.status === 2 ? ' (Konfigurationsfehler)' : '') +
      ': ' + (r.stderr || '').trim().slice(0, 500));
  }
  let json;
  try { json = JSON.parse(r.stdout); } catch (e) { throw new Error('JSON der exe nicht lesbar: ' + e.message); }
  return { json, stderr: r.stderr || '', ms: Date.now() - t };
}

function parseArgs(argv, spec) {
  const out = {};
  Object.keys(spec).forEach(k => { out[k] = spec[k].multi ? [] : spec[k].def; });
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (!a.startsWith('--')) throw new Error('Unerwartetes Argument: ' + a);
    let k = a.slice(2), v;
    const eq = k.indexOf('=');
    if (eq >= 0) { v = k.slice(eq + 1); k = k.slice(0, eq); }
    if (!spec[k]) throw new Error('Unbekannte Option: --' + k);
    if (spec[k].flag) out[k] = true;
    else {
      if (v === undefined) v = argv[++i];
      if (spec[k].multi) out[k].push(v);
      else out[k] = spec[k].num ? Number(v) : v;
    }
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
    const s = String(c);
    return /[;"\n]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s;
  }).join(';');
}
function mdTable(head, rows) {
  const esc = s => String(s).replace(/\|/g, '/');
  return ['| ' + head.map(esc).join(' | ') + ' |', '|' + head.map(() => '---').join('|') + '|']
    .concat(rows.map(r => '| ' + r.map(esc).join(' | ') + ' |')).join('\n') + '\n';
}
function mkdirp(p) { fs.mkdirSync(p, { recursive: true }); }
/** CSV mit Trenner ";" (ohne Anfuehrungszeichen-Sonderfaelle ausser "..."), liefert Liste von Objekten. */
function readCsv(file) {
  const lines = fs.readFileSync(file, 'utf8').split(/\r?\n/).filter(Boolean);
  const split = l => {
    const out = []; let cur = '', q = false;
    for (let i = 0; i < l.length; i++) {
      const c = l[i];
      if (q) { if (c === '"') { if (l[i + 1] === '"') { cur += '"'; i++; } else q = false; } else cur += c; }
      else if (c === '"') q = true; else if (c === ';') { out.push(cur); cur = ''; } else cur += c;
    }
    out.push(cur); return out;
  };
  const head = split(lines[0]);
  return lines.slice(1).map(l => { const c = split(l), o = {}; head.forEach((h, i) => { o[h] = c[i]; }); return o; });
}

module.exports = {
  ROOT, SIM_YML, findExe, simArgs, runSim, parseArgs, mean, quantile, fmt, csvLine, mdTable, mkdirp, readCsv
};
