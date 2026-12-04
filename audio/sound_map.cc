/*
 *  Copyright (C) 2026  The Exult Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 */

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "sound_map.h"

#include "sound_categories.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <vector>

namespace {
	enum Class_kind {
		Weapon_class,
		Armour_class,
		Surface_class
	};

	struct Rule {
		Sfx_event            event      = Sfx_event::Any;
		int                  sfx        = -1;
		int                  shape      = -1;
		int                  frame      = -1;
		int                  fn         = -1;
		int                  weapon     = -1;
		int                  ammo       = -1;
		int                  target     = -1;
		int                  armour     = -1;
		int                  gump_kind  = -1;
		int                  gump_shape = -1;
		int                  tx         = -1;
		int                  ty         = -1;
		int                  dir        = 0;
		int                  site       = -1;
		const std::set<int>* wclass     = nullptr;
		const std::set<int>* aclass     = nullptr;
		const std::set<int>* surface    = nullptr;
		int                  out        = -1;
		std::vector<int>     outs;              // more than one target: one is picked at random each time
		int                  gap_ms    = 0;     // gap=<seconds>: at most one play per gap
		mutable long         last_ms   = -1;    // when this rule last played (-1 = never)
		mutable int          last_pick = -1;    // index in outs of the last pick
		bool                 silent    = false;
		int                  volume    = 100;
		int                  category  = -1;    // category= override, -1 = from the table
		int                  line      = 0;
		int                  score     = 0;
	};

	struct State {
		std::vector<Rule>                    rules;
		std::map<std::string, std::set<int>> classes[3];
		std::string                          name;
		bool                                 loaded  = false;
		bool                                 enabled = true;
	};

	State state;
	long  test_clock = -1;

