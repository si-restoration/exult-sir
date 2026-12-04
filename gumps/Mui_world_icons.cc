/*
Copyright (C) 2026 The Exult Team
This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "Mui_world_icons.h"

#include "Mui_painter.h"
#include "shapeid.h"
#include "vgafile.h"

#include <algorithm>
#include <cmath>

namespace {
	constexpr int grid = 12;
	// Glyph masks, 12 x 12. '#' main colour, 'o' light detail, '.' empty. The outline is added around both.
	const char* const glyphs[int(Map_icon::count)][grid] = {
			// town: a house.
			{"............", ".....##.....", "....####....", "...######...", "..########..", ".##########.", "..########..",
			 "..###oo###..", "..###oo###..", "..###oo###..", "............", "............"},
			// dungeon: a cave mouth with a door.
			{"............", "...######...", "..########..", ".##########.", ".####oo####.", ".###oooo###.", ".###oooo###.",
			 ".###oooo###.", ".###oooo###.", ".###oooo###.", "............", "............"},
			// shrine: an altar with a flame.
			{".....o......", "....ooo.....", "....ooo.....", ".....o......", "..########..", "...######...", "....####....",
			 "....####....", "....####....", "..########..", "............", "............"},
			// poi: a diamond.
			{"............", ".....##.....", "....####....", "...##oo##...", "..###oo###..", ".####oo####.", "..###oo###..",
			 "...##oo##...", "....####....", ".....##.....", "............", "............"},
			// quest giver: an exclamation mark in a disc.
			{"....####....", "..########..", ".####oo####.", ".####oo####.", ".####oo####.", ".####oo####.", ".###########",
			 ".####oo####.", ".####oo####.", "..########..", "....####....", "............"},
			// quest target: a ring with a centre.
			{"....####....", "..########..", ".###....###.", ".##..oo..##.", ".##.oooo.##.", ".##.oooo.##.", ".##..oo..##.",
			 ".###....###.", "..########..", "....####....", "............", "............"},
			// quest step / area: a flag.
			{"..#.........", "..###.......", "..#####.....", "..#######...", "..#####.....", "..###.......", "..#.........",
			 "..#.........", "..#.........", ".###........", "............", "............"},
			// pin: a map pin (point at the bottom).
			{"....####....", "...######...", "..###oo###..", "..##oooo##..", "..###oo###..", "...######...", "....####....",
			 ".....##.....", ".....##.....", ".....#......", "............", "............"},
			// avatar: drawn as an arrow, not from this mask.
			{"............", "............", "............", "............", "............", "............", "............",
			 "............", "............", "............", "............", "............"},
			// place: a ring (a named place).
			{"............", "....####....", "..########..", "..##....##..", ".##......##.", ".##..oo..##.", ".##..oo..##.",
			 ".##......##.", "..##....##..", "..########..", "....####....", "............"},
			// gate: a Serpent Gate, two posts under a lintel.
			{"............", ".##########.", ".##########.", "..##....##..", "..##....##..", "..##.oo.##..", "..##.oo.##..",
			 "..##....##..", "..##....##..", ".####..####.", "............", "............"},
			// dock: an anchor.
			{".....##.....", "....#oo#....", ".....##.....", "..########..", ".....##.....", ".....##.....", ".#...##...#.",
			 ".##..##..##.", "..###oo###..", "....####....", "............", "............"}
    };

	char glyph_at(Map_icon icon, int x, int y) {
		if (x < 0 || y < 0 || x >= grid || y >= grid) {
			return '.';
		}
		return glyphs[int(icon)][y][x];
	}

	Shape_frame* patch_frame(Map_icon icon) {
		// The shape is in no stock gumps.vga; only a patch gumps.vga carries it. Vga_file does not check the shape
		// number, so look only when the file has that many shapes.
		Shape_manager* sm = Shape_manager::get_instance();
		if (!sm || sm->get_file(SF_GUMPS_VGA).get_num_shapes() <= map_icon_shape) {
			return nullptr;
		}
		return ShapeID(map_icon_shape, int(icon), SF_GUMPS_VGA).get_shape();
	}
}    // namespace

int map_icon_size(const Mui_painter& p) {
	return std::max(map_icon_min, p.px(14));
}

bool map_icon_patched(Map_icon icon) {
	return patch_frame(icon) != nullptr;
}

void draw_map_icon(Mui_painter& p, Map_icon icon, int cx, int cy, int size, Mui_colour main, Mui_colour edge, Mui_colour light) {
	size = std::max(size, map_icon_min);
	if (icon == Map_icon::avatar) {
		draw_map_avatar(p, cx, cy, size, 0);
		return;
	}
	const int top  = icon == Map_icon::pin ? cy - size : cy - size / 2;
	const int left = cx - size / 2;
	if (Shape_frame* frame = patch_frame(icon)) {
		p.blit_shape(frame, TileRect(left, top, size, size));
		return;
	}
	const uint8 cm = p.col(main);
	const uint8 ce = p.col(edge);
	const uint8 cl = p.col(light);
	// Output pixel (x, y) reads mask cell (x * grid / size). The outline is any empty pixel whose
	// neighbour one output pixel away (about a cell for large icons) is set.
	const int reach = std::max(1, size / 16);
	auto      cell  = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= size || y >= size) {
            return '.';
        }
        return glyph_at(icon, x * grid / size, y * grid / size);
	};
	for (int y = -reach; y < size + reach; y++) {
		int   run_start = 0;
		uint8 run_col   = 0;
		bool  in_run    = false;
		for (int x = -reach; x <= size + reach; x++) {
			int col = -1;
			if (x <= size + reach - 1) {
				const char c = cell(x, y);
				if (c == '#') {
					col = cm;
				} else if (c == 'o') {
					col = cl;
				} else {
					bool close_to_edge = false;
					for (int dy = -reach; dy <= reach && !close_to_edge; dy++) {
						for (int dx = -reach; dx <= reach && !close_to_edge; dx++) {
							close_to_edge = cell(x + dx, y + dy) != '.';
						}
					}
					col = close_to_edge ? ce : -1;
				}
			}
			if (in_run && col != int(run_col)) {
				p.fill_rect(TileRect(left + run_start, top + y, x - run_start, 1), run_col);
				in_run = false;
			}
			if (!in_run && col >= 0) {
				in_run    = true;
				run_start = x;
				run_col   = uint8(col);
			}
		}
	}
}

void draw_map_avatar(Mui_painter& p, int cx, int cy, int size, int dir) {
	size = std::max(size, map_icon_min);
	if (Shape_frame* frame = patch_frame(Map_icon::avatar)) {
		p.blit_shape(frame, TileRect(cx - size / 2, cy - size / 2, size, size));
		return;
	}
	// An arrow: tip, two rear corners and a notch, rotated by dir * 45 degrees.
	const float a  = float(dir & 7) * 0.785398f;
	const float ca = std::cos(a);
	const float sa = std::sin(a);
	const float r  = float(size) / 2;

	struct Pt {
		float x, y;
	};

	auto rot = [&](float x, float y) {
		return Pt{float(cx) + (x * ca - y * sa) * r, float(cy) + (x * sa + y * ca) * r};
	};
	auto inside = [&](const Pt* t, int n, float px, float py) {
		bool in = false;
		for (int i = 0, j = n - 1; i < n; j = i++) {
			if (((t[i].y > py) != (t[j].y > py)) && (px < (t[j].x - t[i].x) * (py - t[i].y) / (t[j].y - t[i].y) + t[i].x)) {
				in = !in;
			}
		}
		return in;
	};
	const Pt    shape[4] = {rot(0, -1), rot(0.75f, 0.9f), rot(0, 0.45f), rot(-0.75f, 0.9f)};
	const uint8 edge     = p.col(Mui_colour::frame_dark);
	const uint8 fill     = p.col(Mui_colour::focus);
	const int   reach    = std::max(1, size / 12);
	for (int y = cy - size; y <= cy + size; y++) {
		for (int x = cx - size; x <= cx + size; x++) {
			const float fx = float(x) + 0.5f;
			const float fy = float(y) + 0.5f;
			if (inside(shape, 4, fx, fy)) {
				p.fill_rect(TileRect(x, y, 1, 1), fill);
				continue;
			}
			bool close_to_edge = false;
			for (int dy = -reach; dy <= reach && !close_to_edge; dy++) {
				for (int dx = -reach; dx <= reach && !close_to_edge; dx++) {
					close_to_edge = inside(shape, 4, fx + float(dx), fy + float(dy));
				}
			}
			if (close_to_edge) {
				p.fill_rect(TileRect(x, y, 1, 1), edge);
			}
		}
	}
}
