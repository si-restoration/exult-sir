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
 *  Unit test for Mui_ttf (run by make check): metrics of the bundled faces,
 *  UTF-8 decoding, the missing glyph box, cache limits and malformed font
 *  files. Run it under ASan + UBSan as well; the malformed cases are the
 *  point of that run.
 *    mui_ttf_test [folder with ui_sans.ttf ui_sans_bold.ttf ui_serif.ttf ui_serif_bold.ttf]
 */

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "Mui_ttf.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#ifndef MUI_TTF_TEST_DIR
#	define MUI_TTF_TEST_DIR "data/fonts"
#endif

namespace {
	int passed = 0;
	int failed = 0;

	void check(bool ok, const char* what) {
		if (ok) {
			passed++;
		} else {
			failed++;
			std::printf("FAIL %s\n", what);
		}
	}

	std::vector<uint8> read_file(const std::string& path) {
		std::ifstream f(path, std::ios::binary);
		return std::vector<uint8>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
	}

	uint32 lcg_state = 12345;

	uint32 rnd() {
		lcg_state = lcg_state * 1664525u + 1013904223u;
		return lcg_state >> 8;
	}

	// Exercise a face that load() accepted: nothing may crash or read out of range.
	void use_face(const Mui_ttf_face& f) {
		static const uint32 cps[] = {'A', 'g', ' ', 0xE9, 0x416, 0x4E2D, 0x10FFFF, 0xFFFFFFFFu, 0xD800, 0};
		for (const uint32 cp : cps) {
			Mui_glyph g;
			f.render(cp, 16, g);
			f.advance(cp, 20);
			f.kern(cp, 'A', 13);
		}
		f.glyph('A', 24);
		f.ascent(16);
		f.line_height(16);
	}

	void test_utf8() {
		using namespace Mui_utf8;
		auto dec = [](const std::string& s, bool* bad = nullptr) {
			size_t i = 0;
			return decode(s.data(), s.size(), i, bad);
		};
		bool bad = false;
		check(dec("A", &bad) == 'A' && !bad, "utf8 ascii");
		check(dec("\xC3\xA9", &bad) == 0xE9 && !bad, "utf8 2 bytes");
		check(dec("\xE2\x82\xAC", &bad) == 0x20AC && !bad, "utf8 3 bytes");
		check(dec("\xF0\x9F\x98\x80", &bad) == 0x1F600 && !bad, "utf8 4 bytes");
		check(dec("\xC0\x80", &bad) == replacement && bad, "utf8 overlong 2");
		check(dec("\xE0\x80\x80", &bad) == replacement && bad, "utf8 overlong 3");
		check(dec("\x80", &bad) == replacement && bad, "utf8 stray continuation");
		check(dec("\xE2\x82", &bad) == replacement && bad, "utf8 truncated");
		check(dec("\xED\xA0\x80", &bad) == replacement && bad, "utf8 surrogate");
		check(dec("\xF4\x90\x80\x80", &bad) == replacement && bad, "utf8 above 10FFFF");
		check(dec("\xFF", &bad) == replacement && bad, "utf8 FF");
		// A bad byte consumes exactly one byte, so decoding always finishes.
		const std::string junk("\xE2\x82\xE2\x82\xAC\x80\xC3", 7);
		size_t            i = 0;
		int               n = 0;
		while (i < junk.size()) {
			decode(junk.data(), junk.size(), i);
			n++;
		}
		check(n >= 3 && i == junk.size(), "utf8 junk terminates");
		std::string out;
		for (const uint32 cp : {0x41u, 0xE9u, 0x20ACu, 0x1F600u, 0xD800u, 0x110000u}) {
			append(out, cp);
		}
		check(out == "A\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\xEF\xBF\xBD\xEF\xBF\xBD", "utf8 append");
		const std::string s = "a\xC3\xA9z";
		check(back_to_start(s.data(), 2) == 1 && back_to_start(s.data(), 1) == 1 && back_to_start(s.data(), 3) == 3,
			  "utf8 back_to_start");
	}

