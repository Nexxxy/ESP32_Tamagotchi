// Vergleich zweier Pflege-Frequenz-Ergebnisordner (Referenz = frueher gerechnet, z. B. mit dem JS-Kern; neu = pflegefrequenz.js).
//
//   node helper/analysis/vergleich.js --mode exact --ref <ordner> --new <ordner> [--out datei.md]
//        Zelle fuer Zelle (raw_counts.csv, denominators.csv): Anzahl, Minuten, Zeitpunkte, Schonzeit-/Kindnacht-/Wochenende-
//        Zaehler, Tage, Minuten je Betriebsart. Ausgabe: Zahl identischer Zellen, alle Abweichungen.
//   node helper/analysis/vergleich.js --mode agg --ref <ordner> --new <ordner> [--out datei.md]
//        Referenz raw_counts.csv (gepoolt ueber alle Laeufe) gegen agg_stage.csv / agg_total.csv des neuen Ordners
//        (Teil A von pflegefrequenz.js, aus dem exe-Aggregat). Je Kennzahl alt / neu / Differenz.
//   node helper/analysis/vergleich.js --mode stat --ref <ordner> --new <ordner> [--out datei.md]
//        raw_counts.csv gegen raw_counts.csv (verschiedene Stichproben): Anzahl pro Tag alt / neu, Differenz absolut und in %.
'use strict';

const fs = require('fs');
const path = require('path');
const C = require('./common');

const args = C.parseArgs(process.argv.slice(2), { mode: { def: 'exact' }, ref: { def: null }, new: { def: null }, out: { def: null }, tol: { def: '1e-9' } });
if (!args.ref || !args.new) throw new Error('--ref und --new (Ergebnisordner) angeben');
const num = v => (v === '' || v === undefined ? NaN : Number(v));
const same = (a, b) => (isNaN(a) && isNaN(b)) || Math.abs(a - b) <= Number(args.tol) + 1e-12 * Math.abs(a);
const key = r => r.profil + '|' + r.stufe + '|' + r.schluessel;
let md = '';

