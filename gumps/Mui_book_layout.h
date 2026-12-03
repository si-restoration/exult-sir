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
#ifndef MUI_BOOK_LAYOUT_H
#define MUI_BOOK_LAYOUT_H
#include "common_types.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

/*
 *  The text passes of the themed reading window (docs/readable_books.md).
 *  Self-contained: strings in, strings out, no game state and no drawing, so
 *  the unit test (make check) links only this file and Mui_ttf.cc, and the
 *  passes can later run on another core.
 */
namespace Book_layout {
	// Maps a game font byte to a Unicode code point (Font_map::to_unicode).
	using Byte_to_unicode = std::function<uint32(uint8)>;
	// Breaks one paragraph into lines no wider than the pixel width.
	using Wrap = std::function<std::vector<std::string>(const std::string&, int)>;
	/*
	 *  A book's text as the usecode stored it (bytes of the game font, '~'
	 *  ends a line, '*' ends a page) to UTF-8 for reflow. A line end is '\n',
	 *  a page end is a blank line, '@' is a double quote, tabs and carriage
	 *  returns are spaces, a space at the start of a line goes, and no more
	 *  than one blank line in a row is kept. No leading or trailing blank.
	 */
	std::string to_plain(const char* game_text, size_t len, const Byte_to_unicode& map);

	struct Line {
		std::string text;          // Empty: a blank line.
		size_t      offset = 0;    // Byte offset in the plain text of the first character.
	};

	// Lay the plain text out in columns of width pixels.
	std::vector<Line> flow(const std::string& plain, int width, const Wrap& wrap);
	// The index of the first line of each page when a page holds per_page lines;
	// a page never starts with a blank line. Always at least one page.
	std::vector<size_t> page_starts(const std::vector<Line>& lines, int per_page);
	// The page that holds the text at a byte offset of the plain text.
	int page_of(const std::vector<size_t>& starts, const std::vector<Line>& lines, size_t offset);
	// The text of one page (lines joined with '\n', no trailing newline).
	std::string page_text(const std::vector<Line>& lines, const std::vector<size_t>& starts, int page);
	// Page choice: 0 auto, 1 one page, 2 two pages (config books/pages as 0..2).
	// Auto picks two when the body is at least two_page_em text sizes wide.
	constexpr int two_page_em = 38;
	bool          use_two_pages(int mode, int body_w, int px);
	// Turn the text size choice into a factor: small 0.85, normal 1, large 1.3.
	float text_factor(const std::string& size);
}    // namespace Book_layout
#endif