	void test_face(const std::string& dir, const char* name) {
		const std::string path = dir + "/" + name;
		auto              face = Mui_ttf_face::load(read_file(path));
		check(face != nullptr, (std::string("load ") + name).c_str());
		if (!face) {
			return;
		}
		check(face->ascent(16) > 8 && face->ascent(16) < 20, "ascent 16");
		check(face->line_height(16) > face->ascent(16), "line height above ascent");
		check(face->line_height(33) > face->line_height(32), "line height grows by 1 px (any size, not the 7 stored)");
		check(face->advance('W', 16) > face->advance('i', 16), "W wider than i");
		check(face->advance('m', 17) >= face->advance('m', 16), "advance monotonic at odd size");
		check(face->advance('m', 100) > 4 * face->advance('m', 16), "advance scales");
		check(face->has_glyph('A') && face->has_glyph(0xE9) && face->has_glyph(0x416), "latin and cyrillic present");
		check(face->has_glyph(0x00DF) && face->has_glyph(0x00F1), "sharp s and n tilde present");
		check(!face->has_glyph(0x4E2D) && face->glyph_id(0x4E2D) == 0, "CJK absent");
		check(face->glyph_id(0xFFFFFFFFu) == 0 && face->glyph_id(0xD800) == 0 && face->glyph_id(0x110000) == 0,
			  "invalid code points are missing");

		Mui_glyph g;
		check(face->render('A', 16, g) && !g.missing && g.w > 0 && g.h > 0, "render A");
		check(g.yoff < 0 && g.yoff + g.h > 0 - 1, "A sits on the baseline");
		check(g.levels.size() == size_t(g.w) * size_t(g.h), "A bitmap size");
		bool top = false;
		bool bad = false;
		for (const uint8 v : g.levels) {
			top |= v == 4;
			bad |= v > 4;
		}
		check(top && !bad, "A levels within 0..4 and has full coverage");
		check(g.advance == face->advance('A', 16), "render and advance agree");
		check(face->render(' ', 16, g) && g.w == 0 && g.h == 0 && g.advance > 0 && !g.missing, "space is blank");
		Mui_glyph box;
		check(face->render(0x4E2D, 16, box) && box.missing && box.w > 0 && box.h > 0, "missing glyph draws the face's box");
		check(face->render(0xFFFFFFFFu, 16, box) && box.missing, "huge code point gives the box");
		check(face->render(0xD800, 16, box) && box.missing, "surrogate gives the box");
		check(!face->render('A', 0, g) && !face->render('A', -3, g) && !face->render('A', Mui_ttf_face::max_px + 1, g),
			  "px out of range");
		check(face->render('A', 1, g), "px 1 does not crash");
		check(face->render('A', Mui_ttf_face::max_px, g) && g.h > 300, "px 512");
		check(face->advance('A', 0) == 0 && face->ascent(0) == 0 && face->glyph('A', 0) == nullptr, "zero px is inert");

		// The cache keeps one copy and does not rasterise twice.
		const size_t before = face->rasterised();
		const auto*  a      = face->glyph('Q', 22);
		const auto*  b      = face->glyph('Q', 22);
		check(a && a == b && face->rasterised() == before + 1, "second lookup is a cache hit");
		check(a && a->w > 0, "cached glyph has a bitmap");
		// Fill past the byte limit; the cache must stay at the limit.
		size_t made = 0;
		for (uint32 cp = 0x20; cp < 0x3000 && made < 4000; cp++) {
			if (face->has_glyph(cp)) {
				face->glyph(cp, 120);
				made++;
			}
		}
		check(made > 1000, "enough glyphs to fill the cache");
		check(face->cache_bytes() <= Mui_ttf_face::cache_limit() + size_t(64) * 1024, "cache stays at its byte limit");
		check(face->cache_glyphs() < made, "least recently used glyphs were evicted");
		const size_t again = face->rasterised();
		face->glyph(0x20AC, 120);
		face->glyph(0x20AC, 120);
		check(face->rasterised() <= again + 1, "recent glyph is cached");
	}

	struct Region {
		size_t off;
		size_t len;
	};

	std::vector<Region> table_regions(const std::vector<uint8>& d) {
		std::vector<Region> out;
		if (d.size() < 12) {
			return out;
		}
		const unsigned n = (unsigned(d[4]) << 8) | d[5];
		for (unsigned i = 0; i < n && 12 + 16 * size_t(i) + 16 <= d.size(); i++) {
			const uint8* r   = d.data() + 12 + 16 * size_t(i);
			const size_t off = (size_t(r[8]) << 24) | (size_t(r[9]) << 16) | (size_t(r[10]) << 8) | r[11];
			const size_t len = (size_t(r[12]) << 24) | (size_t(r[13]) << 16) | (size_t(r[14]) << 8) | r[15];
			if (off < d.size() && len > 0 && len <= d.size() - off) {
				out.push_back({off, len});
			}
		}
		return out;
	}

