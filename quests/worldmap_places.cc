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
#include "worldmap_places.h"

#include <algorithm>
#include <cstdlib>
#include <istream>
#include <sstream>

namespace {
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

	// Split on " | ".
	std::vector<std::string> split_fields(const std::string& line) {
		std::vector<std::string> out;
		size_t                   pos = 0;
		for (;;) {
			const size_t at = line.find(" | ", pos);
			if (at == std::string::npos) {
				out.push_back(trim(std::string_view(line).substr(pos)));
				break;
			}
			out.push_back(trim(std::string_view(line).substr(pos, at - pos)));
			pos = at + 3;
		}
		return out;
	}

	bool to_int(const std::string& s, int& out) {
		if (s.empty()) {
			return false;
		}
		char* end = nullptr;
		long  v   = std::strtol(s.c_str(), &end, 10);
		if (*end != '\0') {
			return false;
		}
		out = static_cast<int>(v);
		return true;
	}

	bool starts_with(const std::string& s, const char* prefix) {
		return s.compare(0, std::char_traits<char>::length(prefix), prefix) == 0;
	}

	bool parse_stage(const std::string& s, Place_row& row) {
		if (s == "known") {
			row.stage = Place_stage::known;
		} else if (s == "started") {
			row.stage = Place_stage::started;
		} else if (starts_with(s, "step:")) {
			int n = 0;
			if (!to_int(s.substr(5), n) || n < 1) {
				return false;
			}
			row.stage   = Place_stage::step;
			row.step_no = n;
		} else {
			return false;
		}
		return true;
	}
}    // namespace

Place_kind place_kind_from_word(std::string_view word) {
	std::string w(word);
	std::transform(w.begin(), w.end(), w.begin(), [](unsigned char c) {
		return char(c >= 'A' && c <= 'Z' ? c + 32 : c);
	});
	if (w == "town") {
		return Place_kind::town;
	}
	if (w == "dungeon") {
		return Place_kind::dungeon;
	}
	if (w == "shrine") {
		return Place_kind::shrine;
	}
	if (w == "poi") {
		return Place_kind::poi;
	}
	if (w == "gate") {
		return Place_kind::gate;
	}
	if (w == "dock") {
		return Place_kind::dock;
	}
	return Place_kind::place;
}

