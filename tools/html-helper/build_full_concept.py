#!/usr/bin/env python3
"""Erzeugt full_concept.html: das gesamte Spielkonzept (docs/konzept/) als eine
eigenstaendige HTML-Datei mit Kapiteln, Unterkapiteln, Inhaltsverzeichnis und
dem Screenshot des Tasten-Diagramms. Zum Weitergeben an Reviewer.

Nur Python-Standardbibliothek. Aufruf (aus beliebigem Ordner):

    python tools/html-helper/build_full_concept.py [ausgabe.html]

Standardausgabe: tools/html-helper/full_concept.html

Das Bild tools/html-helper/spielablauf_tasten_diagramm.png ist ein Screenshot
des Editors tasten_diagramm.html mit geladener spielablauf_tasten_diagramm.md;
fehlt es, entfaellt das Schaubild (die Uebergangstabelle bleibt).
"""
import base64
import html
import re
import sys
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
KONZEPT = ROOT / "docs" / "konzept"
HELPER = ROOT / "tools" / "html-helper"
DIAGRAM_MD = HELPER / "spielablauf_tasten_diagramm.md"
DIAGRAM_PNG = HELPER / "spielablauf_tasten_diagramm.png"

# Reihenfolge der Kapitel; Titel-Praefix "Spielkonzept: " entfaellt.
NOTES = [
    "konzept_spiel",
    "konzept_spiel_werte",
    "konzept_spiel_leben",
    "konzept_spiel_minispiele",
    "konzept_spiel_tag",
    "konzept_spiel_bedienung",
    "konzept_spiel_grafik",
]
OVERVIEW_TITLE = "Überblick: virtuelles Haustier"
# Vor dieser Ueberschrift (Note, Text) kommt das Tasten-Schaubild.
FIGURE_BEFORE = ("konzept_spiel_bedienung", "Start und Ei-Auswahl")
# Technik-Notizen, die nicht in diesem Dokument stehen.
EXTERNAL = {"arch": "Architektur-Doku", "spec": "Spezifikation", "decisions": "Entscheidungslog"}


def slugify(text: str) -> str:
    t = text.lower()
    for a, b in (("ä", "ae"), ("ö", "oe"), ("ü", "ue"), ("ß", "ss")):
        t = t.replace(a, b)
    return re.sub(r"[^a-z0-9]+", "-", t).strip("-") or "x"


def strip_frontmatter(text: str) -> str:
    text = text.lstrip("﻿").replace("\r\n", "\n")
    if text.startswith("---\n"):
        end = text.find("\n---\n", 4)
        if end != -1:
            return text[end + 5:]
    return text


class Note:
    def __init__(self, name: str, number: int):
        self.name = name
        self.number = number
        self.lines = strip_frontmatter((KONZEPT / f"{name}.md").read_text(encoding="utf-8")).split("\n")
        self.title = ""
        self.heads = {}  # Ueberschriftstext -> id (erste Vorkommen)
        self.chapter_id = f"k{number}"


def scan_headings(note: Note) -> None:
    """Erster Durchlauf: Titel und Ueberschrift-IDs fuer die Wikilinks."""
    in_code = False
    counters = [0, 0, 0]
    used = set()
    for ln in note.lines:
        if ln.startswith("```"):
            in_code = not in_code
            continue
        if in_code:
            continue
        m = re.match(r"^(#{1,4}) (.+?)\s*$", ln)
        if not m:
            continue
        level, text = len(m.group(1)), m.group(2)
        if level == 1:
            note.title = text.split(": ", 1)[1] if text.startswith("Spielkonzept: ") else text
            if note.name == "konzept_spiel":
                note.title = OVERVIEW_TITLE
            continue
        base = f"{note.chapter_id}-{slugify(text)}"
        hid, i = base, 2
        while hid in used:
            hid, i = f"{base}-{i}", i + 1
        used.add(hid)
        note.heads.setdefault(text, hid)


NOTE_BY_NAME = {}
OFFEN_COUNT = {}


