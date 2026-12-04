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
#include "worldmap_poi.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <istream>
#include <map>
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

	std::vector<std::string> split_bar(const std::string& line) {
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

	bool overworld_tile(const World_geo& geo, int tx, int ty) {
		return !geo.valid() || geo.is_overworld(tx, ty);
	}

	int cheb(int ax, int ay, int bx, int by) {
		return std::max(std::abs(ax - bx), std::abs(ay - by));
	}

	bool kind_less(const Poi& a, const Poi& b) {
		if (a.kind != b.kind) {
			return int(a.kind) < int(b.kind);
		}
		if (a.ty != b.ty) {
			return a.ty < b.ty;
		}
		if (a.tx != b.tx) {
			return a.tx < b.tx;
		}
		return a.name < b.name;
	}

	// Add a POI, or fold it into one of the same kind and name that lies within 'dist' tiles.
	void add_merged(std::vector<Poi>& out, const Poi& p, int dist) {
		for (Poi& q : out) {
			if (q.kind == p.kind && q.name == p.name && cheb(q.tx, q.ty, p.tx, p.ty) < dist) {
				const int n = q.count + p.count;
				q.tx        = (q.tx * q.count + p.tx * p.count) / n;
				q.ty        = (q.ty * q.count + p.ty * p.count) / n;
				q.count     = n;
				q.radius    = std::max(q.radius, p.radius);
				return;
			}
		}
		out.push_back(p);
	}

	int find_parent(std::vector<int>& up, int i) {
		while (up[size_t(i)] != i) {
			up[size_t(i)] = up[size_t(up[size_t(i)])];
			i             = up[size_t(i)];
		}
		return i;
	}
}    // namespace

bool poi_kind_from_word(std::string_view word, Place_kind& kind) {
	std::string w(word);
	std::transform(w.begin(), w.end(), w.begin(), [](unsigned char c) {
		return char(c >= 'A' && c <= 'Z' ? c + 32 : c);
	});
	static const std::pair<const char*, Place_kind> words[] = {
			{   "gate",    Place_kind::gate},
            {   "town",    Place_kind::town},
            { "shrine",  Place_kind::shrine},
			{"dungeon", Place_kind::dungeon},
            {   "dock",    Place_kind::dock},
            {    "poi",     Place_kind::poi},
	};
	for (const auto& e : words) {
		if (w == e.first) {
			kind = e.second;
			return true;
		}
	}
	return false;
}

const char* poi_kind_word(Place_kind kind) {
	switch (kind) {
	case Place_kind::gate:
		return "gate";
	case Place_kind::town:
		return "town";
	case Place_kind::shrine:
		return "shrine";
	case Place_kind::dungeon:
		return "dungeon";
	case Place_kind::dock:
		return "dock";
	case Place_kind::poi:
		return "poi";
	case Place_kind::place:
		break;
	}
	return "place";
}

std::string text_stamp(std::string_view text) {
	uint64_t hash = 1469598103934665603ULL;    // FNV-1a.
	for (unsigned char c : text) {
		hash = (hash ^ c) * 1099511628211ULL;
	}
	char buf[24];
	std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(hash));
	return buf;
}

std::string Poi::key() const {
	return std::string("poi:") + poi_kind_word(kind) + ":" + std::to_string(tx) + ":" + std::to_string(ty);
}

void Poi_rules::clear() {
	shape_rules.clear();
	group_rules.clear();
	entrance_rules.clear();
	name_rules.clear();
	apart_rules.clear();
	digest.clear();
	merge_dist = 8;
}

