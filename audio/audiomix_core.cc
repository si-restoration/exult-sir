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
#include "audiomix_core.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace Audiomix {
	namespace {
		// Text up to a '#' that starts a comment (at the line start or after white space), trimmed.
		std::string strip(const std::string& line) {
			std::string s = line;
			for (size_t i = 0; i < s.size(); i++) {
				if (s[i] == '#' && (i == 0 || s[i - 1] == ' ' || s[i - 1] == '\t')) {
					s.erase(i);
					break;
				}
			}
			const size_t a = s.find_first_not_of(" \t\r\n");
			if (a == std::string::npos) {
				return "";
			}
			const size_t b = s.find_last_not_of(" \t\r\n");
			return s.substr(a, b - a + 1);
		}

		std::vector<std::string> split(const std::string& s, char sep) {
			std::vector<std::string> out;
			std::string              cur;
			for (const char c : s) {
				if (c == sep) {
					out.push_back(cur);
					cur.clear();
				} else {
					cur += c;
				}
			}
			out.push_back(cur);
			return out;
		}

		std::vector<std::string> words(const std::string& s) {
			std::istringstream       in(s);
			std::vector<std::string> out;
			for (std::string w; in >> w;) {
				out.push_back(w);
			}
			return out;
		}

		bool to_int(const std::string& s, int& v) {
			if (s.empty()) {
				return false;
			}
			char*      end = nullptr;
			const long n   = std::strtol(s.c_str(), &end, 0);
			if (*end != '\0' || n < -1000000 || n > 1000000) {
				return false;
			}
			v = static_cast<int>(n);
			return true;
		}

		// "12", "12-20" or a comma list of them.
		bool parse_ranges(const std::string& s, std::vector<Track_range>& out) {
			for (const std::string& part : split(s, ',')) {
				Track_range r;
				const auto  dash = part.find('-', 1);
				if (dash == std::string::npos) {
					if (!to_int(part, r.lo)) {
						return false;
					}
					r.hi = r.lo;
				} else if (!to_int(part.substr(0, dash), r.lo) || !to_int(part.substr(dash + 1), r.hi) || r.hi < r.lo) {
					return false;
				}
				out.push_back(r);
			}
			return !out.empty();
		}

		bool in_ranges(const std::vector<Track_range>& list, int n) {
			return std::any_of(list.begin(), list.end(), [n](const Track_range& r) {
				return n >= r.lo && n <= r.hi;
			});
		}

		// key=value pairs after the first word(s); returns false on a word that is not key=value.
		bool key_values(const std::vector<std::string>& w, size_t from, std::vector<std::pair<std::string, std::string>>& kv) {
			for (size_t i = from; i < w.size(); i++) {
				const auto eq = w[i].find('=');
				if (eq == std::string::npos || eq == 0) {
					return false;
				}
				kv.emplace_back(w[i].substr(0, eq), w[i].substr(eq + 1));
			}
			return true;
		}

		int category_number(const std::string& name) {
			// The order of Sfx_category in sound_map.h; kept here so this file needs no engine header.
			static const char* const names[] = {"combat", "interface", "ambience", "world", "magic"};
			for (int i = 0; i < 5; i++) {
				if (name == names[i]) {
					return i;
				}
			}
			return -1;
		}

		int clamp_fade(int ms) {
			return std::max(min_fade_ms, std::min(max_fade_ms, ms));
		}

		// "out=800 in=1200" key values into times. Unknown keys are an error. 0 for both means no fade.
		bool read_times(const std::vector<std::pair<std::string, std::string>>& kv, Fade_times& t, std::string& why) {
			for (const auto& p : kv) {
				int v = 0;
				if (p.first != "out" && p.first != "in") {
					why = "unknown key " + p.first;
					return false;
				}
				if (!to_int(p.second, v) || v < 0) {
					why = "bad number for " + p.first;
					return false;
				}
				(p.first == "out" ? t.out_ms : t.in_ms) = v == 0 ? 0 : clamp_fade(v);
			}
			return true;
		}

		void report(std::vector<std::string>* errors, const std::string& source, int line, const std::string& why) {
			if (errors) {
				errors->push_back(source + ":" + std::to_string(line) + ": " + why);
			}
		}
	}    // namespace

	int parse_music_states(const std::string& text, Music_rules& out, std::vector<std::string>* errors, const std::string& source) {
		out                     = Music_rules();
		int                kept = 0;
		int                line = 0;
		std::istringstream in(text);
		for (std::string raw; std::getline(in, raw);) {
			line++;
			const std::string s = strip(raw);
			if (s.empty()) {
				continue;
			}
			const std::vector<std::string> w = words(s);
			std::string                    why;
			if (w[0] == "version") {
				int v = 0;
				if (w.size() != 2 || !to_int(w[1], v) || v != 1) {
					report(errors, source, line, "only version 1 exists");
				}
			} else if (w[0] == "fade") {
				std::vector<std::pair<std::string, std::string>> kv;
				Fade_times                                       t = out.defaults;
				if (!key_values(w, 1, kv) || !read_times(kv, t, why)) {
					report(errors, source, line, why.empty() ? "expected fade out=<ms> in=<ms>" : why);
				} else {
					out.defaults = t;
					kept++;
				}
			} else if (w[0] == "state") {
				Music_state st;
				if (w.size() != 3 || !parse_ranges(w[2], st.tracks)) {
					report(errors, source, line, "expected state <name> <track>[,<track>|<lo>-<hi>...]");
					continue;
				}
				st.name        = w[1];
				const auto dup = std::find_if(out.states.begin(), out.states.end(), [&](const Music_state& o) {
					return o.name == st.name;
				});
				if (dup != out.states.end()) {
					dup->tracks.insert(dup->tracks.end(), st.tracks.begin(), st.tracks.end());
				} else {
					out.states.push_back(st);
				}
				kept++;
			} else if (w[0] == "transition") {
				// transition <from>-><to> [out=<ms>] [in=<ms>]; out=0 in=0 turns that pair into a hard cut.
				const auto                                       arrow = w.size() > 1 ? w[1].find("->") : std::string::npos;
				std::vector<std::pair<std::string, std::string>> kv;
				Transition                                       tr;
				tr.times = out.defaults;
				if (arrow == std::string::npos || arrow == 0 || arrow + 2 >= w[1].size() || !key_values(w, 2, kv)
					|| !read_times(kv, tr.times, why)) {
					report(errors, source, line, why.empty() ? "expected transition <from>-><to> out=<ms> in=<ms>" : why);
					continue;
				}
				tr.from = w[1].substr(0, arrow);
				tr.to   = w[1].substr(arrow + 2);
				out.transitions.push_back(tr);
				kept++;
			} else if (w[0] == "sting") {
				// sting quest=<id|*> [status=<name>] -> <sfx> [volume=<pct>] [category=<name>]
				// sting place=<name|*> -> <sfx> [volume=<pct>] [category=<name>]
				const auto arrow = std::find(w.begin(), w.end(), "->");
				Sting      st;
				st.line          = line;
				bool ok          = arrow != w.end() && arrow + 1 != w.end() && to_int(*(arrow + 1), st.sfx) && st.sfx >= 0;
				bool have_target = false;
				if (ok) {
					std::vector<std::pair<std::string, std::string>> before;
					std::vector<std::pair<std::string, std::string>> after;
					std::vector<std::string>                         b(w.begin() + 1, arrow);
					std::vector<std::string>                         a(arrow + 2, w.end());
					ok = key_values(b, 0, before) && key_values(a, 0, after);
					for (const auto& p : before) {
						if ((p.first == "quest" || p.first == "place") && !have_target && !p.second.empty()) {
							st.kind     = p.first == "quest" ? Sting_kind::quest : Sting_kind::place;
							st.name     = p.second;
							have_target = true;
						} else if (p.first == "status" && !p.second.empty()) {
							st.status = p.second;
						} else {
							ok = false;
						}
					}
					for (const auto& p : after) {
						int v = 0;
						if (p.first == "volume" && to_int(p.second, v) && v >= 1 && v <= 100) {
							st.volume = v;
						} else if (p.first == "category" && category_number(p.second) >= 0) {
							st.category = category_number(p.second);
						} else {
							ok = false;
						}
					}
					if (!st.status.empty() && st.kind != Sting_kind::quest) {
						ok = false;
					}
				}
				if (!ok || !have_target) {
					report(errors, source, line,
						   "expected sting quest=<id|*> [status=<name>] -> <sfx> [volume=<1-100>] [category=<name>]");
					continue;
				}
				out.stings.push_back(st);
				kept++;
			} else {
				report(errors, source, line, "unknown statement " + w[0]);
			}
		}
		return kept;
	}

	std::string state_of(const Music_rules& rules, int track) {
		for (const Music_state& st : rules.states) {
			if (in_ranges(st.tracks, track)) {
				return st.name;
			}
		}
		return "";
	}

	Fade_plan plan_transition(const Music_rules& rules, int from, int to) {
		Fade_plan plan;
		if (from < 0 || to < 0 || from == to) {
			return plan;
		}
		const std::string a = state_of(rules, from);
		const std::string b = state_of(rules, to);
		if (a == b) {
			return plan;    // Two tracks of one state (or both unlisted): the stock cut.
		}
		plan.times = rules.defaults;
		for (const Transition& t : rules.transitions) {
			if (t.from == a && t.to == b) {
				plan.times = t.times;
			}
		}
		plan.fade = plan.times.out_ms > 0 || plan.times.in_ms > 0;
		return plan;
	}

	const Sting* find_sting(const Music_rules& rules, Sting_kind kind, const std::string& name, const std::string& status) {
		for (const Sting& s : rules.stings) {
			if (s.kind != kind || (s.name != "*" && s.name != name)) {
				continue;
			}
			if (!s.status.empty() && s.status != status) {
				continue;
			}
			return &s;
		}
		return nullptr;
	}

	void Music_fader::begin(uint32_t now_ms, Fade_times times) {
		times_ = times;
		from_  = gain_;
		start_ = now_ms;
		phase_ = Phase::out;
	}

	Music_fader::Step Music_fader::tick(uint32_t now_ms) {
		Step step;
		if (phase_ == Phase::idle) {
			return step;
		}
		const uint32_t elapsed = now_ms - start_;
		if (phase_ == Phase::out) {
			if (times_.out_ms <= 0 || elapsed >= static_cast<uint32_t>(times_.out_ms)) {
				gain_           = 0;
				step.switch_now = true;
				phase_          = Phase::in;
				start_          = now_ms;
				from_           = 0;
				if (times_.in_ms <= 0) {
					gain_     = 1000;
					phase_    = Phase::idle;
					step.done = true;
				}
			} else {
				gain_ = static_cast<int>(static_cast<int64_t>(from_) * (times_.out_ms - elapsed) / times_.out_ms);
			}
		} else {
			if (elapsed >= static_cast<uint32_t>(times_.in_ms)) {
				gain_     = 1000;
				phase_    = Phase::idle;
				step.done = true;
			} else {
				gain_ = static_cast<int>(static_cast<int64_t>(1000) * elapsed / times_.in_ms);
			}
		}
		step.gain = gain_;
		return step;
	}

	void Music_fader::cancel() {
		phase_ = Phase::idle;
		gain_  = 1000;
	}

	int parse_positional(
			const std::string& text, Positional_rules& out, std::vector<std::string>* errors, const std::string& source) {
		out                     = Positional_rules();
		int                kept = 0;
		int                line = 0;
		std::istringstream in(text);
		for (std::string raw; std::getline(in, raw);) {
			line++;
			const std::string s = strip(raw);
			if (s.empty()) {
				continue;
			}
			const std::vector<std::string> w = words(s);
			int                            v = 0;
			if (w[0] == "version") {
				if (w.size() != 2 || !to_int(w[1], v) || v != 1) {
					report(errors, source, line, "only version 1 exists");
				}
			} else if (w[0] == "range" && w.size() == 2 && to_int(w[1], v) && v >= 1 && v <= 200) {
				out.range_tiles = v;
				kept++;
			} else if (w[0] == "pan_width" && w.size() == 2 && to_int(w[1], v) && v >= 1 && v <= 200) {
				out.pan_width = v;
				kept++;
			} else if (w[0] == "pan" && w.size() == 2 && to_int(w[1], v) && v >= 0 && v <= 100) {
				out.pan_percent = v;
				kept++;
			} else if (w[0] == "lift_falloff" && w.size() == 2 && to_int(w[1], v) && v >= 0 && v <= 256) {
				out.lift_falloff = v;
				kept++;
			} else if (w[0] == "curve" && w.size() == 2 && (w[1] == "linear" || w[1] == "quadratic")) {
				out.curve = w[1] == "linear" ? Curve::linear : Curve::quadratic;
				kept++;
			} else if (w[0] == "centre" && w.size() == 3 && w[1] == "sfx" && parse_ranges(w[2], out.centred)) {
				kept++;
			} else {
				report(errors, source, line, "cannot read '" + s + "'");
			}
		}
		out.loaded = true;
		return kept;
	}

	bool is_centred(const Positional_rules& rules, int sfx) {
		return in_ranges(rules.centred, sfx);
	}

	Placement place_sound(const Positional_rules& rules, int dx, int dy, int dlift) {
		Placement       p;
		const long long d2    = static_cast<long long>(dx) * dx + static_cast<long long>(dy) * dy;
		const long long range = rules.range_tiles;
		if (d2 > range * range) {
			p.distance = 257;
			return p;
		}
		int dist;
		if (rules.curve == Curve::quadratic) {
			dist = static_cast<int>(d2 * 256 / (range * range));
		} else {
			dist = static_cast<int>(std::sqrt(static_cast<double>(d2)) * 256.0 / static_cast<double>(range));
		}
		dist += std::abs(dlift) * rules.lift_falloff;
		p.distance          = std::min(dist, 256);
		const long long pan = static_cast<long long>(dx) * 256 / rules.pan_width * rules.pan_percent / 100;
		p.balance           = static_cast<int>(std::max<long long>(-256, std::min<long long>(256, pan)));
		return p;
	}

	Placement stock_placement(int dx, int dy, int source_lift, int listener_lift) {
		// Audio::get_2d_position_for_tile, with the screen-space square distance written out.
		constexpr int falloff = 24;
		const int     dz      = source_lift - listener_lift;
		const int     sx      = dx * 2 - dz;
		const int     sy      = dy * 2 - dz;
		const int     sqr     = (sx * sx + sy * sy) / 4;
		Placement     p;
		if (sqr > falloff * falloff) {
			p.distance = 257;
			return p;
		}
		p.distance = sqr * 256 / (falloff * falloff);
		if (listener_lift > 0) {
			p.distance = std::min(256, p.distance + listener_lift * 8);
		}
		p.balance = (dx * 2 - source_lift - listener_lift) * 32 / 5;
		return p;
	}
}    // namespace Audiomix
