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
#include "worldmap_store.h"

#include <algorithm>
#include <istream>
#include <sstream>
#include <string>

namespace {
	const char hexdigits[] = "0123456789abcdef";

	bool in_range(int c) {
		return c >= 0 && c < World_store::chunks_per_side;
	}

	int hex_value(char c) {
		if (c >= '0' && c <= '9') {
			return c - '0';
		}
		if (c >= 'a' && c <= 'f') {
			return c - 'a' + 10;
		}
		if (c >= 'A' && c <= 'F') {
			return c - 'A' + 10;
		}
		return -1;
	}

	std::string trim(std::string_view s) {
		size_t a = 0;
		size_t b = s.size();
		while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) {
			a++;
		}
		while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) {
			b--;
		}
		return std::string(s.substr(a, b - a));
	}

	void report(std::vector<std::string>* errors, int line, const std::string& msg) {
		if (errors) {
			errors->push_back("worldmap.dat:" + std::to_string(line) + ": " + msg);
		}
	}
}    // namespace

bool World_store::set_cell(int map, int cx, int cy) {
	if (map < 0 || !in_range(cx) || !in_range(cy) || (filter && !filter(map, cx, cy))) {
		return false;
	}
	auto& g = grids[map];
	if (g.empty()) {
		g.assign(grid_bytes, 0);
	}
	const int idx  = cy * chunks_per_side + cx;
	uint8_t&  byte = g[idx >> 3];
	const int bit  = 1 << (idx & 7);
	if (byte & bit) {
		return false;
	}
	byte = static_cast<uint8_t>(byte | bit);
	return true;
}

int World_store::reveal_disc(int map, int cx, int cy, int radius) {
	if (map < 0 || radius < 0) {
		return 0;
	}
	int added = 0;
	for (int dy = -radius; dy <= radius; dy++) {
		for (int dx = -radius; dx <= radius; dx++) {
			if (dx * dx + dy * dy <= radius * radius + radius / 2 && set_cell(map, cx + dx, cy + dy)) {
				added++;
			}
		}
	}
	// A map with no revealed chunk keeps no grid (an off-map disc).
	auto it = grids.find(map);
	if (it != grids.end() && revealed_count(map) == 0) {
		grids.erase(it);
	}
	return added;
}

int World_store::reveal_rect_tiles(int map, int x0, int y0, int x1, int y1) {
	if (map < 0) {
		return 0;
	}
	if (x0 > x1) {
		std::swap(x0, x1);
	}
	if (y0 > y1) {
		std::swap(y0, y1);
	}
	x0 = std::max(x0, 0);
	y0 = std::max(y0, 0);
	x1 = std::min(x1, tiles_per_side - 1);
	y1 = std::min(y1, tiles_per_side - 1);
	if (x0 > x1 || y0 > y1) {
		return 0;
	}
	int added = 0;
	for (int cy = y0 / tiles_per_chunk; cy <= y1 / tiles_per_chunk; cy++) {
		for (int cx = x0 / tiles_per_chunk; cx <= x1 / tiles_per_chunk; cx++) {
			if (set_cell(map, cx, cy)) {
				added++;
			}
		}
	}
	return added;
}

bool World_store::revealed(int map, int cx, int cy) const {
	if (!in_range(cx) || !in_range(cy)) {
		return false;
	}
	if (show_all_on) {
		return true;
	}
	auto it = grids.find(map);
	if (it == grids.end()) {
		return false;
	}
	const int idx = cy * chunks_per_side + cx;
	return ((it->second[idx >> 3] >> (idx & 7)) & 1) != 0;
}

int World_store::revealed_count(int map) const {
	auto it = grids.find(map);
	if (it == grids.end()) {
		return 0;
	}
	int n = 0;
	for (uint8_t b : it->second) {
		for (; b; b = static_cast<uint8_t>(b & (b - 1))) {
			n++;
		}
	}
	return n;
}

bool World_store::visit_place(const std::string& name) {
	return !name.empty() && places.insert(name).second;
}

int World_store::add_pin(int map, int tx, int ty, const std::string& label) {
	World_pin p;
	p.map = map;
	p.tx  = tx;
	p.ty  = ty;
	// One line per pin in the save: no line breaks in a label.
	for (char c : label) {
		p.label += (c == '\n' || c == '\r') ? ' ' : c;
	}
	p.label = trim(p.label);
	pin_list.push_back(p);
	return static_cast<int>(pin_list.size()) - 1;
}

bool World_store::remove_pin(int index) {
	if (index < 0 || index >= static_cast<int>(pin_list.size())) {
		return false;
	}
	pin_list.erase(pin_list.begin() + index);
	return true;
}

void World_store::set_tracked(const std::string& id) {
	// One line in the save: no line breaks in an id.
	track.clear();
	for (char c : id) {
		track += (c == '\n' || c == '\r') ? ' ' : c;
	}
	track = trim(track);
}

