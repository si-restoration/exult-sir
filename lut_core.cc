/*
 *  lut_core.cc - Colour look-up tables (.cube) for the light overlay's grade (pure functions).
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
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "lut_core.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace Lut_core {
	static bool Number(const std::string& s, float& v) {
		char*       end = nullptr;
		const float f   = std::strtof(s.c_str(), &end);
		if (s.empty() || *end != '\0' || !std::isfinite(f)) {
			return false;
		}
		v = f;
		return true;
	}

	bool Parse(const std::string& text, Table& out, std::string* error) {
		Table              t;
		std::istringstream in(text);
		std::string        line;
		int                n         = 0;
		bool               have_size = false;
		auto               fail      = [&](const std::string& why) {
            if (error) {
                *error = "line " + std::to_string(n) + ": " + why;
            }
            return false;
		};
		while (std::getline(in, line)) {
			n++;
			if (!line.empty() && line.back() == '\r') {
				line.pop_back();
			}
			if (const size_t c = line.find('#'); c != std::string::npos) {
				std::istringstream cs(line.substr(c + 1));
				std::string        key, val;
				cs >> key >> val;
				if (key == "interpolation:" && val == "nearest") {
					t.nearest = true;
				}
				line.erase(c);
			}
			std::istringstream ls(line);
			std::string        w[4];
			int                count = 0;
			while (count < 4 && ls >> w[count]) {
				count++;
			}
			if (count == 0 || w[0] == "TITLE") {
				continue;
			}
			if (w[0] == "LUT_1D_SIZE") {
				return fail("1D tables are not supported");
			}
			if (w[0] == "LUT_3D_SIZE") {
				float v = 0.0f;
				if (count != 2 || !Number(w[1], v) || v != std::floor(v) || v < 2.0f || v > 65.0f) {
					return fail("LUT_3D_SIZE must be a whole number from 2 to 65");
				}
				t.size    = static_cast<int>(v);
				have_size = true;
				continue;
			}
			if (w[0] == "DOMAIN_MIN" || w[0] == "DOMAIN_MAX") {
				float* d = w[0] == "DOMAIN_MIN" ? t.dmin : t.dmax;
				if (count != 4) {
					return fail(w[0] + " wants three numbers");
				}
				for (int k = 0; k < 3; k++) {
					if (!Number(w[1 + k], d[k])) {
						return fail(w[0] + " wants three numbers");
					}
				}
				continue;
			}
			// A data row.
			if (!have_size) {
				return fail("data before LUT_3D_SIZE");
			}
			if (count != 3) {
				return fail("a table row wants three numbers");
			}
			for (int k = 0; k < 3; k++) {
				float v = 0.0f;
				if (!Number(w[k], v)) {
					return fail("not a number: " + w[k]);
				}
				if (v < t.dmin[k] || v > t.dmax[k]) {
					return fail("value outside DOMAIN_MIN/DOMAIN_MAX: " + w[k]);
				}
				t.rgb.push_back(v);
			}
			if (t.rgb.size() > static_cast<size_t>(t.size) * t.size * t.size * 3) {
				return fail("more rows than LUT_3D_SIZE gives");
			}
		}
		if (!have_size) {
			n = 0;
			return fail("no LUT_3D_SIZE");
		}
		if (t.rgb.size() != static_cast<size_t>(t.size) * t.size * t.size * 3) {
			return fail(
					"expected " + std::to_string(t.size * t.size * t.size) + " rows, found " + std::to_string(t.rgb.size() / 3));
		}
		for (int k = 0; k < 3; k++) {
			if (!(t.dmax[k] > t.dmin[k])) {
				return fail("DOMAIN_MAX must exceed DOMAIN_MIN");
			}
		}
		static std::atomic<uint64_t> next_serial{0};
		t.serial = ++next_serial;
		out      = std::move(t);
		return true;
	}

	static const float* Node(const Table& t, int r, int g, int b) {
		return &t.rgb[3 * (static_cast<size_t>(b) * t.size * t.size + static_cast<size_t>(g) * t.size + r)];
	}

	// Input 0..1 of the domain to node units 0..size-1.
	static float Unit(const Table& t, float v) {
		return std::clamp(v, 0.0f, 1.0f) * static_cast<float>(t.size - 1);
	}

	void Sample_nearest(const Table& t, float r, float g, float b, float out[3]) {
		const int    i = static_cast<int>(std::lround(Unit(t, r)));
		const int    j = static_cast<int>(std::lround(Unit(t, g)));
		const int    k = static_cast<int>(std::lround(Unit(t, b)));
		const float* n = Node(t, i, j, k);
		for (int c = 0; c < 3; c++) {
			out[c] = n[c];
		}
	}

	void Sample_tetra(const Table& t, float r, float g, float b, float out[3]) {
		const float u[3] = {Unit(t, r), Unit(t, g), Unit(t, b)};
		int         i0[3];
		float       f[3];
		for (int c = 0; c < 3; c++) {
			i0[c] = std::min(static_cast<int>(u[c]), t.size - 2);
			f[c]  = u[c] - static_cast<float>(i0[c]);
		}
		// The cell's corner offsets, walked in order of falling fraction: the tetrahedron round the cell's diagonal.
		int order[3] = {0, 1, 2};
		std::sort(order, order + 3, [&](int a, int c) {
			return f[a] > f[c];
		});
		int          p[3]   = {i0[0], i0[1], i0[2]};
		const float* c0     = Node(t, p[0], p[1], p[2]);
		float        res[3] = {c0[0], c0[1], c0[2]};
		for (int s = 0; s < 3; s++) {
			const float* before = Node(t, p[0], p[1], p[2]);
			p[order[s]]++;
			const float* after = Node(t, p[0], p[1], p[2]);
			const float  w     = f[order[s]];
			for (int c = 0; c < 3; c++) {
				res[c] += w * (after[c] - before[c]);
			}
		}
		for (int c = 0; c < 3; c++) {
			out[c] = res[c];
		}
	}

	void Grade(const Table& t, int strength_pct, const int rgb_in[3], int rgb_out[3]) {
		const int s = std::clamp(strength_pct, 0, 100);
		if (s == 0 || !t.valid()) {
			for (int k = 0; k < 3; k++) {
				rgb_out[k] = rgb_in[k];
			}
			return;
		}
		float in[3], res[3];
		for (int k = 0; k < 3; k++) {
			const float v = static_cast<float>(std::clamp(rgb_in[k], 0, 255)) / 255.0f;
			in[k]         = (v - t.dmin[k]) / (t.dmax[k] - t.dmin[k]);
		}
		if (t.nearest) {
			Sample_nearest(t, in[0], in[1], in[2], res);
		} else {
			Sample_tetra(t, in[0], in[1], in[2], res);
		}
		for (int k = 0; k < 3; k++) {
			const float graded = std::clamp(res[k], 0.0f, 1.0f) * 255.0f;
			const float mixed
					= static_cast<float>(rgb_in[k]) + (graded - static_cast<float>(rgb_in[k])) * static_cast<float>(s) / 100.0f;
			rgb_out[k] = std::clamp(static_cast<int>(std::lround(mixed)), 0, 255);
		}
	}
}    // namespace Lut_core
