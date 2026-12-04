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

#include "Inv_categories.h"

#include "files/U7file.h"    // IWYU pragma: keep
#include "files/databuf.h"
#include "files/utils.h"
#include "fnames.h"
#include "game.h"
#include "ignore_unused_variable_warning.h"
#include "items.h"
#include "objs.h"
#include "ready.h"
#include "shapeid.h"
#include "shapeinf.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>
#include <sstream>
#include <string>

namespace {
	struct Tab_name {
		const char* key;
		const char* english;
		int         msg;    // exultmsg.txt id of the label.
	};

	// In Inv_tab order.
	constexpr std::array<Tab_name, Inv_categories::tab_count> tab_names{
			{
             {"all", "Everything", 0xE40},
             {"weapons", "Weapons", 0xE41},
             {"armour", "Armour", 0xE42},
             {"ammo", "Ammo", 0xE43},
             {"food", "Food", 0xE44},
             {"reagents", "Reagents", 0xE45},
             {"keys", "Keys", 0xE46},
             {"valuables", "Valuables", 0xE47},
             {"tools", "Tools", 0x10C0},
             {"books", "Documents", 0xE48},
             {"quest", "Quest items", 0xE49},
             {"other", "Other", 0xE4A},
			 }
    };

	// frame -1 stands for every frame of the shape.
	using Row_key = std::pair<int, int>;
	using Table   = std::map<Row_key, std::optional<Inv_tab>>;    // empty: row removed (`none`)

	// The subgroups of one file: definitions in file order, and the rows placing items in them.
	struct Sub_def {
		Inv_tab     tab = Inv_tab::other;
		std::string key;
		std::string label;    // Empty: removed (`none`).
	};

	using Sub_rows = std::map<Row_key, std::optional<std::string>>;    // empty: row removed
	// Subgroups by ready spot (`subspots`: spot -> key) and by quality (`subquality`: (shape, quality) -> key).
	using Spot_rows = std::map<int, std::optional<std::string>>;

	struct Sub_data {
		std::vector<Sub_def> defs;
		Sub_rows             rows;
		Sub_rows             quality_rows;
		Spot_rows            spots;

		void clear() {
			defs.clear();
			rows.clear();
			quality_rows.clear();
			spots.clear();
		}
	};

	// The ready spots a `subspots` row may name (shapes/ready.h, Exult's own numbering).
	struct Spot_name {
		const char* name;
		int         spot;
	};

	constexpr std::array<Spot_name, 15> spot_names{
			{{"head", head},
			 {"belt", belt},
			 {"lhand", lhand},
			 {"lfinger", lfinger},
			 {"legs", legs},
			 {"feet", feet},
			 {"rfinger", rfinger},
			 {"torso", torso},
			 {"amulet", amulet},
			 {"back_shield", back_shield},
			 {"earrings", earrings},
			 {"cloak", cloak},
			 {"gloves", gloves},
			 {"lrgloves", lrgloves},
			 {"neck", neck}}
    };

	bool spot_from_name(const std::string& name, int& spot) {
		for (const Spot_name& n : spot_names) {
			if (name == n.name) {
				spot = n.spot;
				return true;
			}
		}
		return false;
	}

	struct State {
		bool                       loaded = false;
		std::string                key;    // Game and mod the tables were read for.
		Table                      shipped;
		Table                      patch;
		Sub_data                   shipped_sub;
		Sub_data                   patch_sub;
		std::optional<std::string> patch_override;
		bool                       has_override = false;
	};

	State& state() {
		static State st;
		return st;
	}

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

