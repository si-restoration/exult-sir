#!/usr/bin/env python3
"""Builds the comparison page for relit session A (roof map weather, colour looks, moons).

Reads the headless shots the session's scenarios wrote under RUN (default /tmp/relit-session-a-run) and writes
OUT/compare.html (default ~/Desktop/SIR/relit-session-a) with the images copied next to it and relative links.
    python3 tools/sir/make-compare-session-a.py [RUN] [OUT]
A missing shot is listed in the page as "not taken" and in the final line; nothing else is read or changed.
"""
from __future__ import annotations

import html
import shutil
import sys
from pathlib import Path

RUN = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/tmp/relit-session-a-run")
OUT = Path(sys.argv[2]) if len(sys.argv) > 2 else Path.home() / "Desktop" / "SIR" / "relit-session-a"
LOOKS = ["none", "vivid", "warm_film", "teal_orange", "storybook", "faded_print", "cross_process", "bleach_bypass",
         "sepia", "noir", "posterize", "ega"]
missing: list[str] = []


def shot(src: Path, name: str) -> str | None:
    """Copies src to OUT/img/name and returns the relative link, or None when the shot does not exist."""
    if not src.is_file():
        missing.append(str(src))
        return None
    dst = OUT / "img" / name
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, dst)
    return f"img/{name}"


def figure(link: str | None, caption: str) -> str:
    cap = html.escape(caption)
    if link is None:
        return f'<figure><div class="gap">not taken</div><figcaption>{cap}</figcaption></figure>'
    return f'<figure><a href="{link}"><img src="{link}" alt="{cap}"></a><figcaption>{cap}</figcaption></figure>'


def section(title: str, note: str, figs: list[str]) -> str:
    return f"<h2>{html.escape(title)}</h2><p>{html.escape(note)}</p><div class='grid'>{''.join(figs)}</div>"


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    parts: list[str] = []

    rw = RUN / "roof-weather"
    r1 = []
    for kind in ("rain", "snow"):
        for state in ("off", "on"):
            r1.append(figure(shot(rw / state / "shots" / "after" / f"roof-{state}-{kind}.png", f"r1-{kind}-{state}.png"),
                             f"{kind}, roof map weather {state}"))
    r1.append(figure(shot(rw / "rain-off-on.png", "r1-rain-off-on.png"), "rain beside a house, off then on (side by side)"))
    r1.append(figure(shot(rw / "dumps" / "env-roof-rain-on.png", "r1-roofmap-rain.png"),
                     "roof map there: green sheltered, red open, blue the avatar"))
    r1.append(figure(shot(rw / "dumps" / "env-roof-fawn-on.png", "r1-roofmap-fawn.png"), "roof map, Fawn"))
    parts.append(section("R1 Roof map weather", "Rain and snow with the option off and on, and the map the drops follow.", r1))

    lut = RUN / "luts"
    r2 = [figure(shot(lut / "sheet" / "looks-12.png", "r2-sheet.png"), "contact sheet: none and the 11 looks at noon")]
    for look in LOOKS:
        for hour, label in ((12, "day"), (23, "night")):
            r2.append(figure(shot(lut / f"{look}-{hour}" / "shaded-0-screen.png", f"r2-{look}-{hour}.png"),
                             f"{look}, {label}"))
    parts.append(section("R2 Colour looks", "None and the 11 looks, day (12:00) and night (23:00).", r2))
    r2s = [
        figure(shot(lut / "s0-12" / "shaded-0-screen.png", "r2-strength0.png"), "sepia at strength 0 (the original colours)"),
        figure(shot(lut / "sepia-12" / "shaded-0-screen.png", "r2-strength100.png"), "sepia at strength 100"),
        figure(None, "strength 50: not shot in the session (strength 0 and 100 are)"),
    ]
    parts.append(section("R2 Look strength", "One look at 0 and 100.", r2s))
    gump = lut / "gump" / "shots"
    r2g = [
        figure(shot(gump / "off-gump.png", "r2-gump-off.png"), "game menu open, look off"),
        figure(shot(gump / "on-gump.png", "r2-gump-on.png"), "game menu open, look on: the window keeps its colours"),
    ]
    parts.append(section("R2 Windows are never graded", "The world is graded, the menu is not.", r2g))

    mo = RUN / "moons"
    r3 = []
    for name, label in (("full", "Trammel full (day 5, 01:00)"), ("quarter", "quarter (day 3, 21:00)"),
                        ("crescent", "crescent (day 2, 20:00)"), ("newnew", "double new moon (day 0, 01:00)"),
                        ("off-1", "moons off (day 5, 01:00)"), ("noshadow", "full, shadows off"),
                        ("rain", "full, rain"), ("overcast", "full, overcast")):
        r3.append(figure(shot(mo / name / "d" / "shaded-0-screen.png", f"r3-{name}.png"), label))
    r3.append(figure(None, "Felucca-only fill: not taken"))
    parts.append(section("R3 Moons", "Night in Trinsic (Black Gate).", r3))

    page = f"""<!doctype html>
<html lang="en-AU"><head><meta charset="utf-8"><title>Relit session A: roof map, colour looks, moons</title>
<style>
body {{ font-family: sans-serif; background: #181818; color: #ddd; margin: 1.5em; }}
.grid {{ display: flex; flex-wrap: wrap; gap: 12px; }}
figure {{ margin: 0; width: 480px; }}
figure img {{ width: 480px; image-rendering: pixelated; border: 1px solid #444; }}
.gap {{ width: 480px; height: 120px; border: 1px dashed #666; display: flex; align-items: center; justify-content: center; }}
figcaption {{ font-size: 0.9em; padding: 3px 0 10px; }}
a {{ color: #8bf; }}
</style></head><body>
<h1>Relit session A</h1>
<p>Headless shots from the feature branch's own scenarios. Click an image for full size.</p>
{''.join(parts)}
</body></html>
"""
    (OUT / "compare.html").write_text(page, encoding="utf-8")
    print(f"make-compare: wrote {OUT / 'compare.html'}; {len(missing)} shot(s) missing")
    for m in missing:
        print(f"  missing {m}")


if __name__ == "__main__":
    main()
