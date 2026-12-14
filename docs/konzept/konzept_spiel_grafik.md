---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Grafiken und Animationen

Teil von [[konzept_spiel]]. Welche Bilder das Spiel braucht, als Baum: jedes
stehende Bild (Sprite) und jede Animation, die das Konzept verlangt, mit der
Stelle, an der es sie verlangt. Die Liste ist die Bestellung für die
Grafiken; wie sie entstehen und gespeichert werden, ist offen
([[konzept_spiel#Präsentation]]) und wird mit den echten Grafiken geklärt.
Bis dahin zeichnet die Grafik-Engine für jede Kennung einen beschrifteten
Platzhalter-Kasten (Vorhaben „Basis-Renderer“ in [[todo]]).

## Zusammenfassung

Stil: Pixel-Art, kleine Sprites in der Größenordnung 32×32, groß
hochskaliert, mit begrenzter Palette und wenigen Phasen je Bewegung
([[konzept_spiel#Präsentation]]). Der größte Block sind die Tiere: drei Arten
in fünf Altersstufen, jede mit einem Satz Animationen. Dazu kommen Eier,
Engel, das Zimmer mit seinen Varianten, Symbole für Gründe und Ursachen,
Menü-Icons und einfache Screens. Die Minispiele brauchen eigene Grafiken,
sobald sie geplant sind.

**Legende:**

- **[S]** stehendes Bild (Sprite), **[A n]** Animation mit etwa n Phasen.
- **[P]** gehört zum ersten Platzhalter-Satz, mit dem das Spiel am Gerät
  läuft (Vorhaben „Firmware-Architektur“ und „Spielkern“ in [[todo]]); alles andere kommt
  mit den echten Grafiken.
- **[offen]** Gestaltung oder Bedarf noch nicht entschieden; **Vorschlag:**
  nicht im Konzept gefordert, aber naheliegend.
- Die Kennung in `Code-Schrift` ist ein Arbeitsname, damit Liste, Grafiken
  und Code dieselben Namen benutzen.

## Überblick

```text
Grafik
├── Tiere            3 Arten × 5 Stufen, je ein Satz Animationen
├── Eier             3 Arten: Auswahl, liegt da, Schlüpfen
├── Engel            3 Arten: Flug in den Himmel, schwebt
├── Zimmer           Hintergrund, Fenster, Lampe, Tür, Häufchen, Dunkelheit
├── Symbole          Gründe einer Ablehnung, Todesursache, Zustände
├── Menüs            Aktionsmenü, Futter, Status, Schwierigkeit, Rückfrage, Sperrcode
├── Screens          Neu, Uhr stellen, coming soon, Reset, Start
├── Schrift          Pixel-Font
└── Minispiele       später, eigener Plan
```

## Tiere

Je **Art** (Kätzchen `katze`, Hund `hund`, Eule `eule`) und je **Stufe**
(Baby `baby`, Kind `kind`, Jugendlicher `jugend`, Erwachsen `erwachsen`, Alt
`alt`) ein eigener Satz; das sind 15 Sätze. Kennung:
`tier/<art>/<stufe>/<animation>`.

- **Grundhaltungen**
  - `stehen` [A 2–4] [P] — wach, gesund, Ruhe-Animation im Zimmer
    (Atmen, Blinzeln). Im Platzhalter-Satz nur ein Tier je Art mit zwei
    Phasen.
  - `liegt` [A 2] — liegt bei niedriger HP nur herum
    ([[konzept_spiel#Präsentation]]).
  - `krank` [A 2] — krankes Tier; ob es ein eigenes Symbol trägt, ist offen
    ([[konzept_spiel_werte#Krankheit]]).
  - `muede` [A 2] — Vorschlag: gähnt, wenn es ein Nickerchen bräuchte.
- **Schlaf**
  - `schlaeft` [A 2] — Nachtschlaf und Nickerchen, mit Zzz
    ([[konzept_spiel_tag#Schlafen und Aufwachen]]). Im dunklen Zimmer
    dieselbe Animation in der Nacht-Palette (s. [[#Zimmer]]).
  - `einschlafen` [A 2–3], `aufwachen` [A 2–3] — Übergänge; Vorschlag.
- **Reaktionen auf Aktionen** (Ergebnis-Bild nach einer Aktion,
  [[konzept_spiel_bedienung#Aktionsmenü]])
  - `frisst` [A 2–4] — mit dem Futter-Sprite davor (s. [[#Menüs]]).
  - `kopfschuetteln` [A 2–3] [P] — lehnt ab; dazu ein Symbol für den Grund
    (s. [[#Symbole]]).
  - `freut_sich` [A 2] — Vorschlag: nach Spielen und Kuchen.
  - `nimmt_pille` [A 2], `wird_gebadet` [A 2–4], Sauber machen — erst mit den
    Pflege-Minispielen; bis dahin „coming soon“ ohne Animation
    ([[konzept_spiel_minispiele]]).
- **Entwicklung des Tiers** (Stufenwechsel, [[konzept_spiel_leben#Enden]])
  - `entwicklung` [A ~3 s] — das Tier verwandelt sich sichtbar in die nächste
    Stufe: vier Übergänge je Art (Baby → Kind → Jugendlicher → Erwachsen →
    Alt). Vorschlag: ein gemeinsamer Verwandlungs-Effekt (Funkeln, Aufblitzen)
    über dem alten und dem neuen Sprite statt zwölf eigener Animationen.
- **Tot** (schlechtes Ende, [[konzept_spiel_leben#Enden]])
  - `tot` [S] — das Tier mit Kreuzchen-Augen, in jeder Stufe möglich.
    Vorschlag: die Liege-Haltung der Stufe mit aufgesetzten Kreuzchen-Augen,
    statt 15 eigener Bilder. Das Ursachen-Symbol kommt aus [[#Symbole]].

## Eier

Je Art ein Ei: Kätzchen-, Hunde- und Eulen-Ei
([[konzept_spiel_leben#Ei-Auswahl]]). Kennung: `ei/<art>/<bild>`.

- `auswahl` [S] [P] — das Ei in der Ei-Auswahl, groß in der Mitte.
- `liegt` [A 2] — das Ei im Zimmer bis zum Schlüpfen; Vorschlag: wackelt ab
  und zu.
- `schluepfen` [A 3–4] — Riss, Schale bricht, das Baby der Art erscheint.

## Engel

Das gute Ende ([[konzept_spiel_leben#Enden]]). Je Art. Kennung:
`engel/<art>/<bild>`.

- `flug` [A 3–4] — das Tier fliegt als Engel in den Himmel.
- `schwebt` [A 2–4] — der Engel bleibt endlos; Schlussbild.
- Der Stern im Nachtfenster gehört zum Zimmer (s. [[#Zimmer]]).

## Zimmer

Der Hauptbildschirm und seine Varianten
([[konzept_spiel_bedienung#Zimmer]], [[konzept_spiel_tag]]). Kennung:
`zimmer/<teil>`.

- **Hintergrund**
  - `raum` [S] [P] — Wand, Boden, Platz für Tier und Häufchen.
  - **Dunkelheit** — das Zimmer bei Licht aus in der Nacht. Vorschlag: eine
    Nacht-Palette für alle Bilder im Zimmer statt eigener dunkler Sprites.
- **Fenster** [P]
  - `fenster_sonne` [S] — tagsüber.
  - `fenster_mond` [S] — nachts.
  - `stern` [S] — je Engel ein Stern im Nachtfenster, der über alle Leben
    bleibt ([[konzept_spiel_leben#Enden]]); braucht Plätze für viele Sterne.
- **Lampe** [P]
  - `lampe_an` [S], `lampe_aus` [S] ([[konzept_spiel_tag#Das Licht]]).
- **Tür**
  - `tuer` [S] — normal.
  - `tuer_zettel` [S] — in der Betreuung hängt ein Zettel an der Tür; das
    Zimmer ist leer ([[konzept_spiel_tag#Betreuung]]).
- **Häufchen** ([[konzept_spiel_werte#Hygiene]])
  - `haeufchen` [S] [P] — bis zu drei gleichzeitig, an festen Plätzen.
  - `gestank` [A 2–3] — Wölkchen über einem Häufchen, das schon schadet.
  - `fliegen` [A 2–3] — kreisen dazu; beide verschwinden beim Wegmachen.

## Symbole

Kleine Bilder (etwa halbe Sprite-Größe), die über oder neben dem Tier
erscheinen. Kennung: `symbol/<name>`.

- **Gründe einer Ablehnung** (Kopfschütteln mit Symbol,
  [[konzept_spiel_bedienung#Aktionsmenü]])
  - `hunger` — fehlendes Bedürfnis bei der Medizin; Spielen zu hungrig.
  - `langeweile` — fehlendes Bedürfnis bei der Medizin.
  - `schmutz` — fehlendes Bedürfnis bei der Medizin.
  - `satt` (voller Bauch) — Futter abgelehnt.
  - `muede` (Zzz) — Spielen, weil zu müde.
  - `schwach` — Kuchen, weil zu schwach; Spielen nur ruhig.
  - `sauber` — Baden, weil schon sauber.
  - `kein_haeufchen` — Sauber machen ohne Häufchen.
  - `noch_tag` (Sonne) — Licht aus außerhalb der erlaubten Zeit.
  - `uhr` mit Restzeit — Abholen vor der Mindestdauer
    ([[konzept_spiel_bedienung#Betreuung und Sperrcode]]); die Restzeit als
    Text (s. [[#Schrift]]).
- **Todesursache** im Tot-Bild: `hunger`, `schmutz`, `langeweile`, `krankheit`
  (die ersten drei sind dieselben Bilder wie oben).
- **Zustände**
  - `krank` — **[offen]** ob es ein eigenes Krankheits-Symbol gibt
    ([[konzept_spiel_werte#Krankheit]]).
  - `zzz` [A 2] — zum Schlafen; kann `muede` sein.

## Menüs

Ring-Menüs ([[konzept_spiel_bedienung]]). Je Eintrag ein Icon; dazu ein
Auswahlrahmen. Kennung: `menue/<menü>/<eintrag>`.

- **Aktionsmenü** [P]
  - `spielen`, `fuettern`, `sauber_machen`, `baden`, `medizin` (Pille),
    `betreuung`, `zurueck` [S]
  - `auswahl` [S] — Rahmen bzw. Markierung des gewählten Eintrags.
- **Futter-Menü** ([[konzept_spiel_bedienung#Futter-Menü]])
  - `fisch` [S] — Kätzchen.
  - `fisch_eule` [S] — die Eule hat ein eigenes Fisch-Bild.
  - `knochen` [S] — Hund.
  - `kuchen` [S], `zurueck` [S] (dasselbe wie im Aktionsmenü).
  - Die Futter-Sprites erscheinen auch beim Fressen vor dem Tier.
- **Status-Ansicht** ([[konzept_spiel_bedienung#Zimmer]])
  - Icons `hp`, `satt`, `fitness`, `spass`, `hygiene` [S] [P].
  - Die Balken und ihre Marken an den Grenzen für starken und leichten
    Mangel ([[konzept_spiel_werte]]) sind gezeichnete Formen, keine Bilder.
  - In der Ei-Phase nur die verbleibende Brutzeit als Balken (Vorschlag in
    [[open-questions]] M3).
- **Schwierigkeit** (verstecktes Menü am Eulen-Ei,
  [[konzept_spiel_bedienung]]): `normal`, `schwer`, `ultra` [S] — Vorschlag:
  ein, zwei, drei Flammen oder Sterne.
- **Rückfrage** „Wirklich abgeben?“ mit `ja` und `nein` [S]
  ([[konzept_spiel_bedienung#Betreuung und Sperrcode]]).
- **Sperrcode** — Anzeige, wie weit der Code L, R, M schon eingegeben ist;
  Vorschlag: drei Punkte, die sich füllen.

## Screens

Kennung: `screen/<name>`.

- `neu` [S] [P] — Titelbild ohne Spielstand; M startet die Ei-Auswahl
  ([[konzept_spiel_bedienung#Start und Ei-Auswahl]]).
- `uhr_stellen` [S] — die Uhr des Geräts ist ungültig.
- `coming_soon` [S] [P] — kurz eingeblendet bei Spielen, Baden, Sauber
  machen und Medizin, solange es dort nur den Platzhalter gibt.
- `reset` — Anzeige während des Haltens beim Reset; **[offen]** wie sie
  aussieht ([[konzept_spiel_bedienung#Reset]]).
- `start` — Ladebalken im Start-Fenster nach dem Einschalten (Technik,
  Vorhaben „Firmware-Architektur“ in [[todo]]); gezeichnete Form, kein Bild.
- **Abholen aus der Betreuung** — **[offen]** ob es eine eigene Animation
  gibt ([[konzept_spiel_bedienung#Offene Fragen]]).

## Schrift

- `font` [P] — ein Pixel-Font für alle Texte (Menü-Texte, „Wirklich
  abgeben?“, „coming soon“, „Uhr stellen“, Restzeit, Punkte). Umfang:
  Buchstaben mit Umlauten, Ziffern, wenige Satzzeichen.

## Minispiele

Kommen mit einem eigenen Plan ([[konzept_spiel_minispiele]]); hier nur, was
das Konzept schon nennt:

- **Wolken-Schießen:** Wolkendecke mit Lücken, Schuss, Ziel unter den Wolken
  (**[offen]**, was genau).
- **Hindernislauf:** das Tier läuft, springt und duckt sich (je Art und
  Stufe oder eine gemeinsame Spiel-Figur: **[offen]**); Hindernisse, Boden.
- **Flatterflug:** das Tier fliegt bzw. flattert; Hindernisse mit Lücken.
- **Pflege-Minispiele** Sauber machen und Baden: **[offen]**, wie sie
  aussehen.
- Ergebnis: Punkte bzw. Distanz als Zahl (s. [[#Schrift]]).

## Umfang

Grob, für die Planung der echten Grafiken (mit den Vorschlägen oben, die
Bilder sparen):

| Block | Anzahl |
|---|---|
| Tier-Sätze | 15 (3 Arten × 5 Stufen), je etwa 8 bis 10 Animationen |
| Eier | 3 × (1 Bild + 2 Animationen) |
| Engel | 3 × 2 Animationen |
| Zimmer | etwa 10 Bilder, 2 Animationen, eine Nacht-Palette |
| Symbole | etwa 14 Bilder |
| Menüs | etwa 20 Icons |
| Screens | etwa 4 Bilder |

Der erste Platzhalter-Satz **[P]** ist klein: Font, drei Eier, je Art ein
Tier mit zwei Phasen, Zimmer mit Fenster und Lampe, ein Häufchen, die
Menü- und Status-Icons, „Neu“ und „coming soon“.

## Offene Fragen

- Wie die Grafiken entstehen ([[konzept_spiel#Präsentation]]) und in
  welchem Format sie gespeichert werden (mit den echten Grafiken zu klären).
- Krankheits-Symbol, Reset-Anzeige, Abhol-Animation (s. oben).
- Ob jede Stufe eigene Grafiken für die Minispiele braucht.
- Ob die Vorschläge zum Sparen gelten: gemeinsamer Verwandlungs-Effekt,
  Tot als Liege-Haltung mit Kreuzchen-Augen, Nacht-Palette statt dunkler
  Bilder.
