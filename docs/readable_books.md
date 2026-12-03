# Readable books and scrolls

In the Enhanced and Modern menu styles a book or scroll can open in a themed reading window instead of the original `Book_gump` / `Scroll_gump`. It is off by default; with the option off, or in the Classic menu style, the original gumps open exactly as before.

## How it works
- `config/gameplay/books/style` is `classic` (default) or `themed`. `Mui::books_themed()` is true only for `themed` in a non-Classic menu style. `Usecode_internal::set_book` then marks the `Text_gump` (`set_themed_view`), only if `Text_gump::can_theme()`: font 4 (the readable font), the stock gump art, not from the help system. Serpentine books and scrolls (font 8, the rune font), books made with `book_mode_ex` with a gump shape of their own, and the help and sound-test scrolls keep the original gump.
- The text buffer stays in `Text_gump` (`add_text`), so every usecode path is unchanged. `show_pending_text` runs one modal `Mui_book_window` session for a themed book instead of the `show_next_page()` / `Get_click` loop. The usecode continues when the reader closes the window. A book with no text opens nothing, as the original loop would show no page. Text shown once is not shown again when more is added.
- `Mui_book_window` (`gumps/Mui_book.cc`, `Screen_kind::book`) is a `Mui_window`: the standard title bar with X, Esc and drag, Menu opacity on the page fill with solid text, Menu size, and the body in the shared scroll view.
- Text passes (`gumps/Mui_book_layout.cc`) are self-contained: game markup to UTF-8 (`~` ends a line, `*` ends a page and becomes a blank line, `@` is a quote, font bytes go through `Font_map::to_unicode`), reflow into columns with `Mui_text_font::wrap_utf8`, pages, and the page that holds a text offset. Unit test: `make check` (`mui_book_layout_test`).
- A book is a page, or a spread of two when the body is at least 38 text sizes wide (config `pages`: `auto`, `one`, `two`). A scroll is one continuous page the scroll view moves. When the size or the window changes, the text flows again and the page that holds the first line that was showing stays.
- Fonts are `Mui_fonts::pick(serif or sans, px)`: with `config/video/ttf/enabled` on, any size in TrueType; off, the nearest bundled bitmap size.

## Keys
Right, Left, Page Down, Page Up turn pages; Home and End go to the first and last page; Enter or Space (with no button focused), a click on the page, and the pad's Confirm turn the page and close the book after the last one, as a click does in the original gump. The wheel turns pages. Pad shoulder and trigger buttons turn pages; the directions walk the focus (Previous, Next, X). In a scroll Up, Down, Page Up, Page Down, Home, End and the wheel scroll. Esc, X close.

## Provides
`Mui_book_window::plain_text()`, `page_count()`, `current_page()` (0-based first page showing), `page_text(i)`, `set_page_shown_callback(fn(page, text))` (called on open, on each turn and when a reflow moves the page; for text to speech), `turn()`, `go_to()`. `Text_gump::is_themed_view()`, `is_scroll()`, `get_text()`, `get_title()`.

## Config keys (`data/mui_config_keys.txt`, Options > Menus & Conversations)
`config/gameplay/books/style` (classic), `text_size` (small, normal, large; unset follows `dialogue_text_size`), `face` (serif), `pages` (auto). Text size, face and pages are read when a book opens. Ids: exultmsg 0xF40-0xF4E (Options rows), 0xF50-0xF59 (window).

## Assumptions (assumed, James to confirm)
1. The journal view is not part of this feature; `Notebook_gump` and the Quest Journal are unchanged.
2. Signs and tombstones are not included.
3. A page change is plain, with no flip effect.
4. Three sizes (small 85%, medium, large 130% of 20 px at the reference size), default medium, the same default as the conversation text.
5. The page-turn sound plays for each page change through the sound map's `page_turn` event; silent without a mapped sound.
6. A plain themed page, no original art. Serpentine books keep the original gump.
7. The window title is the title the caller sets (`Text_gump::set_title`), else "Book" or "Scroll". Nothing sets it from the usecode yet; the book's own first line is part of the text.
8. The default of `books/style` is `classic` (engineering policy rule 3), so the themed window is opt-in even in Enhanced and Modern.
9. No `book_page` / `book_ink` colour roles were added: the page uses the theme's `panel` and `text`, so the existing themes and mods work unchanged.
10. Closing a themed book early (Esc, X, a click outside) ends it: the text read so far and the unread rest are both marked shown. The original gump leaves the unread pages pending, so the next `show_pending_text` in the same usecode run (a later `say`, an item call) opens the book again at the next page. The themed window does not reopen a book the reader closed. Text added after the window closes still opens on its own, as in the original. Usecode output and return values do not change.

## Tests
`tools/mui/tests/book.mui` (run.sh): the usecode path with the loop counted, paging keys, callbacks, reflow, spread and single page, scrolls, markup, no text, 200 KB text, Serpentine, Classic, `expect-standard`, focus and pad walks, opacity layers. `book-shots-run.sh OUTDIR` writes the three-style screenshots; the Classic frames turn the original gump's page with a click, the themed ones with a key.

Classic A/B proof: `tools/mui/tests/books-ab/run.sh BASE_EXULT BRANCH_EXULT OUTDIR` (needs `SIR_ROOT`). Real usecode (`books-ab/ab.uc`: `UI_book_mode_ex` and `say`) opens a long book, a long scroll and two books in one usecode run, through `tools/test/run-headless.sh` on both binaries; `books-ab/ab.mui` pages them with clicks and takes a screenshot of each page. Three cases: Classic style with `books/style=themed`, Classic style with `books/style=classic`, Enhanced with `books/style=classic`. Each frame must be byte-identical, or identical inside the gump's rectangle (`books-ab/png_diff.py`, standard library only) when the animated water behind it differs between runs. The script also checks that each click really turned the page. The base binary needs the self-test hook of this branch (`Mui_selftest::on_conversation_wait` steps the script while a `Text_gump` waits for a click) and nothing else; without it the script cannot page a book. Result on 3 Dec: 24 of 24 frames identical in the gump.

## Known limits
Timings against the UI budget are measured at integration.

The game's `*` page break becomes a blank line in the themed window, so a page the author ended early runs on into the next once the text re-flows. Starting a new page at `*` is a follow-up.