def inline(text: str, cur: Note) -> str:
    """Inline-Markdown nach HTML."""
    text = text.replace("\\*", "\x00STAR\x00")
    out = html.escape(text, quote=False)

    def wikilink(m):
        target = m.group(1)
        name, _, head = target.partition("#")
        name = name or cur.name
        if name in EXTERNAL:
            return f'<span class="ext" title="steht in der {EXTERNAL[name]}, nicht in diesem Dokument">{EXTERNAL[name]}</span>'
        note = NOTE_BY_NAME.get(name)
        if note is None:
            return html.escape(target)
        if head:
            hid = note.heads.get(head)
            label = head if name == cur.name else f"{note.title} › {head}"
            return f'<a href="#{hid}">{label}</a>' if hid else label
        return f'<a href="#{note.chapter_id}">{note.title}</a>'

    out = re.sub(r"\[\[([^\]]+)\]\]", wikilink, out)
    # Link auf Dateien ausserhalb des Dokuments: nur den Text zeigen
    out = re.sub(r"\[([^\]]+)\]\((?!#)[^)]*\)", r"<code>\1</code>", out)
    out = re.sub(r"`([^`]+)`", r"<code>\1</code>", out)
    out = re.sub(r"\*\*\[offen\]\*\*|\[offen\]", '<span class="offen">offen</span>', out)
    out = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", out)
    return out.replace("\x00STAR\x00", "*")


def render_mermaid(code: str) -> str:
    """Der einzige Mermaid-Block ist ein Ring: A <--> B <--> ... zurueck zu A."""
    labels = []
    for part in code.split("flowchart LR", 1)[-1].split("<-->"):
        part = part.strip()
        m = re.search(r'\["([^"]+)"\]', part)
        labels.append(m.group(1) if m else part)
    if len(labels) > 1 and labels[0] == labels[-1]:
        labels = labels[:-1]
    chips = '<span class="sep">↔</span>'.join(f'<span class="chip">{html.escape(l)}</span>' for l in labels)
    return f'<div class="ring" role="img" aria-label="Ring-Menü">{chips}<span class="sep">↻</span></div>'


def render_table(rows, cur: Note) -> str:
    def cells(r):
        r = r.strip().strip("|")
        return [c.strip() for c in re.split(r"(?<!\\)\|", r)]

    head = cells(rows[0])
    body = [cells(r) for r in rows[2:]]
    h = "".join(f"<th>{inline(c, cur)}</th>" for c in head)
    b = "".join("<tr>" + "".join(f"<td>{inline(c, cur)}</td>" for c in r) + "</tr>" for r in body)
    return f'<div class="tw"><table><thead><tr>{h}</tr></thead><tbody>{b}</tbody></table></div>'


