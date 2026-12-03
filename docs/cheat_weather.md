# Weather and time of day in the cheat window

A testing aid. With cheats on, the themed cheat window (Enhanced and Modern styles) has a section **Weather & time** under World.

## Weather
Buttons: Clear, Cloudy, Overcast, Fog, Rain, Storm, Snow, and Stop weather. A segmented control sets how long it lasts: 5 minutes, 15 minutes (real time) or until changed.

Only Exult's own effects are used:

| Button | Effect |
|---|---|
| Cloudy, Overcast, Fog, Storm, Snow | `Egg_object::set_weather` with weather 6, 5, 4, 2, 1 (the same call as the `set_weather` usecode intrinsic) |
| Rain | The clouds and rain a Storm adds, without the lightning (`Effects_manager::start_rain`) |
| Clear, Stop weather | `Effects_manager::remove_weather_effects` |

Starting a kind first removes the weather already running, unless **Keep current weather** is on. The "Now" line shows the last numbered weather added.

### Keep current weather

A toggle above "Lasts" (off each time the game starts; not saved). On, a kind is added to what is running instead of replacing it, so fog can go on top of snow, rain or a storm, and snow, rain or a storm can follow a fog. A kind already running is not added twice. Clear and Stop weather still remove everything. The effects are added directly (`Fog_effect`, `Snowstorm_effect`, `Storm_effect`, `Clouds_effect`, `Effects_manager::start_rain`), because `Egg_object::set_weather` removes the current weather when anything but fog starts; egg and usecode weather are unchanged. A weather egg that hatches later still replaces the whole set, as in normal play.
The game loop starts a fog or storm, so it begins when the window is closed (the window holds the world still).
Shaded light follows these effects as it does any weather (see shaded_light.md, "Weather").

Limits: Rain alone is not kept in a save (a Storm is, as weather 2, and comes back with lightning). Lightning only flashes outside dungeons.

## Time of day
Dawn 5:00, Noon 12:00, Dusk 20:00, Night 23:00, or any hour with Set hour. It sets the hour and minute 0 of the current day, updates the palette and the NPC schedules (as the Next time period key does) and leaves the weather alone. The World section's Set time (day, hour, minute) is unchanged.

## Gate and styles
The window only opens with cheats on, and `Cheat_weather::start/stop/set_time` return false and do nothing with cheats off. Nothing runs on its own: with cheats off the engine behaves as upstream.
Classic style keeps the text cheat screen unchanged: it has its own Set Time and the Next time period key; Exult has no weather key, and its fixed screen has no free area, so Classic has no weather control. Use the "Classic screen" button to reach it from the themed window.

## Test
`tools/mui/tests/weather.mui` (ids `cheats.weather.*`, `cheats.tod.*`; commands `expect-weather`, `expect-weather-set`, `expect-weather-refused`). Combinations tested with Keep current weather on: snow + fog, rain + fog, storm + fog in both orders; off: the second kind replaces the first.
