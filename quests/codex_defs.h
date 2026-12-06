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
#ifndef CODEX_DEFS_H
#define CODEX_DEFS_H
#include "quest_expr.h"

#include <iosfwd>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
/*
 *  The entries of the bestiary and lore codex, read from <PATCH>/codex.txt
 *  (format and examples: docs/codex.md). No game or window types.
 *
 *      gold: 644                         (file level: the shape the journey page counts as gold spent)
 *      entry wolf
 *        kind: monster                   (monster | book | lore)
 *        shape: 0x1B8                    (monster, book)
 *        frame: 0                        (book, optional; default any)
 *        quality: 12                     (book, optional; default any)
 *        title: Wolf                     (optional for a monster: the game's item name is used)
 *        stats: killed 5                 (monster, optional: when the stat line shows)
 *        tier: met => A grey hunter.
 *        tier: killed 3 => Goes for the throat.
 *        + a continuation line, as in quests.txt
 *
 *  A tier is "<when> => <text>". <when> is a shorthand for the entry's own shape ("met", "opened", "killed N",
 *  "known" = always) or any quest expression with met(), killed() and opened() added. An entry is shown once any
 *  tier is true, and then shows the text of every true tier in file order.
 */
enum class Codex_kind {
	monster,
	book,
	lore
};
const char* codex_kind_name(Codex_kind k);

struct Codex_tier {
	std::shared_ptr<const Quest_expr> when;
	std::string                       text;
};

struct Codex_entry {
	std::string                       id;
	Codex_kind                        kind    = Codex_kind::monster;
	int                               shape   = -1;      // -1 = none (lore).
	int                               frame   = -359;    // -359 = any.
	int                               quality = -359;
	std::string                       title;    // Empty = the game's item name (monsters).
	std::shared_ptr<const Quest_expr> stats;    // Null = no stat line.
	std::vector<Codex_tier>           tiers;
	int                               line = 0;
	// True if any tier holds. 'texts' receives the text of each true tier, in order; 'stat_line' whether the
	// stat line may show.
	bool resolve(Quest_world& world, std::vector<const std::string*>* texts = nullptr, bool* stat_line = nullptr) const;
};

class Codex_defs {
public:
	const std::vector<Codex_entry>& entries() const {
		return list;
	}

	const Codex_entry* find(std::string_view id) const;
	// First entry of the kind for a book or monster key (frame and quality -359 = any), or null.
	const Codex_entry* find_monster(int shape) const;
	const Codex_entry* find_book(int shape, int frame, int quality) const;

	// The shape counted as gold, -1 = none given.
	int gold_shape() const {
		return gold;
	}

	// Parse text. Each problem is appended to 'errors' as "name:line: message"; a bad entry is skipped, the rest
	// are kept. Returns the number of entries added or replaced.
	int parse(std::istream& in, const std::string& name, std::vector<std::string>& errors);
	int parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors);

	void clear() {
		list.clear();
		gold = -1;
	}

private:
	std::vector<Codex_entry> list;
	int                      gold = -1;
};
#endif