	long now_ms() {
		if (test_clock >= 0) {
			return test_clock;
		}
		using namespace std::chrono;
		return static_cast<long>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count() & 0x7fffffff);
	}

	const char* const event_names[] = {"any",       "usecode", "usecode_item", "script",        "egg",       "shape_sfx",
									   "swing",     "hit",     "hit_layer",    "deflect",       "gump_open", "gump_close",
									   "page_turn", "engine",  "usecode_call", "usecode_click", "item_say"};
	const char* const site_names[]  = {"gump_button", "pickup_refused", "drop_refused", "drop_gump",     "drop_map",
									   "ready_drop",  "schedule",       "guard_hammer", "deflect_actor", "deflect_object"};
	const char* const gump_names[]  = {"container", "paperdoll", "stats",  "combat_stats", "spellbook", "spellscroll",
									   "jawbone",   "book",      "scroll", "sign",         "notebook"};

	bool parse_int(const std::string& s, int& out) {
		if (s.empty()) {
			return false;
		}
		char*      end = nullptr;
		const long v   = std::strtol(s.c_str(), &end, 0);
		if (*end != '\0' || v < 0 || v > 1000000) {
			return false;
		}
		out = static_cast<int>(v);
		return true;
	}

	std::vector<std::string> tokens(const std::string& line) {
		std::vector<std::string> out;
		std::istringstream       in(line);
		std::string              t;
		while (in >> t) {
			out.push_back(t);
		}
		return out;
	}

	// Remove a comment: '#' at the start of the line or after whitespace.
	std::string strip_comment(const std::string& line) {
		for (size_t i = 0; i < line.size(); i++) {
			if (line[i] == '#' && (i == 0 || line[i - 1] == ' ' || line[i - 1] == '\t')) {
				return line.substr(0, i);
			}
		}
		return line;
	}

	void warn(const std::string& source, int line, const std::string& why) {
		std::cerr << "SOUNDMAP: " << source << ":" << line << ": " << why << std::endl;
	}

	int score_rule(const Rule& r) {
		int s = 0;
		if (r.tx >= 0 && r.ty >= 0) {
			s += 1 << 9;
		}
		if (r.fn >= 0) {
			s += 1 << 8;
		}
		if (r.ammo >= 0) {
			s += 1 << 7;
		}
		if (r.weapon >= 0 || r.gump_kind >= 0 || r.gump_shape >= 0 || r.site >= 0) {
			s += 1 << 6;
		}
		if (r.shape >= 0) {
			s += 1 << 5;
		}
		if (r.frame >= 0) {
			s += 1 << 4;
		}
		if (r.target >= 0 || r.armour >= 0 || r.dir != 0) {
			s += 1 << 3;
		}
		if (r.wclass || r.aclass || r.surface) {
			s += 1 << 2;
		}
		if (r.sfx >= 0) {
			s += 1 << 1;
		}
		if (r.event != Sfx_event::Any) {
			s += 1;
		}
		return s;
	}

	bool matches(const Rule& r, const Sfx_ctx& c) {
		if (r.event != Sfx_event::Any && r.event != c.event) {
			return false;
		}
#define NEED(field)                           \
	if (r.field >= 0 && r.field != c.field) { \
		return false;                         \
	}
		NEED(sfx)
		NEED(shape)
		NEED(frame)
		NEED(fn)
		NEED(weapon)
		NEED(ammo)
		NEED(target)
		NEED(armour)
		NEED(gump_kind)
		NEED(gump_shape)
		NEED(tx)
		NEED(ty)
		NEED(site)
#undef NEED
		if (r.dir != 0 && r.dir != c.dir) {
			return false;
		}
		if (r.wclass && (c.weapon < 0 || !r.wclass->count(c.weapon))) {
			return false;
		}
		if (r.aclass && (c.armour < 0 || !r.aclass->count(c.armour))) {
			return false;
		}
		if (r.surface && (c.target < 0 || !r.surface->count(c.target))) {
			return false;
		}
		return true;
	}

	const Rule* best(const Sfx_ctx& c) {
		const Rule* found = nullptr;
		for (const Rule& r : state.rules) {
			if (!matches(r, c)) {
				continue;
			}
			// '>=' so that a tie goes to the later rule.
			if (!found || r.score >= found->score) {
				found = &r;
			}
		}
		return found;
	}

	bool parse_event(const std::string& v, Sfx_event& e) {
		for (int i = 0; i < static_cast<int>(Sfx_event::Count_); i++) {
			if (v == event_names[i]) {
				e = static_cast<Sfx_event>(i);
				return true;
			}
		}
		return false;
	}

	// Parse one rule statement. Returns an error text, empty on success.
	std::string parse_rule(const std::vector<std::string>& tok, Rule& r, const Sound_map::Target_check& check) {
		size_t i     = 1;
		bool   event = false;
		bool   arrow = false;
		for (; i < tok.size(); i++) {
			if (tok[i] == "->") {
				arrow = true;
				i++;
				break;
			}
			const size_t eq = tok[i].find('=');
			if (eq == std::string::npos) {
				return "expected key=value, got '" + tok[i] + "'";
			}
			const std::string k = tok[i].substr(0, eq);
			const std::string v = tok[i].substr(eq + 1);
			int               n = 0;
			if (k == "event") {
				if (!parse_event(v, r.event)) {
					return "unknown event '" + v + "'";
				}
				event = true;
			} else if (k == "wclass" || k == "surface" || (k == "armour" && !parse_int(v, n))) {
				const Class_kind kind = k == "wclass" ? Weapon_class : (k == "surface" ? Surface_class : Armour_class);
				const auto       it   = state.classes[kind].find(v);
				if (it == state.classes[kind].end()) {
					return "unknown class '" + v + "' for " + k;
				}
				(kind == Weapon_class ? r.wclass : (kind == Surface_class ? r.surface : r.aclass)) = &it->second;
			} else if (k == "gump") {
				bool found = false;
				for (int g = 0; g < static_cast<int>(Sfx_gump::Count_); g++) {
					if (v == gump_names[g]) {
						r.gump_kind = g;
						found       = true;
					}
				}
				if (!found) {
					if (!parse_int(v, r.gump_shape)) {
						return "unknown gump '" + v + "'";
					}
				}
			} else if (k == "site") {
				bool found = false;
				for (int g = 0; g < static_cast<int>(Sfx_site::Count_); g++) {
					if (v == site_names[g]) {
						r.site = g;
						found  = true;
					}
				}
				if (!found) {
					return "unknown site '" + v + "'";
				}
			} else if (k == "dir") {
				if (v == "next") {
					r.dir = 1;
				} else if (v == "prev") {
					r.dir = -1;
				} else {
					return "dir must be next or prev";
				}
			} else {
				int* field = nullptr;
				if (k == "sfx") {
					field = &r.sfx;
				} else if (k == "shape") {
					field = &r.shape;
				} else if (k == "frame") {
					field = &r.frame;
				} else if (k == "fn") {
					field = &r.fn;
				} else if (k == "weapon") {
					field = &r.weapon;
				} else if (k == "ammo") {
					field = &r.ammo;
				} else if (k == "target") {
					field = &r.target;
				} else if (k == "armour") {
					field = &r.armour;
				} else if (k == "tx") {
					field = &r.tx;
				} else if (k == "ty") {
					field = &r.ty;
				} else {
					return "unknown key '" + k + "'";
				}
				if (!parse_int(v, *field)) {
					return "bad number '" + v + "' for " + k;
				}
			}
		}
		if (!event) {
			return "rule has no event=";
		}
		if (!arrow || i >= tok.size()) {
			return "missing '-> target'";
		}
		if ((r.tx >= 0) != (r.ty >= 0)) {
			return "tx and ty must be given together";
		}
		if (tok[i] == "none") {
			r.silent = true;
		} else {
			// One number, or several separated by commas (no spaces): one is picked at random.
			size_t pos = 0;
			while (true) {
				const size_t      comma = tok[i].find(',', pos);
				const std::string part  = tok[i].substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
				int               num   = -1;
				if (!parse_int(part, num)) {
					return "bad target '" + part + "'";
				}
				if (check && !check(num)) {
					return "target " + part + " has no sound file and is not in the stock pack";
				}
				r.outs.push_back(num);
				if (comma == std::string::npos) {
					break;
				}
				pos = comma + 1;
			}
			r.out = r.outs[0];
			if (r.outs.size() == 1) {
				r.outs.clear();
			}
		}
		if (r.event == Sfx_event::Usecode_call && r.fn < 0) {
			return "event=usecode_call needs fn=<function number>";
		}
		if (r.event == Sfx_event::Usecode_click && r.fn < 0) {
			return "event=usecode_click needs fn=<function number>";
		}
		for (i++; i < tok.size(); i++) {
			if (tok[i].compare(0, 9, "category=") == 0) {
				r.category = category_from_name(tok[i].c_str() + 9);
				if (r.category < 0) {
					return "unknown category '" + tok[i].substr(9) + "'";
				}
			} else if (tok[i].compare(0, 4, "gap=") == 0) {
				int secs = 0;
				if (!parse_int(tok[i].substr(4), secs) || secs < 1 || secs > 3600) {
					return "bad option '" + tok[i] + "' (gap=1..3600 seconds)";
				}
				r.gap_ms = secs * 1000;
			} else if (
					tok[i].compare(0, 7, "volume=") != 0 || !parse_int(tok[i].substr(7), r.volume) || r.volume < 1
					|| r.volume > 400) {
				return "bad option '" + tok[i] + "' (volume=1..400, gap=<seconds> or category=<name>)";
			}
		}
		return "";
	}
}    // namespace

