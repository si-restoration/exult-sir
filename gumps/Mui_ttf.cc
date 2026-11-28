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

#include "Mui_ttf.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <list>
#include <unordered_map>

// stb_truetype (public domain / MIT, third_party/stb_truetype.h) is not hardened against
// malformed fonts, so load() validates every table it reads and pads the copy with zeros.
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#if defined(__clang__)
#	pragma clang diagnostic push
#	pragma clang diagnostic ignored "-Wunknown-warning-option"
#	pragma clang diagnostic ignored "-Wunused-function"
#	pragma clang diagnostic ignored "-Wsign-compare"
#	pragma clang diagnostic ignored "-Wmissing-field-initializers"
#	pragma clang diagnostic ignored "-Wimplicit-fallthrough"
#	pragma clang diagnostic ignored "-Wunused-parameter"
#	pragma clang diagnostic ignored "-Wcast-qual"
#	pragma clang diagnostic ignored "-Wshadow"
#	pragma clang diagnostic ignored "-Wconversion"
#	pragma clang diagnostic ignored "-Wextra-semi-stmt"
#	pragma clang diagnostic ignored "-Wold-style-cast"
#	pragma clang diagnostic ignored "-Wzero-as-null-pointer-constant"
#elif defined(__GNUC__)
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wunused-function"
#	pragma GCC diagnostic ignored "-Wsign-compare"
#	pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#	pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#	pragma GCC diagnostic ignored "-Wunused-parameter"
#	pragma GCC diagnostic ignored "-Wcast-qual"
#	pragma GCC diagnostic ignored "-Wshadow"
#	pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#	pragma GCC diagnostic ignored "-Wold-style-cast"
#	pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#elif defined(_MSC_VER)
#	pragma warning(push)
#	pragma warning(disable : 4244 4267 4456 4457 4996)
#endif
#include "../third_party/stb_truetype.h"
#if defined(__clang__)
#	pragma clang diagnostic pop
#elif defined(__GNUC__)
#	pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#	pragma warning(pop)
#endif

namespace {
	constexpr size_t cache_limit_bytes = size_t(4) << 20;    // Per face, glyph bitmaps.
	constexpr size_t small_cache_max   = 32768;              // Advance and kern entries before a reset.
	// stb reads a few fields (cmap format 4 range offsets, glyph point arrays) from offsets the file
	// supplies. Zero padding after the validated bytes keeps those reads inside the allocation.
	constexpr size_t pad_bytes      = size_t(1) << 20;
	constexpr int    max_components = 64;
	constexpr int    max_comp_depth = 6;
	constexpr int    num_levels     = 4;

	struct Free_deleter {
		void operator()(uint8* p) const {
			std::free(p);
		}
	};

	inline unsigned be16(const uint8* p) {
		return (unsigned(p[0]) << 8) | p[1];
	}

	inline uint32 be32(const uint8* p) {
		return (uint32(p[0]) << 24) | (uint32(p[1]) << 16) | (uint32(p[2]) << 8) | p[3];
	}

	struct Table {
		size_t off = 0;
		size_t len = 0;
		bool   ok  = false;
	};

	// Walk the table directory; records the tables and rewrites the tag of an unusable table.
	struct Directory {
		uint8*   data;
		size_t   size;
		unsigned count = 0;

		Table find(const char* tag) const {
			Table t;
			for (unsigned i = 0; i < count; i++) {
				const uint8* r = data + 12 + 16 * size_t(i);
				if (std::memcmp(r, tag, 4) == 0) {
					t.off = be32(r + 8);
					t.len = be32(r + 12);
					t.ok  = t.off <= size && t.len <= size - t.off;
					return t;
				}
			}
			return t;
		}

		// Make a table invisible to stb (it looks tables up by tag).
		void hide(const char* tag) {
			for (unsigned i = 0; i < count; i++) {
				uint8* r = data + 12 + 16 * size_t(i);
				if (std::memcmp(r, tag, 4) == 0) {
					r[0] = 'X';
				}
			}
		}
	};

