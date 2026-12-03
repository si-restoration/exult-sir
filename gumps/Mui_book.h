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
#ifndef MUI_BOOK_H
#define MUI_BOOK_H
#include "Mui_book_layout.h"
#include "Mui_font.h"
#include "Mui_window.h"

#include <functional>
#include <string>
#include <vector>
class Text_gump;
class Mui_book_page;

/*
 *  The themed reading window for books and scrolls (docs/readable_books.md),
 *  shown in the Enhanced and Modern menu styles instead of Book_gump and
 *  Scroll_gump when config/gameplay/books/style is "themed". The text stays
 *  in the Text_gump the usecode filled, so no usecode path changes.
 *
 *  A book is paged: one page, or a spread of two when the window is wide.
 *  A scroll is one continuous page in the shared scroll view. Text is a
 *  serif (or sans) face at the user's size and flows again whenever the
 *  size or window changes, keeping the first line shown.
 */
class Mui_book_window : public Mui_window {
public:
	explicit Mui_book_window(Text_gump* source_);

	Screen_kind screen_kind() const override {
		return Screen_kind::book;
	}

	// The whole text as UTF-8 without the game's markup: lines end in '\n', pages in a blank line.
	std::string plain_text() const {
		return plain;
	}

	// Pages of the current layout (1 for a scroll), and the first one showing (0-based).
	int page_count() const {
		return int(starts.size());
	}

	int current_page() const {
		return page;
	}

	bool is_spread() const {
		return two;
	}

	bool is_scroll_kind() const {
		return scroll;
	}

	// The text of one page of the current layout.
	std::string page_text(int index) const;

	// Called with the first page showing and the text of what shows (both pages of a spread)
	// when the page changes and when the book opens. Text to speech hooks in here.
	void set_page_shown_callback(std::function<void(int page, const std::string& text)> fn) {
		shown_cb = std::move(fn);
	}

	// Turn pages (books). A turn past the last page ends the reading when close_at_end is set,
	// as a click on the last page of the original gump does. True if the page changed.
	bool turn(int dir, bool close_at_end = false);
	bool go_to(int page_index);
	// Show the text of a Text_gump in this window until the reader closes it (modal).
	static void read(Text_gump* source);
	// Self-test commands (book-read, expect-book ...); false for any other command.
	static bool run_command(const std::string& cmd, const std::string& rest, Mui_window* win);
	bool        key_down(SDL_Keycode chr, SDL_Keycode unicode) override;
	bool        pad_action(Pad_logic::Win_action a) override;

protected:
	void build(Mui_box& body) override;
	void build_footer(Mui_box& footer) override;

	void preferred_size(float& w, float& h) const override {
		w = main_w_ref;
		h = main_h_ref;
	}

	std::string default_help() const override;

	bool show_tick_tab() const override {
		return false;
	}

private:
	friend class Mui_book_page;
	Text_gump*  source;
	std::string plain;
	bool        scroll      = false;
	Mui_face    face        = Mui_face::serif;
	float       size_factor = 1.0f;
	int         pages_mode  = 0;    // 0 auto, 1 one, 2 two.
	// The layout, rebuilt by flow_for() when the width, height or size changes.
	std::vector<Book_layout::Line>               lines;
	std::vector<size_t>                          starts{0};
	const Mui_text_font*                         font         = nullptr;
	bool                                         two          = false;
	int                                          page         = 0;
	size_t                                       anchor       = 0;    // Plain-text offset of the first line showing.
	int                                          line_h       = 0;
	int                                          margin       = 0;
	int                                          gutter       = 0;
	int                                          col_w        = 0;
	int                                          per_page     = 1;
	int                                          key_w        = -1;
	int                                          key_h        = -1;
	const Mui_text_font*                         key_font     = nullptr;
	bool                                         key_two      = false;
	int                                          notified     = -1;
	bool                                         notified_two = false;
	std::function<void(int, const std::string&)> shown_cb;
	static std::string                           title_for(const Text_gump* g);
	// Lay the text out for a page widget of avail_w x view_h; gives the height the widget needs.
	void        flow_for(Mui_painter& p, int avail_w, int view_h, int& out_h);
	void        apply_settings();
	void        notify_shown();
	void        update_nav();
	bool        nav_key(SDL_Keycode key);
	std::string shown_text() const;
};
#endif