void Sound_map::clear() {
	const bool ena = state.enabled;
	state          = State();
	state.enabled  = ena;
	call_rules     = false;
	click_rules    = false;
	say_rules      = false;
}

int Sound_map::load_text(
		const std::string& text, const std::string& game_name, const Target_check& check, const std::string& source) {
	clear();
	state.loaded = true;
	std::istringstream in(text);
	std::string        raw;
	std::string        name;
	int                lineno     = 0;
	bool               wrong_game = false;
	std::vector<Rule>  rules;
	while (std::getline(in, raw)) {
		lineno++;
		if (!raw.empty() && raw.back() == '\r') {
			raw.pop_back();
		}
		const std::string              line = strip_comment(raw);
		const std::vector<std::string> tok  = tokens(line);
		if (tok.empty()) {
			continue;
		}
		const std::string& kw = tok[0];
		int                n  = 0;
		if (kw == "version") {
			if (tok.size() != 2 || !parse_int(tok[1], n) || n != 1) {
				warn(source, lineno, "unsupported version");
			}
		} else if (kw == "name") {
			const size_t p = line.find("name");
			name           = line.substr(p + 4);
			const size_t b = name.find_first_not_of(" \t");
			const size_t e = name.find_last_not_of(" \t");
			name           = b == std::string::npos ? "" : name.substr(b, e - b + 1);
		} else if (kw == "game") {
			if (tok.size() != 2 || (tok[1] != "bg" && tok[1] != "si" && tok[1] != "any")) {
				warn(source, lineno, "game must be bg, si or any");
			} else if (tok[1] != "any" && tok[1] != game_name) {
				wrong_game = true;
			}
		} else if (kw == "define") {
			if (tok.size() < 4) {
				warn(source, lineno, "define needs a kind, a name and shapes");
				continue;
			}
			Class_kind kind;
			if (tok[1] == "wclass") {
				kind = Weapon_class;
			} else if (tok[1] == "armour") {
				kind = Armour_class;
			} else if (tok[1] == "surface") {
				kind = Surface_class;
			} else {
				warn(source, lineno, "define kind must be wclass, armour or surface");
				continue;
			}
			std::set<int> shapes;
			bool          ok = true;
			for (size_t i = 3; i < tok.size(); i++) {
				if (!parse_int(tok[i], n)) {
					warn(source, lineno, "bad shape number '" + tok[i] + "'");
					ok = false;
					break;
				}
				shapes.insert(n);
			}
			if (ok) {
				state.classes[kind][tok[2]] = shapes;
			}
		} else if (kw == "rule") {
			Rule        r;
			std::string err = parse_rule(tok, r, check);
			if (!err.empty()) {
				warn(source, lineno, err);
				continue;
			}
			r.line  = lineno;
			r.score = score_rule(r);
			rules.push_back(r);
		} else {
			warn(source, lineno, "unknown statement '" + kw + "'");
		}
	}
	if (wrong_game) {
		const bool ena = state.enabled;
		state          = State();
		state.enabled  = ena;
		call_rules     = false;
		click_rules    = false;
		say_rules      = false;
		return 0;
	}
	state.rules = std::move(rules);
	state.name  = name;
	for (const Rule& r : state.rules) {
		if (r.event == Sfx_event::Usecode_call) {
			call_rules = true;
		}
		if (r.event == Sfx_event::Usecode_click) {
			click_rules = true;
		}
		if (r.event == Sfx_event::Item_say) {
			say_rules = true;
		}
	}
	return static_cast<int>(state.rules.size());
}

