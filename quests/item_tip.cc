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
#include "item_tip.h"

namespace {
	std::string with_number(std::string words, const std::string& value) {
		const auto at = words.find("%1");
		if (at == std::string::npos) {
			return words + " " + value;
		}
		words.replace(at, 2, value);
		return words;
	}
}    // namespace

std::string item_tip_weight_text(int tenths) {
	if (tenths < 0) {
		tenths = 0;
	}
	return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
}

std::vector<std::string> item_tip_lines(const Item_tip_facts& facts, const Item_tip_words& words) {
	std::vector<std::string> out;
	if (facts.name.empty()) {
		return out;
	}
	out.push_back(facts.name);
	if (facts.weight_tenths > 0) {
		out.push_back(with_number(words.weight, item_tip_weight_text(facts.weight_tenths)));
	}
	if (facts.damage > 0) {
		out.push_back(with_number(words.damage, std::to_string(facts.damage)));
	}
	if (facts.armour > 0) {
		out.push_back(with_number(words.armour, std::to_string(facts.armour)));
	}
	if (!facts.lore.empty()) {
		out.push_back(facts.lore);
	}
	return out;
}
