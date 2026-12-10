/*
 *  lut_test.cc - Unit tests for the colour look-up tables.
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

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <sstream>
using namespace Lut_core;
static int failures = 0;
#define CHECK(cond)                                                                       \
	do {                                                                                  \
		if (!(cond)) {                                                                    \
			std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond << '\n'; \
			++failures;                                                                   \
		}                                                                                 \
	} while (0)

static bool near(float a, float b, float eps = 1e-4f) {
	return std::fabs(a - b) <= eps;
}

// A table of size n whose node colour is f(r, g, b) (each 0..1).
template <class F>
static std::string cube(int n, F f, const char* extra = "") {
	std::ostringstream o;
	o << "TITLE \"test\"\n" << extra << "LUT_3D_SIZE " << n << "\n";
	for (int b = 0; b < n; b++) {
		for (int g = 0; g < n; g++) {
			for (int r = 0; r < n; r++) {
				float c[3];
				f(static_cast<float>(r) / (n - 1), static_cast<float>(g) / (n - 1), static_cast<float>(b) / (n - 1), c);
				o << c[0] << ' ' << c[1] << ' ' << c[2] << '\n';
			}
		}
	}
	return o.str();
}

static void identity(float r, float g, float b, float c[3]) {
	c[0] = r;
	c[1] = g;
	c[2] = b;
}

static bool bad(const std::string& text, const char* want = nullptr) {
	Table       t;
	std::string err;
	const bool  ok = Parse(text, t, &err);
	if (ok || err.rfind("line ", 0) != 0) {
		std::cerr << "expected failure, got: " << (ok ? "ok" : err) << '\n';
		return false;
	}
	return !want || err.find(want) != std::string::npos;
}

int main() {
	// Identity by tetrahedral: every grey and 1000 random colours come back within 1/255.
	{
		Table       t;
		std::string err;
		CHECK(Parse(cube(17, identity), t, &err));
		CHECK(t.size == 17 && t.valid() && !t.nearest);
		for (int v = 0; v < 256; v++) {
			const int in[3] = {v, v, v};
			int       out[3];
			Grade(t, 100, in, out);
			for (int k = 0; k < 3; k++) {
				CHECK(std::abs(out[k] - v) <= 1);
			}
		}
		std::srand(7);
		for (int n = 0; n < 1000; n++) {
			const int in[3] = {std::rand() % 256, std::rand() % 256, std::rand() % 256};
			int       out[3];
			Grade(t, 100, in, out);
			for (int k = 0; k < 3; k++) {
				CHECK(std::abs(out[k] - in[k]) <= 1);
			}
		}
	}
	// Nearest on a 3-node table gives hard steps.
	{
		Table t;
		CHECK(
				Parse(cube(
							  3,
							  [](float r, float g, float b, float c[3]) {
								  c[0] = r > 0.7f ? 1.0f : r > 0.2f ? 0.5f : 0.0f;
								  c[1] = g;
								  c[2] = b;
							  },
							  "# interpolation: nearest\n"),
					  t, nullptr));
		CHECK(t.nearest);
		float out[3];
		Sample_nearest(t, 0.1f, 0.0f, 0.0f, out);
		CHECK(near(out[0], 0.0f));
		Sample_nearest(t, 0.4f, 0.0f, 0.0f, out);
		CHECK(near(out[0], 0.5f));
		Sample_nearest(t, 0.6f, 0.0f, 0.0f, out);
		CHECK(near(out[0], 0.5f));
		Sample_nearest(t, 0.9f, 0.0f, 0.0f, out);
		CHECK(near(out[0], 1.0f));
		// Grade uses the nearest lookup: 0.4 and 0.6 inputs give the same colour.
		const int a[3] = {102, 0, 0}, b[3] = {153, 0, 0};
		int       oa[3], ob[3];
		Grade(t, 100, a, oa);
		Grade(t, 100, b, ob);
		CHECK(oa[0] == ob[0] && oa[0] == 128);
	}
	// A 2x2x2 table with distinct corners: the six simplex cases.  Corner value = 0.1 + 0.2 r + 0.3 g + 0.4 b
	// (linear), so tetrahedral must reproduce the linear function exactly in every case.
	{
		Table t;
		CHECK(
				Parse(cube(2,
						   [](float r, float g, float b, float c[3]) {
							   c[0] = 0.1f + 0.2f * r + 0.3f * g + 0.4f * b;
							   c[1] = r * g;
							   c[2] = b;
						   }),
					  t, nullptr));
		const float pts[6][3] = {
				{0.9f, 0.5f, 0.1f},
                {0.9f, 0.1f, 0.5f},
                {0.5f, 0.9f, 0.1f},
				{0.1f, 0.9f, 0.5f},
                {0.5f, 0.1f, 0.9f},
                {0.1f, 0.5f, 0.9f}
        };
		for (const auto& p : pts) {
			float out[3];
			Sample_tetra(t, p[0], p[1], p[2], out);
			CHECK(near(out[0], 0.1f + 0.2f * p[0] + 0.3f * p[1] + 0.4f * p[2]));
			CHECK(near(out[2], p[2]));
		}
		// The product r*g is not linear: at a cell's diagonal it follows the tetrahedron, which for r > g > b
		// is value(1,0,0) + g * (value(1,1,0) - value(1,0,0)) + r_term ...: check one case by hand.
		float out[3];
		Sample_tetra(t, 0.8f, 0.5f, 0.2f, out);
		// Walk r then g then b: node(0,0,0)=0, +0.8*(n(1,0,0)-n(0,0,0))=0, +0.5*(n(1,1,0)-n(1,0,0))=0.5, +0.2*0.
		CHECK(near(out[1], 0.5f));
		Sample_tetra(t, 0.5f, 0.8f, 0.2f, out);
		// g first: +0.8*(n(0,1,0)-n(0,0,0))=0, then r: +0.5*(n(1,1,0)-n(0,1,0))=0.5.
		CHECK(near(out[1], 0.5f));
	}
	// Strength.
	{
		Table t;
		CHECK(
				Parse(cube(5,
						   [](float r, float g, float b, float c[3]) {
							   c[0] = 1.0f - r;
							   c[1] = 1.0f - g;
							   c[2] = 1.0f - b;
						   }),
					  t, nullptr));
		const int in[3] = {40, 200, 90};
		int       out[3];
		Grade(t, 0, in, out);
		CHECK(out[0] == 40 && out[1] == 200 && out[2] == 90);
		Grade(t, 100, in, out);
		CHECK(std::abs(out[0] - 215) <= 1 && std::abs(out[1] - 55) <= 1 && std::abs(out[2] - 165) <= 1);
		Grade(t, 50, in, out);
		CHECK(std::abs(out[0] - 128) <= 1 && std::abs(out[1] - 128) <= 1 && std::abs(out[2] - 128) <= 1);
		Grade(t, -5, in, out);
		CHECK(out[0] == 40);
		Grade(t, 500, in, out);
		CHECK(std::abs(out[0] - 215) <= 1);
	}
	// Malformed files fail safe, with a line.
	CHECK(bad("TITLE \"x\"\n0 0 0\n", "LUT_3D_SIZE"));
	CHECK(bad("0 0 0\n"));
	CHECK(bad("LUT_3D_SIZE 2\n0 0 0\n1 1 1\n"));    // Short.
	CHECK(bad("LUT_1D_SIZE 4\n0 0 0\n1 1 1\n2 2 2\n3 3 3\n", "1D"));
	CHECK(bad("LUT_3D_SIZE 1\n0 0 0\n", "LUT_3D_SIZE"));
	CHECK(bad("LUT_3D_SIZE 66\n", "LUT_3D_SIZE"));
	CHECK(bad("LUT_3D_SIZE 2.5\n", "LUT_3D_SIZE"));
	CHECK(bad("LUT_3D_SIZE\n", "LUT_3D_SIZE"));
	CHECK(bad(cube(2, identity) + "0 0 0\n", "more rows"));
	{
		std::string s = cube(2, identity);
		s.replace(s.rfind('1'), 1, "x");
		CHECK(bad(s, "not a number"));
		std::string n = cube(2, identity);
		n.replace(n.rfind('1'), 1, "nan");
		CHECK(bad(n));
		std::string o = cube(2, identity);
		o.replace(o.rfind("1 1 1"), 5, "9 1 1");
		CHECK(bad(o, "DOMAIN"));
	}
	// Domain scaling: a table over 0..2 sees an input of 255 as 2.0, the middle as 1.0.
	{
		Table t;
		CHECK(
				Parse(cube(
							  2,
							  [](float r, float g, float b, float c[3]) {
								  c[0] = r;
								  c[1] = g;
								  c[2] = b;
							  },
							  "DOMAIN_MIN 0 0 0\nDOMAIN_MAX 2 2 2\n"),
					  t, nullptr));
		CHECK(near(t.dmax[0], 2.0f));
		const int in[3] = {255, 0, 0};
		int       out[3];
		Grade(t, 100, in, out);
		CHECK(out[0] == 128);
	}
	// CRLF files and comments.
	{
		std::string s = cube(2, identity, "# a comment\n");
		std::string crlf;
		for (char c : s) {
			if (c == '\n') {
				crlf += '\r';
			}
			crlf += c;
		}
		Table t;
		CHECK(Parse(crlf, t, nullptr) && t.size == 2 && !t.nearest);
	}
	if (failures) {
		std::cerr << failures << " check(s) failed\n";
		return 1;
	}
	std::cout << "lut_test: all passed\n";
	return 0;
}
