# Run-time TrueType fonts for the themed menus

Off by default. Classic style never uses it. With `config/video/ttf/enabled = yes` (Options, UI page, "Run-time fonts") every themed text role is drawn from a TrueType face at the exact pixel size the theme and the menu scale ask for, instead of the nearest of the 7 stored bitmap sizes (13, 16, 20, 24, 30, 36, 48).

## Files

| File | Role |
|---|---|
| `third_party/stb_truetype.h` | stb_truetype v1.28 (public domain or MIT, Sean Barrett). Unmodified. |
| `gumps/Mui_ttf.{h,cc}` | `Mui_ttf_face`: validate and load a TrueType file, rasterise a glyph, advance, kerning, metrics, a bounded glyph cache. `Mui_utf8`: decode and append. No engine dependencies. |
| `gumps/Mui_font.{h,cc}` | `Mui_text_font` gets a TrueType mode and `draw_utf8`, `width_utf8`, `elide_utf8`, `wrap_utf8`. `Mui_fonts::pick` returns any size when the option is on. `Font_map::to_unicode` and `from_unicode`. |
| `data/fonts/ui_{sans,sans_bold,serif,serif_bold}.ttf` | DejaVu 2.37, bundled in exult.flx (`EXULT_FLX_UI_SANS_TTF` and so on). Licence: `data/fonts/DejaVu-LICENSE.txt`. |
| `gumps/Mui_ttf_test.cc` | Unit test, run by `make check` (`mui_ttf_test`). |
| `tools/mui/tests/ttf.mui`, `ttf-classic.mui`, `ttf-run.sh` | Headless screenshots with the option on and off. |

## Where faces come from

For each face the first usable file wins:

1. `config/video/ttf/sans` or `config/video/ttf/serif` (regular faces only).
2. `<PATCH>/fonts/ui_<face>.ttf`, face being `sans`, `sans_bold`, `serif` or `serif_bold`. A mod or translation can ship a face with a script DejaVu lacks.
3. The bundled DejaVu face in exult.flx.

A face that fails every step keeps the bitmap font for that face (a line is written to stderr). Only TrueType outlines (`glyf`) are accepted; OpenType/CFF and font collections are refused.

## Text

The byte-string methods of `Mui_text_font` keep working on exultmsg text, which is translated to game font bytes through `data/fonts/font_map.txt`. On a TrueType font they decode a valid UTF-8 sequence as one character and any other byte as a game font byte (`Font_map::to_unicode`), so both translated strings and raw UTF-8 draw correctly. The `*_utf8` methods take UTF-8 only. `Font_map::from_unicode` is the inverse for readable books.

Accents in exultmsg strings reach the screen as game font bytes only when `config/gameplay/fonts` is `original` or `serif` (the default). With `disabled` the translator has already replaced them by ASCII.

A character the face lacks draws the face's own missing-glyph box. Controls (below U+0020, U+007F to U+009F) are skipped.

## Cost

Glyphs are rasterised on first use and kept per face in a least-recently-used cache of at most 4 MiB (`cache_limit_bytes` in `Mui_ttf.cc`). Advances and kerning are cached separately. There are no threads. Sizes are whole pixels: each glyph advance is rounded, as in the bitmap fonts, and kerning comes from the `kern` table only (GPOS is ignored).

## Safety

stb_truetype does no bounds checking. `Mui_ttf_face::load` therefore checks the table directory, `head`, `hhea`, `maxp`, `hmtx`, `cmap` subtables, `loca` (monotonic, inside `glyf`), every glyph (contour ends, flags and coordinate arrays inside their slot, composite parts valid, no cycles, depth at most 6) and `kern`, hides `GPOS`, and copies the file into a zero-padded buffer. Fonts from `<PATCH>` are still trusted like other mod data.