Sfx_result Sound_map::resolve(const Sfx_ctx& ctx) {
	Sfx_result res;
	res.sfx      = ctx.sfx;
	res.category = static_cast<int>(category_of(ctx));
	if (!state.enabled || !state.loaded) {
		return res;
	}
	const Rule* r = best(ctx);
	if (!r) {
		return res;
	}
	if (r->gap_ms > 0) {
		// gap=: the rule plays at most once in this time. A blocked call plays nothing at all.
		const long now = now_ms();
		if (r->last_ms >= 0 && now >= r->last_ms && now - r->last_ms < r->gap_ms) {
			res.mapped = true;
			res.line   = r->line;
			res.silent = true;
			return res;
		}
		r->last_ms = now;
	}
	res.mapped         = true;
	res.line           = r->line;
	res.volume_percent = r->volume;
	if (r->category >= 0) {
		res.category = r->category;
	}
	if (r->silent) {
		res.silent = true;
	} else {
		res.sfx = r->out;
		if (r->outs.size() > 1) {
			// Random pick, never the same one twice in a row.
			const int n    = static_cast<int>(r->outs.size());
			int       pick = std::rand() % n;
			if (pick == r->last_pick) {
				pick = (pick + 1 + std::rand() % (n - 1)) % n;
			}
			r->last_pick = pick;
			res.sfx      = r->outs[pick];
		}
	}
	return res;
}

bool Sound_map::find_layer(const Sfx_ctx& ctx, Sfx_result& out) {
	out = resolve(ctx);
	return out.mapped;
}

void Sound_map::set_test_clock(long ms) {
	test_clock = ms;
}

void Sound_map::set_enabled(bool ena) {
	state.enabled = ena;
}

bool Sound_map::enabled() {
	return state.enabled;
}

bool Sound_map::has_map() {
	return state.loaded && !state.rules.empty();
}

const std::string& Sound_map::mod_name() {
	return state.name;
}

int Sound_map::rule_count() {
	return static_cast<int>(state.rules.size());
}

bool Sound_map::tracing() {
	static const bool on = std::getenv("EXULT_SFX_TRACE") != nullptr;
	return on;
}

bool Sound_map::tracing_categories() {
	static const bool on = [] {
		const char* v = std::getenv("EXULT_SFX_TRACE");
		return v && v[0] == '2';
	}();
	return on;
}

const char* Sound_map::event_name(Sfx_event e) {
	return event_names[static_cast<int>(e)];
}

const char* Sound_map::site_name(Sfx_site s) {
	const int i = static_cast<int>(s);
	return i >= 0 && i < static_cast<int>(Sfx_site::Count_) ? site_names[i] : "none";
}