	// One simple glyph: mirror of the reads stbtt__GetGlyphShapeTT makes.
	bool check_simple(const uint8* g, size_t len, int contours) {
		size_t pos = 10;
		if (len < pos + 2 * size_t(contours) + 2) {
			return false;
		}
		unsigned prev_end = 0;
		for (int c = 0; c < contours; c++) {
			const unsigned e = be16(g + pos + 2 * size_t(c));
			if (c > 0 && e <= prev_end) {
				return false;
			}
			prev_end = e;
		}
		const size_t points = size_t(prev_end) + 1;
		pos += 2 * size_t(contours);
		pos += 2 + be16(g + pos);    // Instructions.
		if (pos > len) {
			return false;
		}
		size_t   xbytes = 0;
		size_t   ybytes = 0;
		unsigned flags  = 0;
		unsigned repeat = 0;
		for (size_t i = 0; i < points; i++) {
			if (repeat == 0) {
				if (pos >= len) {
					return false;
				}
				flags = g[pos++];
				if (flags & 8) {
					if (pos >= len) {
						return false;
					}
					repeat = g[pos++];
				}
			} else {
				repeat--;
			}
			xbytes += (flags & 2) ? 1 : ((flags & 16) ? 0 : 2);
			ybytes += (flags & 4) ? 1 : ((flags & 32) ? 0 : 2);
		}
		return xbytes + ybytes <= len - pos;
	}

	// Component list of a composite glyph; false if it runs past the slot.
	bool composite_parts(const uint8* g, size_t len, unsigned num_glyphs, std::vector<unsigned>& parts) {
		parts.clear();
		size_t pos = 10;
		for (;;) {
			if (pos + 4 > len || int(parts.size()) >= max_components) {
				return false;
			}
			const unsigned flags = be16(g + pos);
			const unsigned index = be16(g + pos + 2);
			pos += 4;
			if (index >= num_glyphs) {
				return false;
			}
			parts.push_back(index);
			pos += (flags & 1) ? 4 : 2;
			if (flags & 8) {
				pos += 2;
			} else if (flags & 0x40) {
				pos += 4;
			} else if (flags & 0x80) {
				pos += 8;
			}
			if (pos > len) {
				return false;
			}
			if (!(flags & 0x20)) {
				return true;
			}
		}
	}

	// Check glyf and loca: every glyph fits its slot, composites are acyclic and shallow.
	bool check_glyphs(const uint8* d, const Table& glyf, const Table& loca, bool long_loca, unsigned num_glyphs) {
		const size_t entry = long_loca ? 4 : 2;
		if (loca.len / entry < size_t(num_glyphs) + 1) {
			return false;
		}
		std::vector<size_t> start(size_t(num_glyphs) + 1);
		for (size_t i = 0; i <= num_glyphs; i++) {
			const uint8* p = d + loca.off + i * entry;
			start[i]       = long_loca ? be32(p) : size_t(be16(p)) * 2;
			if (start[i] > glyf.len || (i > 0 && start[i] < start[i - 1])) {
				return false;
			}
		}
		std::vector<unsigned char> state(num_glyphs, 0);    // 0 new, 1 visiting, 2 done.
		std::vector<unsigned char> depth(num_glyphs, 0);
		std::vector<unsigned>      parts;
		// Iterative post-order over composite references.
		std::vector<std::pair<unsigned, size_t>> stack;
		for (unsigned root = 0; root < num_glyphs; root++) {
			if (state[root] == 2) {
				continue;
			}
			stack.clear();
			stack.emplace_back(root, 0);
			while (!stack.empty()) {
				const unsigned gi = stack.back().first;
				if (state[gi] == 2) {
					stack.pop_back();
					continue;
				}
				const size_t len = start[gi + 1] - start[gi];
				const uint8* g   = d + glyf.off + start[gi];
				if (len == 0) {
					state[gi] = 2;
					stack.pop_back();
					continue;
				}
				if (len < 10) {
					return false;
				}
				const int contours = int(int16_t(be16(g)));
				if (contours >= 0) {
					if (contours > 0 && !check_simple(g, len, contours)) {
						return false;
					}
					state[gi] = 2;
					stack.pop_back();
					continue;
				}
				if (!composite_parts(g, len, num_glyphs, parts)) {
					return false;
				}
				if (state[gi] == 0) {
					state[gi] = 1;
				}
				bool pending = false;
				for (const unsigned p : parts) {
					if (state[p] == 1) {
						return false;    // Cycle.
					}
					if (state[p] == 0) {
						stack.emplace_back(p, 0);
						pending = true;
					}
				}
				if (pending) {
					continue;
				}
				unsigned deepest = 0;
				for (const unsigned p : parts) {
					deepest = std::max<unsigned>(deepest, depth[p] + 1u);
				}
				if (deepest > unsigned(max_comp_depth)) {
					return false;
				}
				depth[gi] = static_cast<unsigned char>(deepest);
				state[gi] = 2;
				stack.pop_back();
			}
		}
		return true;
	}

