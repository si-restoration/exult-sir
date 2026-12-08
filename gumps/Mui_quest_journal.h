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

#ifndef MUI_QUEST_JOURNAL_H
#define MUI_QUEST_JOURNAL_H

#include "Mui_window.h"

#include <memory>
#include <string>
#include <vector>

class Mui_codex_section;

/*
 *  The themed Quest Journal. A list of the quests the Avatar knows (or all
 *  of them when config/gameplay/quest_journal_show_all is on) with a state
 *  filter, a region filter, a sort order and a search field, and a details
 *  pane for the selected quest. The data comes from Quest_log (questlog.h);
 *  the window only shows it. Filters and the selection are remembered until
 *  the game is closed. With the world map on, a Track button (and the T key)
 *  follows the selected quest on the map.
 */
class Mui_quest_window : public Mui_window {
public:
	struct Row;    // One quest as shown.

	Mui_quest_window();
	~Mui_quest_window() override;

	bool key_down(SDL_Keycode chr, SDL_Keycode unicode) override;

	// Used by the details painter.
	const Row* selected_row() const;

	// Test driver access.
	int         shown_count() const;    // Quests listed (after the filters).
	std::string shown_id(int index) const;
	std::string selected_id() const;
	// Hint 1, Hint 2 or the Solution (tier 0-2) of the selected quest: "<none>", "<hidden>", "<locked>" or its text.
	std::string selected_hint(int tier) const;
	void        reveal_hint(int tier);    // Reveal a hint of the selected quest (saved with the game).
	bool        select_by_title(const std::string& title);

	// The sections of the window: 0 Quests, 1 Bestiary, 2 Library, 3 Journey. The last three exist only while the codex is on
	// (codexlog.h); with it off the window is the Quest Journal alone.
	int         section() const;
	void        set_section(int s);
	int         codex_shown_count() const;
	std::string codex_selected_id() const;
	bool        codex_select(const std::string& id);
	std::string codex_dump() const;    // The selected entry, or the journey page, as text.

protected:
	void        build(Mui_box& body) override;
	void        build_title(Mui_box& bar) override;
	void        build_footer(Mui_box& footer) override;
	std::string default_help() const override;
	void        preferred_size(float& w, float& h) const override;

	std::string filter_row_id() const override {
		return "quests.filters";
	}

private:
	enum class Sort {
		recent,
		title,
		npc,
		region,
		state
	};

	std::vector<Row>                   all;                            // Every quest that may be shown, file order.
	std::vector<Row*>                  shown;                          // After the filters, in order.
	int                                counts[5] = {0, 0, 0, 0, 0};    // All, Not started, Started, Completed, Failed.
	std::vector<std::string>           regions;                        // Region dropdown choices after "All regions".
	std::string                        search;
	std::string                        selected;    // Quest id.
	Mui_scroll_view*                   details_view = nullptr;
	std::unique_ptr<Mui_codex_section> codex;    // Null while the codex is off.

	void update_track_button(Mui_button* b = nullptr);
	void toggle_track();
	void load_rows();
	void apply_filters();
	void choose(const std::string& id);
	void reset_filters();
	void select_default();
	int  shown_index(const std::string& id) const;
	bool is_main(const std::string& id) const;
	void reveal_selected();
	int  group_count(bool main) const;
};

#endif