def render_note(note: Note, figure_html: str) -> str:
    out = []
    lines = note.lines
    i = 0
    used = set()
    nums = [0, 0, 0]  # Zaehler fuer Ebene 2, 3, 4
    n_offen = 0

    def flush_para(buf):
        if buf:
            txt = " ".join(s.strip() for s in buf)
            if re.fullmatch(r"_.+_", txt):
                out.append(f'<p class="placeholder">{inline(txt[1:-1], note)}</p>')
            else:
                out.append(f"<p>{inline(txt, note)}</p>")
            buf.clear()

    para = []
    while i < len(lines):
        ln = lines[i]
        if ln.startswith("```"):
            flush_para(para)
            j = i + 1
            code = []
            while j < len(lines) and not lines[j].startswith("```"):
                code.append(lines[j])
                j += 1
            body = "\n".join(code)
            if ln.strip() == "```mermaid":
                out.append(render_mermaid(body))
            else:
                out.append(f"<pre>{html.escape(body)}</pre>")
            i = j + 1
            continue
        m = re.match(r"^(#{1,4}) (.+?)\s*$", ln)
        if m:
            flush_para(para)
            level, text = len(m.group(1)), m.group(2)
            if level == 1:
                out.append(
                    f'<h2 class="chapter" id="{note.chapter_id}"><span class="num">{note.number}</span>{html.escape(note.title)}</h2>'
                )
            else:
                if (note.name, text) == FIGURE_BEFORE and figure_html:
                    nums[0] += 1
                    nums[1] = nums[2] = 0
                    out.append(
                        f'<h3 id="{note.chapter_id}-schaubild"><span class="num">{note.number}.{nums[0]}</span>Tasten-Schaubild</h3>'
                    )
                    out.append(figure_html)
                d = level - 2
                nums[d] += 1
                for k in range(d + 1, 3):
                    nums[k] = 0
                label = ".".join(str(x) for x in [note.number] + nums[: d + 1])
                hid = note.heads[text]
                # Doppelte Ueberschriften: scan_headings vergibt nur die erste ID
                base, k = hid, 2
                while hid in used:
                    hid, k = f"{base}-{k}", k + 1
                used.add(hid)
                out.append(
                    f'<h{level + 1} id="{hid}"><span class="num">{label}</span>{inline(text, note)}</h{level + 1}>'
                )
            i += 1
            continue
        if ln.startswith("|"):
            flush_para(para)
            rows = []
            while i < len(lines) and lines[i].startswith("|"):
                rows.append(lines[i])
                i += 1
            out.append(render_table(rows, note))
            continue
        lm = re.match(r"^(\s*)(- |\d+\. )(.*)$", ln)
        if lm and not lm.group(1):
            flush_para(para)
            ordered = lm.group(2) != "- "
            items = []
            while i < len(lines):
                mm = re.match(r"^(- |\d+\. )(.*)$", lines[i])
                if mm and (mm.group(1) != "- ") == ordered:
                    items.append([mm.group(2)])
                    i += 1
                    # Fortsetzungszeilen (eingerueckt)
                    while i < len(lines) and lines[i].startswith("  ") and lines[i].strip():
                        items[-1].append(lines[i].strip())
                        i += 1
                else:
                    break
            tag = "ol" if ordered else "ul"
            out.append(f"<{tag}>" + "".join(f"<li>{inline(' '.join(it), note)}</li>" for it in items) + f"</{tag}>")
            continue
        if not ln.strip():
            flush_para(para)
        else:
            para.append(ln)
        i += 1
    flush_para(para)
    body = "\n".join(out)
    OFFEN_COUNT[note.name] = len(re.findall(r'class="offen"', body))
    return f'<section class="note">\n{body}\n</section>'


def parse_diagram(path: Path):
    """Liest Knoten und Uebergaenge aus dem Tasten-Diagramm-Markdown."""
    text = strip_frontmatter(path.read_text(encoding="utf-8"))
    trans = []
    in_trans = False
    for ln in text.split("\n"):
        if ln.startswith("## Übergänge"):
            in_trans = True
            continue
        if in_trans and ln.startswith("|") and not re.match(r"^\|\s*(Quelle|-+)", ln):
            c = [x.strip() for x in re.split(r"(?<!\\)\|", ln.strip().strip("|"))]
            while len(c) < 5:
                c.append("")
            # source, trigger, target, description, condition (older files have only 3 or 4 columns)
            trans.append(c[:5])
    return trans


