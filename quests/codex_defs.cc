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
#include "codex_defs.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <istream>
#include <sstream>

const char* codex_kind_name(Codex_kind k) {
	switch (k) {
	case Codex_kind::monster:
		return "monster";
	case Codex_kind::book:
		return "book";
	case Codex_kind::lore:
		return "lore";
	}
	return "monster";
}

namespace {
	std::string trim(const std::string& s) {
		size_t a = 0;
		size_t b = s.size();
		while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) {
			a++;
		}
		while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
			b--;
		}
		return s.substr(a, b - a);
	}

	// Drop a '#' comment (\# keeps a literal '#').
	std::string strip_comment(const std::string& line) {
		std::string out;
		for (size_t i = 0; i < line.size(); i++) {
			if (line[i] == '\\' && i + 1 < line.size() && line[i + 1] == '#') {
				out += '#';
				i++;
			} else if (line[i] == '#') {
				break;
			} else {
				out += line[i];
			}
		}
		return out;
	}

	bool valid_id(const std::string& id) {
		return !id.empty() && std::all_of(id.begin(), id.end(), [](char c) {
			return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
		});
	}

	bool parse_int(const std::string& s, int& out) {
		if (s.empty()) {
			return false;
		}
		try {
			size_t     used = 0;
			const bool hex  = s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
			const long v    = std::stol(s, &used, hex ? 16 : 10);
			if (used != s.size() || v < 0 || v > INT_MAX) {
				return false;
			}
			out = static_cast<int>(v);
			return true;
		} catch (...) {
			return false;
		}
	}

	std::string lower(std::string s) {
		for (auto& c : s) {
			c = char(std::tolower(static_cast<unsigned char>(c)));
		}
		return s;
	}

	struct Field {
		std::string key;
		std::string value;
		int         line = 0;
	};

	// Turn a "<when>" into an expression for entry 'e'. Returns null and sets 'err' on a problem.
	std::shared_ptr<const Quest_expr> parse_when(const std::string& when_in, const Codex_entry& e, std::string& err) {
		const std::string when       = trim(when_in);
		const std::string low        = lower(when);
		std::string       text       = when;
		auto              need_shape = [&]() {
            if (e.shape < 0) {
                err = "'" + when + "' needs a shape: line (lore entries use an expression)";
                return false;
            }
            return true;
		};
		if (low == "known" || low == "always") {
			text = "1";
		} else if (low == "met") {
			if (!need_shape()) {
				return nullptr;
			}
			text = "met(" + std::to_string(e.shape) + ")";
		} else if (low == "opened") {
			if (!need_shape()) {
				return nullptr;
			}
			text = "opened(" + std::to_string(e.shape) + "," + std::to_string(e.frame) + "," + std::to_string(e.quality) + ")";
		} else if (low.compare(0, 7, "killed ") == 0) {
			if (!need_shape()) {
				return nullptr;
			}
			int n = 0;
			if (!parse_int(trim(when.substr(7)), n) || n < 1) {
				err = "killed needs a count of 1 or more";
				return nullptr;
			}
			text = "killed(" + std::to_string(e.shape) + ") >= " + std::to_string(n);
		}
		return Quest_expr::parse(text, err, true);
	}

	// Turn the fields of one block into an entry. Returns false and sets 'msg'/'line' on the first problem.
	bool build(const std::string& id, int eline, const std::vector<Field>& fields, Codex_entry& e, std::string& msg, int& line) {
		e              = Codex_entry();
		e.id           = id;
		e.line         = eline;
		bool have_kind = false;
		// First pass: the keys the tiers depend on.
		for (const Field& f : fields) {
			auto num = [&](int& dst, bool allow_any) {
				if (!parse_int(f.value, dst) && !(allow_any && f.value == "any")) {
					msg  = f.key + ": not a number";
					line = f.line;
					return false;
				}
				if (allow_any && f.value == "any") {
					dst = -359;
				}
				return true;
			};
			if (f.key == "kind") {
				const std::string k = lower(f.value);
				if (k == "monster") {
					e.kind = Codex_kind::monster;
				} else if (k == "book") {
					e.kind = Codex_kind::book;
				} else if (k == "lore") {
					e.kind = Codex_kind::lore;
				} else {
					msg  = "kind: expected monster, book or lore";
					line = f.line;
					return false;
				}
				have_kind = true;
			} else if (f.key == "shape") {
				if (!num(e.shape, false)) {
					return false;
				}
			} else if (f.key == "frame") {
				if (!num(e.frame, true)) {
					return false;
				}
			} else if (f.key == "quality") {
				if (!num(e.quality, true)) {
					return false;
				}
			} else if (f.key == "title") {
				e.title = f.value;
			} else if (f.key != "stats" && f.key != "tier") {
				msg  = "unknown field '" + f.key + "'";
				line = f.line;
				return false;
			}
		}
		if (!have_kind) {
			msg  = "missing kind:";
			line = eline;
			return false;
		}
		if (e.kind != Codex_kind::lore && e.shape < 0) {
			msg  = "a " + std::string(codex_kind_name(e.kind)) + " entry needs a shape:";
			line = eline;
			return false;
		}
		if (e.kind != Codex_kind::monster && e.title.empty()) {
			msg  = "a " + std::string(codex_kind_name(e.kind)) + " entry needs a title:";
			line = eline;
			return false;
		}
		for (const Field& f : fields) {
			std::string err;
			if (f.key == "stats") {
				if (e.kind != Codex_kind::monster) {
					msg  = "stats: only a monster has a stat line";
					line = f.line;
					return false;
				}
				e.stats = parse_when(f.value, e, err);
				if (!e.stats) {
					msg  = "stats: " + err;
					line = f.line;
					return false;
				}
			} else if (f.key == "tier") {
				const auto arrow = f.value.find("=>");
				if (arrow == std::string::npos) {
					msg  = "tier: expected '<when> => <text>'";
					line = f.line;
					return false;
				}
				Codex_tier t;
				t.when = parse_when(f.value.substr(0, arrow), e, err);
				if (!t.when) {
					msg  = "tier: " + err;
					line = f.line;
					return false;
				}
				t.text = trim(f.value.substr(arrow + 2));
				if (t.text.empty()) {
					msg  = "tier: no text after '=>'";
					line = f.line;
					return false;
				}
				e.tiers.push_back(std::move(t));
			}
		}
		if (e.tiers.empty()) {
			msg  = "no tier: line, so the entry could never show";
			line = eline;
			return false;
		}
		return true;
	}
}    // namespace