	void test_malformed(const std::string& dir) {
		const std::vector<uint8> good = read_file(dir + "/ui_sans.ttf");
		check(good.size() > 100000, "font file readable");
		check(Mui_ttf_face::load({}) == nullptr, "empty file");
		check(Mui_ttf_face::load(std::vector<uint8>(11, 0)) == nullptr, "11 bytes");
		check(Mui_ttf_face::load(std::vector<uint8>(4096, 0)) == nullptr, "zeros");
		check(Mui_ttf_face::load(std::vector<uint8>(4096, 0xFF)) == nullptr, "all 0xFF");
		std::vector<uint8> otto = good;
		std::memcpy(otto.data(), "OTTO", 4);
		check(Mui_ttf_face::load(otto) == nullptr, "OpenType/CFF is refused");
		std::vector<uint8> ttcf = good;
		std::memcpy(ttcf.data(), "ttcf", 4);
		check(Mui_ttf_face::load(ttcf) == nullptr, "font collection is refused");

		// Truncated at many points: either refused, or usable without a crash.
		int refused = 0;
		for (size_t cut = 0; cut < good.size(); cut += 6007) {
			auto f = Mui_ttf_face::load(std::vector<uint8>(good.begin(), good.begin() + std::ptrdiff_t(cut)));
			if (f) {
				use_face(*f);
			} else {
				refused++;
			}
		}
		check(refused > 20, "truncated files are refused");
		auto last = Mui_ttf_face::load(std::vector<uint8>(good.begin(), good.end() - 1));
		if (last) {
			use_face(*last);
		}

		// Random byte damage: anywhere, and inside each table (directory, cmap, loca, glyf, hmtx, kern, head, ...).
		const auto regions  = table_regions(good);
		int        accepted = 0;
		int        rejected = 0;
		// MUI_TTF_FUZZ=<iterations>[:<seed>] runs a longer damage test (for sanitiser runs).
		int iterations = 600;
		if (const char* fz = std::getenv("MUI_TTF_FUZZ")) {
			iterations = std::max(1, std::atoi(fz));
			if (const char* colon = std::strchr(fz, ':')) {
				lcg_state = uint32(std::strtoul(colon + 1, nullptr, 10));
			}
		}
		for (int iter = 0; iter < iterations; iter++) {
			std::vector<uint8> d    = good;
			const int          hits = 1 + int(rnd() % 8);
			for (int k = 0; k < hits; k++) {
				size_t pos;
				if (iter % 3 == 0 || regions.empty()) {
					pos = rnd() % d.size();
				} else if (iter % 3 == 1) {
					pos = rnd() % 512;    // Directory and table headers.
				} else {
					const Region& r = regions[rnd() % regions.size()];
					pos             = r.off + rnd() % std::min<size_t>(r.len, 4096);
				}
				d[pos] = static_cast<uint8>(rnd());
			}
			auto f = Mui_ttf_face::load(std::move(d));
			if (f) {
				accepted++;
				use_face(*f);
			} else {
				rejected++;
			}
		}
		std::printf("damaged copies: %d refused, %d accepted and used\n", rejected, accepted);
		check(rejected > 0 && accepted + rejected == iterations, "damaged copies handled");
	}
}    // namespace

namespace {
	// Cost of a full window of text, as Mui_text_font::draw does it (kerning, glyph cache, one pixel
	// store per covered pixel into a 1280x800 8-bit buffer). Cold: a freshly loaded face. Warm: the
	// same text again. Run with --bench; make check does not run it.
	constexpr size_t screen_w = 1280;
	constexpr size_t screen_h = 800;

	const char* const bench_lines[]
			= {"Options", "Search settings", "Status Bars", "Where the party's status bars are shown.", "Use ShortcutBar",
			   "Show the shortcut bar at the top of the screen.", "Use outline color",
			   "Outline colour of the items on the shortcut bar.", "Hide missing items",
			   "Hide shortcut bar items the party does not carry.", "Text Background",
			   "Colour behind the text that floats over the game.", "Smooth scrolling",
			   "Scroll the game view smoothly instead of a tile at a time.", "Skip intro",
			   "Skip the splash screens when Exult starts.", "Use extended SI intro",
			   "Play the longer Serpent Isle introduction of a new game.", "Needs restart", "Reset page", "Cancel", "Apply",
			   "Video", "Audio", "Engine", "Display", "Input", "UI", "Advanced", "Menu style", "Menu size",
			   // German, French and Spanish accents (UTF-8 in octal escapes).
			   "Fenstergr\303\266\303\237e \303\244\303\266\303\274",
			   "Pr\303\251f\303\251rences d'affichage \303\240 l'\303\251cran", "Opci\303\263n de fuentes \302\277s\303\255?"};
	const int bench_sizes[] = {13, 16, 18, 22, 27};    // 100% and 150% menu sizes, mostly not stored sizes.

