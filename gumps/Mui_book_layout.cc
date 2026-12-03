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
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "Mui_book_layout.h"

#include "Mui_ttf.h"

#include <algorithm>

namespace Book_layout {
	namespace {
		// Newlines at the end of out.
		size_t trailing_newlines(const std::string& out) {
			size_t n = 0;
			while (n < out.size() && out[out.size() - 1 - n] == '\n') {
				n++;
			}
			return n;
		}

		// Make sure out ends in at least `want` (1 or 2) newlines, never more than 2 in a row.
		void end_line(std::string& out, size_t want) {
			if (out.empty()) {
				return;    // Nothing before it: no leading blank lines.
			}
			// A space before the break is not wanted.
			while (!out.empty() && out.back() == ' ') {
				out.pop_back();
			}
			for (size_t n = trailing_newlines(out); n < want; n++) {
				out += '\n';
			}
		}
	}    // namespace

	std::string to_plain(const char* game_text, size_t len, const Byte_to_unicode& map) {
		std::string out;
		if (!game_text) {
			return out;
		}
		out.reserve(len);
		for (size_t i = 0; i < len; i++) {
			const auto c = static_cast<uint8>(game_text[i]);
			if (c == 0) {
				break;
			}
			if (c == '~') {
				end_line(out, 1);
				// "~~" is a blank line: the second one adds it.
				if (trailing_newlines(out) < 2 && i + 1 < len && game_text[i + 1] == '~') {
					i++;
					end_line(out, 2);
				}
			} else if (c == '*') {
				end_line(out, 2);
			} else if (c == '\r' || c == '\n' || c == '\t') {
				if (!out.empty() && out.back() != ' ' && out.back() != '\n') {
					out += ' ';
				}
			} else if (c == ' ') {
				// No space at the start of a line, and one at a time.
				if (!out.empty() && out.back() != ' ' && out.back() != '\n') {
					out += ' ';
				}
			} else if (c == '@') {
				out += '"';
			} else if (c > ' ' && c < 127) {
				out += static_cast<char>(c);
			} else if (c >= 127 || c < ' ') {
				Mui_utf8::append(out, map ? map(c) : c);
			}
		}
		// No blank lines or spaces at the end.
		while (!out.empty() && (out.back() == '\n' || out.back() == ' ')) {
			out.pop_back();
		}
		return out;
	}

	std::vector<Line> flow(const std::string& plain, int width, const Wrap& wrap) {
		std::vector<Line> lines;
		size_t            at = 0;
		while (at <= plain.size()) {
			size_t end = plain.find('\n', at);
			if (end == std::string::npos) {
				end = plain.size();
			}
			const std::string para = plain.substr(at, end - at);
			if (para.empty()) {
				if (!plain.empty()) {
					lines.push_back({std::string(), at});
				}
			} else {
				size_t cursor = 0;
				for (auto& text : wrap(para, std::max(1, width))) {
					const size_t found = para.find(text, cursor);
					const size_t where = found == std::string::npos ? cursor : found;
					cursor             = std::min(para.size(), where + text.size());
					lines.push_back({std::move(text), at + where});
				}
			}
			if (end >= plain.size()) {
				break;
			}
			at = end + 1;
		}
		return lines;
	}

	std::vector<size_t> page_starts(const std::vector<Line>& lines, int per_page) {
		std::vector<size_t> starts{0};
		const size_t        step = static_cast<size_t>(std::max(1, per_page));
		size_t              at   = 0;
		while (at + step < lines.size()) {
			at += step;
			// A page does not open on a blank line.
			while (at < lines.size() && lines[at].text.empty()) {
				at++;
			}
			if (at >= lines.size()) {
				break;
			}
			starts.push_back(at);
		}
		return starts;
	}

	int page_of(const std::vector<size_t>& starts, const std::vector<Line>& lines, size_t offset) {
		int page = 0;
		for (size_t i = 0; i < starts.size(); i++) {
			if (starts[i] < lines.size() && lines[starts[i]].offset <= offset) {
				page = static_cast<int>(i);
			}
		}
		return page;
	}

	std::string page_text(const std::vector<Line>& lines, const std::vector<size_t>& starts, int page) {
		std::string out;
		if (page < 0 || static_cast<size_t>(page) >= starts.size()) {
			return out;
		}
		const size_t from = starts[static_cast<size_t>(page)];
		const size_t to   = static_cast<size_t>(page) + 1 < starts.size() ? starts[static_cast<size_t>(page) + 1] : lines.size();
		for (size_t i = from; i < to && i < lines.size(); i++) {
			if (i > from) {
				out += '\n';
			}
			out += lines[i].text;
		}
		while (!out.empty() && out.back() == '\n') {
			out.pop_back();
		}
		return out;
	}

	bool use_two_pages(int mode, int body_w, int px) {
		if (mode == 1) {
			return false;
		}
		if (mode == 2) {
			return true;
		}
		return body_w >= px * two_page_em;
	}

	float text_factor(const std::string& size) {
		return size == "small" ? 0.85f : size == "large" ? 1.3f : 1.0f;
	}
}    // namespace Book_layout
