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
#include "worldmap_geo.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <istream>
#include <sstream>

void World_geo::clear() {
	*this = World_geo();
}

bool World_geo::parse(std::istream& in, const std::string& name, std::vector<std::string>& errors) {
	std::ostringstream all;
	all << in.rdbuf();
	return parse_text(all.str(), name, errors);
}

bool World_geo::parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors) {
	clear();
	std::istringstream in{std::string(text)};
	std::string        line;
	int                n   = 0;
	auto               bad = [&](const std::string& why) {
        errors.push_back(name + ":" + std::to_string(n) + ": " + why);
	};
	while (std::getline(in, line)) {
		n++;
		const auto hash = line.find('#');
		if (hash != std::string::npos) {
			line.erase(hash);
		}
		std::istringstream ls(line);
		std::string        key;
		if (!(ls >> key)) {
			continue;
		}
		if (key == "picture") {
			int w = 0, h = 0;
			if (!(ls >> w >> h) || w < 8 || h < 8) {
				bad("picture needs W H");
				continue;
			}
			picture_w = w;
			picture_h = h;
		} else if (key == "inner") {
			int a = 0, b = 0, c = 0, d = 0;
			if (!(ls >> a >> b >> c >> d) || c <= a || d <= b) {
				bad("inner needs X0 Y0 X1 Y1");
				continue;
			}
			inner_x0 = a;
			inner_y0 = b;
			inner_x1 = c;
			inner_y1 = d;
		} else if (key == "point") {
			Geo_point p;
			if (!(ls >> p.name >> p.tx >> p.ty >> p.px >> p.py)) {
				bad("point needs NAME TX TY PX PY");
				continue;
			}
			pts.push_back(p);
		} else if (key == "block") {
			Geo_block b;
			if (!(ls >> b.name >> b.cx0 >> b.cy0 >> b.cx1 >> b.cy1) || b.cx1 < b.cx0 || b.cy1 < b.cy0) {
				bad("block needs NAME CX0 CY0 CX1 CY1");
				continue;
			}
			blks.push_back(b);
		} else if (key == "decor") {
			Geo_block b;
			b.name = "decor";
			if (!(ls >> b.cx0 >> b.cy0 >> b.cx1 >> b.cy1) || b.cx1 < b.cx0 || b.cy1 < b.cy0) {
				bad("decor needs X0 Y0 X1 Y1 [round]");
				continue;
			}
			std::string shape;
			if (ls >> shape) {
				if (shape != "round") {
					bad("decor shape must be 'round'");
					continue;
				}
				b.name = "round";
			}
			dec.push_back(b);
		} else if (key == "entrance") {
			Geo_entrance e;
			if (!(ls >> e.sx >> e.sy >> e.dx >> e.dy)) {
				bad("entrance needs SX SY DX DY");
				continue;
			}
			ents.push_back(e);
		} else {
			bad("unknown word '" + key + "'");
		}
	}
	ok = fit();
	if (!ok && !pts.empty()) {
		errors.push_back(name + ": the points do not give a calibration (need two that differ in x and in y)");
	}
	return ok;
}

// Least squares per axis: px on tx, py on ty.
bool World_geo::fit() {
	if (pts.size() < 2) {
		return false;
	}
	auto line = [&](bool xaxis, float& a, float& b) {
		double sx = 0, sy = 0, sxx = 0, sxy = 0;
		for (const Geo_point& p : pts) {
			const double t = xaxis ? p.tx : p.ty;
			const double v = xaxis ? p.px : p.py;
			sx += t;
			sy += v;
			sxx += t * t;
			sxy += t * v;
		}
		const double n   = double(pts.size());
		const double den = n * sxx - sx * sx;
		if (std::fabs(den) < 1e-6) {
			return false;
		}
		b = float((n * sxy - sx * sy) / den);
		a = float((sy - double(b) * sx) / n);
		return b > 0;
	};
	return line(true, ax, bx) && line(false, ay, by);
}

void World_geo::to_picture(int tx, int ty, int w, int h, float& px, float& py) const {
	px = (ax + bx * float(tx)) * float(w) / float(picture_w);
	py = (ay + by * float(ty)) * float(h) / float(picture_h);
}

void World_geo::to_tile(float px, float py, int w, int h, int& tx, int& ty) const {
	const float fx = px * float(picture_w) / float(w);
	const float fy = py * float(picture_h) / float(h);
	tx             = int(std::floor((fx - ax) / bx));
	ty             = int(std::floor((fy - ay) / by));
}

bool World_geo::in_world_pixel(int x, int y, int w, int h) const {
	const float fx = (float(x) + 0.5f) * float(picture_w) / float(w);
	const float fy = (float(y) + 0.5f) * float(picture_h) / float(h);
	return fx >= float(inner_x0) && fx < float(inner_x1) && fy >= float(inner_y0) && fy < float(inner_y1);
}

bool World_geo::in_decor(int x, int y, int w, int h) const {
	const float fx = (float(x) + 0.5f) * float(picture_w) / float(w);
	const float fy = (float(y) + 0.5f) * float(picture_h) / float(h);
	for (const Geo_block& b : dec) {
		if (fx >= float(b.cx0) && fx < float(b.cx1) && fy >= float(b.cy0) && fy < float(b.cy1)) {
			if (b.name != "round") {
				return true;
			}
			// The ellipse inside the rectangle.
			const float rx = float(b.cx1 - b.cx0) / 2;
			const float ry = float(b.cy1 - b.cy0) / 2;
			const float dx = (fx - float(b.cx0) - rx) / rx;
			const float dy = (fy - float(b.cy0) - ry) / ry;
			if (dx * dx + dy * dy <= 1.0f) {
				return true;
			}
		}
	}
	return false;
}

bool World_geo::in_block(int cx, int cy) const {
	for (const Geo_block& b : blks) {
		if (cx >= b.cx0 && cx <= b.cx1 && cy >= b.cy0 && cy <= b.cy1) {
			return true;
		}
	}
	return false;
}

bool World_geo::is_overworld(int tx, int ty) const {
	if (tx < 0 || ty < 0 || tx >= 3072 || ty >= 3072) {
		return false;
	}
	if (!ok) {
		return true;    // No file: everything counts, as before.
	}
	if (in_block(tx / 16, ty / 16)) {
		return false;
	}
	float px = 0, py = 0;
	to_picture(tx, ty, picture_w, picture_h, px, py);
	return in_world_pixel(int(px), int(py), picture_w, picture_h);
}

bool World_geo::nearest_entrance(int tx, int ty, int& sx, int& sy) const {
	long best = -1;
	for (const Geo_entrance& e : ents) {
		const long dx = e.dx - tx;
		const long dy = e.dy - ty;
		const long d  = dx * dx + dy * dy;
		if (best < 0 || d < best) {
			best = d;
			sx   = e.sx;
			sy   = e.sy;
		}
	}
	return best >= 0;
}

float World_geo::rms_error() const {
	if (!ok) {
		return 0;
	}
	double sum = 0;
	for (const Geo_point& p : pts) {
		float px = 0, py = 0;
		to_picture(p.tx, p.ty, picture_w, picture_h, px, py);
		sum += double(px - p.px) * double(px - p.px) + double(py - p.py) * double(py - p.py);
	}
	return float(std::sqrt(sum / double(pts.size())));
}

float World_geo::max_error() const {
	float m = 0;
	for (const Geo_point& p : pts) {
		float px = 0, py = 0;
		to_picture(p.tx, p.ty, picture_w, picture_h, px, py);
		m = std::max(m, std::hypot(px - p.px, py - p.py));
	}
	return m;
}