	bool check_cmap(const uint8* d, const Table& cmap) {
		if (cmap.len < 4) {
			return false;
		}
		const uint8*   t      = d + cmap.off;
		const unsigned tables = be16(t + 2);
		if (4 + 8 * size_t(tables) > cmap.len) {
			return false;
		}
		for (unsigned i = 0; i < tables; i++) {
			const size_t off = be32(t + 4 + 8 * size_t(i) + 4);
			if (off > cmap.len || cmap.len - off < 4) {
				return false;
			}
			const uint8*   s     = t + off;
			const size_t   avail = cmap.len - off;
			const unsigned fmt   = be16(s);
			size_t         need  = 0;
			if (fmt == 0) {
				need = 262;
			} else if (fmt == 4) {
				if (avail < 8) {
					return false;
				}
				need = 16 + 4 * size_t(be16(s + 6));
			} else if (fmt == 6) {
				if (avail < 10) {
					return false;
				}
				need = 10 + 2 * size_t(be16(s + 8));
			} else if (fmt == 12 || fmt == 13) {
				if (avail < 16) {
					return false;
				}
				need = 16 + 12 * size_t(be32(s + 12));
			}
			if (need > avail) {
				return false;
			}
		}
		return true;
	}

	// The legacy kern table as stb reads it (one format 0 subtable); anything else is hidden.
	bool kern_usable(const uint8* d, const Table& kern) {
		if (kern.len < 18) {
			return false;
		}
		const uint8* k = d + kern.off;
		if (be16(k + 2) < 1 || be16(k + 8) != 1) {
			return false;
		}
		return 18 + 6 * size_t(be16(k + 10)) <= kern.len;
	}
}    // namespace

namespace Mui_utf8 {
	uint32 decode(const char* text, size_t len, size_t& i, bool* bad) {
		const auto*  s    = reinterpret_cast<const unsigned char*>(text);
		const size_t n    = len - i;
		const uint32 c    = s[i];
		auto         fail = [&]() {
            if (bad) {
                *bad = true;
            }
            i++;
            return replacement;
		};
		if (bad) {
			*bad = false;
		}
		if (c < 0x80) {
			i++;
			return c;
		}
		int    extra = 0;
		uint32 cp    = 0;
		uint32 min   = 0;
		if (c >= 0xC2 && c <= 0xDF) {
			extra = 1;
			cp    = c & 0x1F;
			min   = 0x80;
		} else if (c >= 0xE0 && c <= 0xEF) {
			extra = 2;
			cp    = c & 0x0F;
			min   = 0x800;
		} else if (c >= 0xF0 && c <= 0xF4) {
			extra = 3;
			cp    = c & 0x07;
			min   = 0x10000;
		} else {
			return fail();
		}
		if (n < size_t(extra) + 1) {
			return fail();
		}
		for (int k = 1; k <= extra; k++) {
			const uint32 cc = s[i + size_t(k)];
			if ((cc & 0xC0) != 0x80) {
				return fail();
			}
			cp = (cp << 6) | (cc & 0x3F);
		}
		if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
			return fail();
		}
		i += size_t(extra) + 1;
		return cp;
	}

	void append(std::string& out, uint32 cp) {
		if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
			cp = replacement;
		}
		if (cp < 0x80) {
			out += char(cp);
		} else if (cp < 0x800) {
			out += char(0xC0 | (cp >> 6));
			out += char(0x80 | (cp & 0x3F));
		} else if (cp < 0x10000) {
			out += char(0xE0 | (cp >> 12));
			out += char(0x80 | ((cp >> 6) & 0x3F));
			out += char(0x80 | (cp & 0x3F));
		} else {
			out += char(0xF0 | (cp >> 18));
			out += char(0x80 | ((cp >> 12) & 0x3F));
			out += char(0x80 | ((cp >> 6) & 0x3F));
			out += char(0x80 | (cp & 0x3F));
		}
	}

	size_t back_to_start(const char* text, size_t pos) {
		while (pos > 0 && (static_cast<unsigned char>(text[pos]) & 0xC0) == 0x80) {
			pos--;
		}
		return pos;
	}
}    // namespace Mui_utf8

struct Mui_ttf_face::Impl {
	std::unique_ptr<uint8, Free_deleter> data;
	size_t                               size = 0;
	stbtt_fontinfo                       info{};
	bool                                 has_kern     = false;
	int                                  hhea_ascent  = 0;
	int                                  hhea_descent = 0;
	int                                  hhea_gap     = 0;

	struct Entry {
		uint64    key;
		Mui_glyph glyph;
	};

