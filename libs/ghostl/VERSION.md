# ghostl (vendored)

Von Hand uebernommen, nicht automatisch aktualisieren. Die Upstream-Dateien werden nie
von Hand geaendert; ein Update ersetzt sie komplett aus einem neuen Tag.

## Herkunft

- Upstream: https://github.com/dok-net/ghostl
- Tag: 1.0.1 (erfuellt die Anforderung `dok-net/ghostl ^1.0.0` von EspSoftwareSerial
  8.2.0)
- Commit: 52a206b3fab6cf3a0aa5089b2acb911180543ce6 (Tag zeigt direkt auf den Commit;
  geprueft per `git get-tar-commit-id` am GitHub-Tarball des Tags und per GitHub-API
  `repos/dok-net/ghostl/git/refs/tags/1.0.1`)
- Lizenz: LGPL-2.1+ (`LICENSE`, `library.json`)

## Umfang

Unveraendert und in Upstream-Struktur uebernommen (binaergetreu, Zeilenenden LF):
`src/` komplett (18 Dateien), `LICENSE`, `library.json`, `library.properties`;
insgesamt 19 Dateien, 206609 Byte.

Weggelassen: `examples/`, `.gitignore`.

Pruefsummen: `SHA256SUMS` (sha256sum-Format, ordinal nach Pfad sortiert, nur ueber die
uebernommenen Dateien).

## Verwendung

Nur die Header werden genutzt (Ziel `//libs/ghostl`, Include-Pfad `src/`), kompiliert
wird nichts; Begruendung in `BUILD.bazel`. Verbraucher: `//libs/SoftwareSerial`.

Nicht von Upstream: `BUILD.bazel`, `VERSION.md`, `SHA256SUMS` (von uns).