	long bench_pass(const Mui_ttf_face& f, std::vector<uint8>& screen) {
		long glyphs = 0;
		for (const int px : bench_sizes) {
			size_t top = 20;
			for (int rep = 0; rep < 2; rep++) {
				for (const char* l : bench_lines) {
					int          pen  = 20;
					uint32       prev = 0;
					size_t       i    = 0;
					const size_t n    = std::strlen(l);
					const int    base = int(top % (screen_h - 100)) + f.ascent(px);
					while (i < n) {
						const uint32 cp = Mui_utf8::decode(l, n, i);
						if (prev != 0) {
							pen += f.kern(prev, cp, px);
						}
						prev               = cp;
						const Mui_glyph* g = f.glyph(cp, px);
						if (g == nullptr) {
							continue;
						}
						for (int r = 0; r < g->h; r++) {
							const int y = base + g->yoff + r;
							for (int c = 0; c < g->w; c++) {
								const uint8 v = g->levels[size_t(r) * size_t(g->w) + size_t(c)];
								const int   x = pen + g->xoff + c;
								if (v != 0 && x >= 0 && size_t(x) < screen_w && y >= 0 && size_t(y) < screen_h) {
									screen[size_t(y) * screen_w + size_t(x)] = v;
								}
							}
						}
						pen += g->advance;
						glyphs++;
					}
					top += size_t(f.line_height(px));
				}
			}
		}
		return glyphs;
	}

	void bench(const std::string& dir) {
		using clock = std::chrono::steady_clock;
		std::vector<uint8> screen(screen_w * screen_h);
		auto               us = [](clock::time_point a, clock::time_point b) {
            return std::chrono::duration<double, std::micro>(b - a).count();
		};
		for (const char* name : {"ui_sans.ttf", "ui_sans_bold.ttf", "ui_serif.ttf"}) {
			const auto t0   = clock::now();
			const auto face = Mui_ttf_face::load(read_file(dir + "/" + name));
			const auto t1   = clock::now();
			if (!face) {
				std::printf("BENCH %s: does not load\n", name);
				continue;
			}
			const long n  = bench_pass(*face, screen);
			const auto t2 = clock::now();
			bench_pass(*face, screen);
			const auto t3 = clock::now();
			bench_pass(*face, screen);
			const auto t4 = clock::now();
			std::printf(
					"BENCH %-18s load+validate %8.0f us | cold pass %8.0f us (%ld glyphs drawn, %zu rasterised, cache %zu KiB) | "
					"warm pass %8.0f us / %8.0f us\n",
					name, us(t0, t1), us(t1, t2), n, face->rasterised(), face->cache_bytes() / 1024, us(t2, t3), us(t3, t4));
		}
	}

	int run_tests(int argc, char** argv) {
		const bool want_bench
				= (argc > 1 && std::strcmp(argv[1], "--bench") == 0) || (argc > 2 && std::strcmp(argv[2], "--bench") == 0);
		const std::string dir = argc > 1 && std::strcmp(argv[1], "--bench") != 0 ? argv[1] : MUI_TTF_TEST_DIR;
		if (want_bench) {
			bench(dir);
			return 0;
		}
		test_utf8();
		for (const char* name : {"ui_sans.ttf", "ui_sans_bold.ttf", "ui_serif.ttf", "ui_serif_bold.ttf"}) {
			test_face(dir, name);
		}
		test_malformed(dir);
		std::printf("mui_ttf_test: %d passed, %d failed\n", passed, failed);
		return failed != 0 ? 1 : 0;
	}
}    // namespace

int main(int argc, char** argv) {
	try {
		return run_tests(argc, argv);
	} catch (const std::exception& e) {
		std::printf("mui_ttf_test: exception %s\n", e.what());
		return 1;
	}
}
