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
#include "quest_expr.h"

#include <cctype>
#include <climits>
#include <utility>
#include <vector>
enum class Qop {
	num,
	call,
	not_,
	and_,
	or_,
	eq,
	ne,
	lt,
	le,
	gt,
	ge
};
enum class Qfn {
	flag,
	npcflag,
	have,
	static_int,
	killed,
	met,
	opened
};

struct Quest_expr_node {
	Qop                                           op  = Qop::num;
	Qfn                                           fn  = Qfn::flag;
	int                                           val = 0;
	std::vector<std::unique_ptr<Quest_expr_node>> kids;
};

namespace {
	using Node_ptr          = std::unique_ptr<Quest_expr_node>;
	constexpr int max_depth = 64;    // Nesting limit, so a hostile file cannot overflow the stack.
	enum class Tok {
		end,
		num,
		ident,
		lparen,
		rparen,
		comma,
		op_not,
		op_and,
		op_or,
		op_eq,
		op_ne,
		op_lt,
		op_le,
		op_gt,
		op_ge,
		bad
	};

	struct Token {
		Tok         kind = Tok::end;
		int         num  = 0;
		std::string text;
	};

	class Parser {
		std::string_view src;
		size_t           pos = 0;
		Token            cur;
		int              depth = 0;
		std::string      err;
		bool             codex = false;    // killed(), met() and opened() are allowed.

		void fail(const std::string& m) {
			if (err.empty()) {
				err = m;
			}
		}

