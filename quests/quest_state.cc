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
#include "quest_state.h"

#include <algorithm>
#include <istream>
#include <ostream>
#include <sstream>

const Quest_entry* Quest_state::find(std::string_view id) const {
	for (const Quest_entry& e : list) {
		if (e.id == id) {
			return &e;
		}
	}
	return nullptr;
}

Quest_status Quest_state::status(std::string_view id) const {
	const Quest_entry* e = find(id);
	return e ? e->state : Quest_status::unknown;
}

Quest_entry& Quest_state::entry_for(std::string_view id) {
	for (Quest_entry& e : list) {
		if (e.id == id) {
			return e;
		}
	}
	list.emplace_back();
	list.back().id = std::string(id);
	return list.back();
}

int Quest_state::evaluate(const Quest_defs& defs, Quest_world& world, int day) {
	int changed = 0;
	for (const Quest_def& q : defs.quests()) {
		const Quest_entry* cur  = find(q.id);
		const Quest_status have = cur ? cur->state : Quest_status::unknown;
		if (quest_status_terminal(have)) {
			continue;    // First terminal state wins; nothing more to ask.
		}
		// Ask only what could raise the state: completed, failed, then started
		// and heard in turn.
		Quest_status now = Quest_status::unknown;
		if (q.completed && q.completed->truth(world)) {
			now = Quest_status::completed;
		} else if (q.failed && q.failed->truth(world)) {
			now = Quest_status::failed;
		} else if (have < Quest_status::started && q.started && q.started->truth(world)) {
			now = Quest_status::started;
		} else if (have < Quest_status::known && (!q.heard || q.heard->truth(world))) {
			now = Quest_status::known;
		}
		if (now > have) {
			Quest_entry& e = entry_for(q.id);
			e.state        = now;
			e.day          = day;
			e.seq          = ++counter;
			changed++;
		}
	}
	return changed;
}

void Quest_state::write(std::ostream& out) const {
	for (const Quest_entry& e : list) {
		if (e.state != Quest_status::unknown) {
			out << e.id << '|' << quest_status_name(e.state) << '|' << e.day << '|' << e.seq << '\n';
		}
	}
}

std::string Quest_state::to_text() const {
	std::ostringstream out;
	write(out);
	return out.str();
}

int Quest_state::read(std::istream& in, std::vector<std::string>* errors) {
	clear();
	std::string line;
	int         lineno = 0;
	while (std::getline(in, line)) {
		lineno++;
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty() || line[0] == '#') {
			continue;    // Blank line or comment.
		}
		std::vector<std::string> part;
		size_t                   start = 0;
		while (true) {
			const size_t bar = line.find('|', start);
			if (bar == std::string::npos) {
				part.push_back(line.substr(start));
				break;
			}
			part.push_back(line.substr(start, bar - start));
			start = bar + 1;
		}
		Quest_entry e;
		bool        ok = part.size() == 4 && !part[0].empty() && quest_status_from_name(part[1], e.state);
		if (ok) {
			try {
				size_t used = 0;
				e.day       = std::stoi(part[2], &used);
				ok          = used == part[2].size();
				if (ok) {
					const unsigned long s = std::stoul(part[3], &used);
					ok                    = used == part[3].size() && s <= 0x7fffffffUL;
					e.seq                 = static_cast<unsigned>(s);
				}
			} catch (...) {
				ok = false;
			}
		}
		if (!ok || find(part[0])) {
			if (errors) {
				errors->push_back("questlog:" + std::to_string(lineno) + ": bad or repeated line skipped");
			}
			continue;
		}
		e.id    = part[0];
		counter = std::max(counter, e.seq);
		list.push_back(std::move(e));
	}
	return static_cast<int>(list.size());
}

int Quest_state::read_text(std::string_view text, std::vector<std::string>* errors) {
	std::istringstream in{std::string(text)};
	return read(in, errors);
}
