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
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
*/
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "Valuables_purse.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>

#ifndef VALUABLES_PURSE_TEST
#	include "Inv_categories.h"
#	include "actors.h"
#	include "contain.h"
#	include "exult_constants.h"
#	include "files/U7file.h"
#	include "files/databuf.h"
#	include "files/utils.h"
#	include "game.h"
#	include "gamewin.h"
#	include "objiter.h"
#	include "objs.h"
#	include "party.h"

#	include <optional>
#endif

namespace {
	std::string trim(const std::string& s) {
		const auto b = s.find_first_not_of(" \t\r\n");
		if (b == std::string::npos) {
			return std::string();
		}
		return s.substr(b, s.find_last_not_of(" \t\r\n") - b + 1);
	}

	std::string lower_trim(const std::string& s) {
		std::string out = trim(s);
		std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
			return char(std::tolower(c));
		});
		return out;
	}

	bool parse_int(const std::string& text, int& out) {
		if (text.empty()) {
			return false;
		}
		char*      end = nullptr;
		const long v   = std::strtol(text.c_str(), &end, 0);
		if (*end != '\0' || v < 0 || v > 0xFFFF) {
			return false;
		}
		out = int(v);
		return true;
	}
}    // namespace

bool Valuables_purse::Config::is_purse(int shape, int frame) const {
	return std::any_of(purses.begin(), purses.end(), [&](const Rule& r) {
		return r.shape == shape && (r.frame == -1 || r.frame == (frame & 31));
	});
}

bool Valuables_purse::Config::accepts(const std::string& tab_key) const {
	return std::find(accept.begin(), accept.end(), tab_key) != accept.end();
}

Valuables_purse::Config Valuables_purse::parse(const std::string& text) {
	Config             cfg;
	bool               accept_seen = false;
	std::istringstream in(text);
	std::string        line;
	std::string        section;
	while (std::getline(in, line)) {
		line = trim(line);
		if (line.empty() || line[0] == '#') {
			continue;
		}
		if (line.compare(0, 12, "%%endsection") == 0) {
			section.clear();
			continue;
		}
		if (line.compare(0, 9, "%%section") == 0) {
			section = trim(line.substr(9));
			if (section == "accept") {
				accept_seen = true;
			}
			continue;
		}
		if (line[0] != ':') {
			continue;
		}
		// A trailing comment on the row.
		if (const auto hash = line.find('#'); hash != std::string::npos) {
			line.erase(hash);
		}
		if (section == "purse") {
			std::istringstream row(line.substr(1));
			std::string        f_shape;
			std::string        f_frame;
			std::getline(row, f_shape, '/');
			std::getline(row, f_frame, '/');
			f_frame   = trim(f_frame);
			int shape = 0;
			int frame = -1;
			if (!parse_int(trim(f_shape), shape) || (!f_frame.empty() && f_frame != "*" && !parse_int(f_frame, frame))) {
				continue;
			}
			cfg.purses.push_back({shape, frame});
		} else if (section == "accept") {
			const std::string key = lower_trim(line.substr(1));
			if (!key.empty()) {
				cfg.accept.push_back(key);
			}
		}
	}
	if (!accept_seen || cfg.accept.empty()) {
		cfg.accept = {"valuables"};
	}
	return cfg;
}

bool Valuables_purse::should_store(const Candidate& c) {
	return c.enabled && !c.is_actor && !c.is_container && !c.is_purse && c.member_ok && c.accepted && c.has_purse;
}

#ifndef VALUABLES_PURSE_TEST

namespace {
#	define PATCH_VALUABLES_PURSE "<PATCH>/valuables_purse.txt"

	struct State {
		bool                       loaded = false;
		std::string                key;    // Game and mod the file was read for.
		Valuables_purse::Config    cfg;
		std::optional<std::string> patch_override;
		bool                       has_override = false;
	};

	State& state() {
		static State st;
		return st;
	}

	std::string game_key() {
		return Game::get_gametitle() + '|' + Game::get_modtitle();
	}

