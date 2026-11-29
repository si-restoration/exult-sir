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

#include "Tools_model.h"

#include <cstdlib>
#include <sstream>

namespace {
	bool read_int(const std::string& token, int& out) {
		if (token.empty()) {
			return false;
		}
		char*      end = nullptr;
		const long v   = std::strtol(token.c_str(), &end, 0);
		if (*end != '\0' || v < 0 || v > 0xFFFF) {
			return false;
		}
		out = static_cast<int>(v);
		return true;
	}

	bool read_frame(const std::vector<std::string>& words, size_t at, int& frame) {
		frame = -1;
		if (words.size() <= at || words[at] == "*") {
			return true;
		}
		return read_int(words[at], frame);
	}

	bool known_readout(const std::string& kind) {
		return kind == "position" || kind == "time" || kind == "gold";
	}
}    // namespace

Tools_table parse_tools_table(const std::string& text) {
	Tools_table        table;
	std::istringstream in(text);
	std::string        line;
	while (std::getline(in, line)) {
		const auto hash = line.find('#');
		if (hash != std::string::npos) {
			line.erase(hash);
		}
		std::istringstream       ls(line);
		std::vector<std::string> words;
		std::string              w;
		while (ls >> w) {
			words.push_back(w);
		}
		if (words.empty()) {
			continue;
		}
		Tools_row row;
		if (words[0] == "tool" && words.size() >= 3 && words.size() <= 4) {
			row.id = words[1];
			if (!read_int(words[2], row.shape) || !read_frame(words, 3, row.frame)) {
				continue;
			}
			table.rows.push_back(row);
		} else if (words[0] == "tool-extra" && words.size() >= 2 && words.size() <= 3) {
			row.extra = true;
			if (!read_int(words[1], row.shape) || !read_frame(words, 2, row.frame)) {
				continue;
			}
			row.id = "extra" + words[1];
			table.rows.push_back(row);
		} else if (words[0] == "currency" && words.size() == 2) {
			if (read_int(words[1], row.shape)) {
				table.currency.push_back(row.shape);
			}
		} else if ((words[0] == "game" || words[0] == "party") && words.size() >= 2) {
			auto& list = words[0] == "game" ? table.game_slots : table.party_slots;
			for (size_t i = 1; i < words.size(); ++i) {
				int slot = 0;
				if (read_int(words[i], slot) && slot < 32) {
					list.push_back(slot);
				}
			}
		} else if (words[0] == "party-icon" && words.size() == 2) {
			table.party_icon = words[1];
		} else if (words[0] == "readout" && words.size() == 3 && known_readout(words[2])) {
			// Attaches to the tool of that id, whichever row comes first.
			for (auto& r : table.rows) {
				if (r.id == words[1] && !r.extra) {
					r.readout = words[2];
				}
			}
			// A readout row that precedes its tool is kept for later.
			Tools_row pending;
			pending.id      = words[1];
			pending.readout = words[2];
			pending.shape   = -1;
			table.rows.push_back(pending);
		}
	}
	// Fold pending readout rows into their tools and drop them.
	Tools_table out;
	out.currency    = table.currency;
	out.game_slots  = table.game_slots;
	out.party_slots = table.party_slots;
	out.party_icon  = table.party_icon;
	for (const auto& r : table.rows) {
		if (r.shape >= 0) {
			out.rows.push_back(r);
		}
	}
	for (const auto& r : table.rows) {
		if (r.shape < 0) {
			for (auto& o : out.rows) {
				if (o.id == r.id && !o.extra) {
					o.readout = r.readout;
				}
			}
		}
	}
	return out;
}

Tools_table choose_tools_table(const Tools_table& bundled, const Tools_table& patch) {
	return patch.empty() ? bundled : patch;
}

std::vector<Tools_slot> collect_tools(const std::vector<Tools_carrier>& party, const Tools_table& table) {
	std::vector<Tools_slot> out;
	out.reserve(table.rows.size());
	for (const auto& row : table.rows) {
		Tools_slot slot;
		slot.id      = row.id;
		slot.shape   = row.shape;
		slot.frame   = row.frame < 0 ? 0 : row.frame;
		slot.readout = row.readout;
		for (const auto& who : party) {
			int mine = 0;
			for (const auto& item : who.items) {
				if (item.shape != row.shape || (row.frame >= 0 && item.frame != row.frame)) {
					continue;
				}
				if (!slot.first) {
					slot.first = item.obj;
					slot.frame = item.frame;
				}
				mine += item.count > 0 ? item.count : 1;
			}
			if (mine > 0) {
				slot.count += mine;
				slot.carried = true;
				if (!slot.carrier.empty()) {
					slot.carrier += ", ";
				}
				slot.carrier += who.name;
			}
		}
		out.push_back(std::move(slot));
	}
	return out;
}