	mutable std::list<Entry>                                       lru;
	mutable std::unordered_map<uint64, std::list<Entry>::iterator> index;
	mutable size_t                                                 bytes  = 0;
	mutable size_t                                                 misses = 0;
	mutable std::unordered_map<uint64, int>                        advances;
	mutable std::unordered_map<uint64, int>                        kerns;

	static size_t cost(const Mui_glyph& g) {
		return sizeof(Entry) + g.levels.capacity() + 64;
	}

	float scale(int px) const {
		return stbtt_ScaleForMappingEmToPixels(&info, float(px));
	}

	int gid(uint32 cp) const {
		if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
			return 0;
		}
		const int g = stbtt_FindGlyphIndex(&info, int(cp));
		return g > 0 && g < info.numGlyphs ? g : 0;
	}
};

Mui_ttf_face::Mui_ttf_face(std::unique_ptr<Impl> i) : impl(std::move(i)) {}

Mui_ttf_face::~Mui_ttf_face() = default;

std::unique_ptr<Mui_ttf_face> Mui_ttf_face::load(std::vector<uint8> bytes) {
	const size_t n = bytes.size();
	if (n < 12 || n > max_file) {
		return nullptr;
	}
	auto impl  = std::make_unique<Impl>();
	impl->size = n;
	impl->data.reset(static_cast<uint8*>(std::calloc(n + pad_bytes, 1)));    // Zero pages cost nothing until touched.
	if (!impl->data) {
		return nullptr;
	}
	uint8* d = impl->data.get();
	std::memcpy(d, bytes.data(), n);
	bytes.clear();
	bytes.shrink_to_fit();

	const uint32 version = be32(d);
	if (version != 0x00010000u && version != 0x74727565u /* 'true' */) {
		return nullptr;    // Not a TrueType-outline font (OTTO, ttcf, woff, ...).
	}
	Directory dir{d, n};
	dir.count = be16(d + 4);
	if (dir.count == 0 || dir.count > 256 || 12 + 16 * size_t(dir.count) > n) {
		return nullptr;
	}
	const Table head = dir.find("head");
	const Table hhea = dir.find("hhea");
	const Table maxp = dir.find("maxp");
	const Table cmap = dir.find("cmap");
	const Table hmtx = dir.find("hmtx");
	const Table loca = dir.find("loca");
	const Table glyf = dir.find("glyf");
	if (!head.ok || !hhea.ok || !maxp.ok || !cmap.ok || !hmtx.ok || !loca.ok || !glyf.ok || head.len < 54 || hhea.len < 36
		|| maxp.len < 6) {
		return nullptr;
	}
	const unsigned units  = be16(d + head.off + 18);
	const unsigned fmt    = be16(d + head.off + 50);
	const unsigned glyphs = be16(d + maxp.off + 4);
	const unsigned hm     = be16(d + hhea.off + 34);
	if (units < 16 || units > 16384 || fmt > 1 || glyphs < 1 || hm < 1 || hm > glyphs || hmtx.len < 4 * size_t(hm)) {
		return nullptr;
	}
	if (!check_cmap(d, cmap) || !check_glyphs(d, glyf, loca, fmt == 1, glyphs)) {
		return nullptr;
	}
	// stb also reads GPOS for kerning, with no bounds checks; use the checked kern table only.
	dir.hide("GPOS");
	const Table kern = dir.find("kern");
	if (kern.ok && kern_usable(d, kern)) {
		impl->has_kern = true;
	} else {
		dir.hide("kern");
	}
	if (!stbtt_InitFont(&impl->info, d, 0) || impl->info.numGlyphs != int(glyphs)) {
		return nullptr;
	}
	stbtt_GetFontVMetrics(&impl->info, &impl->hhea_ascent, &impl->hhea_descent, &impl->hhea_gap);
	return std::unique_ptr<Mui_ttf_face>(new Mui_ttf_face(std::move(impl)));
}

int Mui_ttf_face::glyph_id(uint32 cp) const {
	return impl->gid(cp);
}

