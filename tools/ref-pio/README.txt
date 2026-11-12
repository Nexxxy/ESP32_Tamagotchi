PlatformIO-Referenzbuild (T3) - Referenzpaket
==============================================

Zweck
-----
Messlatte fuer T5-T8: Compiler-Flags, Include-/Define-Listen, Link-Zeile,
Bibliotheksreihenfolge und die Images (bootloader.bin, partitions.bin,
boot_app0.bin, firmware.bin) des Bazel-Builds werden gegen diese
PlatformIO-Referenz verglichen.

Herkunft
--------
- platform espressif32 6.10.0
- framework-arduinoespressif32 3.20017.241212+sha.dcc1105b
- toolchain-xtensa-esp32 8.4.0+2021r2-patch5 (gcc 8.4.0, esp-2021r2-patch5)
- esptool 4.5.1 (tool-esptoolpy)
- Board nodemcu-32s
- Sketch project/src/main.cpp: 115200 Baud, gibt jede Sekunde
  "Hello ESP32 NodeMCU #<Zaehler>" mit laufendem Zaehler aus.
- Gebaut in einem Wegwerf-Projekt mit "pio run -v" (PlatformIO aus penv).

Platzhalter
-----------
Alle rechnerspezifischen Pfade sind durch Platzhalter ersetzt. Ersetzt wurden
nur Pfade; Reihenfolge, Flags, Zahlen und Hashes sind unveraendert. Der Rest
des Pfades behaelt seine Original-Trenner ("/", "\" oder in Python-repr "\\").
Die Ersetzung ignoriert Gross-/Kleinschreibung: in artifacts/embedded_strings.txt
steht ein DWARF-String im Original kleingeschrieben (c:\\users\\...\\.platformio\\
packages\\toolchain-...), er erscheint hier ebenfalls als ${TC}.

  Platzhalter  Bedeutung (Original auf dem Referenzrechner)
  -----------  ---------------------------------------------------------------
  ${PIO_HOME}  PlatformIO-Home: C:\Users\<Benutzer>\.platformio
  ${FW}        ${PIO_HOME}\packages\framework-arduinoespressif32
  ${TC}        ${PIO_HOME}\packages\toolchain-xtensa-esp32@8.4.0+2021r2-patch5
  ${PY}        ${PIO_HOME}\penv\Scripts\python.exe
  ${SCRATCH}   temporaeres Arbeitsverzeichnis des T3-Laufs (Rohdaten, Logs)
  ${PROJ}      Referenzprojekt (proj1): ${SCRATCH}\ref\proj1
  ${PROJ2}     Vergleichsprojekt mit anderem, 56 Zeichen laengerem Pfad:
               ${SCRATCH}\ref\proj2\p2_a_considerably_longer_directory_name_for_path_length

Relative Pfade wie .pio\build\nodemcu-32s\... sind relativ zum jeweiligen
Projektverzeichnis und unveraendert.

Inhalt
------
project/platformio.ini           Projektdatei des Referenzbuilds (woertlich).
project/src/main.cpp             Sketch des Referenzbuilds (woertlich).

flags/compile_core_cpp.txt       Compile-Zeile cores/esp32/HardwareSerial.cpp (Core C++), einzeilig plus ein Argument pro Zeile.
flags/compile_core_cpp_main.txt  Compile-Zeile cores/esp32/main.cpp (Core C++), gleiches Format.
flags/compile_core_c.txt         Compile-Zeile cores/esp32/esp32-hal-gpio.c (Core C), gleiches Format.
flags/compile_main.txt           Compile-Zeile des Sketches src/main.cpp, gleiches Format.
flags/compile_asm.txt            Vermerk: kein Assembler-Compile im Build.
flags/compile_library.txt        Vermerk: keine Arduino-Bibliothek kompiliert (LDF: No dependencies).
flags/compile_flag_checks.txt    Uniformitaet der Core-Flags, Unterschiede Core/Sketch und C/C++, Einzel-Flag-Checks.
flags/link.txt                   Link-Zeile firmware.elf, einzeilig woertlich plus ein Argument pro Zeile.
flags/link_breakdown.txt         Link-Zeile nach Kategorien (-T, -L, --wrap, -u, -l, ...) und Positionsfolge.
flags/ar.txt                     ar-/ranlib-Aufrufe fuer libFrameworkArduino.a.
flags/bootloader_cmd.txt         esptool elf2image fuer bootloader.bin.
flags/esptool_elf2image.txt      esptool elf2image fuer firmware.bin (--elf-sha256-offset 0xb0).
flags/partitions_cmd.txt         gen_esp32part.py fuer partitions.bin (default.csv).

lists/includes_core.txt          196 Include-Pfade des Core-Compiles in Originalreihenfolge (absolut und relativ zu ${FW}).
lists/includes_main.txt          197 Include-Pfade des Sketch-Compiles (zusaetzlich -Isrc) plus Vergleich mit Core.
lists/defines.txt                Defines: 18 im Core, 17 im Sketch (ohne ARDUINO_CORE_BUILD), Original und sortiert.
lists/compiled_sources_all.txt   Alle 47 kompilierten Quellen in Log-Reihenfolge (46 Core + src/main.cpp).
lists/core_sources.txt           Inventar cores/esp32 und variants/nodemcu-32s: 46 kompiliert, 58 nicht kompiliert.
lists/sdk_libs_link_order.txt    433 -l-Eintraege in Link-Reihenfolge (ein Name pro Zeile).
lists/sdk_libs_link_order_annotated.txt  Dieselben 433 Eintraege mit aufgeloester .a-Datei und Duplikat-Markierung.

artifacts/sha256.txt             SHA-256 und Groessen von firmware.bin/.elf/.map, bootloader.bin, partitions.bin,
                                 boot_app0.bin fuer drei Laeufe: proj1 Erstbuild, proj2 (anderer Pfad), proj1 nach clean.
artifacts/firmware_masked_sha256.txt  Maskierter SHA-256 von firmware.bin (T8): die 65 vom ELF-Hash abhaengigen
                                 Bytes auf 0 gesetzt; Vergleichswert fuer tools/ps/verify-image.ps1.
artifacts/elf_facts.txt          size, size -A, .comment (Compiler-Version) und Symbole setup/loop/app_main des ELF.
artifacts/map_facts.txt          Verdichtete Fakten aus firmware.map (Archive-Member-Reihenfolge, Symbolzeilen), nicht die Map.
artifacts/embedded_strings.txt   Pfad- und Zeitstempel-Strings in firmware.bin und firmware.elf mit Offsets.
artifacts/repro_diff_proj1_vs_clean_rebuild.txt  Byte-Vergleich proj1 Erstbuild gegen Rebuild nach clean.
artifacts/repro_diff_proj1_vs_proj2.txt          Byte-Vergleich proj1 gegen proj2 (anderer Projektpfad).
artifacts/compare_first_vs_clean_rebuild.txt     Vergleich der Verbose-Logs Erstbuild gegen clean-Rebuild.
artifacts/compare_first_vs_proj2.txt             Vergleich der Verbose-Logs proj1 gegen proj2.

scripts/extract.py               Zerlegt das Verbose-Log in flags/*.txt und lists/*.txt.
scripts/analyze.py               Kopiert die Build-Artefakte, hasht sie, schreibt elf_facts.txt und map_facts.txt.
scripts/diff_artifacts.py        Erklaert Byte-Unterschiede zweier Builds (bin, ELF-Sektionen, Projektpfad).
scripts/compare_logs.py          Vergleicht zwei Verbose-Logs nach Normalisierung von Projektpfad/Tempdateien/Zeiten.
scripts/path_strings.py          Sucht Pfad- und Zeitstempel-Strings in firmware.bin/.elf.
scripts/capture_state.ps1        Haelt den PlatformIO-Paketstand fest (Ordner + pio pkg list --global).

Bewusst NICHT im Repo: die Rohlogs (build_verbose*.log, je ca. 1,1 MB),
compile_commands.json, firmware.map, alle Binaerdateien (.bin, .elf) und die
Projektverzeichnisse (.pio). Sie liegen nur im temporaeren T3-Arbeitsverzeichnis
und lassen sich wie unten beschrieben neu erzeugen. "Source: logs/... line N"
in den Dateien verweist auf diese Rohlogs.

Hashes und Reproduzierbarkeit
-----------------------------
- Die Hashes in artifacts/sha256.txt gelten fuer die Binaries mit den
  ORIGINALPFADEN, d. h. fuer einen Build mit
  ${FW} = C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32.
- firmware.bin enthaelt __FILE__-Strings mit dem Framework-Pfad (siehe
  artifacts/embedded_strings.txt, z. B. ${FW}/cores/esp32/HardwareSerial.cpp)
  firmware.bin ist deshalb nur bei genau diesem Framework-Pfad
  byte-reproduzierbar. Datum/Zeit im App-Deskriptor (Offset 0x70/0x80,
  "Mar  5 2024 12:36:24") stammen aus der vorgebauten SDK-Bibliothek und sind
  fest.
- bootloader.bin, partitions.bin und boot_app0.bin sind pfadunabhaengig
  (in allen drei Laeufen identisch).
- Gleicher Projektpfad, Rebuild nach "pio run -t clean": alle Images und das
  ELF byte-gleich, Verbose-Log zeilengleich (nach Normalisierung von
  Tempdateinamen und Zeitangaben).
- Anderer Projektpfad (proj2): im ELF aendern sich nur DWARF-Sektionen
  (.debug_info, .debug_str; keine SHF_ALLOC-Sektion). In firmware.bin
  unterscheiden sich nur die 65 vom ELF-Hash abhaengigen Bytes: 32 Bytes
  SHA-256 des ELF bei Offset 0xb0 und 33 Bytes am Ende (Pruefsumme plus
  angehaengter SHA-256 des Images).

Neu erzeugen
------------
1. Wegwerf-Projekt ausserhalb des Repos anlegen, project/platformio.ini und
   project/src/main.cpp hineinkopieren.
2. Optional vorher/nachher den Paketstand sichern:
   scripts\capture_state.ps1 -Tag before -OutDir <dir>
3. Im Projekt mit dem penv-PlatformIO bauen und das Log sichern:
   ${PIO_HOME}\penv\Scripts\pio.exe run -v > logs\build_verbose.log
4. Mit ${PY} -I (Pfade als Argumente):
   - scripts/extract.py <log> <ausgabe_dir> <projekt_dir>
   - scripts/analyze.py <projekt_dir> <ausgabe_dir>\artifacts <label>
   - scripts/diff_artifacts.py <artefakte_A> <artefakte_B> <projekt_A> <projekt_B>
   - scripts/compare_logs.py <log_A> <log_B> <projekt_A> <projekt_B>
   - scripts/path_strings.py <firmware.bin> <firmware.elf>
   PlatformIO-Home kommt aus PLATFORMIO_CORE_DIR, sonst ~/.platformio.
5. Vor dem Einchecken alle absoluten Pfade durch die Platzhalter oben ersetzen
   (keine Benutzernamen, keine temporaeren Pfade ins Repo); Dateien als ASCII
   mit LF speichern.