bool World_store::empty() const {
	return grids.empty() && places.empty() && pin_list.empty() && track.empty();
}

void World_store::clear() {
	grids.clear();
	places.clear();
	pin_list.clear();
	track.clear();
	surface_x = surface_y = -1;
}

void World_store::write(std::ostream& out) const {
	out << "worldmap 1\n";
	for (const auto& [map, g] : grids) {
		out << "map " << map << ' ';
		for (uint8_t b : g) {
			out << hexdigits[b >> 4] << hexdigits[b & 15];
		}
		out << '\n';
	}
	for (const auto& name : places) {
		out << "place " << name << '\n';
	}
	for (const auto& p : pin_list) {
		out << "pin " << p.map << ' ' << p.tx << ' ' << p.ty << ' ' << p.label << '\n';
	}
	if (!track.empty()) {
		out << "track " << track << '\n';
	}
	if (surface_x >= 0) {
		out << "surface " << surface_x << ' ' << surface_y << '\n';
	}
}

std::string World_store::to_text() const {
	std::ostringstream o;
	write(o);
	return o.str();
}

int World_store::read(std::istream& in, std::vector<std::string>* errors) {
	clear();
	std::string line;
	int         n      = 0;
	int         lineno = 0;
	while (std::getline(in, line)) {
		lineno++;
		const std::string t = trim(line);
		if (t.empty() || t[0] == '#') {
			continue;
		}
		std::istringstream ls(t);
		std::string        key;
		ls >> key;
		if (key == "worldmap") {
			int ver = 0;
			ls >> ver;
			if (ver != 1) {
				report(errors, lineno, "unknown version");
			} else {
				n++;
			}
		} else if (key == "map") {
			int         map = -1;
			std::string hex;
			ls >> map >> hex;
			if (map < 0 || hex.size() != size_t(grid_bytes) * 2) {
				report(errors, lineno, "bad map grid");
				continue;
			}
			std::vector<uint8_t> g(grid_bytes);
			bool                 ok = true;
			for (int i = 0; i < grid_bytes && ok; i++) {
				const int hi = hex_value(hex[2 * i]);
				const int lo = hex_value(hex[2 * i + 1]);
				if (hi < 0 || lo < 0) {
					ok = false;
				} else {
					g[i] = static_cast<uint8_t>(hi * 16 + lo);
				}
			}
			if (!ok) {
				report(errors, lineno, "bad hex in map grid");
				continue;
			}
			grids[map] = std::move(g);
			n++;
		} else if (key == "place") {
			const std::string name = trim(t.substr(5));
			if (name.empty()) {
				report(errors, lineno, "empty place name");
				continue;
			}
			places.insert(name);
			n++;
		} else if (key == "pin") {
			World_pin p;
			if (!(ls >> p.map >> p.tx >> p.ty)) {
				report(errors, lineno, "bad pin");
				continue;
			}
			std::string rest;
			std::getline(ls, rest);
			p.label = trim(rest);
			pin_list.push_back(p);
			n++;
		} else if (key == "surface") {
			int x = -1;
			int y = -1;
			if (!(ls >> x >> y) || x < 0 || y < 0) {
				report(errors, lineno, "bad surface");
				continue;
			}
			surface_x = x;
			surface_y = y;
			n++;
		} else if (key == "track") {
			set_tracked(t.substr(5));
			if (track.empty()) {
				report(errors, lineno, "empty tracked quest");
				continue;
			}
			n++;
		} else {
			report(errors, lineno, "unknown line '" + key + "' skipped");
		}
	}
	return n;
}

int World_store::read_text(std::string_view text, std::vector<std::string>* errors) {
	std::istringstream in{std::string(text)};
	return read(in, errors);
}

void compose_fog(
		const uint8_t* backdrop, int w, int h, int border, const World_store& store, int map, uint8_t fog_index,
		std::vector<uint8_t>& out, bool veil) {
	out.assign(size_t(std::max(w, 0)) * size_t(std::max(h, 0)), 0);
	const int span  = w - 2 * border;
	const int spany = h - 2 * border;
	if (w <= 0 || h <= 0 || span <= 0 || spany <= 0) {
		return;
	}
	for (int y = 0; y < h; y++) {
		const int ty = std::clamp((y - border) * World_store::tiles_per_side / spany, 0, World_store::tiles_per_side - 1);
		const int cy = ty / World_store::tiles_per_chunk;
		for (int x = 0; x < w; x++) {
			const int  tx  = std::clamp((x - border) * World_store::tiles_per_side / span, 0, World_store::tiles_per_side - 1);
			const int  cx  = tx / World_store::tiles_per_chunk;
			const bool lit = store.revealed(map, cx, cy) || (veil && backdrop && ((x + y) & 1) == 0);
			out[size_t(y) * w + x] = lit ? (backdrop ? backdrop[size_t(y) * w + x] : uint8_t(0)) : fog_index;
		}
	}
}
