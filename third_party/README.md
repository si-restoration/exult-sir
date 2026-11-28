# Third-party code

| File | Version | Source | Licence | Used by |
|---|---|---|---|---|
| `stb_truetype.h` | v1.28 | https://github.com/nothings/stb | Public domain (Unlicense) or MIT, at your choice; the text is at the end of the file. Both are compatible with Exult's GPL-2.0-or-later. | `gumps/Mui_ttf.cc` (run-time TrueType fonts for the themed menus, `docs/runtime_ttf.md`) |

The files are unmodified. `gumps/Mui_ttf.cc` compiles the implementation once, as static functions, and validates every font before stb_truetype reads it.
