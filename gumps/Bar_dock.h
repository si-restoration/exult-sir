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
#ifndef BAR_DOCK_H
#define BAR_DOCK_H
#include "Shortcut_layout.h"

#include <optional>
#include <string>

/*
 *  Where the floating shortcut bar docks: four edges, snap on release and
 *  nudging by keys. A pure pass: points, sizes and areas in, points out. No
 *  SDL and no game state, so make check can test it alone.
 */
namespace Bar_dock {
	enum class Edge {
		top,
		bottom,
		left,
		right
	};
	// Config value of an edge ("top", "bottom", "left", "right") and back; anything else is top.
	const char* edge_name(Edge e);
	Edge        edge_from(const std::string& value);
	// A bar docked to the left or right edge is vertical.
	bool is_vertical(Edge e);

	struct Snap {
		Bar_layout::Point   pos;     // the bar moved flush against the edge, the other coordinate as it was
		std::optional<Edge> edge;    // the edge it snapped to, if one was within the threshold
	};

	// The nearest edge within threshold game pixels of a bar of w by h at p (inside the area). Ties go
	// top, bottom, left, right.
	Snap snap(Bar_layout::Point p, int w, int h, const Bar_layout::Area& a, int threshold);
	// The place of a bar of w by h docked to an edge: centred along it, flush against it.
	Bar_layout::Point dock_at(Edge e, int w, int h, const Bar_layout::Area& a);
	// Move by dx, dy and keep the bar inside the area.
	Bar_layout::Point nudge(Bar_layout::Point p, int dx, int dy, int w, int h, const Bar_layout::Area& a);
}    // namespace Bar_dock
#endif