		static std::string lower(std::string s) {
			for (char& c : s) {
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
			return s;
		}

		void next() {
			while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos]))) {
				pos++;
			}
			cur = Token();
			if (pos >= src.size()) {
				return;
			}
			const char c = src[pos];
			const char d = pos + 1 < src.size() ? src[pos + 1] : '\0';
			if (std::isdigit(static_cast<unsigned char>(c))) {
				size_t   end  = pos;
				unsigned base = 10;
				if (c == '0' && (d == 'x' || d == 'X')) {
					base = 16;
					end  = pos + 2;
				}
				const size_t first = end;
				long long    v     = 0;
				while (end < src.size() && std::isxdigit(static_cast<unsigned char>(src[end]))) {
					const char ch = src[end];
					int        dv = std::isdigit(static_cast<unsigned char>(ch)) ? ch - '0'
																				 : std::tolower(static_cast<unsigned char>(ch)) - 'a' + 10;
					if (static_cast<unsigned>(dv) >= base) {
						break;
					}
					v = v * base + dv;
					if (v > INT_MAX) {
						fail("integer too large");
						cur.kind = Tok::bad;
						return;
					}
					end++;
				}
				if (end == first || (end < src.size() && (std::isalnum(static_cast<unsigned char>(src[end])) || src[end] == '_'))) {
					fail("bad number '" + std::string(src.substr(pos, end - pos + 1)) + "'");
					cur.kind = Tok::bad;
					return;
				}
				cur.kind = Tok::num;
				cur.num  = static_cast<int>(v);
				pos      = end;
				return;
			}
			if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
				size_t end = pos;
				while (end < src.size() && (std::isalnum(static_cast<unsigned char>(src[end])) || src[end] == '_')) {
					end++;
				}
				cur.text = lower(std::string(src.substr(pos, end - pos)));
				pos      = end;
				if (cur.text == "not") {
					cur.kind = Tok::op_not;
				} else if (cur.text == "and") {
					cur.kind = Tok::op_and;
				} else if (cur.text == "or") {
					cur.kind = Tok::op_or;
				} else {
					cur.kind = Tok::ident;
				}
				return;
			}
			auto two = [&](Tok k) {
				cur.kind = k;
				pos += 2;
			};
			auto one = [&](Tok k) {
				cur.kind = k;
				pos += 1;
			};
			switch (c) {
			case '(':
				one(Tok::lparen);
				return;
			case ')':
				one(Tok::rparen);
				return;
			case ',':
				one(Tok::comma);
				return;
			case '!':
				d == '=' ? two(Tok::op_ne) : one(Tok::op_not);
				return;
			case '&':
				if (d == '&') {
					two(Tok::op_and);
					return;
				}
				break;
			case '|':
				if (d == '|') {
					two(Tok::op_or);
					return;
				}
				break;
			case '=':
				if (d == '=') {
					two(Tok::op_eq);
					return;
				}
				break;
			case '<':
				d == '=' ? two(Tok::op_le) : one(Tok::op_lt);
				return;
			case '>':
				d == '=' ? two(Tok::op_ge) : one(Tok::op_gt);
				return;
			case '-':
				// Handled in primary(); lexed as a bad token here with a marker.
				cur.kind = Tok::bad;
				cur.text = "-";
				pos++;
				return;
			default:
				break;
			}
			fail(std::string("unexpected character '") + c + "'");
			cur.kind = Tok::bad;
		}

		static Node_ptr make(Qop op, Node_ptr a = nullptr, Node_ptr b = nullptr) {
			auto n = std::make_unique<Quest_expr_node>();
			n->op  = op;
			if (a) {
				n->kids.push_back(std::move(a));
			}
			if (b) {
				n->kids.push_back(std::move(b));
			}
			return n;
		}

		Node_ptr parse_or() {
			Node_ptr l = parse_and();
			while (l && cur.kind == Tok::op_or) {
				next();
				Node_ptr r = parse_and();
				if (!r) {
					return nullptr;
				}
				l = make(Qop::or_, std::move(l), std::move(r));
			}
			return l;
		}

		Node_ptr parse_and() {
			Node_ptr l = parse_not();
			while (l && cur.kind == Tok::op_and) {
				next();
				Node_ptr r = parse_not();
				if (!r) {
					return nullptr;
				}
				l = make(Qop::and_, std::move(l), std::move(r));
			}
			return l;
		}

		Node_ptr parse_not() {
			if (cur.kind == Tok::op_not) {
				if (++depth > max_depth) {
					fail("expression nested too deeply");
					return nullptr;
				}
				next();
				Node_ptr e = parse_not();
				depth--;
				return e ? make(Qop::not_, std::move(e)) : nullptr;
			}
			return parse_compare();
		}

		Node_ptr parse_compare() {
			Node_ptr l = parse_primary();
			while (l) {
				Qop op;
				switch (cur.kind) {
				case Tok::op_eq:
					op = Qop::eq;
					break;
				case Tok::op_ne:
					op = Qop::ne;
					break;
				case Tok::op_lt:
					op = Qop::lt;
					break;
				case Tok::op_le:
					op = Qop::le;
					break;
				case Tok::op_gt:
					op = Qop::gt;
					break;
				case Tok::op_ge:
					op = Qop::ge;
					break;
				default:
					return l;
				}
				next();
				Node_ptr r = parse_primary();
				if (!r) {
					return nullptr;
				}
				l = make(op, std::move(l), std::move(r));
			}
			return l;
		}

		bool expect(Tok k, const char* what) {
			if (cur.kind != k) {
				fail(std::string("expected ") + what);
				return false;
			}
			next();
			return true;
		}

		Node_ptr parse_primary() {
			if (cur.kind == Tok::num) {
				auto n = make(Qop::num);
				n->val = cur.num;
				next();
				return n;
			}
			if (cur.kind == Tok::bad && cur.text == "-") {
				next();
				if (cur.kind != Tok::num) {
					fail("expected a number after '-'");
					return nullptr;
				}
				auto n = make(Qop::num);
				n->val = -cur.num;
				next();
				return n;
			}
			if (cur.kind == Tok::lparen) {
				if (++depth > max_depth) {
					fail("expression nested too deeply");
					return nullptr;
				}
				next();
				Node_ptr e = parse_or();
				depth--;
				if (!e || !expect(Tok::rparen, "')'")) {
					return nullptr;
				}
				return e;
			}
			if (cur.kind == Tok::ident) {
				return parse_call();
			}
			if (cur.kind == Tok::end) {
				fail("unexpected end of expression");
			} else if (cur.kind != Tok::bad) {
				fail("unexpected token");
			}
			return nullptr;
		}

		Node_ptr parse_call() {
			const std::string name = cur.text;
			Qfn               fn;
			size_t            lo, hi;
			if (name == "flag") {
				fn = Qfn::flag;
				lo = hi = 1;
			} else if (name == "npcflag") {
				fn = Qfn::npcflag;
				lo = hi = 2;
			} else if (name == "have") {
				fn = Qfn::have;
				lo = 1;
				hi = 3;
			} else if (name == "static") {
				fn = Qfn::static_int;
				lo = hi = 1;
			} else if (codex && name == "killed") {
				fn = Qfn::killed;
				lo = hi = 1;
			} else if (codex && name == "met") {
				fn = Qfn::met;
				lo = hi = 1;
			} else if (codex && name == "opened") {
				fn = Qfn::opened;
				lo = 1;
				hi = 3;
			} else {
				fail("unknown function '" + name + "'");
				return nullptr;
			}
			next();
			if (!expect(Tok::lparen, "'(' after function name")) {
				return nullptr;
			}
			auto call = make(Qop::call);
			call->fn  = fn;
			if (++depth > max_depth) {
				fail("expression nested too deeply");
				return nullptr;
			}
			while (true) {
				Node_ptr a = parse_or();
				if (!a) {
					return nullptr;
				}
				call->kids.push_back(std::move(a));
				if (cur.kind == Tok::comma) {
					next();
					continue;
				}
				break;
			}
			depth--;
			if (!expect(Tok::rparen, "')' or ','")) {
				return nullptr;
			}
			if (call->kids.size() < lo || call->kids.size() > hi) {
				fail("wrong number of arguments to " + name + "()");
				return nullptr;
			}
			return call;
		}

	public:
		explicit Parser(std::string_view s, bool codex_calls = false) : src(s), codex(codex_calls) {}

		Node_ptr run(std::string& error) {
			next();
			Node_ptr e;
			if (err.empty()) {
				e = parse_or();
			}
			if (e && err.empty() && cur.kind != Tok::end) {
				fail("unexpected text after expression");
			}
			if (!err.empty()) {
				e = nullptr;
			}
			if (!e) {
				error = err.empty() ? "malformed expression" : err;
			}
			return e;
		}
	};

	int eval_node(const Quest_expr_node& n, Quest_world& w) {
		switch (n.op) {
		case Qop::num:
			return n.val;
		case Qop::not_:
			return eval_node(*n.kids[0], w) == 0 ? 1 : 0;
		case Qop::and_:
			return (eval_node(*n.kids[0], w) != 0 && eval_node(*n.kids[1], w) != 0) ? 1 : 0;
		case Qop::or_:
			return (eval_node(*n.kids[0], w) != 0 || eval_node(*n.kids[1], w) != 0) ? 1 : 0;
		case Qop::call: {
			int a[3] = {-359, -359, -359};
			for (size_t i = 0; i < n.kids.size(); i++) {
				a[i] = eval_node(*n.kids[i], w);
			}
			switch (n.fn) {
			case Qfn::flag:
				return w.flag(a[0]);
			case Qfn::npcflag:
				return w.npcflag(a[0], a[1]);
			case Qfn::have:
				return w.have(a[0], a[1], a[2]);
			case Qfn::static_int:
				return w.static_int(a[0]);
			case Qfn::killed:
				return w.killed(a[0]);
			case Qfn::met:
				return w.met(a[0]);
			case Qfn::opened:
				return w.opened(a[0], a[1], a[2]);
			}
			return 0;
		}
		default:
			break;
		}
		const int l = eval_node(*n.kids[0], w);
		const int r = eval_node(*n.kids[1], w);
		switch (n.op) {
		case Qop::eq:
			return l == r;
		case Qop::ne:
			return l != r;
		case Qop::lt:
			return l < r;
		case Qop::le:
			return l <= r;
		case Qop::gt:
			return l > r;
		case Qop::ge:
			return l >= r;
		default:
			return 0;
		}
	}
}    // namespace

Quest_expr::Quest_expr()  = default;
Quest_expr::~Quest_expr() = default;

std::shared_ptr<const Quest_expr> Quest_expr::parse(std::string_view text, std::string& error, bool codex_calls) {
	Parser   p(text, codex_calls);
	Node_ptr root = p.run(error);
	if (!root) {
		return nullptr;
	}
	std::shared_ptr<Quest_expr> e(new Quest_expr());
	e->root = std::move(root);
	return e;
}

int Quest_expr::eval(Quest_world& world) const {
	return root ? eval_node(*root, world) : 0;
}
