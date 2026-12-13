# Font 5x7 (origin of the glyph table)

`font5x7.cpp` is generated, not hand-written. Do not edit it; regenerate it with
`tools/fw/bdf_to_c.py` (standard-library Python, run with the project's Python).

## Origin

- Font: X11 misc-fixed `5x7.bdf` (Markus Kuhn's ucs-fonts, `5x7.bdf,v 1.38 2006-01-05`)
- URL: https://gitlab.freedesktop.org/xorg/font/misc-misc/-/raw/master/5x7.bdf
- Downloaded: 2026-12-13
- File size: 194754 bytes
- SHA-256 of the `.bdf`: `57197fb80351bd95d00110eb710158706cca883f517bdf3c4db373332ef894ca`
- Licence line in the file header (verbatim): `COPYRIGHT "Public domain font.  Share and enjoy."`
- The file's other header lines:
  `COMMENT "$ucs-fonts: 5x7.bdf,v 1.38 2006-01-05 20:03:17+00 mgk25 Rel $"`,
  `COMMENT "Send bug reports to Markus Kuhn <http://www.cl.cam.ac.uk/~mgk25/>"`,
  `FONT -Misc-Fixed-Medium-R-Normal--7-70-75-75-C-50-ISO10646-1`

## What was taken

ASCII 32..126 plus the German umlauts and the sharp s (U+00C4, U+00D6, U+00DC, U+00DF,
U+00E4, U+00F6, U+00FC). Every glyph has the box 5x7; one row byte per glyph row, bit 7 =
leftmost column. Nothing else was changed.

## Regenerate

The `.bdf` is untrusted download data: put it in its own empty directory outside the repo
and pass the paths as arguments.

```text
uv run --project helper/analysis python -I tools/fw/bdf_to_c.py <dir>/5x7.bdf src/gfx/font5x7.cpp --source-url <url>
```
