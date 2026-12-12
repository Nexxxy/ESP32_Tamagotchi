# EspSoftwareSerial (vendored)

Von Hand uebernommen, nicht automatisch aktualisieren. Die Upstream-Dateien werden nie
von Hand geaendert; ein Update ersetzt sie komplett aus einem neuen Tag.

## Herkunft

- Upstream: https://github.com/plerup/espsoftwareserial
- Tag: 8.2.0
- Commit: 40038df467853f47dde4641769183fa46996decb (Tag zeigt direkt auf den Commit;
  geprueft per `git get-tar-commit-id` am GitHub-Tarball des Tags und per GitHub-API
  `repos/plerup/espsoftwareserial/git/refs/tags/8.2.0`)
- Lizenz: LGPL-2.1+ (laut `library.json` des Tags und Datei-Koepfen)

## Umfang

`src/` des Tags unveraendert uebernommen (binaergetreu, Zeilenenden LF), abgelegt im
Lib-Root statt in `src/`:

- `src/SoftwareSerial.cpp` -> `SoftwareSerial.cpp`
- `src/SoftwareSerial.h` -> `SoftwareSerial.h`

Nicht uebernommen: `examples/`, `README.md`, `keywords.txt`, `library.json`,
`library.properties`, `LICENSE`, `.gitignore`.

Pruefsummen: `SHA256SUMS` (sha256sum-Format, ordinal nach Pfad sortiert, nur ueber die
uebernommenen Dateien).

## Abhaengigkeit

`library.json` des Tags verlangt `dok-net/ghostl ^1.0.0`; `SoftwareSerial.h` bindet
`<circular_queue.h>` ein. Die Abhaengigkeit liegt als eigene Lib in `libs/ghostl`
(Label `//libs/ghostl`).

Nicht von Upstream: `BUILD.bazel`, `VERSION.md`, `SHA256SUMS` (von uns).
