// Trace-Kennzahlen der Balancing-Runde (nicht im Aggregat der exe): Anteil der Lebenszeit mit HP < Schwelle und
// Haeufchen beim ersten Blick des Tages.
//
//   node helper/analysis/balancing_trace.js --variants E0,E3_G [--lives 100] [--seed 1] [--thr own|80,60,50]
//        [--out ordner] [--tag balancing] [--exe pfad]
//
// Quelle: traces.first (Lauf 0) von pflege_sim.exe; je Aufruf --runs 10 --seed <s> --level alle -> 9 Beispiel-Leben (3 Stufen x 3
// Profile). Seeds seed..seed+lives-1 ergeben `lives` Leben je Stufe x Profil. Das sind ANDERE Leben als die N Laeufe des Seeds
// (seedFor hasht Seed und Laufnummer). Definitionen:
//   HP-Anteil     Minuten mit hp[i] < Schwelle / Lebensminuten (ab Ende des Eis bis Lebensende, einschliesslich Schlaf und Betreuung;
//                 Todes-Minute mit HP 0 eingerechnet), gepoolt ueber alle Leben; "own" = aktionen.spielen_ab_hp der Variante.
//   Erster Blick  erste Minute eines Kalendertags mit Aktionscode 0-8 (Aktion oder Draufschauen, auch Abgabe/Abholung) im Abschnitt
//                 "morgen_ab" <= Minute des Tages < "nacht_ab" (der Blick vor Morgen ab oder nachts zaehlt nicht).
//   Haeufchen     Zahl der Haeufchen mit Beginn <= i <= Ende (Ende = Minute der Entfernung; ein im selben Blick entferntes
//                 Haeufchen zaehlt noch mit; nie entfernte Haeufchen haben Ende = Lebensende).
//   Tage          nur Tage, an denen das Tier lebt und es ab "morgen_ab" einen solchen Blick gab.
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');
const B = require('./balancing');

const opt = C.parseArgs(process.argv.slice(2), {
  variants: { def: 'E0,E3_G' }, lives: { def: 100, num: true }, seed: { def: 1, num: true }, thr: { def: 'own' }, out: { def: '' },
  tag: { def: 'balancing' }, exe: { def: '' }
});
const t0 = Date.now();
const exe = C.findExe(opt.exe || undefined);
const hash = B.exeHash(exe);
const date = new Date().toISOString().slice(0, 10);
const outDir = opt.out ? path.resolve(opt.out) : path.join(__dirname, 'out', date + '-' + opt.tag);
C.mkdirp(outDir);
const variants = B.variantsOf(opt.variants);
const f = C.fmt;

