/*
Copyright (C) 2000-2025 The Exult Team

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

#ifndef TEXT_GUMP_H
#define TEXT_GUMP_H

#include "Gump.h"

#include <string>

/*
 *  A text gump is the base class for books and scrolls.
 */
class Text_gump : public Gump {
protected:
	char* text;         // The text.
	int   textlen;      // Length of text.
	int   curtop;       // Offset of top of current page.
	int   curend;       // Offset past end of current page(s).
	int   font;         // The shape in fonts.vga to use
	bool  from_help;    // Text is from help system
	// Themed reading window (docs/readable_books.md). Off unless Usecode_internal::set_book turns it on.
	bool        themed_view = false;
	bool        custom_art  = false;    // Created with a gump shape of its own (book_mode_ex).
	int         themed_from = 0;        // Text before this offset was already read in the themed window.
	std::string title;                  // Shown in the themed title bar; empty: "Book" or "Scroll".

public:
	Text_gump(int shapenum, int fnt = 4)
			: Gump(nullptr, shapenum), text(nullptr), textlen(0), curtop(0), curend(0), font(fnt), from_help(false) {}

	~Text_gump() override;

	void set_from_help(bool val) {
		from_help = val;
	}

	void add_text(const char* str);    // Append text.
	int  paint_page(const TileRect& box, int start);
	// Next page of book/scroll.
	int show_next_page();

	// Themed reading window. The text buffer stays here, so every usecode path is unchanged.
	virtual bool is_themed_view() const {
		return themed_view;
	}

	virtual bool is_scroll() const {
		return false;
	}

	// True for a book or scroll the themed window may replace: the readable font (4) and the stock art.
	bool can_theme() const {
		return font == 4 && !custom_art && !from_help;
	}

	void set_themed_view(bool on) {
		themed_view = on;
	}

	const char* get_text() const {
		return text ? text : "";
	}

	int get_text_len() const {
		return textlen;
	}

	int get_themed_from() const {
		return themed_from;
	}

	// The themed window showed everything added so far.
	void mark_themed_read() {
		themed_from = textlen;
	}

	void set_title(const std::string& t) {
		title = t;
	}

	const std::string& get_title() const {
		return title;
	}

	// The sound of turning a page in the themed window (stock has none; a sound_map rule may add one).
	void play_page_turn(int dir);

protected:
	bool begin_layer_paint(int drawx, int drawy, int& ox, int& oy, int& w, int& h, Image_buffer8*& prev_target);

	void end_layer_paint(int w, int h, Image_buffer8* prev_target);
	// Above normal/hud gumps, below modal gumps.
	constexpr static int text_gump_layer_z = (1 << 18) + (1 << 16) + 1;
};
#endif