	/*
	 *  Reads item_categories.txt text. Same layout as gump_info.txt: `#`
	 *  comments, `%%section NAME` ... `%%endsection`, and in the `items`
	 *  section rows of the form `:shape/frame/category`, where frame is a
	 *  number or `*` for every frame. Later rows replace earlier ones for the
	 *  same shape and frame. Unknown lines are ignored.
	 */
	void parse_table(const std::string& text, Table& table, Sub_data& sub) {
		std::istringstream in(text);
		std::string        line;
		std::string        section;
		while (std::getline(in, line)) {
			line = trim(line);
			if (line.empty() || line[0] == '#') {
				continue;
			}
			if (line.compare(0, 9, "%%section") == 0) {
				section = trim(line.substr(9));
				continue;
			}
			if (line.compare(0, 13, "%%endsection") == 0) {
				section.clear();
				continue;
			}
			if (line[0] != ':'
				|| (section != "items" && section != "subgroups" && section != "subitems" && section != "subspots"
					&& section != "subquality")) {
				continue;
			}
			if (section == "subspots") {
				// :spot/key
				std::istringstream row(line.substr(1));
				std::string        f_spot;
				std::string        f_key;
				std::getline(row, f_spot, '/');
				std::getline(row, f_key, '/');
				if (const auto hash = f_key.find('#'); hash != std::string::npos) {
					f_key.erase(hash);
				}
				f_key    = lower_trim(f_key);
				int spot = 0;
				if (f_key.empty() || !spot_from_name(lower_trim(f_spot), spot)) {
					continue;
				}
				sub.spots[spot] = f_key == "none" ? std::nullopt : std::optional<std::string>(f_key);
				continue;
			}
			if (section == "subgroups") {
				// :tab/key/Label
				std::istringstream def(line.substr(1));
				std::string        f_tab;
				std::string        f_key;
				std::string        f_label;
				std::getline(def, f_tab, '/');
				std::getline(def, f_key, '/');
				std::getline(def, f_label);
				f_tab       = lower_trim(f_tab);
				f_key       = lower_trim(f_key);
				f_label     = trim(f_label);
				Inv_tab tab = Inv_tab::other;
				if (f_key.empty() || f_key == Inv_categories::other_subgroup || !Inv_categories::from_key(f_tab, tab)
					|| tab == Inv_tab::all) {
					continue;
				}
				Sub_def d;
				d.tab   = tab;
				d.key   = f_key;
				d.label = f_label == "none" ? std::string() : f_label;
				sub.defs.push_back(d);
				continue;
			}
			if (section == "subitems" || section == "subquality") {
				// :shape/frame/key, or in subquality :shape/quality/key
				std::istringstream row(line.substr(1));
				std::string        f_shape;
				std::string        f_frame;
				std::string        f_key;
				std::getline(row, f_shape, '/');
				std::getline(row, f_frame, '/');
				std::getline(row, f_key, '/');
				if (const auto hash = f_key.find('#'); hash != std::string::npos) {
					f_key.erase(hash);
				}
				f_key     = lower_trim(f_key);
				int shape = 0;
				int frame = -1;
				f_frame   = trim(f_frame);
				if (f_key.empty() || !parse_int(trim(f_shape), shape) || (f_frame != "*" && !parse_int(f_frame, frame))) {
					continue;
				}
				if (section == "subquality" && frame < 0) {
					continue;    // A quality row needs a number.
				}
				Sub_rows& rows = section == "subquality" ? sub.quality_rows : sub.rows;
				if (f_key == "none") {
					rows[{shape, frame}] = std::nullopt;
				} else {
					rows[{shape, frame}] = f_key;
				}
				continue;
			}
			std::istringstream row(line.substr(1));
			std::string        f_shape;
			std::string        f_frame;
			std::string        f_cat;
			std::getline(row, f_shape, '/');
			std::getline(row, f_frame, '/');
			std::getline(row, f_cat, '/');
			f_cat = trim(f_cat);
			// Allow a trailing comment on the row.
			if (const auto hash = f_cat.find('#'); hash != std::string::npos) {
				f_cat = trim(f_cat.substr(0, hash));
			}
			int shape = 0;
			int frame = -1;
			if (!parse_int(trim(f_shape), shape)) {
				continue;
			}
			f_frame = trim(f_frame);
			if (f_frame != "*" && !parse_int(f_frame, frame)) {
				continue;
			}
			std::transform(f_cat.begin(), f_cat.end(), f_cat.begin(), [](unsigned char c) {
				return char(std::tolower(c));
			});
			Inv_tab tab = Inv_tab::other;
			if (f_cat == "none") {
				table[{shape, frame}] = std::nullopt;
			} else if (Inv_categories::from_key(f_cat, tab) && tab != Inv_tab::all) {
				table[{shape, frame}] = tab;
			}
		}
	}

	std::string game_key() {
		return Game::get_gametitle() + '|' + Game::get_modtitle();
	}

