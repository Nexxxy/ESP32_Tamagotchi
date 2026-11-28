---
type: spec
status: aktuell
hub: true
---

# Spec: Produkt-Scope und verbindliche Verträge

Was verbindlich gilt: Produkt-Scope, Grundannahmen und die
Schnittstellen-/Format-Verträge des Systems. Specs beschreiben das WAS im
Präsens und datumsfrei — das WIE steht in [[arch]], das WARUM in
[[decisions]]. Pflege-Regeln: [[doc-guide]].

## Bestand

![[spec.base]]

## Produkt-Scope (verbindlich)

ESP32_Tamagotchi ist ein Bazel-Monorepo, das die Firmware für ein **ESP32
NodeMCU-32S** (Arduino-Core 2.0.17, Xtensa-gcc 8.4.0) baut, als Image per USB
flasht und deren serielle Ausgabe zeigt. Nicht dazu gehören OTA-Update, weitere
Arduino-Libs außer dem Core und ein x86-Build mit Host-Tests. Die Details stehen
in [[spec_build]].

## Grundannahmen

_(leer — Laufumgebung, Datenquellen, Rahmenbedingungen.)_
