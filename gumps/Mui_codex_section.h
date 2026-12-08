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
#ifndef MUI_CODEX_SECTION_H
#define MUI_CODEX_SECTION_H
#include "Mui_widgets.h"

#include <functional>
#include <string>
#include <vector>
class Mui_window;
class Codex_entry_row;

/*
 *  The Codex and Journey sections of the Quest Journal (docs/codex.md). The window keeps one of these and asks it
 *  to add its two panes (the tree of entries and the details of the selected one, or the single journey page)
 *  to the journal's body. Everything shown comes from Codex_log (codexlog.h); this class keeps no game state, only
 *  the rows it built, the search text and the selection.
 */
class Mui_codex_section {
public:
	// The window hands over the services the section needs: post a function for later and lay out again.
	struct Services {
		std::function<void(std::function<void()>)> post;
		std::function<void(const std::string&)>    rebuild;    // Rebuild the window, then focus this id.
		std::function<void()>                      relayout;
	};

	explicit Mui_codex_section(Services s);
	~Mui_codex_section();
	// Read the entries that are visible now (call before building; cheap, event driven).
	void load();
	void set_search(const std::string& s);
	// Add the entries pane and the details pane (section 1 Bestiary: monsters, section 2 Library: books and lore)
	// or the journey page (section 3) to 'body'.
	void build(Mui_box& body, int section);
	// Test driver access.
	int         shown_count() const;
	int         total_count() const;
	std::string selected_id() const;
	bool        select(const std::string& id);
	// "title|text|text|...|stat line" of the selected entry, or the journey page as "days=N kills=N gold=N places=N".
	std::string selected_dump(int section) const;
	// The entry ids shown, in order.
	std::vector<std::string> shown_ids() const;

	static const char* tree_id() {
		return "codex.tree";
	}

private:
	friend class Codex_details;
	Services                     svc;
	std::vector<Codex_entry_row> rows;
	std::vector<int>             shown;    // Indexes into rows, in group then name order.
	std::string                  search;
	std::string                  selected;
	int                          view = 1;    // 1 lists monsters, 2 lists books and lore.
	void                         set_view(int section);
	void                         apply_filter();
	const Codex_entry_row*       row_for(const std::string& id) const;

public:
	const Codex_entry_row* selected_row() const {
		return row_for(selected);
	}
};
#endif
