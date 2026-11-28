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
#ifndef QUEST_EXPR_H
#define QUEST_EXPR_H
#include <memory>
#include <string>
#include <string_view>

/*
 *  What a quest condition can ask of the game. Implemented by the engine
 *  (Quest_log) and by fakes in the unit test. All values are ints.
 */
class Quest_world {
public:
	virtual ~Quest_world()                           = default;
	virtual int flag(int n)                          = 0;    // Global flag n (0 or 1).
	virtual int npcflag(int npc, int f)              = 0;    // Obj_flags f of NPC number npc.
	virtual int have(int shape, int frame, int qual) = 0;    // Count held by the party (-359 = any).
	virtual int static_int(int n)                    = 0;    // Global usecode static slot n.
};
struct Quest_expr_node;

/*
 *  A parsed condition. Grammar (lowest to highest precedence):
 *    or:      and { ("or" | "||") and }
 *    and:     not { ("and" | "&&") not }
 *    not:     ("not" | "!") not | compare
 *    compare: primary { ("==" | "!=" | "<" | "<=" | ">" | ">=") primary }
 *    primary: integer | "-" integer | "(" or ")" | call
 *    call:    flag(e) | npcflag(e, e) | have(e [, e [, e]]) | static(e)
 *  "and" and "or" short-circuit. Words are case-insensitive.
 */
class Quest_expr {
public:
	~Quest_expr();
	Quest_expr(const Quest_expr&)            = delete;
	Quest_expr& operator=(const Quest_expr&) = delete;
	// Returns null and sets 'error' (no position) on a malformed expression.
	static std::shared_ptr<const Quest_expr> parse(std::string_view text, std::string& error);
	int                                      eval(Quest_world& world) const;

	bool truth(Quest_world& world) const {
		return eval(world) != 0;
	}

private:
	Quest_expr();
	std::unique_ptr<Quest_expr_node> root;
};
#endif
