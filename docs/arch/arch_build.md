---
type: arch
topic: build
status: aktuell
---

# Architektur: Build, Toolchain und Firmware-Images

Ist-Stand des Subsystems `build`: Ein Monorepo, das die Firmware für ein
**ESP32 NodeMCU-32S** (Chip ESP32-D0WD-V3, 4 MB Flash) komplett mit **Bazel**
baut. PlatformIO liefert nur Werkzeuge und vorkompilierte Teile (Compiler,
`esptool`, Python, Framework mit SDK-Blobs); der Build selbst und die
Quellverwaltung gehören dem Repo. Das Warum steht im Log [[decisions]], die
verbindlichen Regeln in [[spec_build]], Messungen in [[research]] (Befunde zum
Thema `build`), die Bedienung in [[howto_build_flash]] und [[howto_setup]].

## Gesamtbild

```
~/.platformio (PlatformIO, nur Werkzeuge)
  toolchain-xtensa-esp32 (gcc)   tool-esptoolpy + penv-Python   framework-arduinoespressif32
        |                                |                        (Core, SDK-Blobs, boot_app0,
        |                                |                         Partitionstabellen)
setup.ps1 --> .env.local.ps1 (ESP_*-Pfade) ------------------------+--> libs/pIO-IDF/ (SDK-Kopie)
   (sucht auch MSYS2-GCC:  HOST_CC_*-Pfade)
        |
   bz.ps1 / start_env.ps1  (laden die ESP_*- und HOST_CC_*-Variablen, rufen Bazel)
        |
   Bazel: @xtensa_gcc (Toolchain) und @esp_tools (esptool, Framework-Dateien);
          @host_gcc (PC-Compiler aus MSYS2) baut PC-Programme, z. B. //tools/sim:hello
        |
   libs/pIO-IDF + libs/arduino_esp32 --> //src:app --> //src:firmware (ELF, Map)
                                                          |
                                                   //src:image (vier .bin)
                                                          |
                              //src:flash (esptool write_flash oder Flash über den debugMonitor)   //src:monitor (miniterm)
```

Bazel bezieht seine eigenen Abhängigkeiten (Regelsätze aus dem Bazel Central
Registry) aus `vendor/`; nach der Einrichtung braucht der Build kein Netz.

## Verzeichnislayout