bool Codex_entry::resolve(Quest_world& world, std::vector<const std::string*>* texts, bool* stat_line) const {
	bool any = false;
	for (const Codex_tier& t : tiers) {
		if (t.when && t.when->truth(world)) {
			any = true;
			if (texts) {
				texts->push_back(&t.text);
			}
		}
	}
	if (stat_line) {
		*stat_line = any && stats && stats->truth(world);
	}
	return any;
}

const Codex_entry* Codex_defs::find(std::string_view id) const {
	for (const Codex_entry& e : list) {
		if (e.id == id) {
			return &e;
		}
	}
	return nullptr;
}

const Codex_entry* Codex_defs::find_monster(int shape) const {
	for (const Codex_entry& e : list) {
		if (e.kind == Codex_kind::monster && e.shape == shape) {
			return &e;
		}
	}
	return nullptr;
}

const Codex_entry* Codex_defs::find_book(int shape, int frame, int quality) const {
	const Codex_entry* any = nullptr;
	for (const Codex_entry& e : list) {
		if (e.kind != Codex_kind::book || e.shape != shape) {
			continue;
		}
		if ((e.frame == -359 || e.frame == frame) && (e.quality == -359 || e.quality == quality)) {
			// An exact key beats a wildcard.
			if (e.frame != -359 || e.quality != -359) {
				return &e;
			}
			any = &e;
		}
	}
	return any;
}

int Codex_defs::parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors) {
	std::istringstream in{std::string(text)};
	return parse(in, name, errors);
}

int Codex_defs::parse(std::istream& in, const std::string& name, std::vector<std::string>& errors) {
	int  added  = 0;
	auto report = [&](int line, const std::string& m) {
		errors.push_back(name + ":" + std::to_string(line) + ": " + m);
	};
	bool               in_block = false;
	bool               bad      = false;
	std::string        id;
	int                eline = 0;
	std::vector<Field> fields;
	auto               finish = [&]() {
        if (in_block && !bad) {
            Codex_entry e;
            std::string msg;
            int         line = 0;
            if (build(id, eline, fields, e, msg, line)) {
                auto it = std::find_if(list.begin(), list.end(), [&](const Codex_entry& o) {
                    return o.id == id;
                });
                if (it != list.end()) {
                    *it = std::move(e);
                } else {
                    list.push_back(std::move(e));
                }
                added++;
            } else {
                report(line, msg);
            }
        }
        in_block = false;
        bad      = false;
        fields.clear();
	};
	std::string raw;
	int         lineno = 0;
	bool        first  = true;
	while (std::getline(in, raw)) {
		lineno++;
		if (first) {
			first = false;
			if (raw.compare(0, 3, "\xEF\xBB\xBF") == 0) {
				raw.erase(0, 3);
			}
		}
		if (!raw.empty() && raw.back() == '\r') {
			raw.pop_back();
		}
		const bool  indented = !raw.empty() && (raw[0] == ' ' || raw[0] == '\t');
		std::string line     = trim(strip_comment(raw));
		if (line.empty()) {
			continue;
		}
		if (indented && line[0] == '+') {
			if (!in_block) {
				report(lineno, "continuation line outside an entry");
				continue;
			}
			if (bad) {
				continue;
			}
			if (fields.empty()) {
				report(lineno, "continuation line with nothing to continue");
				bad = true;
				continue;
			}
			const std::string more = trim(line.substr(1));
			if (!more.empty()) {
				std::string& v = fields.back().value;
				v += v.empty() ? "" : " ";
				v += more;
			}
			continue;
		}
		if (line.compare(0, 5, "entry") == 0 && (line.size() == 5 || std::isspace(static_cast<unsigned char>(line[5])))) {
			finish();
			in_block = true;
			eline    = lineno;
			id       = trim(line.substr(5));
			if (!valid_id(id)) {
				report(lineno, "bad entry id '" + id + "' (use a-z, 0-9, _)");
				bad = true;
			}
			continue;
		}
		const auto colon = line.find(':');
		if (colon == std::string::npos) {
			if (in_block && !bad) {
				report(lineno, "expected 'key: value'");
				bad = true;
			} else if (!in_block) {
				report(lineno, "text outside an entry");
			}
			continue;
		}
		Field f;
		f.key   = lower(trim(line.substr(0, colon)));
		f.value = trim(line.substr(colon + 1));
		f.line  = lineno;
		if (!in_block) {
			// File-level keys.
			if (f.key == "gold") {
				int n = 0;
				if (parse_int(f.value, n)) {
					gold = n;
				} else {
					report(lineno, "gold: not a number");
				}
			} else {
				report(lineno, "'" + f.key + "' outside an entry");
			}
			continue;
		}
		if (!bad) {
			fields.push_back(std::move(f));
		}
	}
	finish();
	return added;
}
