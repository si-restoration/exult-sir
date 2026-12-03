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
/*
 *  Unit test for the text passes of the themed reading window (run by make check): game markup to
 *  UTF-8, reflow into columns, pages, and the reading position kept across a reflow. No game is needed.
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "Mui_book_layout.h"

#include <cstdio>
#include <cstring>
using namespace Book_layout;
static int failures = 0;
#define CHECK(cond)                                                    \
	do {                                                               \
		if (!(cond)) {                                                 \
			std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                                \
		}                                                              \
	} while (0)
static const Byte_to_unicode latin1 = [](uint8 c) {
	return uint32(c);
};

static std::string plain_of(const char* s) {
	return to_plain(s, std::strlen(s), latin1);
}

// Words of at most width characters, one character per pixel.
static const Wrap fixed_wrap = [](const std::string& para, int width) {
	std::vector<std::string> out;
	std::string              line;
	size_t                   at = 0;
	while (at < para.size()) {
		size_t end = para.find(' ', at);
		if (end == std::string::npos) {
			end = para.size();
		}
		const std::string word = para.substr(at, end - at);
		if (!line.empty() && int(line.size() + 1 + word.size()) > width) {
			out.push_back(line);
			line.clear();
		}
		line += (line.empty() ? "" : " ") + word;
		at = end + 1;
	}
	if (!line.empty()) {
		out.push_back(line);
	}
	return out;
};

static std::string words(int n) {
	std::string s;
	for (int i = 0; i < n; i++) {
		s += (i ? " " : "") + std::string("word") + std::to_string(i);
	}
	return s;
}

int main() {
	// Markup.
	CHECK(plain_of("").empty());
	CHECK(plain_of("One~Two") == "One\nTwo");
	CHECK(plain_of("One~~Two") == "One\n\nTwo");
	CHECK(plain_of("One~~~~Two") == "One\n\nTwo");    // One blank line at most.
	CHECK(plain_of("One*Two") == "One\n\nTwo");       // A page end is a blank line.
	CHECK(plain_of("~~One") == "One");                // No leading blank.
	CHECK(plain_of("One~~") == "One");                // No trailing blank.
	CHECK(plain_of("say @hi@") == "say \"hi\"");
	CHECK(plain_of("a\tb\r\nc") == "a b c");
	CHECK(plain_of("One~ Two") == "One\nTwo");    // No space at the start of a line.
	CHECK(plain_of("One   Two") == "One Two");
	CHECK(plain_of("caf\xe9") == "caf\xc3\xa9");    // A font byte becomes UTF-8.
	CHECK(plain_of("a\x01").size() >= 2);           // A control byte maps, nothing crashes.
	CHECK(to_plain(nullptr, 5, latin1).empty());
	{
		const char bad[] = {char(0xff), char(0xfe), 'x', 0, 'y'};
		CHECK(to_plain(bad, sizeof bad, latin1).find('y') == std::string::npos);    // A NUL ends the text.
	}
	// Flow: lines fit, offsets rise and point at the line's text.
	{
		const std::string p     = plain_of("Alpha beta gamma delta epsilon~~Zeta eta theta");
		const auto        lines = flow(p, 12, fixed_wrap);
		size_t            last  = 0;
		bool              ok    = !lines.empty();
		bool              blank = false;
		for (const auto& l : lines) {
			ok    = ok && int(l.text.size()) <= 12 && l.offset >= last;
			ok    = ok && (l.text.empty() || p.compare(l.offset, l.text.size(), l.text) == 0);
			last  = l.offset;
			blank = blank || l.text.empty();
		}
		CHECK(ok);
		CHECK(blank);
	}
	CHECK(flow("", 10, fixed_wrap).empty());
	// A word wider than the column still gets a line.
	CHECK(flow("abcdefghijklmnop", 4, fixed_wrap).size() == 1);
	// Pages.
	{
		std::vector<Line> lines;
		for (int i = 0; i < 25; i++) {
			lines.push_back({i % 7 == 6 ? std::string() : "l" + std::to_string(i), size_t(i * 10)});
		}
		const auto starts = page_starts(lines, 6);
		CHECK(starts.size() >= 4);
		CHECK(starts[0] == 0);
		bool ok = true;
		for (size_t i = 0; i < starts.size(); i++) {
			ok = ok && !lines[starts[i]].text.empty() && (i == 0 || starts[i] > starts[i - 1]);
		}
		CHECK(ok);
		CHECK(page_of(starts, lines, 0) == 0);
		CHECK(page_of(starts, lines, lines[starts[2]].offset) == 2);
		CHECK(page_of(starts, lines, lines[starts[2]].offset + 3) == 2);
		CHECK(page_of(starts, lines, 100000) == int(starts.size()) - 1);
		CHECK(page_text(lines, starts, 0).find("l0\nl1") == 0);
		CHECK(page_text(lines, starts, 99).empty());
		CHECK(page_text(lines, starts, -1).empty());
		CHECK(page_starts(lines, 0).size() > 1);    // Zero lines a page acts as one.
		CHECK(page_starts({}, 5) == std::vector<size_t>{0});
	}
	// The reading position survives a reflow: the page of the first line that showed still holds it.
	{
		const std::string p      = words(400);
		const auto        wide   = flow(p, 60, fixed_wrap);
		const auto        narrow = flow(p, 25, fixed_wrap);
		const auto        s_wide = page_starts(wide, 10);
		const auto        s_nar  = page_starts(narrow, 10);
		CHECK(s_nar.size() > s_wide.size());
		const size_t anchor = wide[s_wide[2]].offset;
		const int    pg     = page_of(s_nar, narrow, anchor);
		const size_t first  = narrow[s_nar[size_t(pg)]].offset;
		const size_t next   = size_t(pg) + 1 < s_nar.size() ? narrow[s_nar[size_t(pg) + 1]].offset : p.size();
		CHECK(first <= anchor && anchor < next);
	}
	// A large text flows and pages without trouble.
	{
		std::string big;
		for (int i = 0; i < 4000; i++) {
			big += "In the days after the Banes were bound the Order kept its records in many hands~~";
		}
		const std::string p     = to_plain(big.data(), big.size(), latin1);
		const auto        lines = flow(p, 40, fixed_wrap);
		CHECK(lines.size() > 4000);
		const auto starts = page_starts(lines, 20);
		CHECK(starts.size() > 100);
		CHECK(page_of(starts, lines, p.size()) == int(starts.size()) - 1);
	}
	// Pages and size.
	CHECK(!use_two_pages(1, 5000, 20));
	CHECK(use_two_pages(2, 100, 20));
	CHECK(use_two_pages(0, 20 * two_page_em, 20));
	CHECK(!use_two_pages(0, 20 * two_page_em - 1, 20));
	CHECK(text_factor("small") < text_factor("normal") && text_factor("normal") < text_factor("large"));
	CHECK(text_factor("") == 1.0f && text_factor("bogus") == 1.0f);
	if (failures == 0) {
		std::printf("mui_book_layout_test: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
