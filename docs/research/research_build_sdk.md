---
type: research
topic: build
status: aktuell
---

# Research: SDK-Paket unter Bazel

Befunde aus dem Bau des SDK-Pakets `libs/pIO-IDF/` (T5 in [[plan_build]]):
Kopie und Lockfiles, Abgleich mit der Referenz aus [[research_build#^9-2]] und
[[research_build#^9-4]], Link-Smoke, Symbolvertrag zum Core und Pfadbudget.
Fortsetzung von [[research_build]] (dort 9.1-9.7, die Note ist an der
Größengrenze). Vergangenheit, mit Datum.

## 9.8 SDK-Paket unter Bazel (2026-11-12)

**Frage:** Lässt sich das vorkompilierte ESP32-SDK aus dem Arduino-Framework als
Bazel-Paket einbinden, sodass Header-Pfade und Link-Flags mit der Referenz
übereinstimmen, der Link ohne Core durchläuft und die Windows-Pfadgrenze hält? ^9-8

**Messung:** `setup.ps1 -Update` und der Normallauf im echten Repo sowie an
Repo-Kopien im Scratchpad (frischer Klon, manipulierte und gelöschte Dateien,
abweichende Lockfiles, Zusatzdateien; je unter pwsh 7 und Windows PowerShell
5.1); `aquery` der Compile-Aktionen gegen die `-I`-Liste der Referenz; Link von
`//libs/pIO-IDF:sdk_smoke` mit `-Wl,--trace` und `nm`/`size` am ELF; Abgleich der
`-l`-, `-T`-, `--wrap`-, `-u`- und `--undefined`-Flags gegen
`tools/ref-pio/lists/sdk_libs_link_order.txt` und `tools/ref-pio/flags/`;
`nm`-Lauf über alle SDK-Archive für den Symbolvertrag; Pfad- und
Befehlszeilenlängen; Header-Smoke mit neun Headern ohne `-D`.

**Befund:**

- **Kopie und Lockfiles:** Umfang nur ESP32 mit `dio_qspi` (`include/`, `lib/`,
  `ld/`, `dio_qspi/` komplett, aus `bin/` nur `bootloader_dio_40m.elf`, dazu
  `sdkconfig`), Struktur wie `tools/sdk/esp32`. Die Kopie hat 2224 Dateien und
  169.225.822 Byte (161,4 MiB): `include` 2097, `lib` 100, `ld` 23, `dio_qspi` 2.
  `VERSION.yaml` (flaches YAML) trägt `source` (= Framework-Pin), `arduino_core`
  (aus `cores/esp32/esp_arduino_version.h`, 2.0.17), `esp_idf` (aus
  `tools/sdk/versions.txt`, v4.4.7 `38eeba213a`), `subtree`, `flash_variant`,
  `toolchain` (= Pin) und `copied`. `SHA256SUMS` im `sha256sum`-Format deckt alle
  kopierten Dateien ab, nicht Lockfiles, `BUILD.bazel` und `.gitignore`.
- **Zeiten:** Erstes `-Update` im echten Repo: Quelle in 1,0 s gehasht, 2224
  Dateien in 11,1 s kopiert, Nachprüfung 7,6 s, SDK-Schritt gesamt 21,3 s.
  Normaler Lauf: Hashen 0,6-0,8 s, SDK-Schritt 0,9 s, ganzes `setup.ps1`
  1,8-1,9 s. Frischer Klon: SDK-Schritt 10-16 s. Eine schnellere Prüfvariante ist
  nicht nötig.
- **Verhalten von `setup.ps1` (Schritt 7, `Sync-IdfSdk` in
  `tools/ps/idf-sdk.ps1`):** Normalfall bei vorhandenen Lockfiles und
  `source` = Pin: Kopie gegen `SHA256SUMS` prüfen (Zusatzdateien: Warnung),
  fehlende oder abweichende Dateien aus der Quelle neu kopieren; die Quelle wird
  vorher gegen `SHA256SUMS` geprüft, weicht sie ab, bricht der Lauf mit Hinweis
  auf `-Update` ab, ohne zu überschreiben. Fehlt `libs/pIO-IDF/` ganz, wird
  komplett kopiert. Fehlen die Lockfiles, endet der Lauf mit Exit 1 und dem
  Hinweis, sie mit `-Update` zu erzeugen. Alle Schlüssel von `VERSION.yaml`
  werden geprüft; ein anderes `source` bricht mit Hinweis auf `-Update` ab.
  `-Update` kopiert die Teilmenge, entfernt veraltete Dateien samt leerem
  Ordner und erzeugt die Lockfiles neu. Die `setup`-Suite an Repo-Kopien
  (frischer Klon, 1 Byte manipuliert, Datei gelöscht, `SHA256SUMS` weicht von
  der Quelle ab, anderes `source`, fehlende Lockfiles, `-Update` erzeugt sie
  byte-gleich zum Repo, Zusatzdateien, `-Update` zweimal) war unter beiden
  Shells vollständig grün.
- **Abgleich mit der Referenz:** Die Fehlliste ist leer. Alle 194 SDK-`-I` sind
  vorhanden; `-L` für `lib`, `ld`, `dio_qspi` und die neun `-T`-Skripte
  liegen in `ld/`. Die Auflösung der 113 `-l`-Namen per `-Wl,--trace`: 100 aus
  `lib/`, 8 aus `ld/` (`btdm_app`, `cat_face_detect`, `color_detect`, `dl`,
  `human_face_detect`, `mfn`, `phy`, `rtc`), `spi_flash` aus `dio_qspi/`, `c`,
  `m`, `stdc++` aus `${TC}/xtensa-esp32-elf/lib/no-rtti/`, `gcc` aus
  `${TC}/lib/gcc/xtensa-esp32-elf/8.4.0/no-rtti/` (no-rtti-Multilib wegen
  `-fno-rtti` im Link). `libnosys.a` fügt der gcc-Treiber selbst hinzu, es steht
  nicht in der `-l`-Liste. Kein Archiv bleibt ohne `-l`; sechs `ld/*.ld` werden
  nicht per `-T` benutzt. Das SDK enthält keine `BUILD`-, `WORKSPACE`- oder
  `MODULE.bazel`-Dateien, es gibt also keine Unterpakete.
- **`-I`-Diff (aquery) leer:** 194 `-I` in der Reihenfolge der Referenz, kein
  `-isystem`, kein `-D`; dazu nur `-iquote .` und `-iquote bazel-out/...` aus
  [[research_build#^9-7]]. Der Header-Smoke (`esp_system.h`,
  `freertos/FreeRTOS.h`, `freertos/task.h`, `driver/gpio.h`, `esp_log.h`,
  `nvs_flash.h`, `esp_wifi.h`, `lwip/sockets.h`, `mbedtls/ssl.h`) kompiliert ohne
  `-D` und ohne Warnung. Nicht geprüft: ob ohne `MBEDTLS_CONFIG_FILE` die
  richtige mbedtls-Konfiguration greift (die Defines kommen mit T6;
  geklärt in [[research_build_core#^9-14]]).
- **Link-Smoke `//libs/pIO-IDF:sdk_smoke`:** Exit 0, kein „undefined reference".
  ELF EXEC, `e_machine` 0x5e, Entry 0x400812fc (= `call_start_cpu0`), `app_main`
  enthalten; `size`: text 156289, data 55492, bss 4561. Befehlszeile gekürzt:
  `g++ -o ... -mlongcalls -Wno-frame-address -Wl,--gc-sections -fno-rtti -fno-lto
  <4 --wrap> -Wl,--undefined=uxTopUsedPriority <9x -T> <19x -u>
  -Llibs/pIO-IDF/lib -Llibs/pIO-IDF/ld -Llibs/pIO-IDF/dio_qspi
  -Wl,--start-group [433 -l] -Wl,--end-group <sdk_smoke_main.o>`. Der `-l`-Diff
  gegen `tools/ref-pio/lists/sdk_libs_link_order.txt` ist leer (433 Einträge
  wörtlich gleich, mit Dubletten); `-T`, `--wrap` und `--undefined` sind gleich;
  bei `-u` fehlen nur `_Z5setupv` und `_Z4loopv` (kommen mit T6). Stubs braucht der
  Smoke nicht: Das SDK liefert alle vier Wrapper selbst (`__wrap_esp_log_write`,
  `__wrap_esp_log_writev`, `__wrap_log_printf` in `libesp_diagnostics.a`,
  `__wrap_longjmp` in `libesp_rom.a`).
- **Symbolvertrag SDK -> Core (per `nm` über alle Archive):** `app_main` (ruft
  `libfreertos.a` auf; im Core in `main.cpp`) und `log_printfv` (braucht
  `__wrap_log_printf` in `libesp_diagnostics.a`; im Core in `esp32-hal-uart.c`;
  nötig erst, wenn jemand `log_printf` aufruft), dazu die Arduino-`-u`
  `_Z5setupv` und `_Z4loopv`. 53 weitere ungelöste Symbole (asio, lwip-sio,
  `async_memcpy` u. a.) werden im Link nicht gezogen und gehören nicht zum
  Vertrag. `start_app` und `start_app_other_cores` (`-u`) definiert kein
  SDK-Archiv; sie bleiben im ELF undefiniert, ohne den Link zu stören (Flags wie
  in der Referenz).
- **Pfadbudget (Grenze 259, Execroot 64 Zeichen):** Der längste SDK-Header
  (`.../libsodium/.../crypto_box_curve25519xchacha20poly1305.h`) wurde tatsächlich
  kompiliert: Rohpfad 175 Zeichen, Spielraum 84. Keine SDK-Include-Anweisung
  enthält `..`. `.d`/`.o` des Smoke 160 Zeichen; der längste vom Linker geöffnete
  Pfad (`libstdc++.a`, no-rtti) 190 Zeichen, Spielraum 69. Befehlszeile einer
  Compile-Aktion: 10.279 Zeichen, davon 9.529 für die 194 `-I`; Spielraum 22.488
  bis zur Grenze von 32.767; für T6 (2 `-I`, 17 Defines, prefix-map) geschätzt
  ca. 1k mehr. Der Link läuft über eine Param-Datei (6.099 Zeichen).
- **Link-Reihenfolge unter Bazel:** Mit `cc_binary` und der T4-Toolchain stehen
  die `user_link_flags` (hier die SDK-Gruppe) vor den Objekten und Archiven der
  Abhängigkeiten; die Referenz hat `main.cpp.o`, dann `-L`, dann
  `--start-group libFrameworkArduino.a -l... --end-group`. Das Core-Archiv bliebe
  bei `cc_binary` außerhalb der Gruppe.
- **Weitere Läufe:** Analyse `//libs/pIO-IDF:all` kalt 2,3 s (88 Pakete, 3993
  Ziele), warm 0,14 s; `bz build //...` und `bz build //libs/pIO-IDF:all` Exit 0;
  `bz query //libs/...` Exit 0; `--config=x86` überspringt die ESP32-Ziele mit
  Exit 0. Fehlt die Kopie, geht `query`, `build` endet mit der Meldung
  „SDK-Kopie fehlt oder ist unvollstaendig: setup.ps1 ausfuehren ...". Pin-Dateien,
  `MODULE.bazel(.lock)`, `.bazelrc`, `.gitignore` und `cc_toolchain_config.bzl`
  sind vorher/nachher SHA-256-gleich.

**Konsequenz:** Das SDK-Paket liefert `-I`, Linker-Skripte, `--wrap`, `-u` und
die `-l`-Liste wörtlich wie die Referenz; offen bleibt nur die Position der
Arduino-`-u` (Referenz: Stelle 2/3 der `-u`-Liste), ob sie das Image beeinflusst,
ist nicht belegt (T7/T8). Wegen der Link-Reihenfolge hängt T7 die Firmware an
eine eigene Link-Regel statt an `cc_binary`; sie nutzt den Provider `IdfLinkInfo`
des SDK-Pakets. T6 liefert `app_main`, `log_printfv`, `_Z5setupv`/`_Z4loopv`
und die Defines und misst die mbedtls-Konfiguration. Die Entscheidungen stehen
in [[decisions]].
