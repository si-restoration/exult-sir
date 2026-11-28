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

#ifndef MUI_TTF_H
#define MUI_TTF_H

#include "common_types.h"

#include <memory>
#include <string>
#include <vector>

/*
 *  Run-time TrueType rasteriser for the themed screens (feature/runtime-ttf).
 *  This header has no engine dependencies, so the unit test links only
 *  Mui_ttf.cc. Contract for readable-books and tts (frozen once they build on it).
 *
 *  Not thread safe: the face caches are filled on first use from the main thread.
 */

/*
 *  One rasterised glyph. levels holds w * h bytes of coverage, 0 (none) or
 *  1-4 (the four levels Mui_text_font::draw remaps to a ramp from the
 *  background to the text colour). xoff and yoff give the top-left of the
 *  bitmap relative to the pen position on the baseline (y grows downwards,
 *  so yoff is negative for pixels above the baseline).
 */
struct Mui_glyph {
	int                w       = 0;
	int                h       = 0;
	int                xoff    = 0;
	int                yoff    = 0;
	int                advance = 0;        // Whole pixels.
	bool               missing = false;    // The face has no glyph: this is its missing-glyph box.
	std::vector<uint8> levels;
};

class Mui_ttf_face {
public:
	// Largest pixel size render() accepts, and the largest font file load() accepts.
	constexpr static int    max_px   = 512;
	constexpr static size_t max_file = size_t(64) << 20;

	/*
	 *  Parse and validate a TrueType (glyf) font. Returns nullptr for anything
	 *  malformed: truncated, tables or offsets out of range, loca not
	 *  monotonic, glyph data that overruns its slot, composite glyph cycles,
	 *  OpenType/CFF or font collections. The bytes are copied.
	 */
	static std::unique_ptr<Mui_ttf_face> load(std::vector<uint8> bytes);
	~Mui_ttf_face();
	Mui_ttf_face(const Mui_ttf_face&)            = delete;
	Mui_ttf_face& operator=(const Mui_ttf_face&) = delete;

	// Glyph index of a code point; 0 (the missing glyph) if absent or not a Unicode scalar value.
	int glyph_id(uint32 codepoint) const;

	bool has_glyph(uint32 codepoint) const {
		return glyph_id(codepoint) != 0;
	}

	// Rasterise one code point at px pixels per em (no cache). A code point the
	// face lacks gives the face's own missing-glyph box and out.missing = true.
	// Returns false only if px is outside 1..max_px.
	bool render(uint32 codepoint, int px, Mui_glyph& out) const;
	// Horizontal advance in whole pixels (cached).
	int advance(uint32 codepoint, int px) const;
	// Kerning adjustment in whole pixels between two code points (cached; 0 if the face has no kern table).
	int kern(uint32 a, uint32 b, int px) const;
	// Baseline distance from the top of a line, and the line height, in pixels.
	int ascent(int px) const;
	int line_height(int px) const;

	// render() through a least-recently-used cache limited to cache_limit() bytes.
	// The reference stays valid until the next glyph() call. nullptr if px is out of range.
	const Mui_glyph* glyph(uint32 codepoint, int px) const;
	// Counters for the unit test and the benchmark.
	size_t        cache_bytes() const;
	size_t        cache_glyphs() const;
	size_t        rasterised() const;    // Glyphs rasterised since load (cache misses).
	static size_t cache_limit();

private:
	struct Impl;
	explicit Mui_ttf_face(std::unique_ptr<Impl> i);
	std::unique_ptr<Impl> impl;
};

namespace Mui_utf8 {
	constexpr uint32 replacement = 0xFFFD;
	// Decode the code point at text[i], advance i. Malformed input (stray or
	// truncated sequence, overlong form, surrogate, above U+10FFFF) gives
	// `replacement` and consumes one byte, so progress is always made.
	// If bad is non-null it is set to whether the sequence was malformed.
	uint32 decode(const char* text, size_t len, size_t& i, bool* bad = nullptr);
	// Append the UTF-8 form of a code point (replacement for non scalar values).
	void append(std::string& out, uint32 codepoint);
	// Start of the sequence that contains or precedes byte position pos (steps back over continuation bytes).
	size_t back_to_start(const char* text, size_t pos);
}    // namespace Mui_utf8

#endif
