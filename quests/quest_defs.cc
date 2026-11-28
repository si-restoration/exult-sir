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
#include "quest_defs.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <istream>
#include <sstream>

const char* quest_status_name(Quest_status s) {
	switch (s) {
	case Quest_status::known:
		return "known";
	case Quest_status::started:
		return "started";
	case Quest_status::completed:
		return "completed";
	case Quest_status::failed:
		return "failed";
	default:
		return "unknown";
	}
}

bool quest_status_from_name(std::string_view name, Quest_status& out) {
	for (Quest_status s : {Quest_status::known, Quest_status::started, Quest_status::completed, Quest_status::failed}) {
		if (name == quest_status_name(s)) {
			out = s;
			return true;
		}
	}
	return false;
}

const std::string& Quest_def::text_for(Quest_status s) const {
	static const std::string none;
	switch (s) {
	case Quest_status::known:
		return text_known;
	case Quest_status::started:
		return !text_started.empty() ? text_started : text_known;
	case Quest_status::completed:
		return !text_completed.empty() ? text_completed : text_for(Quest_status::started);
	case Quest_status::failed:
		return !text_failed.empty() ? text_failed : text_for(Quest_status::started);
	default:
		return none;
	}
}

int Quest_def::current_step(Quest_world& world) const {
	int cur = -1;
	for (size_t i = 0; i < steps.size(); i++) {
		if (steps[i].when && steps[i].when->truth(world)) {
			cur = static_cast<int>(i);
		}
	}
	return cur;
}

const Quest_def* Quest_defs::find(std::string_view id) const {
	for (const Quest_def& q : list) {
		if (q.id == id) {
			return &q;
		}
	}
	return nullptr;
}

namespace {
	std::string trim(std::string_view s) {
		size_t a = 0;
		size_t b = s.size();
		while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) {
			a++;
		}
		while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
			b--;
		}
		return std::string(s.substr(a, b - a));
	}

	// Remove a '#' comment. "\#" is a literal '#'.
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
			size_t used = 0;
			// Decimal, or hex with 0x (never octal, as in the expressions).
			const bool hex = s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
			long       v   = std::stol(s, &used, hex ? 16 : 10);
			if (used != s.size() || v < 0 || v > INT_MAX) {
				return false;
			}
			out = static_cast<int>(v);
			return true;
		} catch (...) {
			return false;
		}
	}

	struct Field {
		std::string key;
		std::string value;
		int         line = 0;
	};

	// Turn the fields of one block into a Quest_def. Returns false and sets
	// 'msg'/'line' on the first problem.
	bool build(const std::string& id, int qline, const std::vector<Field>& fields, Quest_def& q, std::string& msg, int& line) {
		q      = Quest_def();
		q.id   = id;
		q.line = qline;
		std::vector<std::string> seen;
		auto                     cond = [&](const Field& f, std::shared_ptr<const Quest_expr>& dst) {
            std::string e;
            dst = Quest_expr::parse(f.value, e);
            if (!dst) {
                msg  = f.key + ": " + e;
                line = f.line;
                return false;
            }
            return true;
		};
		for (const Field& f : fields) {
			if (f.key != "step") {
				if (std::find(seen.begin(), seen.end(), f.key) != seen.end()) {
					msg  = "duplicate '" + f.key + "'";
					line = f.line;
					return false;
				}
				seen.push_back(f.key);
			}
			bool ok = true;
			if (f.key == "title") {
				q.title = f.value;
			} else if (f.key == "giver") {
				if (!parse_int(f.value, q.giver)) {
					msg  = "giver: expected an NPC number";
					line = f.line;
					return false;
				}
			} else if (f.key == "region") {
				q.region = f.value;
			} else if (f.key == "kind") {
				if (f.value != "main" && f.value != "side") {
					msg  = "kind: expected main or side";
					line = f.line;
					return false;
				}
				q.main = f.value == "main";
			} else if (f.key == "heard") {
				ok = cond(f, q.heard);
			} else if (f.key == "started") {
				ok = cond(f, q.started);
			} else if (f.key == "completed") {
				ok = cond(f, q.completed);
			} else if (f.key == "failed") {
				ok = cond(f, q.failed);
			} else if (f.key == "text.known") {
				q.text_known = f.value;
			} else if (f.key == "text.started") {
				q.text_started = f.value;
			} else if (f.key == "text.completed") {
				q.text_completed = f.value;
			} else if (f.key == "text.failed") {
				q.text_failed = f.value;
			} else if (f.key == "final.completed") {
				q.final_completed = f.value;
			} else if (f.key == "final.failed") {
				q.final_failed = f.value;
			} else if (f.key == "step") {
				const size_t arrow = f.value.find("=>");
				if (arrow == std::string::npos) {
					msg  = "step: expected 'expression => text'";
					line = f.line;
					return false;
				}
				Quest_step  st;
				std::string e;
				st.when = Quest_expr::parse(f.value.substr(0, arrow), e);
				if (!st.when) {
					msg  = "step: " + e;
					line = f.line;
					return false;
				}
				st.text = trim(f.value.substr(arrow + 2));
				q.steps.push_back(std::move(st));
			} else {
				msg  = "unknown key '" + f.key + "'";
				line = f.line;
				return false;
			}
			if (!ok) {
				return false;
			}
		}
		if (q.title.empty()) {
			msg  = "quest '" + id + "' has no title";
			line = qline;
			return false;
		}
		return true;
	}
}    // namespace

int Quest_defs::parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors) {
	std::istringstream in{std::string(text)};
	return parse(in, name, errors);
}

int Quest_defs::parse(std::istream& in, const std::string& name, std::vector<std::string>& errors) {
	int  added  = 0;
	auto report = [&](int line, const std::string& m) {
		errors.push_back(name + ":" + std::to_string(line) + ": " + m);
	};
	// State of the block being read.
	bool               in_block = false;    // A quest header was seen.
	bool               bad      = false;    // This block has an error already; skip the rest of it.
	std::string        id;
	int                qline = 0;
	std::vector<Field> fields;
	auto               finish = [&]() {
        if (in_block && !bad) {
            Quest_def   q;
            std::string msg;
            int         line = 0;
            if (build(id, qline, fields, q, msg, line)) {
                auto it = std::find_if(list.begin(), list.end(), [&](const Quest_def& o) {
                    return o.id == id;
                });
                if (it != list.end()) {
                    *it = std::move(q);
                } else {
                    list.push_back(std::move(q));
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
		// Continuation: indented, starts with '+'.
		if (indented && line[0] == '+') {
			if (!in_block || bad) {
				if (!in_block) {
					report(lineno, "continuation line outside a quest");
				}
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
		// "quest <id>" starts a block.
		if (line.compare(0, 5, "quest") == 0 && (line.size() == 5 || std::isspace(static_cast<unsigned char>(line[5])))) {
			finish();
			in_block = true;
			qline    = lineno;
			id       = trim(line.substr(5));
			if (!valid_id(id)) {
				report(lineno, "bad quest id '" + id + "' (use a-z, 0-9, _)");
				bad = true;
			}
			continue;
		}
		if (!in_block) {
			report(lineno, "expected 'quest <id>'");
			continue;
		}
		if (bad) {
			continue;
		}
		const size_t colon = line.find(':');
		if (colon == std::string::npos) {
			report(lineno, "expected 'key: value'");
			bad = true;
			continue;
		}
		Field f;
		f.key = trim(line.substr(0, colon));
		for (char& c : f.key) {
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
		f.value = trim(line.substr(colon + 1));
		f.line  = lineno;
		fields.push_back(std::move(f));
	}
	finish();
	return added;
}