	void load() {
		State& st = state();
		st.shipped.clear();
		st.patch.clear();
		st.shipped_sub.clear();
		st.patch_sub.clear();
		st.key    = game_key();
		st.loaded = true;
		if (game) {
			const str_int_pair& resource = game->get_resource("files/item_categories");
			if (resource.str && *resource.str) {
				IExultDataSource in(resource.str, resource.num);
				if (in.good()) {
					std::string text;
					in.read(text, in.getAvail());
					parse_table(text, st.shipped, st.shipped_sub);
				}
			}
		}
		std::string patch_file;
		if (st.has_override) {
			patch_file = st.patch_override.value_or(std::string());
		} else if (is_system_path_defined("<PATCH>") && U7exists(PATCH_ITEM_CATEGORIES)) {
			patch_file = PATCH_ITEM_CATEGORIES;
		}
		if (!patch_file.empty()) {
			IFileDataSource in(patch_file.c_str(), true);
			if (in.good()) {
				std::string text;
				in.read(text, in.getAvail());
				parse_table(text, st.patch, st.patch_sub);
			}
		}
	}

	void ensure_loaded() {
		State& st = state();
		if (!st.loaded || st.key != game_key()) {
			load();
		}
	}

	// A row of one table: exact frame first, then the whole shape.
	const std::optional<Inv_tab>* find_row(const Table& table, int shape, int frame) {
		auto it = table.find({shape, frame});
		if (it == table.end()) {
			it = table.find({shape, -1});
		}
		return it == table.end() ? nullptr : &it->second;
	}

	// Slots things are worn in, as opposed to carried in the hands.
	bool is_worn_slot(int ready) {
		switch (ready) {
		case head:
		case torso:
		case legs:
		case feet:
		case gloves:
		case lrgloves:
		case cloak:
		case neck:
		case amulet:
		case earrings:
		case lfinger:
		case rfinger:
		case back_shield:
			return true;
		default:
			return false;
		}
	}

	// The subgroup definitions of a tab: shipped, then the patch's (same key replaces in place).
	std::vector<Sub_def> merged_defs(Inv_tab tab) {
		const State&         st = state();
		std::vector<Sub_def> out;
		for (const Sub_data* data : {&st.shipped_sub, &st.patch_sub}) {
			for (const Sub_def& d : data->defs) {
				auto same = std::find_if(out.begin(), out.end(), [&](const Sub_def& o) {
					return o.key == d.key;
				});
				if (same != out.end()) {
					*same = d;
				} else {
					out.push_back(d);
				}
			}
		}
		out.erase(
				std::remove_if(
						out.begin(), out.end(),
						[&](const Sub_def& d) {
							return d.label.empty() || d.tab != tab;
						}),
				out.end());
		return out;
	}

	// The subgroup key a row of either file gives an item (false: none, or the row removes it).
	bool find_sub_row(int shape, int frame, std::string& key) {
		const State& st = state();
		for (const Sub_rows* rows : {&st.patch_sub.rows, &st.shipped_sub.rows}) {
			auto it = rows->find({shape, frame});
			if (it == rows->end()) {
				it = rows->find({shape, -1});
			}
			if (it != rows->end()) {
				key = it->second.value_or(std::string());
				return !key.empty();
			}
		}
		return false;
	}

	// The key a `subquality` row gives this shape and quality; nullptr: no row in either file.
	const std::optional<std::string>* find_quality_row(int shape, int quality) {
		const State& st = state();
		for (const Sub_rows* rows : {&st.patch_sub.quality_rows, &st.shipped_sub.quality_rows}) {
			auto it = rows->find({shape, quality});
			if (it != rows->end()) {
				return &it->second;
			}
		}
		return nullptr;
	}

	// The key a `subspots` row gives the ready spot of a shape; empty: none.
	std::string find_spot_row(int shape) {
		const State& st   = state();
		const int    spot = ShapeID::get_info(shape).get_ready_type();
		for (const Spot_rows* rows : {&st.patch_sub.spots, &st.shipped_sub.spots}) {
			auto it = rows->find(spot);
			if (it != rows->end()) {
				return it->second.value_or(std::string());
			}
		}
		return std::string();
	}
}    // namespace

const char* const Inv_categories::other_subgroup = "other";

std::vector<Inv_subgroup> Inv_categories::subgroups(Inv_tab tab) {
	ensure_loaded();
	std::vector<Inv_subgroup> out;
	for (const Sub_def& d : merged_defs(tab)) {
		out.push_back({d.key, d.label});
	}
	return out;
}

