---
type: arch
topic: system
status: aktuell
---

# Architektur: WLAN-Modul

Das WLAN der Firmware (`src/hal/wlan.*`, Namespace `wlan`): eine Station-Verbindung
(STA), die nur auf Anfrage der Firmware (`src/timekeeping`) hochkommt, um ntp_time zu
holen, und danach vollständig abgebaut wird. Ist-Stand, datumsfrei. Wofür die Verbindung
gebraucht wird, steht in [[arch_worldtime]], die Schnittstelle der Zeit-Lib in
[[spec_worldtime]] (die Lib kennt das WLAN-Modul nicht); die Einbindung in die Firmware
in [[arch_firmware]]; das Warum in [[decisions]].

## Aufbau

- `wlan::Link` ist eine eigene API ohne Lib-Schnittstelle (`available`, `acquire(bool
  interactive)`, `release`, `connected`); `wlan::link()` ist die eine Verbindung der
  Firmware. `src/hal` hängt nicht an `//libs/WorldTime`; angefordert und freigegeben
  wird in `src/timekeeping.cpp` ([[arch_worldtime#Verdrahtung im Projekt]]).
- Es ruft direkt die IDF-APIs `esp_wifi`, `esp_netif`, `esp_event` und `nvs` (Lesen und
  Schreiben der Zugangsdaten). Das NVS selbst initialisiert es nicht: vor jedem Zugriff
  fragt es `sys::nvsReady()` ab, die Initialisierung liegt einmalig im System-Modul
  ([[arch_firmware#System-Modul]]). Die Arduino-Libs `WiFi` und `Preferences` sind nicht Teil des vendorten Cores und
  werden nicht benutzt; die IDF-Bibliotheken sind ohnehin gelinkt.
- WLAN ist nur an, solange jemand die Verbindung angefordert hat. Angefordert wird
  nur, wenn ntp_time gebraucht wird: beim Boot bei fehlendem oder ungültigem RTC, bei
  jedem nächtlichen Abgleich ohne RTC und bei `time ntp` ([[arch_worldtime#Abgleich im Betrieb]]).
  Mit gültigem RTC bleibt das Funkmodul die ganze Zeit aus.

## Einstellung WLAN ein oder aus

Ob die Firmware WLAN überhaupt benutzt, ist eine **Einstellung je Rechner**, nicht der
Quelltext: `enabled` oder `disabled`, ohne Eintrag `enabled`. Der Weg zum Compiler:

```text
setup.ps1 -WlanStatus <enabled|disabled>      (oder Eintrag von Hand)
   -> $env:APP_WLAN_STATUS in .env.local.ps1  (git-ignoriert)
   -> Repo-Regel local_config (tools/config/local_config.bzl, MODULE.bazel) liest die Umgebungsvariable
   -> Repo @local_config: cc_library //:config mit defines APP_WLAN_STATUS=0|1 (und defs.bzl)
   -> //src:app und //src/hal:hal hängen daran; h/app_config.h bricht ohne das Define mit #error ab
```

Ändert sich der Wert, baut Bazel von selbst neu (die Regel liest ihn über
`repository_ctx.getenv`); ein anderer Wert heißt neu bauen und flashen, eine neue
Shell-Sitzung vorausgesetzt (`. .\start_env.ps1`). Der Wert ist `enabled`, `disabled`
oder `1`/`0`, Groß- und Kleinschreibung gleich; alles andere bricht den Build ab
([[spec_build]], [[arch_build_umgebung]]).

- **`enabled`:** Der WLAN-Code ist im Image; die Verbindung kommt auf Anfrage hoch.
- **`disabled`:** `wlan.cpp` übersetzt nur die leere Variante: `available()` ist
  false, es gibt keinen Verbindungsversuch, das Image enthält keinen WLAN-Code dieses
  Projekts. Basisteile des WiFi-Treibers und lwIP zieht der Arduino-Core ohnehin mit,
  und SNTP (Adapter `Esp32Sntp`) ist als Teil der Zeit-Lib ebenfalls gelinkt; das ist so
  gewollt. `src/timekeeping` macht ohne WLAN keine NTP-Anfrage (`ntp=no_network`);
  `time ntp` antwortet mit `no_network`.

Der WLAN-Stack kostet Flash und statischen RAM: Mit `disabled` ist das Image deutlich
kleiner und im Betrieb bleibt mehr Heap frei (Partition `factory`:
[[arch_build_firmware#Partitionstabelle]]). Wie viel, zeigt die Build-Ausgabe
(Image-Größe) und die Log-Zeile `heap:` beim Start ([[arch_firmware#Speicher]]).

## Zugangsdaten

Die Zugangsdaten liegen im NVS (Namespace `wlan`, Schlüssel `ssid` und `pass`), nie im
Image und nie im Repo. `acquire(interactive)` geht so vor:

1. Ist die Verbindung schon oben, liefert es `true`; sonst wird zuerst sauber
   abgebaut (Rest eines halben Versuchs).
2. Zugangsdaten aus dem NVS lesen und verbinden. Fehlen sie, steht
   `WLAN: no credentials stored` im Log.
3. Klappt das nicht und die Anfrage ist **interaktiv**, fragt die Firmware seriell nach
   SSID und Passwort ([[#Serielle Abfrage]]) und verbindet damit. Die eingegebenen Daten
   werden **nur nach erfolgreicher Verbindung** im NVS gespeichert; scheitert sie, steht
   `WLAN: connecting to '<ssid>' failed, the entered credentials are not stored` im Log
   und im NVS bleibt der alte Stand. Ohne Eingabe oder bei einem Fehlschlag geht die
   Firmware ohne WLAN weiter. Eine nicht interaktive Anfrage (nächtlicher Abgleich,
   `rtcpoll`) fragt nie.

Interaktiv ist nur der Boot und `time ntp`. Eine SSID wird geloggt
(`WLAN: connecting to '<ssid>' …`), **das Passwort nie**, auch nicht beim Fehler und
nicht bei unbekannten Befehlen ([[arch_firmware_konsole]]).

## Serielle Abfrage

Die Abfrage blockiert die Hauptschleife und wartet je Eingabe höchstens
`APP_WLAN_PROMPT_S` (30 s) auf die serielle Schnittstelle: erst die SSID, dann das
Passwort. Ein Log-Hinweis kündigt jede Eingabe an. Eingegeben wird über ein Terminal oder
mit `dbgmon send` (das Passwort mit `--obfuscate`, [[howto_build_flash_geraet#WLAN-Zugangsdaten eingeben]]).

- Die Zeichen werden **nicht** wiederholt und nie geloggt. Die Abfrage nutzt den
  Zeilenleser `cmdline::LineReader` im Modus `kPrompt` ([[arch_firmware_konsole]]):
  eine leere Zeile ist eine Antwort, Leerzeichen bleiben erhalten (Passwörter). Ein
  Leser trägt den ganzen Dialog, damit das LF eines CR+LF nach der SSID nicht als leeres
  Passwort zählt; vor der Abfrage wird der Rest des Befehls geleert, der hierher
  führte. Der Puffer wird danach gelöscht (`wipe`).
- Leere SSID oder Zeitüberschreitung bricht ab (`weiter ohne WLAN`); ein leeres
  Passwort heißt offenes Netz. Grenzen: SSID bis 32 Zeichen (vollständig, auch bei
  voller Länge); Passwort bis 63 Zeichen als Passphrase **oder** genau 64 Hex-Ziffern als
  rohe PSK; alles andere (länger, oder 64 Zeichen, die nicht alle Hex-Ziffern sind)
  bricht ab.
- Schlägt das Speichern im NVS nach erfolgreicher Verbindung fehl, warnt die Firmware;
  die Verbindung bleibt für diesen Versuch bestehen.

Das Passwort wird mit `dbgmon send --obfuscate` gesendet: Der Text geht unverändert ans
Board, im Verlauf des debugMonitors steht nur `***`. Da die Firmware nichts wiederholt,
taucht das Passwort auch nicht als Zeile des Boards auf. Ohne `--obfuscate` steht es im
Verlauf (der speichert jede gesendete Zeile; löschen geht nur als Ganzes mit
`dbgmon clear`). Das Argument selbst bleibt in der Shell-History.

## Verbindung und Abbau

`connectTo` initialisiert `esp_netif` (einmal; lässt sich nicht zurücknehmen), legt die
Standard-Event-Schleife an, falls es keine gibt, erzeugt das Standard-STA-Netif und
startet WiFi (Speicher im RAM, Modus STA; `nvs_enable = 0` in der Init-Konfiguration,
der Treiber legt seine Konfiguration nicht im NVS ab). Es wartet auf eine IP-Adresse.
Der Event-Handler und die Hauptaufgabe teilen keinen Zustand außer den Bits einer
Event-Group („IP erhalten“, „fehlgeschlagen“) und einigen eigenen atomaren Werten
(Versuchszähler, letzte Trennungs-Ursache, IP-Adresse); `connected()` liest das Bit
„IP erhalten“, das der Handler bei einer Trennung löscht. Beim Warten gilt:

- Zeitlimit `APP_WLAN_CONNECT_TIMEOUT_S` (15 s), bis zu drei Verbindungsversuche zum
  Zugangspunkt je Verbindungsaufbau.
- Mindest-Authentifizierung WPA-PSK (WPA2 und WPA3 werden akzeptiert), offenes Netz bei
  leerem Passwort; Management-Frames-Schutz wird unterstützt, nicht verlangt.
- Bei einem Fehler loggt die Firmware die Disconnect-Ursache mit Code und Namen
  (`WLAN: connecting to '<ssid>' failed (refused, reason 15 4WAY_HANDSHAKE_TIMEOUT)` bzw.
  `(timeout …)`); der Wert stammt aus der letzten Trennung. Die Treiber-Logs von `wifi`,
  `phy_init` und `esp_netif_handlers` stehen auf Warnung.

`release()` baut vollständig ab (trennen, stoppen, Handler abmelden, `esp_wifi_deinit`,
Netif zerstören, die eigene Event-Schleife löschen), damit der Heap zurückkommt und das
Funkmodul aus ist. Nach der Verbindung bleibt nichts im Hintergrund.

## Blockieren

Jede Anfrage hält die Hauptschleife an; Display und Tasten stehen so lange:

| Phase | Höchstdauer |
|---|---|
| Verbinden | 15 s je Versuch ([[#Verbindung und Abbau]]) |
| NTP-Anfrage | `APP_NTP_TIMEOUT_MS` (10 s) |
| Abfrage der Zugangsdaten | 30 s je Eingabe, also bis 60 s für SSID und Passwort |

Beim Boot läuft der erste Abgleich nach dem Display und vor dem Zimmer, das Display bleibt
währenddessen schwarz. Mit gültigem RTC fällt das alles weg. Verbinden und NTP zusammen
dauern am Gerät rund 1 s.

## Speicher

Bei aktiver Verbindung belegt der Stack spürbar Heap. Nach dem Abschalten ist er bis auf
einen einmaligen Rest der Netz-Grundinitialisierung wieder frei (`esp_netif_init` lässt
sich nicht zurücknehmen); je Verbindung bleibt nur ein vernachlässigbarer Rest, bei
höchstens einem Versuch am Tag unerheblich. Die Zeilen `WLAN: on, heap=…`,
`WLAN: connected, ip=… heap=…` und `WLAN: off, heap=…` machen das sichtbar.

## Hardware-Hinweis

Ist beim WLAN der Modem-Sleep aktiv, kann das Backlight flackern
([[arch_hardware#Display]]). Das Modul benutzt WLAN nur kurz und baut es danach ab; der
Modem-Sleep ist nicht ausgeschaltet.
