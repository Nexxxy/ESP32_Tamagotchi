# Vorschlag für LUXEL: beim Tier nur die geänderten Stellen neu zeichnen

Stand 22.12.2026, bezogen auf Commit `a64ef0d`. Der Prototyp liegt als [luxel-teilzeichnen.patch](luxel-teilzeichnen.patch) daneben; LUXEL selbst ist auch in diesem Branch unverändert.

## Kurz gesagt

Im animierten Zimmer flackert die Helligkeit des ganzen Displays leicht. Auslöser ist die schwankende Rechenlast beim Zeichnen, nicht der Bildinhalt. `luxel::Scene` zeichnet heute bei jeder Bewegung das ganze Rechteck um Tier und Partikel neu, obwohl sich nur ein Bruchteil der Pixel ändert.

Zeichnet `Scene` nur die geänderten Stellen, sinkt die längste Zeichenzeit am Board von rund 57 auf 16 bis 21 ms. Statt 9 bis 10 schafft es dann 14 Bilder pro Sekunde, und das Flackern wird sichtbar schwächer. Ganz weg ist es damit nicht. Das Bild bleibt in allen verglichenen Szenen Pixel für Pixel gleich.

**Bitte an euch:** Schaut euch den Ansatz an und entscheidet, ob ihr ihn so oder in eigener Form in LUXEL übernehmt. An der öffentlichen Schnittstelle ändert sich nur der Wert von `Scene::kMaxDirty` (8 → 32).

## Warum die Rechenlast das Flackern auslöst

Ein Bild braucht am Board etwa 57 ms Rechenzeit, danach ruht die CPU bis zum nächsten. Diese Laststöße kommen rund 10-mal pro Sekunde, und in diesem Takt schwankt die Helligkeit. Vermutlich gibt die 3,3-V-Versorgung unter Last etwas nach; gemessen haben wir die Spannung nicht.

Beobachtungen am Board (eine Person, mit bloßem Auge):

| Versuch | Flackern |
|---|---|
| Menü, stehendes Bild | keines |
| Menü, CPU rechnet künstlich 60 von je 100 ms, nichts wird gesendet | ja; endet mit der Last |
| gleiche weiße Fläche etwa 5-mal pro Sekunde gesendet | sehr leicht |
| Zimmer wie heute | deutlich |
| Zimmer wie heute, CPU durchgehend gleichmäßig belastet | weniger |
| Zimmer mit festen 5 Bildern pro Sekunde | mehr |
| Zimmer mit CPU-Takt 160 statt 240 MHz | keine Besserung |

## Was der Patch bringt

**Am Board** (ESP32, 240 MHz, Katze, Zimmer `Home` am Tag):

| | heute | mit Teilzeichnen |
|---|---|---|
| längstes Bild je Sekunde | 56 bis 62 ms | 16 bis 21 ms |
| Bilder pro Sekunde | 9 bis 10 | 13 bis 14 |

**Am PC** (Durchschnitt je Animationsschritt, Katze; „Fläche“ ist der neu gezeichnete Anteil des Displays):

| Szene | Fläche heute | Fläche neu | Zeit heute | Zeit neu |
|---|---|---|---|---|
| `Home`, Tag | 27 % | 4 % | 103 µs | 30 µs |
| `Home`, Nacht | 21 % | 4 % | 108 µs | 36 µs |
| Küche | 16 % | 3 % | 70 µs | 23 µs |
| Weg in die Küche | 18 % | 13 % | 78 µs | 60 µs |

Hund und Eule liegen ähnlich, bei der Eule ist die Ersparnis etwas kleiner. Tatsächlich ändern sich im Zimmer am Tag nur etwa 0,5 % der Pixel.

**Wirkung auf das Flackern:** Alt und neu liefen zweimal abwechselnd auf demselben Board. Beide Male flackerte es mit Teilzeichnen sichtbar weniger, aber noch erkennbar.

## So funktioniert es

Alles steckt in `Scene::draw()`. Verglichen wird vor dem Zeichnen, die alten Bildpixel braucht es dafür nicht.

