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
#ifndef MUI_SETTINGS_MANIFEST_H
#define MUI_SETTINGS_MANIFEST_H
#include <functional>
#include <string>
#include <vector>

/*
 *  The settings manifest: one table that says where every Options row is
 *  shown, what it costs, and what each performance preset sets it to. The
 *  Options tree (Mui_options_model::tree()) and the presets are both
 *  generated from it, so a new effect adds one row to the table in
 *  Mui_settings_manifest.cc and nothing else. Row refs are "<tab key>/<row id>"
 *  (docs/options_reorg.md). A row with no preset values is never touched by a
 *  preset.
 */
namespace Mui_manifest {
	// What a setting costs when it is on.
	enum class Cost {
		free,     // No measurable cost.
		cpu,      // Per-frame CPU work.
		gpu,      // Scaling or compositing work that may run on the GPU.
		memory    // Extra memory or start-up time.
	};

	// The performance presets, lowest first. custom is not a preset: it is what shows when the switches match none.
	enum Preset {
		preset_low = 0,
		preset_medium,
		preset_high,
		preset_ultra,
		preset_count,
		preset_custom = preset_count
	};

	struct Entry {
		const char*              ref;      // "display/shaded_light".
		const char*              group;    // Id of the tree group that lists it.
		Cost                     cost;
		std::vector<const char*> preset;    // Config value per preset (low..ultra), or empty.
	};

	// A top-level section (parent empty) or a group inside one.
	struct Node {
		const char* id;
		unsigned    label;    // exultmsg id.
		const char* parent;
	};

	const std::vector<Node>&  nodes();      // Sections and groups in display order.
	const std::vector<Entry>& entries();    // Every row, in display order within its group.
	const Entry*              find(const std::string& ref);
	// A row that only exists when a mod or the game ships its data (mod sounds, music states, positional sound).
	bool                      is_optional_row(const std::string& ref);
	const char*               preset_name(int preset);    // "low".."ultra", "custom".
	// The preset whose values every preset row has (value_of gives the row's
	// current config value by ref), or preset_custom.
	int match_preset(const std::function<std::string(const std::string&)>& value_of);

	// What the machine can do, and the preset suggested for it. Pure: the
	// caller measures the machine.
	struct Machine {
		bool accelerated = false;    // The renderer uses the GPU.
		int  cores       = 1;
		int  width       = 0;    // Window size in pixels.
		int  height      = 0;
	};

	int         suggest_preset(const Machine& m);
	std::string signature(const Machine& m);    // Stored in config/video/perf_preset_machine.
	// The machine this run is on.
	Machine this_machine();
}    // namespace Mui_manifest
#endif
