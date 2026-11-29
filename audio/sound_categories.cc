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
#include "sound_categories.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace {
	constexpr int num_categories = static_cast<int>(Sfx_category::Count_);
	constexpr int max_percent    = 100;    // No boost above 100 (provisional answer 2).
	// Names, in Sfx_category order. Change here to rename a category.
	constexpr const char* names[num_categories] = {"combat", "interface", "ambience", "world", "magic"};
	// Default category of each event. Order of Sfx_event. Engine and Deflect are refined by site below.
	constexpr Sfx_category event_table[static_cast<int>(Sfx_event::Count_)] = {
			Sfx_category::World,        // Any
			Sfx_category::World,        // Usecode
			Sfx_category::World,        // Usecode_item
			Sfx_category::World,        // Script
			Sfx_category::Ambience,     // Egg
			Sfx_category::World,        // Shape_sfx
			Sfx_category::Combat,       // Swing
			Sfx_category::Combat,       // Hit
			Sfx_category::Combat,       // Hit_layer
			Sfx_category::Combat,       // Deflect
			Sfx_category::Interface,    // Gump_open
			Sfx_category::Interface,    // Gump_close
			Sfx_category::Interface,    // Page_turn
			Sfx_category::Ambience,     // Engine with no site (ambient engine sounds, weather)
			Sfx_category::World,        // Usecode_call
			Sfx_category::World,        // Usecode_click
			Sfx_category::Ambience,     // Item_say (barks and meows are ambient)
	};
	// Default category of an Engine sound by site. Order of Sfx_site.
	constexpr Sfx_category site_table[static_cast<int>(Sfx_site::Count_)] = {
			Sfx_category::Interface,    // Gump_button
			Sfx_category::Interface,    // Pickup_refused
			Sfx_category::Interface,    // Drop_refused
			Sfx_category::Interface,    // Drop_gump
			Sfx_category::Interface,    // Drop_map
			Sfx_category::Interface,    // Ready_drop
			Sfx_category::World,        // Schedule
			Sfx_category::World,        // Guard_hammer
			Sfx_category::Combat,       // Deflect_actor
			Sfx_category::Combat,       // Deflect_object
	};
	std::array<int, num_categories> percents = [] {
		std::array<int, num_categories> a{};
		a.fill(max_percent);
		return a;
	}();

	bool valid(Sfx_category c) {
		const int i = static_cast<int>(c);
		return i >= 0 && i < num_categories;
	}
}    // namespace

Sfx_category default_category_of(const Sfx_ctx& ctx) {
	const int e = static_cast<int>(ctx.event);
	if (e < 0 || e >= static_cast<int>(Sfx_event::Count_)) {
		return Sfx_category::World;
	}
	if (ctx.event == Sfx_event::Engine && ctx.site >= 0 && ctx.site < static_cast<int>(Sfx_site::Count_)) {
		return site_table[ctx.site];
	}
	return event_table[e];
}

Sfx_category category_of(const Sfx_ctx& ctx) {
	if (ctx.category >= 0 && ctx.category < num_categories) {
		return static_cast<Sfx_category>(ctx.category);
	}
	return default_category_of(ctx);
}

int category_percent(Sfx_category cat) {
	return valid(cat) ? percents[static_cast<int>(cat)] : max_percent;
}

void set_category_percent(Sfx_category cat, int percent) {
	if (valid(cat)) {
		percents[static_cast<int>(cat)] = std::clamp(percent, 0, max_percent);
	}
}

void reset_category_percents() {
	percents.fill(max_percent);
}

const char* category_name(Sfx_category cat) {
	return valid(cat) ? names[static_cast<int>(cat)] : "none";
}

int category_from_name(const char* name) {
	for (int i = 0; name && i < num_categories; i++) {
		if (std::strcmp(name, names[i]) == 0) {
			return i;
		}
	}
	return -1;
}