// Kontroll-Blicke in der Nacht (Runde 3, profile.*.verhalten.nacht_licht). Aus dem Trace abgeleitet (die exe zaehlt sie nicht):
//   Licht-an bei Nachtschlaf  Licht-an-Aktion (Code 5) in Minute i mit Lampe aus in i-1 und Modus Nachtschlaf (1) in i-1 oder i.
//                   Das Morgen-Ritual (licht_morgen) macht dasselbe, sobald das Kind ab morgen_ab schaut (Tier schlaeft oft noch bis 7:00+).
//   Kontroll-Blick  (verifiziert) Licht-an bei Nachtschlaf UND Lampe wieder aus innerhalb von 10 Minuten (Licht-aus des Kindes,
//                   nightLightOff). Nur diese zaehlen als Kontroll-Blicke. Das Morgen-Ritual laesst die Lampe an.
//   Unverifiziert   Licht-an bei Nachtschlaf, Lampe bleibt > 10 Minuten an. Licht-Regel: das Kind kann die Lampe ausschalten ab
//                   licht_aus_ab bis taghell_ab (8:00, Konzept; vor dem Umbau nur bis schonzeit_bis 7:00); Kontroll-Blicke gibt es nur
//                   in der Schonzeit (bis schonzeit_bis 7:00), ihr Licht-aus (1-3 Minuten spaeter) liegt damit immer im Licht-Fenster,
//                   "Licht bleibt ueber das Ende der Schonzeit an" kommt bei einem Kontroll-Blick nicht mehr vor. Lampe bleibt an =
//                   Morgen-Ritual. "morgen" = Start in [morgen_ab, taghell_ab) (Morgen-Ritual; Kontroll-Blicke gehoeren hier nicht hin),
//                   davon "spaet" = Start in den letzten 6 Minuten vor schonzeit_bis (Kennzahl aus Runde 3 beibehalten, damit vergleichbar;
//                   zaehlt jetzt nur noch Morgen-Ritual), "sonst" = alle uebrigen Startzeiten (nach taghell_ab bzw. vor morgen_ab).
//   Nacht           Kalendernacht (Fenster ab schonzeit_ab), in der das Tier mindestens eine Minute im Nachtschlaf war.
//   mit Medizin     im selben Blick auch Aktionscode 4 in Minute i.
//   Licht-Dauer     Minuten von i bis zur ersten Minute mit Lampe aus.
//   Aufgewacht      Modus != Nachtschlaf in einer Minute m mit i <= m <= min(Lampe-aus-Minute, i+60) (Modus in i-1 war Nachtschlaf).
//                   Natuerliches Aufwachen ist nicht trennbar; "frueh" = Blick-Start vor 6:00 oder ab schonzeit_ab (davon wenig beruehrt).
function nightAnalyse(t, cfg, a) {
  const sc = cfg.schlaf, st = t.startMin, len = t.len, state = t.state;
  const ab = sc.schonzeit_ab, bis = sc.schonzeit_bis, morgenAb = cfg.tagesabschnitte.morgen_ab, taghell = sc.taghell_ab;
  const mode = i => state[i] & 7, lamp = i => (state[i] & 8) !== 0;
  const modOf = i => (st + i) % 1440;
  const inSchon = mod => ab > bis ? (mod >= ab || mod < bis) : (mod >= ab && mod < bis);
  const nid = i => Math.floor((st + i - ab) / 1440);
  const nights = new Set();
  for (let i = t.ends[0]; i < len; i++) if (mode(i) === 1) nights.add(nid(i));
  a.nights += nights.size;
  const byMin = new Map();
  for (let q = 0; q < t.acts.length; q += 2) {
    const m = t.acts[q];
    if (!byMin.has(m)) byMin.set(m, []);
    byMin.get(m).push(t.acts[q + 1]);
  }
  const nightsWithLook = new Set();
  for (const [i, codes] of byMin) {
    if (i < 1 || i >= len || !codes.includes(5)) continue;
    if (lamp(i - 1) || !lamp(i)) continue;
    if (!(mode(i - 1) === 1 || mode(i) === 1)) continue;
    const med = codes.includes(4);
    let off = i + 1;
    while (off < len && lamp(off)) off++;
    const dur = off - i;
    let woke = false;
    for (let m = i; m <= off && m <= i + 60 && m < len; m++) if (mode(m) !== 1) woke = true;
    const mo = modOf(i);
    if (dur > 10) {   // unverifiziert (Lampe bleibt an: Morgen-Ritual; Kontroll-Blicke schalten im Licht-Fenster bis taghell_ab wieder aus)
      if (mo >= morgenAb && mo < taghell) { a.ambMorgen++; if (mo >= bis - 6 && mo < bis) { a.ambSpaet++; if (woke) a.ambSpaetWoke++; } }
      else a.ambSonst++;
      continue;
    }
    a.looks++;
    nightsWithLook.add(nid(i));
    if (med) a.med++;
    if (woke) { a.woke++; if (med) a.wokeMed++; if (mo < 360 || mo >= ab) a.wokeEarly++; }
    a.durHist[dur === 1 ? 0 : dur === 2 ? 1 : dur === 3 ? 2 : 3]++;
    a.durSum += dur;
  }
  a.nightsLook += nightsWithLook.size;
}

