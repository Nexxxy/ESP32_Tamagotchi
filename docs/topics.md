---
type: meta
status: aktuell
hub: true
---

# Subsysteme

Die Typ-Ordner schneiden die Doku nach **Dokumentart**. Diese Seite schneidet
sie quer dazu nach **Subsystem** — über die Eigenschaft `topic` im
Frontmatter jeder Note.

Nützlich, wenn die Frage nicht „wo steht die Architektur" lautet, sondern
„was wissen wir über Subsystem X" — Architektur, Vertrag, Befunde und Pläne
dazu liegen in vier verschiedenen Ordnern, tragen aber dasselbe `topic`.

| Topic | Was dahinter steckt |
|---|---|
| `system` | Schichtenübergreifend (Verzeichnisbaum, Import-Regeln, Gesamtarchitektur) |
| `betrieb` | Betriebsabläufe (Start, Release, Wartung) |
| `build` | Bazel-Build, Toolchain, Repo-Layout (`libs/`, `src/`, `h/`, `tools/`), Image-Erzeugung und Flashen |
| `spiel` | Das Spiel selbst: Spielkonzept und Spiellogik des virtuellen Haustiers (Werte, Lebenszyklus, Aktionen) |
| `hardware` | Die Geräte-Hardware: Schaltplan, Pinbelegung, Stromversorgung, Board-Layouts |

Ein neues Topic wird hier und in [[index]] eingetragen, bevor es vergeben
wird — sonst entstehen Synonyme (`frontend` neben `ui`), und die
Querverbindung zerfällt.

## Alles nach Subsystem

![[topics.base]]
