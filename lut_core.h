/*
 *  lut_core.h - Colour look-up tables (.cube) for the light overlay's grade (pure functions).
 *
 *  Copyright (C) 2025  The Exult Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */
#ifndef LUT_CORE_H
#define LUT_CORE_H
#include <cstdint>
#include <string>
#include <vector>

/*
 *  A 3D colour table in the Adobe/Resolve .cube format (LUT_3D_SIZE N, red
 *  fastest).  Plain arrays in and out, no SDL and no game state, so the
 *  per-pixel pass can run on any core.  A '# interpolation: nearest' comment
 *  (ours; other tools ignore it) picks nearest-node lookup for palette-cut
 *  looks; otherwise tetrahedral.  See docs/lut_looks.md.
 */
namespace Lut_core {
	struct Table {
		int                size = 0;
		float              dmin[3]{0.0f, 0.0f, 0.0f};
		float              dmax[3]{1.0f, 1.0f, 1.0f};
		bool               nearest = false;
		uint64_t           serial  = 0;    // Nonzero for a table Parse made, new for each; callers may key caches on it.
		std::vector<float> rgb;            // size^3 triples, red fastest, then green, then blue.

		bool valid() const {
			return size >= 2 && rgb.size() == static_cast<size_t>(size) * size * size * 3;
		}
	};

	// Reads a .cube text.  False with "line N: why" in *error (may be null) for a missing or odd LUT_3D_SIZE
	// (2..65), a wrong entry count, a non-numeric or out-of-domain value, or a 1D table.
	bool Parse(const std::string& text, Table& out, std::string* error);
	// r, g, b in 0..1 of the input domain; out in 0..1 of the table's values.
	void Sample_tetra(const Table& t, float r, float g, float b, float out[3]);
	void Sample_nearest(const Table& t, float r, float g, float b, float out[3]);
	// 0..255 in and out.  Strength 0 returns the input exactly; 100 the table's colour; between, a blend.
	void Grade(const Table& t, int strength_pct, const int rgb_in[3], int rgb_out[3]);
}    // namespace Lut_core
#endif