function analyse(t, cfg, thrs, acc) {
  nightAnalyse(t, cfg, acc.night);
  const ends = t.ends, len = t.len, startMin = t.startMin;
  const from = ends[0];
  acc.lives++;
  acc.minutes += len - from;
  thrs.forEach((th, k) => {
    let c = 0;
    for (let i = from; i < len; i++) if (t.hp[i] < th) c++;
    acc.below[k] += c;
  });
  // erster Blick je Kalendertag
  const ta = cfg.tagesabschnitte;
  const poops = [];
  for (let q = 0; q < t.poops.length; q += 2) poops.push([t.poops[q], t.poops[q + 1]]);
  const seenDay = new Set();
  for (let q = 0; q < t.acts.length; q += 2) {
    const i = t.acts[q], code = t.acts[q + 1];
    if (code > 8) continue;
    const abs = startMin + i, mod = abs % 1440, day = (abs - mod) / 1440;
    if (mod < ta.morgen_ab || mod >= ta.nacht_ab || seenDay.has(day)) continue;
    seenDay.add(day);
    let n = 0;
    for (const p of poops) if (p[0] <= i && p[1] >= i) n++;
    acc.days++;
    acc.poopSum += n;
    acc.poopHist[Math.min(n, 4)]++;
    if (n > acc.poopMax) acc.poopMax = n;
  }
}

const out = [];
variants.forEach(v => {
  const tv = Date.now();
  const acc = {};
  const thrs = opt.thr === 'own' ? null : opt.thr.split(',').map(Number);
  let thrList = thrs;
  for (let k = 0; k < opt.lives; k++) {
    const seed = opt.seed + k;
    const r = C.runSim(exe, C.simArgs({ runs: 10, seed, level: 'alle', sets: v.sets }));
    const j = r.json;
    if ((j.errors && j.errors.length) || (j.warnings && j.warnings.length)) throw new Error('exe meldet: ' + JSON.stringify([j.errors, j.warnings]));
    if (!thrList) thrList = [j.config.aktionen.spielen_ab_hp];
    j.levels.forEach(l => j.profiles.forEach(p => {
      const key = B.LEVELS[l] + '/' + p;
      const a = acc[key] = acc[key] || { lives: 0, minutes: 0, below: thrList.map(() => 0), days: 0, poopSum: 0, poopHist: [0, 0, 0, 0, 0], poopMax: 0,
        night: { nights: 0, nightsLook: 0, looks: 0, med: 0, woke: 0, wokeMed: 0, wokeEarly: 0, ambMorgen: 0, ambSpaet: 0, ambSpaetWoke: 0, ambSonst: 0, durHist: [0, 0, 0, 0], durSum: 0 } };
      analyse(j.byLevel[String(l)][p].traces.first, j.config, thrList, a);
    }));
  }
  console.log('  ' + v.id + ' ' + (Date.now() - tv) + ' ms (' + opt.lives + ' Aufrufe)');
  out.push({ v, thrList, acc, ms: Date.now() - tv });
});

