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
#include "Bar_dock.h"

#include <algorithm>

namespace Bar_dock {
	using Bar_layout::Area;
	using Bar_layout::Point;

	const char* edge_name(Edge e) {
		switch (e) {
		case Edge::bottom:
			return "bottom";
		case Edge::left:
			return "left";
		case Edge::right:
			return "right";
		default:
			return "top";
		}
	}

	Edge edge_from(const std::string& value) {
		return value == "bottom" ? Edge::bottom : value == "left" ? Edge::left : value == "right" ? Edge::right : Edge::top;
	}

	bool is_vertical(Edge e) {
		return e == Edge::left || e == Edge::right;
	}

	Snap snap(Point p, int w, int h, const Area& a, int threshold) {
		struct Candidate {
			Edge edge;
			int  distance;
		};

		const Candidate list[] = {
				{   Edge::top,             p.y},
				{Edge::bottom, a.h - (p.y + h)},
				{  Edge::left,             p.x},
				{ Edge::right, a.w - (p.x + w)},
		};
		const Candidate* best = nullptr;
		for (const auto& c : list) {
			if (c.distance <= threshold && (!best || c.distance < best->distance)) {
				best = &c;
			}
		}
		Snap out;
		out.pos = p;
		if (!best) {
			return out;
		}
		out.edge = best->edge;
		switch (best->edge) {
		case Edge::top:
			out.pos.y = 0;
			break;
		case Edge::bottom:
			out.pos.y = std::max(0, a.h - h);
			break;
		case Edge::left:
			out.pos.x = 0;
			break;
		case Edge::right:
			out.pos.x = std::max(0, a.w - w);
			break;
		}
		return out;
	}

	Point dock_at(Edge e, int w, int h, const Area& a) {
		const int cx = std::max(0, (a.w - w) / 2);
		const int cy = std::max(0, (a.h - h) / 2);
		switch (e) {
		case Edge::bottom:
			return {cx, std::max(0, a.h - h)};
		case Edge::left:
			return {0, cy};
		case Edge::right:
			return {std::max(0, a.w - w), cy};
		default:
			return {cx, 0};
		}
	}

	Point nudge(Point p, int dx, int dy, int w, int h, const Area& a) {
		return Bar_layout::clamp_pos({p.x + dx, p.y + dy}, w, h, a);
	}
}    // namespace Bar_dock