int Poi_rules::parse(std::istream& in, const std::string& name, std::vector<std::string>& errors) {
	clear();
	std::string all;
	std::string line;
	int         lineno = 0;
	int         n      = 0;
	while (std::getline(in, line)) {
		lineno++;
		all += line;
		all += '\n';
		const std::string t = trim(line);
		if (t.empty() || t[0] == '#') {
			continue;
		}
		auto fail = [&](const std::string& msg) {
			errors.push_back(name + ":" + std::to_string(lineno) + ": " + msg);
		};
		const auto         f = split_bar(t);
		std::istringstream head(f[0]);
		std::string        word;
		head >> word;
		if (word == "merge") {
			int d = 0;
			if (!(head >> d) || d < 1) {
				fail("bad merge row");
				continue;
			}
			merge_dist = d;
		} else if (word == "shape") {
			Shape_rule  r;
			std::string frame;
			std::string kind;
			if (!(head >> r.shape >> frame >> kind >> r.radius) || f.size() < 2 || f[1].empty() || r.shape < 0 || r.radius < 0
				|| !poi_kind_from_word(kind, r.kind)) {
				fail("bad shape row");
				continue;
			}
			r.frame = frame == "*" ? -1 : std::atoi(frame.c_str());
			r.name  = f[1];
			shape_rules.push_back(r);
		} else if (word == "group") {
			Group_rule  r;
			std::string kind;
			std::string max;
			if (!(head >> kind >> r.radius >> r.min >> max >> r.gap) || f.size() < 3 || f[1].empty() || r.min < 1 || r.gap < 1
				|| r.radius < 0 || !poi_kind_from_word(kind, r.kind)) {
				fail("bad group row");
				continue;
			}
			r.max = max == "*" ? 0 : std::atoi(max.c_str());
			if (r.max != 0 && r.max < r.min) {
				fail("bad group row");
				continue;
			}
			r.name = f[1];
			std::istringstream shapes(f[2]);
			for (int s = 0; shapes >> s;) {
				r.shapes.push_back(s);
			}
			if (r.shapes.empty()) {
				fail("group row without shapes");
				continue;
			}
			group_rules.push_back(r);
		} else if (word == "name") {
			Poi_edit    e;
			std::string kind;
			if (!(head >> kind >> e.x >> e.y >> e.radius) || f.size() < 2 || f[1].empty() || e.radius < 0
				|| !poi_kind_from_word(kind, e.kind)) {
				fail("bad name row");
				continue;
			}
			e.name      = f[1];
			e.only_kind = true;
			e.line      = lineno;
			name_rules.push_back(e);
		} else if (word == "apart") {
			Apart_rule  r;
			std::string kind;
			std::string other;
			if (!(head >> kind >> other >> r.dist) || r.dist < 0 || !poi_kind_from_word(kind, r.kind)
				|| !poi_kind_from_word(other, r.other)) {
				fail("bad apart row");
				continue;
			}
			apart_rules.push_back(r);
		} else if (word == "entrance") {
			Entrance_rule r;
			std::string   kind;
			if (!(head >> kind >> r.radius) || f.size() < 2 || f[1].empty() || r.radius < 0 || !poi_kind_from_word(kind, r.kind)) {
				fail("bad entrance row");
				continue;
			}
			r.name = f[1];
			entrance_rules.push_back(r);
		} else {
			fail("unknown row '" + word + "'");
			continue;
		}
		n++;
	}
	digest = text_stamp(all);
	return n;
}

int Poi_rules::parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors) {
	std::istringstream in{std::string(text)};
	return parse(in, name, errors);
}

bool Poi_rules::wants(int shape) const {
	for (const Shape_rule& r : shape_rules) {
		if (r.shape == shape) {
			return true;
		}
	}
	for (const Group_rule& r : group_rules) {
		if (std::find(r.shapes.begin(), r.shapes.end(), shape) != r.shapes.end()) {
			return true;
		}
	}
	return false;
}

