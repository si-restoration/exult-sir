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
#include "codex_state.h"

#include <climits>
#include <istream>
#include <ostream>
#include <sstream>

namespace {
	constexpr int any = -359;
	// Counters stop at a sane ceiling instead of wrapping.
	constexpr int count_cap = 1000000;
}    // namespace

bool Codex_counters::note_met(int shape) {
	return shape >= 0 && met_set.insert(shape).second;
}

void Codex_counters::note_killed(int shape) {
	if (shape < 0) {
		return;
	}
	int& n = kill_map[shape];
	if (n < count_cap) {
		n++;
		kill_total++;
	}
	met_set.insert(shape);    // A creature that died to the party was met.
}

void Codex_counters::note_opened(int shape, int frame, int quality) {
	if (shape < 0) {
		return;
	}
	int& n = open_map[{shape, frame, quality}];
	if (n < count_cap) {
		n++;
	}
}

void Codex_counters::note_gold_spent(int amount) {
	if (amount > 0 && gold < LONG_MAX / 2) {
		gold += amount;
	}
}

bool Codex_counters::met(int shape) const {
	return met_set.count(shape) != 0;
}

int Codex_counters::killed(int shape) const {
	const auto it = kill_map.find(shape);
	return it == kill_map.end() ? 0 : it->second;
}

int Codex_counters::opened(int shape, int frame, int quality) const {
	int total = 0;
	for (const auto& kv : open_map) {
		const auto& [s, f, q] = kv.first;
		if (s == shape && (frame == any || f == frame) && (quality == any || q == quality)) {
			total += kv.second;
		}
	}
	return total;
}

void Codex_counters::clear() {
	met_set.clear();
	kill_map.clear();
	open_map.clear();
	gold       = 0;
	kill_total = 0;
}

void Codex_counters::write(std::ostream& out) const {
	out << "codex 1\n";
	for (const int s : met_set) {
		out << "met " << s << '\n';
	}
	for (const auto& kv : kill_map) {
		out << "kill " << kv.first << ' ' << kv.second << '\n';
	}
	for (const auto& kv : open_map) {
		const auto& [s, f, q] = kv.first;
		out << "open " << s << ' ' << f << ' ' << q << ' ' << kv.second << '\n';
	}
	if (gold > 0) {
		out << "gold " << gold << '\n';
	}
}

std::string Codex_counters::to_text() const {
	std::ostringstream out;
	write(out);
	return out.str();
}

int Codex_counters::read(std::istream& in, std::vector<std::string>* errors) {
	clear();
	int         accepted = 0;
	int         lineno   = 0;
	std::string line;
	auto        bad = [&](const std::string& why) {
        if (errors) {
            errors->push_back("codex.txt:" + std::to_string(lineno) + ": " + why);
        }
	};
	while (std::getline(in, line)) {
		lineno++;
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty() || line[0] == '#') {
			continue;
		}
		std::istringstream ls(line);
		std::string        word;
		ls >> word;
		long a = 0;
		long b = 0;
		long c = 0;
		long d = 0;
		if (word == "codex") {
			accepted++;
		} else if (word == "met" && (ls >> a) && a >= 0 && a <= INT_MAX) {
			met_set.insert(int(a));
			accepted++;
		} else if (word == "kill" && (ls >> a >> b) && a >= 0 && a <= INT_MAX && b > 0 && b <= count_cap) {
			kill_map[int(a)] = int(b);
			kill_total += int(b);
			accepted++;
		} else if (
				word == "open" && (ls >> a >> b >> c >> d) && a >= 0 && a <= INT_MAX && b >= any && b <= INT_MAX && c >= any
				&& c <= INT_MAX && d > 0 && d <= count_cap) {
			open_map[{int(a), int(b), int(c)}] = int(d);
			accepted++;
		} else if (word == "gold" && (ls >> a) && a > 0) {
			gold = a;
			accepted++;
		} else {
			bad("bad line '" + line + "'");
		}
	}
	return accepted;
}

int Codex_counters::read_text(std::string_view text, std::vector<std::string>* errors) {
	std::istringstream in{std::string(text)};
	return read(in, errors);
}