std::string Inv_categories::subgroup_of(int shape, int frame, Inv_tab tab, int quality) {
	ensure_loaded();
	const std::vector<Sub_def> defs = merged_defs(tab);
	if (defs.empty()) {
		return std::string();
	}
	const auto in_tab = [&](const std::string& key) {
		return std::any_of(defs.begin(), defs.end(), [&](const Sub_def& d) {
			return d.key == key;
		});
	};
	// A quality row, then a shape/frame row, then the shape's ready spot.
	if (quality >= 0) {
		if (const auto* row = find_quality_row(shape, quality); row && *row) {
			return in_tab(**row) ? **row : other_subgroup;
		}
	}
	std::string key;
	if (find_sub_row(shape, frame, key)) {
		return in_tab(key) ? key : other_subgroup;
	}
	key = find_spot_row(shape);
	return !key.empty() && in_tab(key) ? key : other_subgroup;
}

const char* Inv_categories::key(Inv_tab tab) {
	const int i = static_cast<int>(tab);
	return i >= 0 && i < tab_count ? tab_names[size_t(i)].key : "other";
}

bool Inv_categories::from_key(const std::string& name, Inv_tab& tab) {
	for (int i = 0; i < tab_count; i++) {
		if (name == tab_names[size_t(i)].key) {
			tab = static_cast<Inv_tab>(i);
			return true;
		}
	}
	return false;
}

const char* Inv_categories::label(Inv_tab tab) {
	const int i = static_cast<int>(tab);
	if (i < 0 || i >= tab_count) {
		return "";
	}
	// Ids past the end of the message file read "Missing String": use the English.
	const char* text = get_text_msg(unsigned(tab_names[size_t(i)].msg - msg_file_start));
	return text && *text && std::strcmp(text, "Missing String") != 0 ? text : tab_names[size_t(i)].english;
}

bool Inv_categories::table_lookup(int shape, int frame, Inv_tab& tab) {
	ensure_loaded();
	const State& st = state();
	// A patch row, even one that says `none`, decides over the shipped table.
	if (const auto* row = find_row(st.patch, shape, frame)) {
		if (*row) {
			tab = **row;
			return true;
		}
		return false;
	}
	if (const auto* row = find_row(st.shipped, shape, frame)) {
		if (*row) {
			tab = **row;
			return true;
		}
	}
	return false;
}

Inv_tab Inv_categories::from_engine_data(int shape, int frame) {
	ignore_unused_variable_warning(frame);
	const Shape_info& inf = ShapeID::get_info(shape);
	if (inf.has_ammo_info()) {
		return Inv_tab::ammo;
	}
	if (inf.has_weapon_info()) {
		return Inv_tab::weapons;
	}
	if (inf.has_armor_info()) {
		return Inv_tab::armour;
	}
	const int ready = inf.get_ready_type();
	if (ready == quiver || ready == triple_bolts) {
		return Inv_tab::ammo;
	}
	if (is_worn_slot(ready)) {
		return Inv_tab::armour;
	}
	// A light source that is not a weapon or worn is a tool (the torch, which
	// can be swung, is listed as a tool by the tables; a fire sword stays a
	// weapon and the Helm of Light armour).
	if (inf.has_light_info()) {
		return Inv_tab::tools;
	}
	if (inf.get_shape_class() == Shape_info::spellbook) {
		return Inv_tab::books;
	}
	return Inv_tab::other;
}

Inv_tab Inv_categories::categorise(int shape, int frame) {
	Inv_tab tab = Inv_tab::other;
	if (table_lookup(shape, frame, tab)) {
		return tab;
	}
	return from_engine_data(shape, frame);
}

Inv_tab Inv_categories::categorise(Game_object* obj) {
	return obj ? categorise(obj->get_shapenum(), obj->get_framenum()) : Inv_tab::other;
}

void Inv_categories::reload() {
	state().loaded = false;
}

int Inv_categories::shipped_rows() {
	ensure_loaded();
	return int(state().shipped.size());
}

int Inv_categories::patch_rows() {
	ensure_loaded();
	return int(state().patch.size());
}

void Inv_categories::set_patch_override(const char* path) {
	State& st         = state();
	st.has_override   = path != nullptr;
	st.patch_override = path ? std::optional<std::string>(path) : std::nullopt;
	st.loaded         = false;
}
