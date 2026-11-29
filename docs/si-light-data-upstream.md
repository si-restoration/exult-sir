# Serpent Isle light data: BG leftovers and a missing light (for an upstream fix)
For how the whole renderer works, see [shaded_light.md](shaded_light.md).

`data/si/shape_info.txt` (`light_data`) and the SIR `data/si/shaded_light.txt` carry
Black Gate numbering in places. Checked in Serpent Isle (SI) with the game's own shape
names and a Fawn night dump.

| Shape | Label in the file | In SI | Change |
|---|---|---|---|
| 782 | flaming oil (BG) | "wall" | remove from `light_data` and `shaded_light.txt` (done in `fix/fog`) |
| 998 | (BG light) | "statue" | remove (done in `fix/fog`) |
| 926 | "Firedoom staff" (BG) | Serpent Sceptre; exists only in the developers' test room | remove |
| 992 | not listed | burning urn, 151 on the map, every frame (0-11) shows a flame | add `:992/-1/7`; today it only has the light flag, so it gets strength 1 (candle) |

Upstream has the same 782, 998 and 926 rows (see also PR #1017 for 782 and 998).
