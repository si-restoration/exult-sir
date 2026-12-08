/*
 *  npcextra.cc - Extra NPC records for saves made before a mod added NPCs.
 *
 *  Copyright (C) 2025  The Exult Team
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
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "npcextra.h"

#include "databuf.h"
#include "fnames.h"
#include "npcextra_core.h"
#include "shapeid.h"
#include "shapeinf.h"
#include "utils.h"

#include <iostream>

#ifdef HAVE_ZIP_SUPPORT
#	include "files/zip/unzip.h"
#endif

using std::cerr;
using std::cout;
using std::endl;

#ifdef HAVE_ZIP_SUPPORT
// Reads one file out of a savegame-style zip.  False if it is not there.
static bool Read_zip_member(const char* zipname, const char* member, std::vector<uint8_t>& out) {
	IFileDataSource ds(zipname);
	if (!ds.good()) {
		return false;
	}
	const unzFile uz = unzOpen(&ds);
	if (!uz) {
		return false;
	}
	bool ok = false;
	if (unzLocateFile(uz, member, 2) == UNZ_OK) {
		unz_file_info info;
		if (unzGetCurrentFileInfo(uz, &info, nullptr, 0, nullptr, 0, nullptr, 0) == UNZ_OK && unzOpenCurrentFile(uz) == UNZ_OK) {
			out.resize(info.uncompressed_size);
			ok = unzReadCurrentFile(uz, out.data(), out.size()) == static_cast<int>(out.size());
			unzCloseCurrentFile(uz);
		}
	}
	unzClose(uz);
	return ok;
}
#endif

bool Npc_extra_load(int save_total, Npc_extra_data& extra) {
#ifdef HAVE_ZIP_SUPPORT
	if (save_total <= 0 || !is_system_path_defined("<PATCH>") || !U7exists(PATCH_INITGAME)) {
		return false;
	}
	Npc_extra_data found;
	if (!Read_zip_member(PATCH_INITGAME, "npc.dat", found.npc)) {
		return false;
	}
	Npc_extra_core::Counts counts;
	if (!Npc_extra_core::read_counts(found.npc.data(), found.npc.size(), counts)
		|| Npc_extra_core::missing_count(save_total, counts.total()) == 0) {
		return false;
	}
	// Eggs and virtue stones keep other data where containers keep their type.
	const Npc_extra_core::No_items_fn no_items = [](unsigned shape) {
		const auto cls = ShapeID::get_info(static_cast<int>(shape)).get_shape_class();
		return cls == Shape_info::hatchable || cls == Shape_info::virtue_stone;
	};
	found.pos = Npc_extra_core::record_pos(found.npc.data(), found.npc.size(), save_total, no_items);
	if (found.pos == Npc_extra_core::npos) {
		cerr << "Extra NPCs: cannot find NPC " << save_total << " in " << PATCH_INITGAME << ". Not adding any." << endl;
		return false;
	}
	found.first = save_total;
	found.total = counts.total();
	if (!Read_zip_member(PATCH_INITGAME, "schedule.dat", found.schedule)) {
		found.schedule.clear();    // They get no schedules, as if the mod gave none.
	}
	cout << "Extra NPCs: adding NPCs " << found.first << " to " << found.total - 1 << " from " << PATCH_INITGAME << endl;
	extra = std::move(found);
	return true;
#else
	(void)save_total;
	(void)extra;
	return false;
#endif
}