int World_places::parse(std::istream& in, const std::string& name, std::vector<std::string>& errors) {
	std::string line;
	int         lineno = 0;
	int         n      = 0;
	auto        fail   = [&](const std::string& msg) {
        errors.push_back(name + ":" + std::to_string(lineno) + ": " + msg);
	};
	while (std::getline(in, line)) {
		lineno++;
		const std::string t = trim(line);
		if (t.empty() || t[0] == '#') {
			continue;
		}
		if (starts_with(t, "region ")) {
			auto       f = split_fields(t.substr(7));
			Region_row r;
			r.name = f[0];
			if (f.size() < 7 || r.name.empty() || !to_int(f[1], r.x0) || !to_int(f[2], r.y0) || !to_int(f[3], r.x1)
				|| !to_int(f[4], r.y1) || !to_int(f[5], r.cx) || !to_int(f[6], r.cy)) {
				fail("bad region row");
				continue;
			}
			if (f.size() > 7) {
				r.source = f[7];
			}
			if (f.size() > 8) {
				r.kind = place_kind_from_word(f[8]);
			}
			if (r.x0 > r.x1) {
				std::swap(r.x0, r.x1);
			}
			if (r.y0 > r.y1) {
				std::swap(r.y0, r.y1);
			}
			r.line = lineno;
			region_rows.push_back(r);
			n++;
			continue;
		}
		if (starts_with(t, "poi ")) {
			// poi hide | X | Y | RADIUS   or   poi name | X | Y | RADIUS | NAME [| KIND]
			auto       f = split_fields(t.substr(4));
			Poi_edit   e;
			const bool is_hide = f[0] == "hide";
			const bool is_name = f[0] == "name";
			if ((!is_hide && !is_name) || f.size() < (is_hide ? 4U : 5U) || !to_int(f[1], e.x) || !to_int(f[2], e.y)
				|| !to_int(f[3], e.radius) || e.radius < 0 || (is_name && f[4].empty())) {
				fail("bad poi row");
				continue;
			}
			e.hide = is_hide;
			if (is_name) {
				e.name = f[4];
				if (f.size() > 5 && !f[5].empty()) {
					e.has_kind = true;
					e.kind     = place_kind_from_word(f[5]);
				}
			}
			e.line = lineno;
			edit_rows.push_back(e);
			n++;
			continue;
		}
		if (starts_with(t, "unplaced ")) {
			auto         f = split_fields(t.substr(9));
			Unplaced_row u;
			if (f.size() < 2 || f[0].empty()) {
				fail("bad unplaced row");
				continue;
			}
			u.quest = f[0];
			u.what  = f[1];
			if (f.size() > 2) {
				u.why = f[2];
			}
			unplaced_rows.push_back(u);
			n++;
			continue;
		}
		auto      f = split_fields(t);
		Place_row row;
		if (f.size() < 10 || f.size() > 11) {
			fail("expected 10 or 11 fields, found " + std::to_string(f.size()));
			continue;
		}
		row.quest = f[0];
		row.role  = f[2];
		if (row.quest.empty() || row.quest.find(' ') != std::string::npos) {
			fail("bad quest id");
			continue;
		}
		if (!parse_stage(f[1], row)) {
			fail("bad stage '" + f[1] + "'");
			continue;
		}
		if (!to_int(f[3], row.x) || !to_int(f[4], row.y) || !to_int(f[5], row.z) || !to_int(f[6], row.map)) {
			fail("bad coordinates");
			continue;
		}
		row.fix    = f[7];
		row.label  = f[8];
		row.source = f[9];
		row.line   = lineno;
		if (f.size() == 11 && !f[10].empty()) {
			std::string err;
			row.hide_when = Quest_expr::parse(f[10], err);
			if (!row.hide_when) {
				// Only the condition is dropped; the row stays.
				fail("bad HIDE_WHEN: " + err);
			}
		}
		place_rows.push_back(std::move(row));
		n++;
	}
	return n;
}

int World_places::parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors) {
	std::istringstream in{std::string(text)};
	return parse(in, name, errors);
}

const Region_row* World_places::region_at(int map, int tx, int ty) const {
	if (map != 0) {
		return nullptr;
	}
	for (const Region_row& r : region_rows) {
		if (tx >= r.x0 && tx <= r.x1 && ty >= r.y0 && ty <= r.y1) {
			return &r;
		}
	}
	return nullptr;
}

const Region_row* World_places::find_region(std::string_view name) const {
	for (const Region_row& r : region_rows) {
		if (r.name == name) {
			return &r;
		}
	}
	return nullptr;
}

std::vector<const Place_row*> visible_markers(
		const World_places& places, const Quest_defs& defs, const Quest_state& state, Quest_world& world, bool show_all) {
	std::vector<const Place_row*> out;
	for (const Place_row& row : places.rows()) {
		if (show_all) {
			out.push_back(&row);
			continue;
		}
		const Quest_def* def = defs.find(row.quest);
		if (!def) {
			continue;
		}
		const Quest_status st = state.status(row.quest);
		if (st == Quest_status::unknown || quest_status_terminal(st)) {
			continue;
		}
		bool stage_ok = true;
		switch (row.stage) {
		case Place_stage::known:
			break;
		case Place_stage::started:
			stage_ok = st == Quest_status::started;
			break;
		case Place_stage::step:
			stage_ok = st == Quest_status::started && def->current_step(world) == row.step_no - 1;
			break;
		}
		if (!stage_ok) {
			continue;
		}
		if (row.hide_when && row.hide_when->truth(world)) {
			continue;
		}
		out.push_back(&row);
	}
	return out;
}