def render_figure() -> str:
    parts = []
    if DIAGRAM_PNG.exists():
        b64 = base64.b64encode(DIAGRAM_PNG.read_bytes()).decode("ascii")
        parts.append(
            '<figure class="diagram" id="schaubild">'
            '<div class="scroll" id="dscroll"><img id="dimg" alt="Zustands- und Tastendiagramm des Spiels" '
            f'src="data:image/png;base64,{b64}"></div>'
            "<figcaption><strong>Tasten-Schaubild.</strong> Jeder Kasten ist ein Bildschirm bzw. Zustand, "
            'jeder Pfeil ein Tastendruck: <span class="k kl">L</span> links, <span class="k km">M</span> Mitte, '
            '<span class="k kr">R</span> rechts; gestrichelt: Spielereignis ohne Taste (z. B. Reset). '
            "Ein Klick auf das Bild schaltet zwischen Seitenbreite und Originalgröße um. "
            "Das Schaubild ist Arbeitsstand und deckt die offenen Punkte unter "
            "<em>Offene Fragen</em> (Ausgänge der Aktionen, Zimmer-Varianten) noch nicht ab; der Reset ist dort nur als ein Ereignis eingezeichnet, der mehrstufige Ablauf steht im Abschnitt <em>Reset</em>.</figcaption>"
            "</figure>"
        )
    if DIAGRAM_MD.exists():
        trans = parse_diagram(DIAGRAM_MD)
        by_src = {}
        for s, k, d, desc, cond in trans:
            if k in ("", "–", "—"):
                k = "-"
            elif k.upper() in ("L", "M", "R"):
                k = k.upper()
            by_src.setdefault(s, {}).setdefault(k, []).append((d, desc, cond))
        rows = []
        for s, ks in by_src.items():
            def target(d, cond):
                return html.escape(d) + (f" [{html.escape(cond)}]" if cond else "")

            def cell(key):
                if key not in ks:
                    return '<td class="none">–</td>'
                return "<td>" + "; ".join(target(d, cond) for d, _desc, cond in ks[key]) + "</td>"

            # events ("-") as "description → target"; hold ("L+R 5s") and timer ("T 3s") with their trigger in front
            ev_parts = []
            for k, entries in ks.items():
                if k in ("L", "M", "R"):
                    continue
                for d, desc, cond in entries:
                    prefix = "" if k == "-" else html.escape(k) + (": " if desc else "")
                    ev_parts.append(f"{prefix}{html.escape(desc or '')} → {target(d, cond)}")
            ev = "; ".join(ev_parts)
            rows.append(
                f"<tr><th>{html.escape(s)}</th>{cell('L')}{cell('M')}{cell('R')}<td>{ev}</td></tr>"
            )
        parts.append(
            '<details class="trans"><summary>Alle Übergänge als Tabelle (Wohin führt welche Taste?)</summary>'
            '<div class="tw"><table><thead><tr><th>Bildschirm</th><th>L</th><th>M</th><th>R</th><th>Ereignis</th></tr></thead>'
            f"<tbody>{''.join(rows)}</tbody></table></div></details>"
        )
    return "\n".join(parts)


