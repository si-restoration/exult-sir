# The valuables purse (Edition)

A mod can give the party a purse. While any party member holds it, valuables the player picks up, and coins or gems that usecode hands out, go into it on their own. The inventory tree shows the purse as one row with a total. Shops and usecode that count the party's gold still find the coins inside it.

Without the data file, or while the party holds no purse, nothing here runs and the game behaves exactly as upstream Exult.

## Data file

`<PATCH>/valuables_purse.txt`, the same layout as `item_categories.txt`:

```
%%section purse
:SHAPE/FRAME        # the purse; FRAME may be *
%%endsection
%%section accept
:valuables          # tab names of item_categories.txt; if the section is missing: valuables
%%endsection
```

There is no shape number in the engine and no config key. To switch the feature off, remove the file. The file is read again when the game or mod changes.

The purse is an ordinary container to stock Exult. Weightless and "holds only valuables" come from the mod's `shape_info.txt` (`extradimensional_storage`, `content_rules`) for the purse's own shape.

## What goes into the purse

An object goes in when all of these hold: the file is loaded; the object is not an actor, a container or the purse; the Avatar or a party member is receiving it; its tab in `item_categories.txt` is in the accept list; the party holds a purse (the Avatar first, then each member; a purse inside a backpack counts); and the purse accepts it (its `content_rules`). Coins and gems merge into an existing stack in the purse.

Redirected (the player or usecode gives the item to a party member without choosing a container):

| Path | Code |
|---|---|
| Dropping an item on a party member in the world | `Actor::drop` |
| Dropping on empty space in a member's gump or paperdoll | `Actor_gump::add`, `Paperdoll_gump::add` |
| Dropping on a member's portrait (face strip, inventory screen) | `Face_stats::add`, `Inventory_gump::add` |
| Usecode `give_last_created` to a party member | `give_last_created` |
| Usecode gold and items for the party (`add_party_items`) | new `Actor::add_quantity` |

Not redirected: a drop on a particular bag or slot, the inventory screen's Give and Put in, loading a saved game, readying and putting things back. Those are deliberate choices or must not reorder inventories. Putting coins into a backpack that holds the purse still merges them into the purse's coin stack, because stock `add_quantity` tops up an existing stack anywhere below the container.

## Counting gold

Every gold check goes through `Usecode_internal::count_objects(-357, ...)`, which adds up `Container_game_object::count_objects` over each party member, recursing into every container the member holds. Coins in the purse are therefore counted, and nothing changed there. `remove_party_items` (a shop's payment) first counts the same way, then calls `remove_quantity` on each member, which also recurses, so the coins in the purse are taken. The purse's content rules must accept the currency shapes, or the count skips them.

## Inventory tree

The purse is one row, not a bag: its contents get no rows in Everything, any Group by, a tab or Nearby, and it is not offered as a Put in target. The row reads `Purse (36)` (exultmsg 0x1120, `%s (%d)`): the total is the number of pieces, not a value, because the currencies differ. Search finds the purse by the names of what is inside. Show opens it (the container view lists the contents). Classic never uses the tree and is unchanged.

## Tests

- `make check`: `valuables_purse_test` (file parsing, the store decision).
- `tools/mui/tests/run.sh valuables-purse.mui valuables-purse-off.mui` (the first reads `valuables-purse-patch.txt`, which makes the bag shape 802 the purse). Self-test commands: `inv-pickup LABEL npc:N`, `inv-purse-file PATH|off|default`, `inv-expect-total LABEL N` (-1: not a purse row), `inv-party-count SHAPE N`, `inv-party-remove QTY SHAPE ok|fail`, `inv-give-usecode QTY SHAPE`.

## Known limits

- A shop's usecode is not run by the test. The count and the removal it uses are (`inv-party-count`, `inv-party-remove`).
- `Container_game_object::add_quantity` limits what a container takes by the owner's remaining carrying capacity, even for weightless contents. A member loaded to the limit may not be able to put more coins in the purse.
- The tree refresh calls `count_objects` per purse per refresh. Listed for the integration batch's UI budget run.