bool Mui_ttf_face::render(uint32 cp, int px, Mui_glyph& out) const {
	if (px < 1 || px > max_px) {
		return false;
	}
	const int   gi = impl->gid(cp);
	const float sc = impl->scale(px);
	out            = Mui_glyph();
	out.missing    = gi == 0;
	int adv        = 0;
	int lsb        = 0;
	stbtt_GetGlyphHMetrics(&impl->info, gi, &adv, &lsb);
	out.advance = std::max(0, int(std::lround(float(adv) * sc)));
	int x0      = 0;
	int y0      = 0;
	int x1      = 0;
	int y1      = 0;
	stbtt_GetGlyphBitmapBox(&impl->info, gi, sc, sc, &x0, &y0, &x1, &y1);
	const int w = x1 - x0;
	const int h = y1 - y0;
	if (w <= 0 || h <= 0 || w > 4 * max_px || h > 4 * max_px) {
		return true;    // Blank glyph such as a space.
	}
	std::vector<uint8> cov(size_t(w) * size_t(h), 0);
	stbtt_MakeGlyphBitmap(&impl->info, cov.data(), w, h, w, sc, sc, gi);
	// Same quantisation as tools/mui/gen_mui_fonts.py: below 12% is clear, else ceil(a * 4).
	for (auto& c : cov) {
		if (c * 100 < 12 * 255) {
			c = 0;
		} else {
			c = static_cast<uint8>(std::clamp((int(c) * num_levels + 254) / 255, 1, num_levels));
		}
	}
	out.w      = w;
	out.h      = h;
	out.xoff   = x0;
	out.yoff   = y0;
	out.levels = std::move(cov);
	return true;
}

int Mui_ttf_face::advance(uint32 cp, int px) const {
	if (px < 1 || px > max_px) {
		return 0;
	}
	const uint64 key = (uint64(uint32(px)) << 32) | cp;
	auto         it  = impl->advances.find(key);
	if (it != impl->advances.end()) {
		return it->second;
	}
	if (impl->advances.size() >= small_cache_max) {
		impl->advances.clear();
	}
	int adv = 0;
	int lsb = 0;
	stbtt_GetGlyphHMetrics(&impl->info, impl->gid(cp), &adv, &lsb);
	const int v = std::max(0, int(std::lround(float(adv) * impl->scale(px))));
	impl->advances.emplace(key, v);
	return v;
}

int Mui_ttf_face::kern(uint32 a, uint32 b, int px) const {
	if (!impl->has_kern || px < 1 || px > max_px) {
		return 0;
	}
	const int ga = impl->gid(a);
	const int gb = impl->gid(b);
	if (ga == 0 || gb == 0) {
		return 0;
	}
	const uint64 key = (uint64(uint32(px)) << 40) ^ (uint64(ga) << 20) ^ uint64(gb);
	auto         it  = impl->kerns.find(key);
	if (it != impl->kerns.end()) {
		return it->second;
	}
	if (impl->kerns.size() >= small_cache_max) {
		impl->kerns.clear();
	}
	const int v = int(std::lround(float(stbtt_GetGlyphKernAdvance(&impl->info, ga, gb)) * impl->scale(px)));
	impl->kerns.emplace(key, v);
	return v;
}

int Mui_ttf_face::ascent(int px) const {
	if (px < 1 || px > max_px) {
		return 0;
	}
	return int(std::lround(float(impl->hhea_ascent) * impl->scale(px)));
}

int Mui_ttf_face::line_height(int px) const {
	if (px < 1 || px > max_px) {
		return 0;
	}
	const float h = float(impl->hhea_ascent - impl->hhea_descent + impl->hhea_gap) * impl->scale(px);
	return std::max(1, int(std::lround(h)));
}

const Mui_glyph* Mui_ttf_face::glyph(uint32 cp, int px) const {
	if (px < 1 || px > max_px) {
		return nullptr;
	}
	const uint64 key = (uint64(uint32(px)) << 32) | cp;
	auto         it  = impl->index.find(key);
	if (it != impl->index.end()) {
		impl->lru.splice(impl->lru.begin(), impl->lru, it->second);
		return &impl->lru.front().glyph;
	}
	Impl::Entry e;
	e.key = key;
	if (!render(cp, px, e.glyph)) {
		return nullptr;
	}
	impl->misses++;
	impl->bytes += Impl::cost(e.glyph);
	impl->lru.push_front(std::move(e));
	impl->index[key] = impl->lru.begin();
	while (impl->bytes > cache_limit_bytes && impl->lru.size() > 1) {
		const Impl::Entry& old = impl->lru.back();
		impl->bytes -= Impl::cost(old.glyph);
		impl->index.erase(old.key);
		impl->lru.pop_back();
	}
	return &impl->lru.front().glyph;
}

size_t Mui_ttf_face::cache_bytes() const {
	return impl->bytes;
}

size_t Mui_ttf_face::cache_glyphs() const {
	return impl->lru.size();
}

size_t Mui_ttf_face::rasterised() const {
	return impl->misses;
}

size_t Mui_ttf_face::cache_limit() {
	return cache_limit_bytes;
}