if (args.mode === 'exact') {
  const A = C.readCsv(path.join(args.ref, 'raw_counts.csv')), B = new Map(C.readCsv(path.join(args.new, 'raw_counts.csv')).map(r => [key(r), r]));
  const cols = ['laeufe_erreicht', 'laeufe_komplett', 'tage', 'anzahl', 'anzahl_schonzeit', 'anzahl_ausserhalb_schonzeit', 'anzahl_kindnacht_20_0630', 'anzahl_wochenende',
    'anzahl_werktag', 'tage_schonzeit', 'tage_werktag', 'tage_wochenende', 'minuten', 'lauf_rate_p10', 'lauf_rate_median', 'lauf_rate_p90', 'lauf_rate_n', 'zeitpunkte'];
  let cells = 0, ok = 0; const diffs = []; const missing = [];
  A.forEach(r => {
    const b = B.get(key(r));
    if (!b) { missing.push(key(r)); return; }
    cols.forEach(c => { cells++; if (same(num(r[c]), num(b[c]))) ok++; else diffs.push([r.profil, r.stufe, r.schluessel, c, r[c], b[c]]); });
  });
  const DA = C.readCsv(path.join(args.ref, 'denominators.csv')), DB = new Map(C.readCsv(path.join(args.new, 'denominators.csv')).map(r => [r.profil + '|' + r.stufe, r]));
  const dcols = ['laeufe_erreicht', 'laeufe_komplett', 'minuten', 'tage', 'min_schonzeit', 'min_kindnacht', 'min_wochenende', 'min_wach', 'min_nachtschlaf', 'min_nickerchen', 'min_betreuung'];
  let dcells = 0, dok = 0; const ddiffs = [];
  DA.forEach(r => {
    const b = DB.get(r.profil + '|' + r.stufe);
    if (!b) return;
    dcols.forEach(c => { dcells++; if (same(num(r[c]), num(b[c]))) dok++; else ddiffs.push([r.profil, r.stufe, '-', c, r[c], b[c]]); });
  });
  md += '# Vergleich exakt: ' + args.ref + ' gegen ' + args.new + '\n\n';
  md += 'raw_counts.csv: ' + ok + ' von ' + cells + ' Zellen identisch (' + A.length + ' Zeilen, ' + missing.length + ' ohne Gegenstück). denominators.csv: ' + dok + ' von ' + dcells + ' identisch.\n\n';
  const byKey = {};
  diffs.concat(ddiffs).forEach(d => { const k = d[2]; byKey[k] = (byKey[k] || 0) + 1; });
  md += 'Abweichungen je Schlüssel (Zellen): ' + (Object.keys(byKey).length ? Object.keys(byKey).map(k => k + ' ' + byKey[k]).join(', ') : 'keine') + '\n\n';
  if (diffs.length || ddiffs.length) md += C.mdTable(['Profil', 'Stufe', 'Schlüssel', 'Spalte', 'Referenz', 'neu'], diffs.concat(ddiffs));
} else if (args.mode === 'agg') {
  const R = C.readCsv(path.join(args.ref, 'raw_counts.csv'));
  const get = (pk, st, k, col) => { const r = R.find(x => x.profil === pk && x.stufe === st && x.schluessel === k); return r ? num(r[col]) : NaN; };
  const S = C.readCsv(path.join(args.new, 'agg_stage.csv')), Tt = C.readCsv(path.join(args.new, 'agg_total.csv'));
  const rows = [];
  // tol: Rundungsspielraum der Referenz-CSV (tage 4 Nachkommastellen -> Minuten +-0,08; min_pro_tag/pro_tag 3-4 Stellen)
  const cmp = (pk, st, name, a, b, tol) => rows.push([pk, st, name, C.fmt(a, 4), C.fmt(b, 4), C.fmt(b - a, 4),
    same(a, b) ? 'ja' : (tol !== undefined && Math.abs(a - b) <= tol ? 'ja (Rundung der Referenz-CSV)' : 'NEIN')]);
  S.forEach(r => {
    const pk = r.profil, st = r.stufe;
    cmp(pk, st, 'Läufe erreicht', get(pk, st, 'blicke', 'laeufe_erreicht'), num(r.laeufe_erreicht));
    cmp(pk, st, 'Läufe komplett', get(pk, st, 'blicke', 'laeufe_komplett'), num(r.laeufe_komplett));
    cmp(pk, st, 'Lebensminuten', get(pk, st, 'blicke', 'tage') * 1440, num(r.minuten), 0.08);
    cmp(pk, st, 'Blicke (Anzahl)', get(pk, st, 'blicke', 'anzahl'), num(r.blicke));
    cmp(pk, st, 'Blicke pro Tag', get(pk, st, 'blicke', 'pro_tag'), num(r.blicke_pro_tag), 0.00006);
    cmp(pk, st, 'Bedarfe (Anzahl)', get(pk, st, 'sum_bedarf', 'anzahl'), num(r.bedarfe));
    cmp(pk, st, 'Bedarfe pro Tag', get(pk, st, 'sum_bedarf', 'pro_tag'), num(r.bedarfe_pro_tag), 0.00006);
    cmp(pk, st, 'Pflegeminuten inkl. Draufschauen', get(pk, st, 'sum_mit_drauf', 'minuten'), num(r.pflegeminuten));
    cmp(pk, st, 'Pflegemin pro Tag', get(pk, st, 'sum_mit_drauf', 'min_pro_tag'), num(r.pflegemin_pro_tag), 0.0006);
  });
  const stages = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
  const sumRef = (pk, k, col) => stages.reduce((s, st) => s + get(pk, st, k, col), 0);
  const need = (pk, n) => num((Tt.find(x => x.profil === pk && x.kennzahl === n) || {}).anzahl_gesamt);
  const pks = Array.from(new Set(S.map(r => r.profil)));
  pks.forEach(pk => {
    // Code 5 heisst "Licht" (Licht an und aus); aeltere Ergebnisordner tragen noch die Bezeichnung "Licht aus"
    const ALIAS = { Licht: 'Licht aus' };
    const tg = n => { const r = Tt.find(x => x.profil === pk && (x.kennzahl === n || (ALIAS[n] && x.kennzahl === ALIAS[n]))); return r || {}; };
    const pairs = [
      ['Minuten Füttern gesamt', sumRef(pk, 'fuettern_ges', 'minuten'), num(tg('Füttern gesamt (Fisch + Kuchen)').minuten_gesamt)],
      ['Minuten Spielen', sumRef(pk, 'spielen', 'minuten'), num(tg('Spielen (je Runde)').minuten_gesamt)],
      ['Minuten Baden', sumRef(pk, 'baden', 'minuten'), num(tg('Baden').minuten_gesamt)],
      ['Minuten Sauber', sumRef(pk, 'sauber', 'minuten'), num(tg('Sauber machen (je Häufchen)').minuten_gesamt)],
      ['Minuten Medizin', sumRef(pk, 'medizin', 'minuten'), num(tg('Medizin').minuten_gesamt)],
      ['Minuten Licht', sumRef(pk, 'licht', 'minuten'), num(tg('Licht').minuten_gesamt)],
      ['Minuten Betreuung (abgeben+abholen)', sumRef(pk, 'betr_abgabe', 'minuten') + sumRef(pk, 'betr_abholen', 'minuten'), num(tg('Betreuung (abgeben + abholen)').minuten_gesamt)],
      ['Minuten Draufschauen', sumRef(pk, 'drauf', 'minuten'), num(tg('Nur draufschauen').minuten_gesamt)],
      ['Anzahl Füttern+Kuchen (abgeleitet)', sumRef(pk, 'fuettern_ges', 'anzahl'), num(tg('Füttern gesamt (Fisch + Kuchen)').anzahl_gesamt)],
      ['Anzahl Spielen (abgeleitet)', sumRef(pk, 'spielen', 'anzahl'), num(tg('Spielen (je Runde)').anzahl_gesamt)],
      ['Anzahl Baden (abgeleitet)', sumRef(pk, 'baden', 'anzahl'), num(tg('Baden').anzahl_gesamt)],
      ['Anzahl Sauber (abgeleitet)', sumRef(pk, 'sauber', 'anzahl'), num(tg('Sauber machen (je Häufchen)').anzahl_gesamt)],
      ['Anzahl Medizin (abgeleitet)', sumRef(pk, 'medizin', 'anzahl'), num(tg('Medizin').anzahl_gesamt)],
      ['Anzahl Licht (abgeleitet)', sumRef(pk, 'licht', 'anzahl'), num(tg('Licht').anzahl_gesamt)],
      ['Anzahl Betreuung (abgeleitet)', sumRef(pk, 'betr_abgabe', 'anzahl') + sumRef(pk, 'betr_abholen', 'anzahl'), num(tg('Betreuung (abgeben + abholen)').anzahl_gesamt)],
      ['Anzahl Draufschauen (abgeleitet)', sumRef(pk, 'drauf', 'anzahl'), num(tg('Nur draufschauen').anzahl_gesamt)],
      ['Bedarf Hunger', sumRef(pk, 'n_hunger', 'anzahl'), need(pk, 'Bedarf Hunger')],
      ['Bedarf Langeweile', sumRef(pk, 'n_langeweile', 'anzahl'), need(pk, 'Bedarf Langeweile')],
      ['Bedarf Hygiene', sumRef(pk, 'n_hygiene', 'anzahl'), need(pk, 'Bedarf Hygiene')],
      ['Bedarf Häufchen-Phase', sumRef(pk, 'n_haeufchen_phase', 'anzahl'), need(pk, 'Bedarf Häufchen-Phase')],
      ['Bedarf Krank', sumRef(pk, 'n_krank', 'anzahl'), need(pk, 'Bedarf Krank')],
      ['Zufallskrankheiten', sumRef(pk, 'n_zufallskrank', 'anzahl'), need(pk, 'Zufallskrankheiten')]
    ];
    pairs.forEach(p => cmp(pk, 'alle Stufen', p[0], p[1], p[2]));
  });
  const ok = rows.filter(r => r[6] !== 'NEIN').length;
  md += '# Vergleich Referenz (' + args.ref + ') gegen exe-Aggregat (' + args.new + ')\n\n' + ok + ' von ' + rows.length + ' Kennzahlen identisch (Toleranz ' + args.tol + ').\n\n';
  md += C.mdTable(['Profil', 'Stufe', 'Kennzahl', 'Referenz', 'neu (exe)', 'Differenz', 'identisch'], rows);
} else if (args.mode === 'stat') {
  const A = C.readCsv(path.join(args.ref, 'raw_counts.csv')), B = new Map(C.readCsv(path.join(args.new, 'raw_counts.csv')).map(r => [key(r), r]));
  const rows = [];
  A.forEach(r => {
    const b = B.get(key(r));
    if (!b) return;
    const x = num(r.pro_tag), y = num(b.pro_tag);
    rows.push([r.profil, r.stufe, r.schluessel, b.quelle || '', C.fmt(x, 3), C.fmt(y, 3), C.fmt(y - x, 3), isNaN(x) || x === 0 ? '-' : C.fmt(100 * (y - x) / x, 1) + ' %']);
  });
  md += '# Vergleich pro Tag: Referenz (' + args.ref + ') gegen neu (' + args.new + ', andere Stichprobe)\n\n';
  md += '## Kompakt (Zelle: Referenz / neu pro Tag, Differenz in %)\n\n';
  const stagesAll = ['Baby', 'Kind', 'Jugend', 'Erwachsen', 'Alt'];
  Array.from(new Set(rows.map(r => r[0]))).forEach(pk => {
    md += '### ' + pk + '\n\n';
    const keysAll = Array.from(new Set(rows.filter(r => r[0] === pk).map(r => r[2])));
    md += C.mdTable(['Schlüssel (Quelle)'].concat(stagesAll), keysAll.map(k => {
      const first = rows.find(r => r[0] === pk && r[2] === k);
      return [k + ' (' + first[3] + ')'].concat(stagesAll.map(st => {
        const r = rows.find(x => x[0] === pk && x[1] === st && x[2] === k);
        return r ? r[4] + ' / ' + r[5] + ' (' + r[7] + ')' : '-';
      }));
    })) + '\n';
  });
  md += '## Alle Zeilen\n\n';
  md += C.mdTable(['Profil', 'Stufe', 'Schlüssel', 'Quelle', 'Referenz pro Tag', 'neu pro Tag', 'Differenz', 'Differenz %'], rows);
} else throw new Error('--mode exact|agg|stat');

if (args.out) fs.writeFileSync(args.out, md); else process.stdout.write(md);