std::vector<Poi> Poi_rules::find(const std::vector<Scan_object>& objects, const World_geo& geo) const {
	// A fixed order, so the same game always gives the same list.
	std::vector<const Scan_object*> order;
	order.reserve(objects.size());
	for (const Scan_object& o : objects) {
		order.push_back(&o);
	}
	std::sort(order.begin(), order.end(), [](const Scan_object* a, const Scan_object* b) {
		if (a->ty != b->ty) {
			return a->ty < b->ty;
		}
		if (a->tx != b->tx) {
			return a->tx < b->tx;
		}
		if (a->shape != b->shape) {
			return a->shape < b->shape;
		}
		return a->frame < b->frame;
	});
	std::vector<Poi> out;
	for (const Scan_object* o : order) {
		if (!overworld_tile(geo, o->tx, o->ty)) {
			continue;
		}
		for (const Shape_rule& r : shape_rules) {
			if (r.shape == o->shape && (r.frame < 0 || r.frame == o->frame)) {
				Poi p;
				p.kind   = r.kind;
				p.tx     = o->tx;
				p.ty     = o->ty;
				p.radius = r.radius;
				p.name   = r.name;
				add_merged(out, p, merge_dist);
				break;
			}
		}
		if (o->teleport && geo.valid() && (o->dest_map == -1 || o->dest_map == 0) && !geo.is_overworld(o->dest_x, o->dest_y)) {
			for (const Entrance_rule& r : entrance_rules) {
				Poi p;
				p.kind   = r.kind;
				p.tx     = o->tx;
				p.ty     = o->ty;
				p.radius = r.radius;
				p.name   = r.name;
				add_merged(out, p, merge_dist);
				break;    // The first rule takes it.
			}
		}
	}
	for (const Group_rule& r : group_rules) {
		std::vector<const Scan_object*> in;
		for (const Scan_object* o : order) {
			if (overworld_tile(geo, o->tx, o->ty) && std::find(r.shapes.begin(), r.shapes.end(), o->shape) != r.shapes.end()) {
				in.push_back(o);
			}
		}
		// Objects closer than the gap join one group: bucket by gap-sized cells, join the 3x3 neighbours.
		std::vector<int> up(in.size());
		for (size_t i = 0; i < in.size(); i++) {
			up[i] = int(i);
		}
		std::map<std::pair<int, int>, std::vector<int>> cells;
		for (size_t i = 0; i < in.size(); i++) {
			cells[{in[i]->tx / r.gap, in[i]->ty / r.gap}].push_back(int(i));
		}
		for (size_t i = 0; i < in.size(); i++) {
			const int cx = in[i]->tx / r.gap;
			const int cy = in[i]->ty / r.gap;
			for (int dy = -1; dy <= 1; dy++) {
				for (int dx = -1; dx <= 1; dx++) {
					const auto at = cells.find({cx + dx, cy + dy});
					if (at == cells.end()) {
						continue;
					}
					for (int j : at->second) {
						if (j != int(i) && cheb(in[i]->tx, in[i]->ty, in[size_t(j)]->tx, in[size_t(j)]->ty) < r.gap) {
							up[size_t(find_parent(up, int(i)))] = find_parent(up, j);
						}
					}
				}
			}
		}

		struct Acc {
			long sx = 0, sy = 0;
			int  n = 0, x0 = INT_MAX, y0 = INT_MAX, x1 = INT_MIN, y1 = INT_MIN;
		};

		std::map<int, Acc> groups;
		for (size_t i = 0; i < in.size(); i++) {
			Acc& a = groups[find_parent(up, int(i))];
			a.sx += in[i]->tx;
			a.sy += in[i]->ty;
			a.n++;
			a.x0 = std::min(a.x0, in[i]->tx);
			a.y0 = std::min(a.y0, in[i]->ty);
			a.x1 = std::max(a.x1, in[i]->tx);
			a.y1 = std::max(a.y1, in[i]->ty);
		}
		for (const auto& g : groups) {
			const Acc& a = g.second;
			if (a.n < r.min || (r.max != 0 && a.n > r.max)) {
				continue;
			}
			Poi p;
			p.kind   = r.kind;
			p.tx     = int(a.sx / a.n);
			p.ty     = int(a.sy / a.n);
			p.radius = r.radius + std::max(a.x1 - a.x0, a.y1 - a.y0) / 2;
			p.name   = r.name;
			p.count  = a.n;
			out.push_back(p);
		}
	}
	for (const Apart_rule& r : apart_rules) {
		std::vector<Poi> kept;
		for (const Poi& p : out) {
			bool close_by = false;
			for (const Poi& q : out) {
				close_by = close_by || (p.kind == r.kind && q.kind == r.other && cheb(p.tx, p.ty, q.tx, q.ty) <= r.dist);
			}
			if (!close_by) {
				kept.push_back(p);
			}
		}
		out = std::move(kept);
	}
	apply_poi_edits(out, name_rules);
	std::sort(out.begin(), out.end(), kind_less);
	return out;
}

