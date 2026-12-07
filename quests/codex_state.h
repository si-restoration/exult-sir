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
#ifndef CODEX_STATE_H
#define CODEX_STATE_H
#include <iosfwd>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

/*
 *  What the party has met, killed and opened: the counters behind the codex and the journey page. Pure logic: no
 *  game or window types. Only integer increments, so a hook costs a map lookup.
 *
 *  Save text (<GAMEDAT>/codex.txt), one line each, written in key order so equal counters give equal files:
 *      codex 1
 *      met SHAPE
 *      kill SHAPE COUNT
 *      open SHAPE FRAME QUALITY COUNT
 *      gold SPENT
 */
class Codex_counters {
public:
	// Hooks. 'note_met' returns true the first time a shape is met.
	bool note_met(int shape);
	void note_killed(int shape);
	void note_opened(int shape, int frame, int quality);
	void note_gold_spent(int amount);
	// Queries. For opened(), frame and quality of -359 mean any.
	bool met(int shape) const;
	int  killed(int shape) const;
	int  opened(int shape, int frame, int quality) const;

	int total_killed() const {
		return kill_total;
	}

	int total_met() const {
		return int(met_set.size());
	}

	int total_opened() const {
		return int(open_map.size());
	}

	long gold_spent() const {
		return gold;
	}

	bool empty() const {
		return met_set.empty() && kill_map.empty() && open_map.empty() && gold == 0;
	}

	void        clear();
	void        write(std::ostream& out) const;
	std::string to_text() const;
	// Replace the counters with the file's content. Bad lines are skipped and reported in 'errors' if given.
	// Returns the number of lines accepted.
	int read(std::istream& in, std::vector<std::string>* errors = nullptr);
	int read_text(std::string_view text, std::vector<std::string>* errors = nullptr);

private:
	std::set<int>                            met_set;
	std::map<int, int>                       kill_map;
	std::map<std::tuple<int, int, int>, int> open_map;
	long                                     gold       = 0;
	int                                      kill_total = 0;
};
#endif
