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
#include "quest_hints.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace {
	std::string trim(std::string_view s) {
		size_t a = 0;
		size_t b = s.size();
		while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) {
			a++;
		}
		while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
			b--;
		}
		return std::string(s.substr(a, b - a));
	}

	// Remove a '#' comment. "\#" is a literal '#', as in quests.txt.
	std::string strip_comment(const std::string& line) {
		std::string out;
		for (size_t i = 0; i < line.size(); i++) {
			if (line[i] == '\\' && i + 1 < line.size() && line[i + 1] == '#') {
				out += '#';
				i++;
			} else if (line[i] == '#') {
				break;
			} else {
				out += line[i];
			}
		}
		return out;
	}

	bool valid_id(const std::string& id) {
		return !id.empty() && std::all_of(id.begin(), id.end(), [](char c) {
			return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
		});
	}

	bool parse_count(const std::string& s, int& out) {
		if (s.empty() || s.size() > 5 || !std::all_of(s.begin(), s.end(), [](char c) {
				return c >= '0' && c <= '9';
			})) {
			return false;
		}
		out = std::stoi(s);
		return true;
	}

	// "known", "started" or "step:N" (N from 1) -> rank.
	bool parse_stage(const std::string& s, int& rank) {
		if (s == "known") {
			rank = 0;
			return true;
		}
		if (s == "started") {
			rank = 1;
			return true;
		}
		int n = 0;
		if (s.compare(0, 5, "step:") == 0 && parse_count(s.substr(5), n) && n >= 1) {
			rank = 1 + n;
			return true;
		}
		return false;
	}

	bool parse_tier(const std::string& s, int& tier) {
		static const char* names[] = {"nudge", "direction", "answer"};
		for (int i = 0; i < 3; i++) {
			if (s == names[i]) {
				tier = i;
				return true;
			}
		}
		return false;
	}

	std::string lower(std::string s) {
		for (char& c : s) {
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
		return s;
	}
}    // namespace

void Quest_hints::clear() {
	blocks.clear();
}

bool Quest_hints::has(std::string_view id) const {
	return std::any_of(blocks.begin(), blocks.end(), [&](const Block& b) {
		return b.id == id;
	});
}

int Quest_hints::parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors) {
	std::istringstream in{std::string(text)};
	return parse(in, name, errors);
}

int Quest_hints::parse(std::istream& in, const std::string& name, std::vector<std::string>& errors) {
	int  kept   = 0;
	auto report = [&](int line, const std::string& m) {
		errors.push_back(name + ":" + std::to_string(line) + ": " + m);
	};
	// The block being read; null until a good "hints <id>" line (hints of a bad
	// header are skipped, each line is not reported again).
	Block cur;
	bool  in_block = false;    // A header was seen (good or bad).
	bool  good     = false;    // The header was good.

	// The last hint line, still open for continuation lines.
	struct Open {
		int         line = 0;
		int         rank = 0;
		int         tier = 0;
		std::string text;
		bool        valid = false;
	} open;

	bool seen_reveal = false;
	bool swallow     = false;    // The last hint line was rejected: its continuation lines go with it.
	auto flush_open  = [&]() {
        if (open.valid && good) {
            const bool dup = std::any_of(cur.hints.begin(), cur.hints.end(), [&](const Hint& h) {
                return h.rank == open.rank && h.tier == open.tier;
            });
            if (open.text.empty()) {
                report(open.line, "hint: empty text");
            } else if (dup) {
                report(open.line, "hint: repeated stage and tier");
            } else {
                cur.hints.push_back({open.rank, open.tier, open.text});
                kept++;
            }
        }
        open = Open();
	};
	auto finish = [&]() {
		flush_open();
		if (in_block && good) {
			// A block seen before is replaced in place, as in quests.txt.
			auto it = std::find_if(blocks.begin(), blocks.end(), [&](const Block& b) {
				return b.id == cur.id;
			});
			if (it != blocks.end()) {
				*it = std::move(cur);
			} else {
				blocks.push_back(std::move(cur));
			}
		}
		cur      = Block();
		in_block = false;
		good     = false;
	};
	std::string raw;
	int         lineno = 0;
	bool        first  = true;
	while (std::getline(in, raw)) {
		lineno++;
		if (first) {
			first = false;
			if (raw.compare(0, 3, "\xEF\xBB\xBF") == 0) {
				raw.erase(0, 3);
			}
		}
		if (!raw.empty() && raw.back() == '\r') {
			raw.pop_back();
		}
		const bool        indented = !raw.empty() && (raw[0] == ' ' || raw[0] == '\t');
		const std::string line     = trim(strip_comment(raw));
		if (line.empty()) {
			continue;
		}
		if (indented && line[0] == '+') {
			if (!open.valid) {
				if (swallow) {
					continue;
				}
				if (!in_block) {
					report(lineno, "continuation line outside a hints block");
				} else if (good) {
					report(lineno, "continuation line with nothing to continue");
				}
				continue;
			}
			const std::string more = trim(line.substr(1));
			if (!more.empty()) {
				open.text += open.text.empty() ? "" : " ";
				open.text += more;
			}
			continue;
		}
		if (line.compare(0, 5, "hints") == 0 && (line.size() == 5 || std::isspace(static_cast<unsigned char>(line[5])))) {
			finish();
			swallow  = false;
			in_block = true;
			cur.id   = trim(line.substr(5));
			good     = valid_id(cur.id);
			if (!good) {
				report(lineno, "bad quest id '" + cur.id + "' (use a-z, 0-9, _)");
			}
			continue;
		}
		const size_t colon = line.find(':');
		if (colon == std::string::npos) {
			flush_open();
			report(lineno, in_block ? "expected 'hint: stage/tier => text'" : "expected 'hints <quest id>'");
			continue;
		}
		const std::string key   = lower(trim(line.substr(0, colon)));
		const std::string value = trim(line.substr(colon + 1));
		if (key == "reveal" && !in_block) {
			// reveal: DIRECTION_DAYS ANSWER_DAYS
			std::istringstream ss(value);
			std::string        a, b, extra;
			int                d = 0, n = 0;    // Read only to check the line.
			ss >> a >> b >> extra;
			if (seen_reveal) {
				report(lineno, "reveal: repeated");
			} else if (!parse_count(a, d) || !parse_count(b, n) || !extra.empty() || n < d) {
				report(lineno, "reveal: expected two day counts, direction then answer (answer not earlier)");
			} else {
				// Valid, and ignored: the days no longer gate anything.
			}
			seen_reveal = true;
			continue;
		}
		flush_open();
		swallow = true;
		if (key != "hint") {
			report(lineno, in_block ? "unknown key '" + key + "'" : "expected 'hints <quest id>'");
			continue;
		}
		if (!in_block || !good) {
			if (!in_block) {
				report(lineno, "hint outside a hints block");
			}
			continue;
		}
		const size_t arrow = value.find("=>");
		const size_t slash = value.find('/');
		if (arrow == std::string::npos || slash == std::string::npos || slash > arrow) {
			report(lineno, "hint: expected 'stage/tier => text'");
			continue;
		}
		int rank = 0;
		int tier = 0;
		if (!parse_stage(trim(value.substr(0, slash)), rank)) {
			report(lineno, "hint: stage must be known, started or step:N (N from 1)");
			continue;
		}
		if (!parse_tier(trim(value.substr(slash + 1, arrow - slash - 1)), tier)) {
			report(lineno, "hint: tier must be nudge, direction or answer");
			continue;
		}
		swallow    = false;
		open.valid = true;
		open.line  = lineno;
		open.rank  = rank;
		open.tier  = tier;
		open.text  = trim(value.substr(arrow + 2));
	}
	finish();
	return kept;
}