let md = '# Trace-Kennzahlen (Beispiel-Leben, Seeds ' + opt.seed + '..' + (opt.seed + opt.lives - 1) + ')\n\n';
md += 'Je Zelle ' + opt.lives + ' Leben (traces.first je Aufruf), exe sha256 ' + hash + '. Definitionen siehe Kopf von balancing_trace.js.\n\n';
const HEAD = ['Variante'].concat([].concat(...B.LEVELS.map(l => B.PROFILES.map(p => l + ' ' + p))));
const cols = [].concat(...B.LEVELS.map(l => B.PROFILES.map(p => l + '/' + p)));
md += '## Anteil der Lebenszeit mit HP < Schwelle (%)\n\n';
const rowsHp = [];
out.forEach(o => o.thrList.forEach((th, k) => rowsHp.push([o.v.id + ' (HP < ' + th + ')'].concat(cols.map(c => f(100 * o.acc[c].below[k] / o.acc[c].minutes, 1))))));
md += C.mdTable(HEAD, rowsHp) + '\n';
md += '## Häufchen beim ersten Blick des Tages (Mittel je Tag; Verteilung 0/1/2/3/4+ in %; n Tage)\n\n';
md += C.mdTable(HEAD, out.map(o => [o.v.id].concat(cols.map(c => {
  const a = o.acc[c];
  return a.days ? f(a.poopSum / a.days, 2) + ' [' + a.poopHist.map(h => f(100 * h / a.days, 0)).join('/') + '] n=' + a.days : 'n=0';
})))) + '\n';
const pct = (a, b) => b ? f(100 * a / b, 1) : '-';
md += '## Kontroll-Blicke in der Nacht: Blicke je Nacht (Anteil Nächte mit Blick %; n Nächte)\n\n';
md += C.mdTable(HEAD, out.map(o => [o.v.id].concat(cols.map(c => {
  const n = o.acc[c].night;
  return n.nights ? f(n.looks / n.nights, 2) + ' (' + pct(n.nightsLook, n.nights) + ' %; n=' + n.nights + ')' : 'n=0';
})))) + '\n';
md += '## Kontroll-Blicke: aufgewacht (Anzahl/Blicke = %; davon Blick mit Medizin: aufgewacht/Blicke; Blick-Start vor 6:00 oder ab Schonzeit: aufgewacht)\n\n';
md += C.mdTable(HEAD, out.map(o => [o.v.id].concat(cols.map(c => {
  const n = o.acc[c].night;
  return n.looks ? n.woke + '/' + n.looks + ' = ' + pct(n.woke, n.looks) + ' % (Med ' + n.wokeMed + '/' + n.med + '; früh ' + n.wokeEarly + ')' : '0 Blicke';
})))) + '\n';
md += '## Licht an bei Nachtschlaf, Lampe bleibt > 10 Minuten an (Morgen-Ritual; Kontroll-Blicke schalten im Licht-Fenster bis Taghell 8:00 wieder aus): morgen (morgen_ab bis Taghell) / davon spät (letzte 6 Min. vor Ende der Schonzeit 7:00; davon aufgewacht) / sonst -- Anzahl\n\n';
md += C.mdTable(HEAD, out.map(o => [o.v.id].concat(cols.map(c => {
  const n = o.acc[c].night;
  return n.ambMorgen + ' / ' + n.ambSpaet + ' (' + n.ambSpaetWoke + ') / ' + n.ambSonst;
})))) + '\n';
md += '## Kontroll-Blicke: Licht-Dauer bis Lampe aus, Verteilung 1/2/3/4-10 Minuten (Anzahl), mittlere Dauer\n\n';
md += C.mdTable(HEAD, out.map(o => [o.v.id].concat(cols.map(c => {
  const n = o.acc[c].night;
  return n.looks ? '[' + n.durHist.join('/') + '] Ø ' + f(n.durSum / n.looks, 2) + ' min' : '0 Blicke';
})))) + '\n';
md += '## Lebensminuten je Zelle (Nenner)\n\n';
md += C.mdTable(HEAD, out.map(o => [o.v.id].concat(cols.map(c => o.acc[c].minutes)))) + '\n';
const tag = opt.variants.replace(/[^A-Za-z0-9_,]/g, '').replace(/,/g, '+');
fs.writeFileSync(path.join(outDir, 'trace_' + tag + '.md'), md);
fs.writeFileSync(path.join(outDir, 'trace_' + tag + '.json'), JSON.stringify({ exeSha256: hash, lives: opt.lives, seed: opt.seed, thr: opt.thr, variants: out.map(o => ({ id: o.v.id, sets: o.v.sets, thr: o.thrList, ms: o.ms, cells: o.acc })) }, null, 1));
console.log(md);
console.log('fertig in ' + (Date.now() - t0) + ' ms -> ' + outDir);
