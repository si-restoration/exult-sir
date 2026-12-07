# Rich item tooltips

Opt-in (`config/gameplay/tooltips/enabled`, default off; `delay` 100-3000 ms, default 400). Enhanced and Modern only. Off: the stock name on click is all there is, and no code runs on mouse motion except one flag test.

Rest the pointer on an item (world, container, inventory) or creature: a small themed box shows its name, weight in stones, damage (weapons), armour, and the first true text of its codex entry when it has a visible one. Wording and order come from `quests/item_tip.cc`; the layer is made once on the event that shows it and removed on the next motion, click or option change (`gumps/Mui_item_tip.cc`). The main loop's timer check calls `Item_tip::poll`.

Rule 13: the stock mechanism is the name text shown on click (`show_items`). No hover existed. Mui window tooltips (600 ms, icon buttons only) are window-scoped, so the world tooltip is a separate layer.

Exultmsg ids 0x12E1-0x12E3 (weight, damage, armour), Options rows 0x12DC-0x12DD, config keys `config/gameplay/tooltips/`.
Not in this batch: controller focus tooltips; touch (none in v1).