int Quest_hints::stage_rank(Quest_status status, int cur_step) {
	if (status == Quest_status::known) {
		return 0;
	}
	if (status == Quest_status::started) {
		return cur_step >= 0 ? 2 + cur_step : 1;
	}
	return -1;
}

const std::string* Quest_hints::pick(std::string_view id, Quest_status status, int cur_step, int tier) const {
	const int rank = stage_rank(status, cur_step);
	if (rank < 0 || tier < 0 || tier >= tier_total) {
		return nullptr;
	}
	const auto it = std::find_if(blocks.begin(), blocks.end(), [&](const Block& b) {
		return b.id == id;
	});
	if (it == blocks.end()) {
		return nullptr;
	}
	for (int r = rank; r >= 0; r--) {
		for (const Hint& h : it->hints) {
			if (h.rank == r && h.tier == tier) {
				return &h.text;
			}
		}
	}
	return nullptr;
}

bool Quest_hint_reveals::revealed(std::string_view id, int rank, int tier) const {
	if (tier < 0 || tier >= Quest_hints::tier_total) {
		return false;
	}
	return std::any_of(list.begin(), list.end(), [&](const Entry& e) {
		return e.id == id && e.rank == rank && (e.mask & (1 << tier)) != 0;
	});
}

bool Quest_hint_reveals::reveal(std::string_view id, int rank, int tier) {
	if (tier < 0 || tier >= Quest_hints::tier_total || rank < 0 || revealed(id, rank, tier)) {
		return false;
	}
	for (Entry& e : list) {
		if (e.id == id && e.rank == rank) {
			e.mask |= 1 << tier;
			return true;
		}
	}
	list.push_back({std::string(id), rank, 1 << tier});
	return true;
}

void Quest_hint_reveals::write(std::ostream& out) const {
	out << "# quest journal hints revealed: id|stage rank|mask (1 = Hint 1, 2 = Hint 2, 4 = Solution)\n";
	for (const Entry& e : list) {
		out << e.id << '|' << e.rank << '|' << e.mask << '\n';
	}
}

int Quest_hint_reveals::read_text(std::string_view text, std::vector<std::string>* errors) {
	std::istringstream in{std::string(text)};
	return read(in, errors);
}

int Quest_hint_reveals::read(std::istream& in, std::vector<std::string>* errors) {
	list.clear();
	std::string raw;
	int         lineno = 0;
	while (std::getline(in, raw)) {
		lineno++;
		if (!raw.empty() && raw.back() == '\r') {
			raw.pop_back();
		}
		const std::string line = trim(raw);
		if (line.empty() || line[0] == '#') {
			continue;
		}
		const size_t b1 = line.find('|');
		const size_t b2 = b1 == std::string::npos ? b1 : line.find('|', b1 + 1);
		std::string  id;
		int          rank = 0;
		int          mask = 0;
		bool         ok   = b2 != std::string::npos;
		if (ok) {
			id = trim(line.substr(0, b1));
			ok = valid_id(id) && parse_count(trim(line.substr(b1 + 1, b2 - b1 - 1)), rank)
				 && parse_count(trim(line.substr(b2 + 1)), mask) && mask >= 1 && mask <= 7
				 && std::none_of(list.begin(), list.end(), [&](const Entry& e) {
						return e.id == id && e.rank == rank;
					});
		}
		if (!ok) {
			if (errors) {
				errors->push_back("qhints:" + std::to_string(lineno) + ": bad or repeated line skipped");
			}
			continue;
		}
		list.push_back({id, rank, mask});
	}
	return int(list.size());
}