void apply_poi_edits(std::vector<Poi>& pois, const std::vector<Poi_edit>& edits) {
	std::vector<bool> drop(pois.size(), false);
	for (const Poi_edit& e : edits) {
		if (e.hide) {
			for (size_t i = 0; i < pois.size(); i++) {
				drop[i] = drop[i] || cheb(e.x, e.y, pois[i].tx, pois[i].ty) <= e.radius;
			}
			continue;
		}
		int best      = -1;
		int best_dist = INT_MAX;
		for (size_t i = 0; i < pois.size(); i++) {
			const int d = cheb(e.x, e.y, pois[i].tx, pois[i].ty);
			if (d <= e.radius && d < best_dist && (!e.only_kind || pois[i].kind == e.kind)) {
				best      = int(i);
				best_dist = d;
			}
		}
		if (best >= 0) {
			pois[size_t(best)].name = e.name;
			if (e.has_kind) {
				pois[size_t(best)].kind = e.kind;
			}
		}
	}
	std::vector<Poi> kept;
	for (size_t i = 0; i < pois.size(); i++) {
		if (!drop[i]) {
			kept.push_back(std::move(pois[i]));
		}
	}
	pois = std::move(kept);
}

std::vector<Poi> merge_with_places(std::vector<Poi> found, const World_places& places) {
	std::vector<Poi> out;
	for (Poi& p : found) {
		bool dropped = false;
		for (const Region_row& r : places.regions()) {
			if ((r.kind == p.kind || p.kind == Place_kind::town) && p.tx >= r.x0 - poi_near_region && p.tx <= r.x1 + poi_near_region
				&& p.ty >= r.y0 - poi_near_region && p.ty <= r.y1 + poi_near_region) {
				dropped = true;
				break;
			}
		}
		if (!dropped) {
			out.push_back(std::move(p));
		}
	}
	apply_poi_edits(out, places.poi_edits());
	return out;
}

std::string poi_cache_text(const std::string& stamp, const std::vector<Poi>& pois) {
	std::ostringstream out;
	out << "worldmap_pois 1 " << stamp << ' ' << pois.size() << '\n';
	for (const Poi& p : pois) {
		out << "poi " << poi_kind_word(p.kind) << ' ' << p.tx << ' ' << p.ty << ' ' << p.radius << ' ' << p.count << ' ' << p.name
			<< '\n';
	}
	return out.str();
}

bool poi_cache_read(std::string_view text, const std::string& stamp, std::vector<Poi>& pois) {
	std::istringstream in{std::string(text)};
	std::string        line;
	if (!std::getline(in, line)) {
		return false;
	}
	std::istringstream head(line);
	std::string        word;
	std::string        got_stamp;
	int                version = 0;
	size_t             count   = 0;
	if (!(head >> word >> version >> got_stamp >> count) || word != "worldmap_pois" || version != 1 || got_stamp != stamp) {
		return false;
	}
	std::vector<Poi> read;
	while (std::getline(in, line)) {
		std::istringstream row(line);
		std::string        tag;
		std::string        kind;
		Poi                p;
		if (!(row >> tag >> kind >> p.tx >> p.ty >> p.radius >> p.count) || tag != "poi" || !poi_kind_from_word(kind, p.kind)) {
			return false;
		}
		std::getline(row, p.name);
		p.name = trim(p.name);
		read.push_back(p);
	}
	if (read.size() != count) {
		return false;
	}
	pois = std::move(read);
	return true;
}
