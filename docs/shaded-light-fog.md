# Shaded light: fog, water and night highlights
For how the whole renderer works, see [shaded_light.md](shaded_light.md).

Config keys (all under `config/video/shaded_light/`, percent unless noted; they
belong to the shaded-light prefix block in `docs/sir/registry.md`):

| Key | Default | Meaning |
|---|---|---|
| `weather/fog_variation` | 25 | How much the fog density varies with large slow patches (0 = flat). |
| `weather/fog_depth` | 35 | Share of the fog that thins with height. 100 = the old rule (ground foggy, tall objects clear); 0 = same fog for everything. |
| `weather/fog_halo` | 60 | How much lamps thicken and light the fog round them (0 = lamps only light the ground). |
| `weather/fog_near` | 30 | Share of the fog left at the Avatar's own tile (0 = clear hole as before). |
| `weather/fog_drift` | 100 | Patch drift speed, percent of 0.2 tiles per second (0 = still). Patches move in quarter-tile steps, one relight per step. |
| `night_cap` | 100 | Holds the night palette's brightest colours (the blue water ramp 0x4b-0x50, pale stone) to the ambient level of their DAY brightness. 0 = the game's night colours as they are. |

Setting `fog_variation`, `fog_halo` and `fog_near` to 0, `fog_depth` to 100 and
`night_cap` to 0 gives the previous look.

Environment (headless tests): `EXULT_SHADED_FOG_TIME=<seconds>` freezes the drift.

Water: the cycling water colours 0xe0-0xe7 are now lit like the rest. The displayed palette carries
their night colours (the palette still cycles them), and the colour overlay lights them.
In 8-bit mode they take the ambient night colour but not lamp pools.

Not a fog change, data: SI `shape_info.txt` light_data and `shaded_light.txt` lights no longer list
782 ("wall" in SI; flaming oil in BG) or 998 ("statue" in SI; the burning urn is 992, which keeps its
default light).
