---
type: research
status: aktuell
hub: true
---

# Research: Empirische Befunde

Messungen, Datenanalysen und aus der Umsetzung gelernte Erkenntnisse —
das empirische Fundament hinter [[arch]] und
[[decisions]]. Pflege-Regeln: [[doc-guide]].

## Bestand

![[research.base]]

## Index der Erkenntnisse (9.x)

Die 9.x-Nummerierung ist über alle Notes hinweg stabil (Zitierform:
„research_<topic> 9.3") und wird fortlaufend vergeben. Jeder Befund trägt
eine Block-ID und ist direkt verlinkbar: `[[research_<topic>#^9-3]]`.

Jede Nummer ist genau einmal vergeben. Neue Befunde bekommen ab **9.1**
aufwärts eine Nummer. Wer eine vergibt, prüft mit
`python _hooks/befunde.py`, ob sie frei ist — das Skript warnt bei
Doppelvergabe.

Die Tabelle erzeugt `_hooks/befunde.py` — nicht von Hand ändern.

<!-- BEFUNDE:START -->
| Nr. | Befund | Note |
|---|---|---|
| 9.1 | [[research_build#^9-1\|Referenzbuild: Aufbau und Compiler]] | [[research_build]] |
| 9.2 | [[research_build#^9-2\|Compile-Flags, Defines und Includes]] | [[research_build]] |
| 9.3 | [[research_build#^9-3\|Quellen-Inventar des Cores]] | [[research_build]] |
| 9.4 | [[research_build#^9-4\|Link-Aufruf und SDK-Libs]] | [[research_build]] |
| 9.5 | [[research_build#^9-5\|Images und Größen]] | [[research_build]] |
| 9.6 | [[research_build#^9-6\|Reproduzierbarkeit und `__FILE__`]] | [[research_build]] |
| 9.7 | [[research_build#^9-7\|Xtensa-Toolchain unter Bazel]] | [[research_build]] |
| 9.8 | [[research_build_sdk#^9-8\|SDK-Paket unter Bazel]] | [[research_build_sdk]] |
| 9.9 | [[research_build_umgebung#^9-9\|Preflight: Gerät, PlatformIO und Werkzeugversionen]] | [[research_build_umgebung]] |
| 9.10 | [[research_build_umgebung#^9-10\|Windows-Befunde unter Bazel]] | [[research_build_umgebung]] |
| 9.11 | [[research_build_umgebung#^9-11\|Einrichtungs- und Umgebungsskripte: Paketbindung und Nachtests]] | [[research_build_umgebung]] |
| 9.12 | [[research_build_core#^9-12\|Core vendoren und Lizenz]] | [[research_build_core]] |
| 9.13 | [[research_build_core#^9-13\|Core-Objekte: Byte-Vergleich, Flags, Archiv]] | [[research_build_core]] |
| 9.14 | [[research_build_core#^9-14\|`__FILE__`, Prefix-Map, mbedtls, Befehlszeile und Pfadbudget]] | [[research_build_core]] |
| 9.15 | [[research_build_firmware#^9-15\|Link-Regel `esp32_link`, Compile der eigenen Quelle]] | [[research_build_firmware]] |
| 9.16 | [[research_build_firmware#^9-16\|ELF-, Map- und Image-Vergleich mit der Referenz]] | [[research_build_firmware]] |
| 9.17 | [[research_build_firmware#^9-17\|Pfadbudget, Befehlszeile und Regression]] | [[research_build_firmware]] |
| 9.18 | [[research_build_firmware#^9-18\|Image-Regeln `esp32_image` und Repo-Regel `esp_tools`]] | [[research_build_firmware]] |
| 9.19 | [[research_build_firmware#^9-19\|Image-Vergleich mit der Referenz]] | [[research_build_firmware]] |
| 9.20 | [[research_build_firmware#^9-20\|Verifikationsskript, Negativtests, Pfadbudget und Regression]] | [[research_build_firmware]] |
| 9.21 | [[research_build_betrieb#^9-21\|Flash- und Monitor-Ziel]] | [[research_build_betrieb]] |
| 9.22 | [[research_build_betrieb#^9-22\|Port-Erkennung in `setup.ps1`]] | [[research_build_betrieb]] |
| 9.23 | [[research_build_betrieb#^9-23\|Gerätetest: Flashen und serielle Ausgabe]] | [[research_build_betrieb]] |
| 9.24 | [[research_build_betrieb#^9-24\|`bazel vendor`: Inhalt und Reproduzierbarkeit]] | [[research_build_betrieb]] |
| 9.25 | [[research_build_betrieb#^9-25\|Netzfreier Build und Gegenprobe]] | [[research_build_betrieb]] |
| 9.26 | [[research_build_betrieb#^9-26\|Update-Weg für Bazel-Abhängigkeiten und Nebenbefunde]] | [[research_build_betrieb]] |
| 9.27 | [[research_spiel_erstwerte#^9-27\|Kennzahlen je Profil]] | [[research_spiel_erstwerte]] |
| 9.28 | [[research_spiel_erstwerte#^9-28\|Licht vergessen: der Härtefall der Nacht]] | [[research_spiel_erstwerte]] |
| 9.29 | [[research_spiel_erstwerte#^9-29\|Takt und Aufwand je Altersstufe]] | [[research_spiel_erstwerte]] |
| 9.30 | [[research_spiel_erstwerte#^9-30\|Tageszeit-Spitzen des Bedarfs]] | [[research_spiel_erstwerte]] |
| 9.31 | [[research_spiel_erstwerte#^9-31\|Langeweile-Spirale: Spielen erst ab HP 80]] | [[research_spiel_erstwerte]] |
| 9.32 | [[research_spiel_balancing#^9-32\|Kennzahlen mit den neuen Standardwerten]] | [[research_spiel_balancing]] |
| 9.33 | [[research_spiel_balancing#^9-33\|Unruhige Nacht: Zustand am Morgen]] | [[research_spiel_balancing]] |
| 9.34 | [[research_spiel_balancing#^9-34\|Allein-Schutz: Schultag ohne Betreuung]] | [[research_spiel_balancing]] |
| 9.35 | [[research_spiel_balancing#^9-35\|Baby-Takt mit den neuen Stufen-Faktoren]] | [[research_spiel_balancing]] |
| 9.36 | [[research_spiel_balancing#^9-36\|HP-Verluste und Schwierigkeits-Hebel]] | [[research_spiel_balancing]] |
| 9.37 | [[research_spiel_balancing#^9-37\|Kennzahlen mit den aktuellen Standardwerten, Stufe Normal]] | [[research_spiel_balancing]] |
| 9.38 | [[research_spiel_balancing#^9-38\|Schwierigkeitsstufen: Faktoren je Strafart]] | [[research_spiel_balancing]] |
| 9.39 | [[research_spiel_balancing#^9-39\|Balancing nach den Runden J und K: Schwierigkeit, Schultag, Baby-Takt]] | [[research_spiel_balancing]] |
<!-- BEFUNDE:END -->