CSS = """
:root{--bg:#fff;--fg:#1d2330;--mut:#5d6677;--line:#dfe3ea;--acc:#2b5fd9;--soft:#f5f7fb;--offen-bg:#fff1c2;--offen-fg:#7a5600;--offen-bd:#e7c24a}
@media (prefers-color-scheme:dark){:root{--bg:#14171d;--fg:#e4e8ef;--mut:#9aa3b2;--line:#2b313c;--acc:#7da2ff;--soft:#1b1f27;--offen-bg:#3b3112;--offen-fg:#f0cf6a;--offen-bd:#7a6420}}
*{box-sizing:border-box}
html{scroll-padding-top:16px}
body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.6 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
.layout{display:flex;align-items:flex-start;max-width:1500px;margin:0 auto}
nav.toc{position:sticky;top:0;flex:0 0 310px;max-height:100vh;overflow:auto;padding:24px 16px 40px 24px;border-right:1px solid var(--line);font-size:13.5px;line-height:1.4}
nav.toc .t{font-weight:700;font-size:15px;margin-bottom:10px}
nav.toc ol{list-style:none;margin:0;padding:0}
nav.toc ol ol{padding-left:14px;margin:2px 0 6px}
nav.toc a{color:var(--fg);text-decoration:none;display:block;padding:2px 0}
nav.toc a:hover{color:var(--acc)}
nav.toc .c>a{font-weight:600;margin-top:6px}
nav.toc .n{color:var(--mut);margin-right:5px;font-variant-numeric:tabular-nums}
main{flex:1;min-width:0;padding:32px 40px 80px;max-width:1100px}
h1{font-size:2rem;line-height:1.2;margin:0 0 6px}
.sub{color:var(--mut);margin:0 0 20px}
.review{background:var(--soft);border:1px solid var(--line);border-radius:10px;padding:14px 18px;margin:0 0 28px}
.review h2{font-size:1rem;margin:0 0 6px;border:0;padding:0}
.review ul{margin:6px 0 0;padding-left:20px}
h2.chapter{font-size:1.6rem;margin:56px 0 12px;padding-top:20px;border-top:3px solid var(--acc)}
h3{font-size:1.25rem;margin:32px 0 6px}
h4{font-size:1.07rem;margin:24px 0 4px}
h5{font-size:1rem;margin:18px 0 2px;color:var(--mut)}
.num{display:inline-block;min-width:2.6em;color:var(--acc);font-variant-numeric:tabular-nums;font-weight:600}
h2.chapter .num{min-width:1.6em}
p{margin:8px 0}
ul,ol{margin:8px 0;padding-left:24px}
li{margin:3px 0}
a{color:var(--acc)}
code{background:var(--soft);border:1px solid var(--line);border-radius:4px;padding:0 4px;font-size:.9em}
pre{background:var(--soft);border:1px solid var(--line);border-radius:8px;padding:12px;overflow:auto}
.placeholder{color:var(--mut);font-style:italic}
.ext{color:var(--mut);border-bottom:1px dotted var(--mut);cursor:help}
.offen{display:inline-block;background:var(--offen-bg);color:var(--offen-fg);border:1px solid var(--offen-bd);border-radius:999px;padding:0 8px;font-size:.78em;font-weight:700;letter-spacing:.02em;vertical-align:1px}
.tw{overflow-x:auto;margin:10px 0}
table{border-collapse:collapse;width:100%;font-size:.93rem}
th,td{border:1px solid var(--line);padding:6px 10px;text-align:left;vertical-align:top}
thead th{background:var(--soft)}
tbody th{background:var(--soft);font-weight:600;white-space:nowrap}
td.none{color:var(--mut);text-align:center}
.ring{display:flex;flex-wrap:wrap;align-items:center;gap:6px 8px;margin:12px 0;padding:14px;background:var(--soft);border:1px solid var(--line);border-radius:10px}
.ring .chip{background:var(--bg);border:1px solid var(--acc);border-radius:999px;padding:3px 14px;font-weight:600}
.ring .sep{color:var(--mut)}
figure.diagram{margin:14px 0 8px}
figure.diagram .scroll{overflow:auto;border:1px solid var(--line);border-radius:10px;background:#12151b;max-height:85vh}
figure.diagram img{display:block;width:100%;height:auto;cursor:zoom-in}
figure.diagram.full img{width:auto;max-width:none;cursor:zoom-out}
figcaption{font-size:.9rem;color:var(--mut);margin-top:8px}
.k{display:inline-block;min-width:1.5em;text-align:center;border-radius:999px;font-weight:700;font-size:.8em;color:#111;padding:0 5px}
.kl{background:#4aa3df}.km{background:#e8d83a}.kr{background:#ef7d3a}
details.trans{margin:10px 0 0;border:1px solid var(--line);border-radius:10px;padding:8px 14px}
details.trans summary{cursor:pointer;font-weight:600}
footer{margin-top:60px;color:var(--mut);font-size:.85rem;border-top:1px solid var(--line);padding-top:12px}
@media (max-width:980px){.layout{display:block}nav.toc{position:static;max-height:none;border-right:0;border-bottom:1px solid var(--line)}main{padding:20px 16px 60px}}
@media print{nav.toc{display:none}main{max-width:none;padding:0}h2.chapter{break-before:page}figure.diagram .scroll{max-height:none}details.trans{break-inside:auto}}
"""

JS = """
(function(){
  var f=document.querySelector('figure.diagram'); if(!f) return;
  f.querySelector('img').addEventListener('click',function(){f.classList.toggle('full')});
  var d=document.querySelector('details.trans');
  window.addEventListener('beforeprint',function(){if(d)d.open=true});
})();
"""


def build_toc(notes, sections_toc) -> str:
    items = []
    for note in notes:
        subs = sections_toc[note.name]
        inner = "".join(
            f'<li><a href="#{hid}"><span class="n">{num}</span>{html.escape(text)}</a></li>' for num, text, hid in subs
        )
        items.append(
            f'<li class="c"><a href="#{note.chapter_id}"><span class="n">{note.number}</span>{html.escape(note.title)}</a>'
            + (f"<ol>{inner}</ol>" if inner else "")
            + "</li>"
        )
    return "<ol>" + "".join(items) + "</ol>"


