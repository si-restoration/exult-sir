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
#include "ui_frame_timing.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <ratio>
#include <sstream>
#include <string>
#include <vector>

namespace Ui_frame_timing {
	const bool on = std::getenv("EXULT_UI_FRAME_TIMING") != nullptr;

	namespace {
		using Clock = std::chrono::steady_clock;

		// What one pass did.
		struct Pass {
			Clock::time_point begin;
			float             ui_us       = 0;    // All UI paint in the pass.
			float             ui_in_paint = 0;    // The part of it inside Game_window::paint.
			float             paint_us    = 0;    // Game_window::paint, UI included.
			float             show_us     = 0;
			int               ui_calls    = 0;
			int               paint_calls = 0;
			int               rebuilds    = 0;
			int               paint_depth = 0;
		};

		struct Row {    // One recorded pass, for the raw file.
			float total;
			float ui;
			float world;
			float show;
			int   kind;    // 1 repaint, 2 blit only, 0 idle; +4 shown
		};

		struct Stats {
			std::string        label;
			std::string        phase;
			long               frames         = 0;
			long               repaints       = 0;
			long               ui_repaints    = 0;
			long               world_repaints = 0;
			long               rebuilds       = 0;
			long               shown          = 0;
			long               blit_only      = 0;
			long               idle           = 0;
			std::vector<float> repaint_us;
			std::vector<float> ui_us;
			std::vector<float> world_us;
			std::vector<float> show_us;
			std::vector<float> idle_us;
			std::vector<Row>   raw;
		};

		Pass               pass;
		std::vector<Stats> all;
		std::string        cur_label = "-";
		std::string        cur_phase = "act";
		int                hold_left = -1;

		Stats& current() {
			for (auto& s : all) {
				if (s.label == cur_label && s.phase == cur_phase) {
					return s;
				}
			}
			all.emplace_back();
			all.back().label = cur_label;
			all.back().phase = cur_phase;
			return all.back();
		}

		void print_dist(const char* tag, const Stats& s, std::vector<float> v) {
			if (v.empty()) {
				return;
			}
			std::sort(v.begin(), v.end());
			double sum = 0;
			for (const float f : v) {
				sum += f;
			}
			const auto q = [&](double p) {
				return v[static_cast<size_t>(p * static_cast<double>(v.size() - 1))];
			};
			std::cout << tag << " label=" << s.label << " phase=" << s.phase << ": n=" << v.size()
					  << " mean_us=" << sum / double(v.size()) << " p50_us=" << q(0.5) << " p95_us=" << q(0.95)
					  << " p99_us=" << q(0.99) << " max_us=" << v.back() << '\n';
		}

		void print_stats(const Stats& s) {
			if (s.frames == 0) {
				return;
			}
			std::cout << "UI-FRAMES label=" << s.label << " phase=" << s.phase << ": frames=" << s.frames
					  << " repaints=" << s.repaints << " ui_repaints=" << s.ui_repaints << " world_repaints=" << s.world_repaints
					  << " ui_rebuilds=" << s.rebuilds << " shown=" << s.shown << " blit_only=" << s.blit_only << " idle=" << s.idle
					  << '\n';
			print_dist("UI-REPAINT", s, s.repaint_us);
			print_dist("UI-PAINT", s, s.ui_us);
			print_dist("UI-WORLD", s, s.world_us);
			print_dist("UI-SHOW", s, s.show_us);
			print_dist("UI-IDLE", s, s.idle_us);
			std::cout << std::flush;
			if (const char* path = std::getenv("EXULT_UI_FRAME_TIMING_RAW")) {
				std::ofstream out(path, std::ios::app);
				for (const auto& r : s.raw) {
					out << s.label << ' ' << s.phase << ' ' << r.total << ' ' << r.ui << ' ' << r.world << ' ' << r.show << ' '
						<< r.kind << '\n';
				}
			}
		}

		void flush_label(const std::string& label) {
			for (auto it = all.begin(); it != all.end();) {
				if (it->label == label) {
					print_stats(*it);
					it = all.erase(it);
				} else {
					++it;
				}
			}
		}
	}    // namespace

	void scope_begin(Part part) {
		if (part == Part::paint) {
			++pass.paint_depth;
		}
	}

	void scope_end(Part part, float us) {
		switch (part) {
		case Part::ui:
			pass.ui_us += us;
			++pass.ui_calls;
			if (pass.paint_depth > 0) {
				pass.ui_in_paint += us;
			}
			break;
		case Part::paint:
			--pass.paint_depth;
			if (pass.paint_depth == 0) {
				pass.paint_us += us;    // Nested paints are inside the outer one.
				++pass.paint_calls;
			}
			break;
		case Part::show:
			pass.show_us += us;
			break;
		}
	}

	void note_ui_rebuild() {
		if (on) {
			++pass.rebuilds;
		}
	}

	void frame_begin() {
		if (!on) {
			return;
		}
		pass       = Pass();
		pass.begin = Clock::now();
	}

	void frame_end(bool ui_open, bool shown) {
		if (!on || !ui_open) {
			return;
		}
		const float total     = std::chrono::duration<float, std::micro>(Clock::now() - pass.begin).count();
		Stats&      s         = current();
		const float world     = std::max(0.0f, pass.paint_us - pass.ui_in_paint);
		const bool  ui_rep    = pass.ui_calls > 0 || pass.rebuilds > 0;
		const bool  world_rep = pass.paint_calls > 0;
		++s.frames;
		s.rebuilds += pass.rebuilds;
		s.shown += shown ? 1 : 0;
		int kind = 0;
		if (ui_rep || world_rep) {
			kind = 1;
			++s.repaints;
			s.repaint_us.push_back(total);
			if (ui_rep) {
				++s.ui_repaints;
				s.ui_us.push_back(pass.ui_us);
			}
			if (world_rep) {
				++s.world_repaints;
				s.world_us.push_back(world);
			}
			if (shown) {
				s.show_us.push_back(pass.show_us);
			}
		} else if (shown) {
			kind = 2;
			++s.blit_only;
		} else {
			++s.idle;
			s.idle_us.push_back(total);
		}
		if (std::getenv("EXULT_UI_FRAME_TIMING_RAW") != nullptr) {
			s.raw.push_back({total, pass.ui_us, world, pass.show_us, kind + (shown ? 4 : 0)});
		}
	}

	bool run_command(const std::string& cmd, const std::string& rest) {
		if (cmd == "ui-label") {
			// Start (or continue) a measurement under this label; the phase goes back to act.
			cur_label = rest.empty() ? "-" : rest;
			cur_phase = "act";
			return true;
		}
		if (cmd == "ui-phase") {
			cur_phase = rest.empty() ? "act" : rest;
			return true;
		}
		if (cmd == "ui-end") {
			if (on) {
				flush_label(cur_label);
			}
			cur_label = "-";
			cur_phase = "act";
			return true;
		}
		return cmd == "ui-hold";    // Handled by hold().
	}

	bool hold(const std::string& rest) {
		if (hold_left < 0) {
			std::istringstream in(rest);
			int                n = 0;
			in >> n;
			hold_left = std::max(0, n);
		}
		if (hold_left > 0) {
			--hold_left;
			return true;
		}
		hold_left = -1;
		return false;
	}

	void report_all() {
		if (!on) {
			return;
		}
		for (const auto& s : all) {
			print_stats(s);
		}
		all.clear();
	}
}    // namespace Ui_frame_timing