| Pfad | Inhalt |
|---|---|
| `src/` | eigene Quellen (`main.cpp`, `app.*`, `gameplay.*`, `minigame_run.*`, `timekeeping.*`, `commands.*`, `hal/`, `core/`, `minigames/`, `visu/`; [[arch_firmware]]) und `BUILD.bazel` mit den Firmware-Zielen |
| `h/` | eigene Header (`app_config.h`: Baudrate, Display-, Tasten- und RTC-Pins, Display-Werte, Zeit- und WLAN-Werte), Ziel `//h:headers` |
| `libs/pIO-IDF/` | vorkompiliertes ESP-IDF-SDK (Header, Archive, Linker-Skripte, Bootloader-ELF); Kopie aus PlatformIO, git-ignoriert, eingecheckt sind nur die Lockfiles und `BUILD.bazel` |
| `libs/arduino_esp32/` | Arduino-Core samt Variante `nodemcu-32s`, binärgetreue Kopie, eingecheckt |
| `libs/NexLogMonitor/`, `libs/SoftwareSerial/`, `libs/ghostl/` | Logger der Firmware und seine Fremd-Abhängigkeiten, eingecheckt ([[arch_build_libs#Logging-Libs]]) |
| `libs/LUXEL/` | Grafik-Bibliothek, eigener Code im Repo, gehört dem Grafik-Entwickler ([[arch_visu]], [[arch_build_libs#LUXEL]]) |
| `libs/WorldTime/` | Zeit-Lib, eigener Code im Repo, allgemein ([[arch_worldtime]], [[arch_build_libs#WorldTime]]) |
| `libs/BUILD.bazel` | Sammelziel `//libs` |
| `platforms/` | Plattformen `esp32` und `x86`, Constraint `mcu` |
| `tools/toolchain/` | Repo-Regeln `@xtensa_gcc` und `@host_gcc`, `cc_toolchain`-Konfigurationen, Plattform-Übergang für PC-Programme (`host_binary.bzl`) |
| `tools/sim/` | PC-Programme (Simulator, Tests), gebaut mit dem MSYS2-GCC |
| `tools/fw/` | PC-Programme für den plattformneutralen Firmware-Code (Fachtests von Scheduler, Tasten-Entprellung, Halte-Erkenner und virtuellen Tasten, Panel-Geometrie, Zeilenleser der Konsole, Zeit-Lib, Bild-ID, Pet-Modell, Ring-Menü und Screen-Maschine, Minuten-Zusammenfassung, Minispiel-Sitzung und Hindernislauf, [[arch_firmware#Fachtests]]; dazu die Liste der fehlenden Grafiken `catalog`) |
| `tools/pcsim/` | PC-Simulator der Firmware und Läufer der Usecases ([[arch_pcsim]]) |
| `tests/` | Usecases, Startzustände und Prüfdateien der Leser ([[spec_test]]) |
| `tools/config/` | Repo-Regel `local_config`: macht Einstellungen je Rechner (`APP_WLAN_STATUS`) aus der Umgebung zu Defines ([[arch_build_umgebung#Lokale Einstellungen je Rechner]]) |
| `tools/idf/` | Regeln `idf_headers` und `idf_link`, Provider `IdfLinkInfo` |
| `tools/esp/` | Link-, Image-, Flash- und Monitor-Regeln (mit der debugMonitor-Anbindung), Repo-Regel `@esp_tools` |
| `tools/ps/` | PowerShell-Funktionen von `setup.ps1`, `start_env.ps1`, `bz.ps1` und Hilfsskripte (u. a. `dbgmon.ps1`, der Aufruf der `dbgmon`-CLI, und `test.ps1`, die Tests, [[howto_test]]) |
| `tools/bazel/` | portables `bazel.exe`, git-ignoriert |
| `tools/ref-pio/` | PlatformIO-Referenzpaket (Messlatte für Flags und Images) |
| `tools/uv/` | portables uv samt projektlokalem Python und Cache für die Analyse-Skripte unter `helper/analysis/`, git-ignoriert |
| `tools/*.yaml` | Pins (`pio-pins.yaml`, `bazel-pins.yaml`, `host-pins.yaml`, `uv-pins.yaml`) |
| `vendor/` | Bazel-Abhängigkeiten aus `bazel vendor`, git-ignoriert; eingecheckt nur `VENDOR.bazel` |
| `_build/` | Output-Root von Bazel, git-ignoriert (`bazel-*`-Links an der Wurzel ebenso) |
| Wurzel | `setup.ps1`, `start_env.ps1`, `bz.ps1`, `.bazelrc`, `.bazelversion`, `.bazelignore`, `MODULE.bazel`, `MODULE.bazel.lock`, `BUILD.bazel`, `.vscode/settings.json`; erzeugt: `.env.local.ps1` |

## Die Teile

- [[arch_build_umgebung]] — Einrichtung (`setup.ps1`), Suche des PC-Compilers,
  Umgebung (`.env.local.ps1`, `start_env.ps1`, `bz.ps1`), uv und Python für die
  Analyse-Skripte, Pins und Lockfiles, `vendor/`, Bazel-Konfiguration.
- [[arch_build_toolchain]] — Plattformen, Repo-Regeln `@xtensa_gcc` und
  `@esp_tools`, `cc_toolchain`, Flags in Referenz-Reihenfolge, `__FILE__`-Abbildung.
- [[arch_build_host]] — PC-Toolchain: MSYS2-GCC als zweite C++-Toolchain
  (`@host_gcc`), Flags, Plattform-Übergang für PC-Programme.
- [[arch_build_libs]] — SDK-Paket und Arduino-Core, Logging-Libs, Regeln
  `idf_headers` und `idf_link`, Provider-Vertrag zwischen SDK, Core und Firmware.
- [[arch_build_firmware]] — Link-Regel, Firmware-Ziele, Image-Regel, Flash- und
  Monitor-Ziel samt debugMonitor-Anbindung, Image-Prüfung gegen die Referenz.

## Grenzen

Nicht Teil des Builds: OTA-Update und weitere Arduino-Libs außer dem Core; sie
stehen als Ideen in [[todo]]. PC-Programme baut die zweite Toolchain
([[arch_build_host]]); eine Testregel (`bazel test`) gibt es nicht. Der Build
kennt keine Bash: Bazel-Regeln laufen über Starlark und `ctx.actions.run` mit
dem PlatformIO-Python.