1. **Tier merken:** `Scene` behält eine Kopie der zuletzt gezeichneten Tier-Zellen (`PetCanvas::pixels`) samt Palette, Position und Maßstab.
2. **Tier vergleichen:** Sind Position, Maßstab, Beschnitt, Schattenfarbe und Palette gleich, können sich nur einzelne Zellen unterscheiden. Je zwei Zeilen entsteht ein Rechteck um die geänderten Zellen, mit einer Zelle Rand für geglättete Kanten und den Schattenrand. Andernfalls wird das Tier wie heute ganz gezeichnet.
3. **Partikel einzeln:** Neu gezeichnet werden die alten und neuen Rechtecke der einzelnen Partikel, nicht mehr das Rechteck um alle zusammen.
4. **Rechtecke sparsamer zusammenfassen:** Bisher verschmelzen Rechtecke, sobald sie sich berühren. Neu nur, wenn sie sich überlappen oder das gemeinsame Rechteck höchstens 128 Pixel größer ist als beide zusammen. Dafür steigt `kMaxDirty` von 8 auf 32.

Enthält eine Szene mehrere Tiere oder Partikelsysteme, zeichnet `Scene` deren Rechtecke wie heute ganz.

## Kosten und Grenzen

- **RAM:** `Scene` wächst um knapp 3 KB (am PC 4752 → 7616 Byte), vor allem durch die 2000 Byte große Kopie der Tier-Zellen bei `LUXEL_PET_DETAIL=2`.
- **Laufen:** Bewegt sich das Tier durchs Bild, wird es weiter ganz gezeichnet. Dort sinkt die Zeit nur um etwa ein Fünftel.
- **Sockel:** Das Tier wird weiterhin in jedem Schritt komplett in sein `PetCanvas` gerechnet. Auch ein Bild mit wenigen Änderungen kostet deshalb Zeit.

## Was geprüft ist

- **Bildgleichheit:** 6912 Bilder von altem und neuem Code verglichen, kein Unterschied. Dabei waren alle drei Tierarten als Baby, Tag und Nacht, Lampe an und aus, zwei Zimmer samt Weg, Tür, Tierbilder, Menü, Infobox und Symbol.
- **Build und Tests:** Mit dem beiliegenden Patch bauen Firmware und PC-Programme, die Tests im Simulator laufen fehlerfrei.
- **Am Board** lief eine Testfassung mit Umschalter zwischen alt und neu. Der beiliegende Patch ohne Umschalter liefert am PC dieselben Bilder, lief aber selbst noch nicht am Board.
- **Nicht geprüft:** ältere Tierstufen, die übrigen Zimmer und andere Werte von `LUXEL_PET_DETAIL`.

## Was vom Flackern übrig bleibt

Weitere Versuche mit eingeschaltetem Teilzeichnen: Bei gleichmäßiger CPU-Last flackerte es fast nicht mehr, mit einem festen Raster von 30 Bildern pro Sekunde nur noch ganz leicht. Der Rest hängt also ebenfalls überwiegend an der schwankenden Last. Die Einschätzungen sind grob: Dieselbe Einstellung wirkte am Anfang der Reihe schwächer als am Ende.

Für LUXEL heißt das: **Jede Millisekunde weniger je Bild hilft.** Der nächste Ansatzpunkt wäre das Berechnen des Tiers selbst, etwa Körperteile nur neu zu rechnen, wenn sich ihre Haltung ändert. Um Bildraster und Stromversorgung kümmert sich die Core-Seite.

## Patch ausprobieren

Im Repo-Ordner, auf dem Branch `feature/anti-flicker`, aus der aktivierten Umgebung (`. .\start_env.ps1`):

```powershell
git apply proposals/anti-flicker/luxel-teilzeichnen.patch      # anwenden
.\bz.ps1 build //...                                           # bauen
.\tools\ps\test.ps1                                            # Tests im Simulator
git apply -R proposals/anti-flicker/luxel-teilzeichnen.patch   # zurücknehmen
```
