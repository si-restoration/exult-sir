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

#include "Quick_slots.h"

#include <istream>
#include <ostream>
#include <sstream>

namespace {
	constexpr int file_version = 1;
}

void Quick_slots::assign(int npc, int slot, const Quick_ref& ref) {
	if (slot < 0 || slot >= quick_slot_count || npc < 0) {
		return;
	}
	auto& row = slots[npc];
	row.resize(quick_slot_count);
	row[slot] = ref;
}

void Quick_slots::clear(int npc, int slot) {
	assign(npc, slot, Quick_ref());
}

Quick_ref Quick_slots::get(int npc, int slot) const {
	const auto it = slots.find(npc);
	if (slot < 0 || slot >= quick_slot_count || it == slots.end() || static_cast<int>(it->second.size()) <= slot) {
		return Quick_ref();
	}
	return it->second[slot];
}

bool Quick_slots::any_assigned() const {
	for (const auto& [npc, row] : slots) {
		for (const auto& ref : row) {
			if (ref.kind != Quick_ref::empty) {
				return true;
			}
		}
	}
	return false;
}

Slot_view Quick_slots::view_slot(int npc, int slot, Quick_world& world) const {
	Slot_view v;
	v.ref = get(npc, slot);
	if (v.ref.kind == Quick_ref::item) {
		v.count  = world.count_items(npc, v.ref.shape, v.ref.frame);
		v.usable = v.count > 0;
		if (!v.usable) {
			v.reason = "none left";
		}
	} else if (v.ref.kind == Quick_ref::spell) {
		if (!world.has_spellbook(npc)) {
			v.reason = "no spellbook";
		} else {
			v.count  = world.spell_casts(npc, v.ref.spell_id);
			v.usable = true;
		}
	}
	return v;
}

std::vector<Slot_view> Quick_slots::view(int npc, Quick_world& world) const {
	std::vector<Slot_view> out;
	out.reserve(quick_slot_count);
	for (int i = 0; i < quick_slot_count; ++i) {
		out.push_back(view_slot(npc, i, world));
	}
	return out;
}

bool Quick_slots::use(int npc, int slot, Quick_world& world) const {
	const Slot_view v = view_slot(npc, slot, world);
	if (v.ref.kind == Quick_ref::empty || !v.usable) {
		return false;
	}
	if (v.ref.kind == Quick_ref::item) {
		return world.use_item(npc, v.ref.shape, v.ref.frame);
	}
	return world.cast_spell(npc, v.ref.spell_id);
}

// Lines: "version 1", then "slot <npc> <index> item <shape> <frame>" or "slot <npc> <index> spell <number>".
void Quick_slots::write(std::ostream& out) const {
	out << "version " << file_version << '\n';
	for (const auto& [npc, row] : slots) {
		for (int i = 0; i < static_cast<int>(row.size()); ++i) {
			const Quick_ref& r = row[i];
			if (r.kind == Quick_ref::item) {
				out << "slot " << npc << ' ' << i << " item " << r.shape << ' ' << r.frame << '\n';
			} else if (r.kind == Quick_ref::spell) {
				out << "slot " << npc << ' ' << i << " spell " << r.spell_id << '\n';
			}
		}
	}
}

void Quick_slots::read(std::istream& in) {
	slots.clear();
	std::string line;
	if (!std::getline(in, line)) {
		return;
	}
	std::istringstream first(line);
	std::string        word;
	int                version = 0;
	if (!(first >> word >> version) || word != "version" || version != file_version) {
		return;    // Unknown or newer version, or garbage: no slots.
	}
	while (std::getline(in, line)) {
		std::istringstream ls(line);
		std::string        tag;
		std::string        kind;
		int                npc  = 0;
		int                slot = 0;
		if (!(ls >> tag >> npc >> slot >> kind) || tag != "slot" || slot < 0 || slot >= quick_slot_count || npc < 0) {
			continue;
		}
		Quick_ref ref;
		if (kind == "item") {
			ref.kind = Quick_ref::item;
			if (!(ls >> ref.shape >> ref.frame) || ref.shape < 0) {
				continue;
			}
		} else if (kind == "spell") {
			ref.kind = Quick_ref::spell;
			if (!(ls >> ref.spell_id) || ref.spell_id < 0) {
				continue;
			}
		} else {
			continue;
		}
		assign(npc, slot, ref);
	}
}
