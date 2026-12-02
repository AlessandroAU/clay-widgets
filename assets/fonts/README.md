# Bundled fonts

These fonts are redistributed under their own licenses, separate from this
project's LICENSE:

- `Roboto-Regular.ttf` - Apache License 2.0 (Google,
  https://fonts.google.com/specimen/Roboto). This is the demo's UI font; it is
  baked into the binary via `tools/embed_font.py` ->
  `assets/generated/embedded-font.h`, so the license also covers that
  generated header.
- `OpenSans-Regular.ttf` - SIL Open Font License 1.1 (
  https://fonts.google.com/specimen/Open+Sans).
- The Win95 demo uses the 12-pixel proportional regular and bold screen
  faces from [X.Org font-adobe-75dpi 1.0.4](https://www.x.org/releases/individual/font/font-adobe-75dpi-1.0.4.tar.xz).
  Their [license](classic-LICENSE.txt) also applies to the embedded outlines.
  Run `python tools/embed_classic_fonts.py path/to/font-adobe-75dpi-1.0.4.tar.xz`
  to regenerate them with fontTools and skia-pathops.

If you swap or update a font, verify the license shipped with that specific
release and update this note.