def collect_toc(note: Note, with_figure: bool):
    """Ebene-2-Ueberschriften (Unterkapitel) je Note fuer das Inhaltsverzeichnis."""
    res = []
    n = 0
    in_code = False
    for ln in note.lines:
        if ln.startswith("```"):
            in_code = not in_code
            continue
        if in_code:
            continue
        m = re.match(r"^## (.+?)\s*$", ln)
        if m:
            text = m.group(1)
            if with_figure and (note.name, text) == FIGURE_BEFORE:
                n += 1
                res.append((f"{note.number}.{n}", "Tasten-Schaubild", f"{note.chapter_id}-schaubild"))
            n += 1
            res.append((f"{note.number}.{n}", text, note.heads[text]))
    return res


def main() -> int:
    out_path = Path(sys.argv[1]) if len(sys.argv) > 1 else HELPER / "full_concept.html"
    notes = [Note(name, i + 1) for i, name in enumerate(NOTES)]
    for n in notes:
        NOTE_BY_NAME[n.name] = n
        scan_headings(n)
    figure_html = render_figure()
    with_figure = bool(figure_html)
    toc = {n.name: collect_toc(n, with_figure) for n in notes}
    body = "\n".join(render_note(n, figure_html) for n in notes)
    total_offen = sum(OFFEN_COUNT.values())
    def chapter_line(n):
        cnt = OFFEN_COUNT[n.name]
        of = n.heads.get("Offene Fragen")
        parts = [f'{cnt} Markierung{"en" if cnt != 1 else ""} im Text'] if cnt else []
        if of:
            parts.append(f'Abschnitt <a href="#{of}">Offene Fragen</a>')
        detail = ", ".join(parts) or "keine offenen Punkte"
        return f'<li><a href="#{n.chapter_id}">{html.escape(n.title)}</a>: {detail}</li>'

    per_chapter = "".join(chapter_line(n) for n in notes)
    page = f"""<!doctype html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Spielkonzept: virtuelles Haustier (ESP32 Tamagotchi) – Gesamtkonzept zum Review</title>
<style>{CSS}</style>
</head>
<body>
<div class="layout">
<nav class="toc"><div class="t">Inhalt</div>{build_toc(notes, toc)}</nav>
<main>
<h1>Spielkonzept: virtuelles Haustier</h1>
<p class="sub">ESP32 Tamagotchi · Gesamtkonzept zum Review · Stand {date.today().strftime('%d.%m.%Y')}</p>
<div class="review">
<h2>Hinweise zum Review</h2>
<p>Dieses Dokument fasst das gesamte Spielkonzept in einer Datei zusammen; es beschreibt, <strong>wie sich das Spiel spielt</strong>, nicht wie es gebaut wird. Alles ohne Markierung gilt als gesetzt. Was noch nicht entschieden ist, trägt die Markierung <span class="offen">offen</span>, oft mit einem Vorschlag; dazu sind Rückmeldungen besonders willkommen.</p>
<p>Insgesamt <strong>{total_offen} Markierungen</strong> im Text; dazu kommen die Abschnitte „Offene Fragen“ der Kapitel:</p>
<ul>{per_chapter}</ul>
<p>Das Tasten-Schaubild steht in Kapitel <a href="#{notes[-1].chapter_id}-schaubild">{notes[-1].number}</a>.</p>
</div>
{body}
<footer>Erzeugt aus docs/konzept/*.md mit tools/html-helper/build_full_concept.py. Änderungen bitte im Quell-Markdown vornehmen, nicht in dieser Datei.</footer>
</main>
</div>
<script>{JS}</script>
</body>
</html>
"""
    out_path.write_text(page, encoding="utf-8")
    print(f"{out_path}  ({out_path.stat().st_size // 1024} KiB, {total_offen} offene Punkte)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