	void ensure_loaded() {
		State& st = state();
		if (st.loaded && st.key == game_key()) {
			return;
		}
		st.cfg    = Valuables_purse::Config();
		st.key    = game_key();
		st.loaded = true;
		std::string patch_file;
		if (st.has_override) {
			patch_file = st.patch_override.value_or(std::string());
		} else if (is_system_path_defined("<PATCH>") && U7exists(PATCH_VALUABLES_PURSE)) {
			patch_file = PATCH_VALUABLES_PURSE;
		}
		if (patch_file.empty()) {
			return;
		}
		IFileDataSource in(patch_file.c_str(), true);
		if (in.good()) {
			std::string text;
			in.read(text, in.getAvail());
			st.cfg = Valuables_purse::parse(text);
		}
	}

	bool member_ok(const Actor* member) {
		return member && member->is_in_party();    // Includes the Avatar.
	}

	// Would the tab of this shape be accepted?
	bool accepted(int shape, int frame) {
		return state().cfg.accepts(Inv_categories::key(Inv_categories::categorise(shape, frame)));
	}
}    // namespace

bool Valuables_purse::enabled() {
	ensure_loaded();
	return state().cfg.enabled();
}

void Valuables_purse::set_patch_override(const char* path) {
	State& st         = state();
	st.has_override   = path != nullptr;
	st.patch_override = path ? std::optional<std::string>(path) : std::nullopt;
	st.loaded         = false;
}

bool Valuables_purse::is_purse(const Game_object* obj) {
	return obj && !obj->as_actor() && enabled() && state().cfg.is_purse(obj->get_shapenum(), obj->get_framenum());
}

Container_game_object* Valuables_purse::find_purse(Actor* member) {
	if (!enabled()) {
		return nullptr;
	}
	Game_window*        gwin = Game_window::get_instance();
	std::vector<Actor*> order;
	order.push_back(gwin->get_main_actor());
	for (int i = 0; i < gwin->get_party_man()->get_count(); i++) {
		order.push_back(gwin->get_party_man()->get_actor(i));
	}
	if (member && std::find(order.begin(), order.end(), member) == order.end()) {
		return nullptr;
	}
	for (Actor* who : order) {
		if (!who) {
			continue;
		}
		for (const Rule& r : state().cfg.purses) {
			Game_object* found = who->find_item(r.shape, c_any_qual, r.frame < 0 ? c_any_framenum : r.frame);
			if (found && found->as_container() && !found->as_actor()) {
				return found->as_container();
			}
		}
	}
	return nullptr;
}

bool Valuables_purse::store(Actor* member, Game_object* obj, bool combine) {
	if (!obj || !enabled()) {
		return false;
	}
	Candidate c;
	c.enabled                    = true;
	c.is_actor                   = obj->as_actor() != nullptr;
	c.is_container               = obj->as_container() != nullptr;
	c.is_purse                   = state().cfg.is_purse(obj->get_shapenum(), obj->get_framenum());
	c.member_ok                  = member_ok(member);
	c.accepted                   = !c.is_actor && !c.is_container && accepted(obj->get_shapenum(), obj->get_framenum());
	Container_game_object* purse = nullptr;
	if (c.member_ok && c.accepted && !c.is_purse) {
		purse       = find_purse(member);
		c.has_purse = purse != nullptr;
	}
	return should_store(c) && purse->add(obj, true, combine);
}

int Valuables_purse::add_quantity(Actor* member, int delta, int shapenum, int qual, int framenum, bool dontcreate, bool temporary) {
	if (delta <= 0 || !enabled() || !member_ok(member)) {
		return delta;
	}
	const int frame = framenum == c_any_framenum ? 0 : framenum;
	if (state().cfg.is_purse(shapenum, frame) || !accepted(shapenum, frame)) {
		return delta;
	}
	Container_game_object* purse = find_purse(member);
	return purse ? purse->add_quantity(delta, shapenum, qual, framenum, dontcreate, temporary) : delta;
}

int Valuables_purse::total_in(Container_game_object* purse) {
	int total = 0;
	if (!purse) {
		return 0;
	}
	Object_iterator next(purse->get_objects());
	Game_object*    obj;
	while ((obj = next.get_next()) != nullptr) {
		total += std::max(1, obj->get_quantity());
	}
	return total;
}

#endif    // VALUABLES_PURSE_TEST
