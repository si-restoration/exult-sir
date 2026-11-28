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
#ifndef UI_FRAME_TIMING_H
#define UI_FRAME_TIMING_H
#include <chrono>
#include <string>

/*
 *  Frame counter for UI screens (headless bench only, docs/ui-frame-timing.md).
 *  Inert unless the environment variable EXULT_UI_FRAME_TIMING is set: then
 *  every loop pass that runs while a window, menu or dialogue is open is
 *  recorded, split into UI paint, world paint and show, and printed as
 *  UI-FRAMES / UI-REPAINT / UI-PAINT / UI-WORLD / UI-SHOW / UI-IDLE lines
 *  (same fields as SHOWN-TIMING). With the variable unset every call here is
 *  one test of a constant bool and prints nothing.
 *  EXULT_UI_FRAME_TIMING_RAW=<file> also writes one line per recorded pass.
 */
namespace Ui_frame_timing {
	extern const bool on;    // Set once at start-up from the environment.

	inline bool enabled() {
		return on;
	}
	enum class Part {
		ui,       // Gump_manager::paint, the themed dialogue and modal backdrops.
		paint,    // The whole of Game_window::paint(rect); the world is this minus the UI inside it.
		show      // Game_window::show: composite the layers and present.
	};
	void scope_begin(Part part);
	void scope_end(Part part, float us);

	// Times a Part for the pass in progress. One test of `on` when unset.
	class Scope {
		const Part                            part;
		const bool                            active;
		std::chrono::steady_clock::time_point start;

	public:
		explicit Scope(Part p) : part(p), active(on) {
			if (active) {
				scope_begin(part);
				start = std::chrono::steady_clock::now();
			}
		}

		~Scope() {
			if (active) {
				scope_end(part, std::chrono::duration<float, std::micro>(std::chrono::steady_clock::now() - start).count());
			}
		}

		Scope(const Scope&)            = delete;
		Scope& operator=(const Scope&) = delete;
	};

	// A themed window rebuilt its layer (Mui_window::paint did work).
	void note_ui_rebuild();
	// One pass of a loop that can show UI: the main loop, the modal gump loop, the dialogue wait loop.
	void frame_begin();
	// ui_open: a window, menu or dialogue is open in this pass. shown: the pass presented a frame.
	void frame_end(bool ui_open, bool shown);
	// Selftest commands (ui-label, ui-phase, ui-end). Returns true when `cmd` is one of them.
	bool run_command(const std::string& cmd, const std::string& rest);
	// ui-hold N: true while the command must run again next pass. Counts passes of the script driver, so it works unset too.
	bool hold(const std::string& rest);
	// Print whatever is still recorded (end of the main loop).
	void report_all();
}    // namespace Ui_frame_timing
#endif
