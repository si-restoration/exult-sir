# Rich item tooltips

Opt-in (`config/gameplay/tooltips/enabled`, default off; `delay` 100-3000 ms, default 400). Enhanced and Modern only. Off: the stock name on click is all there is, and no code runs on mouse motion except one flag test.

Rest the pointer on an item (world, container, inventory) or creature: a small themed box shows its name, weight in stones, damage (weapons), armour, and the first true text of its Bestiary or Library entry (a creature's line starts with "Bestiary:") when it has a visible one. Wording and order come from `quests/item_tip.cc`; the layer is made once on the event that shows it and removed on the next motion, click or option change (`gumps/Mui_item_tip.cc`). The main loop's timer check calls `Item_tip::poll`.

Rule 13: the stock mechanism is the name text shown on click (`show_items`). No hover existed. Mui window tooltips (600 ms, icon buttons only) are window-scoped, so the world tooltip is a separate layer.

Exultmsg ids 0x12E1-0x12E3 (weight, damage, armour), Options rows 0x12DC-0x12DD, config keys `config/gameplay/tooltips/`.
Not in this batch: controller focus tooltips; touch (none in v1).

## Design notes
Why a separate layer: the stock mechanism is the name text shown on click (`Game_window::show_items`); no hover existed. Mui window tooltips (600 ms, icon buttons only) are scoped to a Mui window, so the world tooltip is its own layer (`gumps/Mui_item_tip.cc`).
- `Item_tip::poll` is called from the main loop's timer check. It does nothing unless the option is on. On mouse motion it restarts the delay; when the pointer has rested for `delay` ms it builds the box once. Motion, a click or an option change removes it. Nothing is drawn or recomputed per frame while it is up.
- `quests/item_tip.cc` builds the lines from the item: name, weight in stones (shown in tenths), damage when the item has any, armour when it has any, and the Bestiary or Library line. A line is left out when its value is 0.
- The lore line is the first true tier text of the item's Bestiary or Library entry, when the entry is visible. A creature's line is prefixed "Bestiary:". With the option off, or without a `codex.txt`, no lore line shows. The tooltip is otherwise independent of the Bestiary and Library.
- It works on items in the world, in containers and in the inventory, and on creatures. Enhanced and Modern only; Classic never shows it.
- Strings: `0x12E1` weight, `0x12E2` damage, `0x12E3` armour; Options rows `0x12DC`-`0x12DD`.
## Config keys
- `config/gameplay/tooltips/enabled` (bool, default `no`).
- `config/gameplay/tooltips/delay` (int, 100-3000 ms, default 400).
## Tests
`codex.mui` covers the lore line through the Bestiary and Library (see `docs/codex.md`). `run.sh` runs the Options rows through `options-coverage.mui`. The batch 16 ASan+UBSan run had zero reports.
## Timings
Batch 16 A/B, option off: no measurable cost (see Timings in `docs/codex.md`; p50 and CPU per shown frame within about 3% of batch 15 on the quiet repeat; p95 is report-only on this Mac). With the option on, the cost is a flag test on mouse motion and one box build per rest; a separate A/B with the option on was not run. UI paint of Mui windows (0.1-0.5 ms p50) is unchanged.
## Known problems and limits
- No controller-focus tooltip and no touch tooltip.
- The lore line shows only the first true tier text, not the full entry.
- The box is at most half the game width (and about 280 px at scale 1) wide and is kept inside the game area.
- clang-tidy findings in `Mui_item_tip.cc` (16 new keys at batch 16) are listed in `docs/codex.md`.
## What's next
- Controller-focus tooltips, once the controller's focus model gives an item under focus.
