/*
 *  voidfill_test.cc - Unit tests for the void fill core (quilt, mask, layers, painting).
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
#include "voidfill_core.h"

#include <cstdlib>
#include <iostream>
#include <set>
using namespace Void_fill_core;
static int failures = 0;
#define CHECK(cond)                                                                       \
	do {                                                                                  \
		if (!(cond)) {                                                                    \
			std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond << '\n'; \
			++failures;                                                                   \
		}                                                                                 \
	} while (0)

// A palette with index 0 black and every other index a grey ramp.
static Palette_rgb make_palette() {
	Palette_rgb pal;
	for (int i = 1; i < 256; i++) {
		pal.c[size_t(3 * i)]     = uint8_t(13 + i % 50);    // (i % 50, i / 50) is unique, so is every colour
		pal.c[size_t(3 * i + 1)] = uint8_t(13 + (i / 50) * 10);
		pal.c[size_t(3 * i + 2)] = uint8_t(13 + (i * 7) % 50);
	}
	return pal;
}

// A noisy picture of indices 100..163 (never black).
static Index_image make_source(int w, int h, uint32_t salt) {
	Index_image im;
	im.w = w;
	im.h = h;
	im.px.resize(size_t(w) * h);
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			im.px[size_t(y) * w + x] = uint8_t(100 + ((x * 7 + y * 13 + int(salt) * 5 + (x * y) % 11) % 64));
		}
	}
	return im;
}

static std::string mask_file(int map, const std::vector<std::pair<int, int>>& at, uint8_t cls) {
	std::string out = "SIRVFM01";
	out += char(map & 255);
	out += char(map >> 8);
	out += char(at.size() & 255);
	out += char(at.size() >> 8);
	for (const auto& [cx, cy] : at) {
		out += char(cx);
		out += char(cy);
		const uint8_t b = uint8_t(cls | (cls << 2) | (cls << 4) | (cls << 6));
		out.append(64, char(b));
	}
	return out;
}

static void test_settings() {
	Settings          s;
	const std::string good = "map 0\nsnow 983:0 983:4\nrock 983:2\nsize 1008\npatch 32\noverlap 8\nseed 9\n# comment\n";
	CHECK(Parse_settings(good, s));
	CHECK(s.map_num == 0 && s.par.tex_size == 1008 && s.par.seed == 9);
	CHECK(s.frames[0].size() == 2 && s.frames[1].size() == 1 && s.frames[0][1] == std::make_pair(983, 4));
	CHECK(!Parse_settings("map 0\nsnow 983:0\n", s));                                 // no rock frames
	CHECK(!Parse_settings("snow 1:0\nrock 1:1\nsize 1000\n", s));                     // 1000 is not a multiple of 24
	CHECK(!Parse_settings("snow 1:0\nrock 1:1\npatch 8\noverlap 8\n", s));            // no stride
	CHECK(!Parse_settings("snow x:0\nrock 1:1\n", s));                                // not numbers
	CHECK(!Parse_settings("snow 1:0\nrock 1:1\nsize 1008\nnoise_tiles 0.5\n", s));    // noise cell under a tile
}

static void test_mask() {
	Mask m;
	CHECK(m.empty());
	CHECK(!m.parse("", 0));
	CHECK(!m.parse("SIRVFM02\0\0\0\0", 0));
	std::string bad = mask_file(
			0,
			{
					{5, 6}
    },
			1);
	bad[0] = 'X';
	CHECK(!m.parse(bad, 0));
	CHECK(!m.parse(
			mask_file(
					1,
					{
							{5, 6}
    },
					1),
			0));    // a mask for another map
	CHECK(!m.parse(
			mask_file(
					0,
					{
							{5, 6}
    },
					1)
					.substr(0, 40),
			0));    // truncated
	CHECK(!m.parse(
			mask_file(
					0,
					{
							{200, 6}
    },
					1),
			0));    // chunk outside the map
	CHECK(m.empty() && m.tile_class(5 * 16, 6 * 16) == 0);
	CHECK(
			m.parse(mask_file(
							0,
							{
									{5, 6}
    },
							2),
					0));
	CHECK(m.tile_class(5 * 16, 6 * 16) == 2 && m.tile_class(5 * 16 + 15, 6 * 16 + 15) == 2);
	CHECK(m.tile_class(5 * 16 - 1, 6 * 16) == 0 && m.tile_class(5 * 16, 7 * 16) == 0);
	CHECK(m.tile_class(5 * 16 + c_world_tiles, 6 * 16 - c_world_tiles) == 2);    // the map wraps
	CHECK(m.near_mask(5, 6) && m.near_mask(4, 5) && m.near_mask(6, 7) && !m.near_mask(7, 6) && !m.near_mask(5, 8));
	CHECK(m.parse(mask_file(
						  0,
						  {
								  {0, 0}
    },
						  1),
				  0)
		  && m.near_mask(c_world_chunks - 1, c_world_chunks - 1));
	CHECK(m.parse(mask_file(
						  0,
						  {
								  {3, 3}
    },
						  3),
				  0)
		  && m.tile_class(3 * 16, 3 * 16) == 3);    // 3 is water
}

static void test_quilt() {
	const Palette_rgb        pal = make_palette();
	std::vector<Index_image> src = {make_source(64, 64, 1), make_source(64, 64, 2)};
	const Index_image        a   = Quilt(src, pal, 96, 32, 8, 8, 5);
	const Index_image        b   = Quilt(src, pal, 96, 32, 8, 8, 5);
	const Index_image        c   = Quilt(src, pal, 96, 32, 8, 8, 6);
	CHECK(a.w == 96 && a.h == 96 && a.px.size() == 96u * 96u);
	CHECK(a.px == b.px);    // deterministic for a seed
	CHECK(a.px != c.px);
	std::set<uint8_t> used;
	for (const Index_image& s : src) {
		used.insert(s.px.begin(), s.px.end());
	}
	bool only_source = true;
	for (const uint8_t v : a.px) {
		only_source = only_source && used.count(v) != 0;
	}
	CHECK(only_source);    // no colour that is not in the player's own frames
	// Wrap-safe: the join across the edge is as smooth as the joins inside (no seam at the wrap).
	auto jump = [&](int x0, int y0, int x1, int y1) {
		int d = 0;
		for (int k = 0; k < 4; k++) {
			d += std::abs(
					int(pal.c[size_t(3 * a.px[size_t(y0) * 96 + x0] + k % 3)])
					- int(pal.c[size_t(3 * a.px[size_t(y1) * 96 + x1] + k % 3)]));
		}
		return d;
	};
	long wrap_sum = 0, inner_sum = 0;
	for (int k = 0; k < 96; k++) {
		wrap_sum += jump(95, k, 0, k) + jump(k, 95, k, 0);
		inner_sum += jump(47, k, 48, k) + jump(k, 47, k, 48);
	}
	CHECK(wrap_sum < inner_sum * 3);
	// Parameters that cannot work give an all-zero picture, not a crash.
	CHECK(Quilt({}, pal, 96, 32, 8, 8, 5).px == std::vector<uint8_t>(96u * 96u, 0));
	CHECK(Quilt(src, pal, 100, 32, 8, 8, 5).px == std::vector<uint8_t>(100u * 100u, 0));
}

static void test_brightness_and_noise() {
	const Palette_rgb pal  = make_palette();
	const Index_image tex  = make_source(40, 40, 3);
	const auto        same = Brightness_map(tex, pal, 1.0f);
	std::set<uint8_t> used(tex.px.begin(), tex.px.end());
	bool              identity = true, closed = true;
	const auto        dimmer = Brightness_map(tex, pal, 0.6f);
	for (const uint8_t u : used) {
		identity = identity && same[u] == u;
		closed   = closed && used.count(dimmer[u]) != 0;
	}
	CHECK(identity && closed);
	CHECK(same[0] == 0 && dimmer[0] == 0);    // unused entries map to themselves
	bool in_range = true, steady = true;
	for (int k = 0; k < 400; k++) {
		const float x = float(k) * 0.37f - 20.f, y = float(k) * 0.11f + 3.f;
		const float v = Value_noise(x, y, 4);
		in_range      = in_range && v >= 0.f && v <= 1.f;
		steady        = steady && Value_noise(x, y, 4) == v && std::abs(Value_noise(x + 0.01f, y, 4) - v) < 0.05f;
	}
	CHECK(in_range && steady);
	CHECK(Value_noise(3.3f, 4.4f, 1) != Value_noise(3.3f, 4.4f, 2));
}

// Two textures with distinct, known indices: snow is indices 100.., rock 200..; every level maps to itself.
static void make_textures(Class_texture tex[2]) {
	for (int cl = 0; cl < 2; cl++) {
		tex[cl].tex.w = tex[cl].tex.h = 16;
		tex[cl].tex.px.assign(256, uint8_t(cl ? 200 : 100));
		for (auto& level : tex[cl].levels) {
			for (int i = 0; i < 256; i++) {
				level[size_t(i)] = uint8_t(i);
			}
		}
	}
}

static std::vector<uint8_t> grid(const Mask& m, int cx, int cy) {
	std::vector<uint8_t> cls(c_grid * c_grid);
	for (int j = 0; j < c_grid; j++) {
		for (int i = 0; i < c_grid; i++) {
			cls[size_t(j) * c_grid + i] = uint8_t(m.tile_class(cx * 16 + i - c_margin, cy * 16 + j - c_margin));
		}
	}
	return cls;
}

static void test_water() {
	Class_texture tex[2];
	make_textures(tex);
	Params par;
	par.tex_size = 16;
	Mask m;
	CHECK(
			m.parse(mask_file(
							0,
							{
									{10, 10}
    },
							3),
					0));
	Water_set water;
	for (int f = 0; f < 4; f++) {
		water.frames.push_back({});
		water.frames.back().fill(uint8_t(10 + f));
	}
	water.frames.push_back(water.frames[0]);    // a frame listed twice
	CHECK(water.usable());
	Chunk_layer none, wet, again;
	const auto  g = grid(m, 10, 10);
	Build_chunk_layer(g.data(), 10 * 16, 10 * 16, par, tex, nullptr, none);
	CHECK(!none.any);    // no water set: water tiles stay black
	Build_chunk_layer(g.data(), 10 * 16, 10 * 16, par, tex, &water, wet);
	Build_chunk_layer(g.data(), 10 * 16, 10 * 16, par, tex, &water, again);
	CHECK(wet.any && wet.idx == again.idx && wet.rim.empty());
	bool tiles_ok = true;
	for (int y = 0; y < c_chunk_px; y++) {
		for (int x = 0; x < c_chunk_px; x++) {
			const uint8_t v = wet.idx[size_t(y) * c_chunk_px + x];
			tiles_ok        = tiles_ok && wet.mode[size_t(y) * c_chunk_px + x] == layer_solid && v >= 10 && v <= 13
					   && v == wet.idx[size_t(y / 8 * 8) * c_chunk_px + x / 8 * 8];    // one frame a tile
		}
	}
	CHECK(tiles_ok);
	// A neighbour of the water chunk gets no snow fade from it.
	Chunk_layer next;
	Build_chunk_layer(grid(m, 11, 10).data(), 11 * 16, 10 * 16, par, tex, &water, next);
	CHECK(!next.any);
	Settings st;
	CHECK(Parse_settings("snow 1:0\nrock 2:0\nsize 1008\nwater 8:8 8:8 8:9\n", st) && st.water.size() == 3
		  && st.water[2].second == 9);
	CHECK(Parse_settings("snow 1:0\nrock 2:0\nsize 1008\n", st) && st.water.empty());
}

static void test_layer() {
	Class_texture tex[2];
	make_textures(tex);
	Params par;
	par.tex_size = 16;
	Mask m;
	CHECK(
			m.parse(mask_file(
							0,
							{
									{10, 10},
                                    {11, 10},
                                    {10, 11},
                                    {11, 11}
    },
							1),
					0));
	Chunk_layer empty, a, b, edge;
	const auto  none = grid(m, 2, 2);
	Build_chunk_layer(none.data(), 2 * 16, 2 * 16, par, tex, nullptr, empty);
	CHECK(!empty.any && empty.idx.empty() && empty.rim.empty());
	const auto inside = grid(m, 10, 10);
	Build_chunk_layer(inside.data(), 10 * 16, 10 * 16, par, tex, nullptr, a);
	Build_chunk_layer(inside.data(), 10 * 16, 10 * 16, par, tex, nullptr, b);
	CHECK(a.any && a.idx.size() == size_t(c_chunk_px) * c_chunk_px && a.mode.size() == a.idx.size());
	CHECK(a.idx == b.idx && a.mode == b.mode && a.rim == b.rim);    // a function of the mask
	// The chunk's own corner tile has mask on two sides and the neighbour's mask on the others: its core is solid.
	bool core_solid = true, all_snow = true;
	for (int y = 16; y < c_chunk_px; y++) {
		for (int x = 16; x < c_chunk_px; x++) {
			core_solid = core_solid && a.mode[size_t(y) * c_chunk_px + x] == layer_solid;
			all_snow   = all_snow && a.idx[size_t(y) * c_chunk_px + x] == 100;
		}
	}
	CHECK(core_solid && all_snow);
	// A chunk beside the mask: the fade is thin there; far pixels are none, rim pixels are listed.
	Build_chunk_layer(grid(m, 9, 10).data(), 9 * 16, 10 * 16, par, tex, nullptr, edge);
	CHECK(edge.any);
	size_t rim_count = 0, none_count = 0;
	for (size_t p = 0; p < edge.mode.size(); p++) {
		rim_count += edge.mode[p] == layer_rim;
		none_count += edge.mode[p] == layer_none;
	}
	CHECK(rim_count == edge.rim.size());
	bool reach_ok = true;
	for (const uint32_t e : edge.rim) {
		reach_ok = reach_ok && (e >> 16) >= 4 && (e >> 16) <= 24 && edge.mode[e & 0xFFFFu] == layer_rim;
	}
	CHECK(reach_ok);
	CHECK(none_count > 0 && rim_count > 0);
	// No fill on the far side of the chunk from the mask (more than 7 tiles away): the left edge column.
	bool far_none = true;
	for (int y = 0; y < c_chunk_px; y++) {
		far_none = far_none && edge.mode[size_t(y) * c_chunk_px] == layer_none;
	}
	CHECK(far_none);
	// With rock in the mask the texture is the rock one.
	Mask rm;
	CHECK(rm.parse(
			mask_file(
					0,
					{
							{10, 10}
    },
					2),
			0));
	Chunk_layer rock;
	Build_chunk_layer(grid(rm, 10, 10).data(), 10 * 16, 10 * 16, par, tex, nullptr, rock);
	size_t rock_px = 0, snow_px = 0;
	for (int y = 16; y < c_chunk_px; y++) {
		for (int x = 16; x < c_chunk_px; x++) {
			const size_t p = size_t(y) * c_chunk_px + x;
			rock_px += rock.idx[p] == 200;
			snow_px += rock.idx[p] == 100;
		}
	}
	CHECK(rock.any && rock_px > snow_px && rock_px + snow_px == size_t(c_chunk_px - 16) * (c_chunk_px - 16));
}

// A 40 x 20 picture, indices 0 (black) except a lit block at x 20..39.
static std::vector<uint8_t> make_frame(int pitch, int h) {
	std::vector<uint8_t> bits(size_t(pitch) * h, 0);
	for (int y = 0; y < h; y++) {
		for (int x = 20; x < pitch; x++) {
			bits[size_t(y) * pitch + x] = 50;
		}
	}
	return bits;
}

static void test_paint() {
	std::array<bool, 256> dark{};
	dark[0] = true;
	Chunk_layer layer;
	layer.any = true;
	layer.idx.assign(size_t(c_chunk_px) * c_chunk_px, 77);
	layer.mode.assign(layer.idx.size(), layer_none);
	for (int y = 0; y < 20; y++) {
		for (int x = 0; x < 40; x++) {
			layer.mode[size_t(y) * c_chunk_px + x] = x < 10 ? layer_solid : layer_rim;
			if (x >= 10) {
				layer.rim.push_back(uint32_t(y * c_chunk_px + x));
			}
		}
	}
	const int                  pitch = 40, h = 20;
	std::vector<uint8_t>       bits = make_frame(pitch, h);
	const auto                 orig = bits;
	const Clip                 clip{0, 0, pitch, h};
	std::vector<Pending_pixel> pending;
	Collect_rim(layer, 0, 0, clip, bits.data(), pitch, dark, pending);
	CHECK(bits == orig);    // phase 1 writes nothing
	// Rim pixels at x 10..19 are black; those with a drawn pixel within 10 columns (x >= 10) qualify.
	size_t want = 0;
	for (int y = 0; y < h; y++) {
		for (int x = 10; x < 20; x++) {
			want += (20 - x) <= 10;
		}
	}
	CHECK(pending.size() == want);
	Paint_solid(layer, 0, 0, clip, bits.data(), pitch, dark);
	for (const Pending_pixel& p : pending) {
		bits[p.offset] = p.value;
	}
	bool solid_ok = true, lit_ok = true;
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < pitch; x++) {
			const uint8_t v = bits[size_t(y) * pitch + x];
			if (x < 10) {
				solid_ok = solid_ok && v == 77;
			}
			if (x >= 20) {
				lit_ok = lit_ok && v == 50;    // drawn pixels are never covered
			}
		}
	}
	CHECK(solid_ok && lit_ok);
	// A rim pixel with nothing drawn within 10 pixels stays black.
	std::vector<uint8_t>       black(size_t(pitch) * h, 0);
	std::vector<Pending_pixel> none;
	Collect_rim(layer, 0, 0, clip, black.data(), pitch, dark, none);
	CHECK(none.empty());
	// The clip is respected: nothing outside it is touched, and a layer placed off-screen is harmless.
	std::vector<uint8_t> clipped = make_frame(pitch, h);
	Paint_solid(layer, 0, 0, Clip{2, 3, 6, 5}, clipped.data(), pitch, dark);
	size_t changed = 0;
	for (size_t k = 0; k < clipped.size(); k++) {
		changed += clipped[k] != orig[k];
	}
	CHECK(changed == 4u * 2u);
	std::vector<uint8_t> far = make_frame(pitch, h);
	Paint_solid(layer, 500, 500, clip, far.data(), pitch, dark);
	Paint_solid(layer, -500, -500, clip, far.data(), pitch, dark);
	CHECK(far == orig);
	// A layer shifted by an origin paints the same pixels shifted.
	std::vector<uint8_t> shifted = make_frame(pitch, h);
	Paint_solid(layer, 4, 2, clip, shifted.data(), pitch, dark);
	CHECK(shifted[size_t(2) * pitch + 4] == 77 && shifted[size_t(2) * pitch + 3] == 0 && shifted[size_t(1) * pitch + 4] == 0);
}

int main() {
	test_settings();
	test_mask();
	test_quilt();
	test_brightness_and_noise();
	test_layer();
	test_water();
	test_paint();
	if (failures) {
		std::cerr << failures << " check(s) failed\n";
		return 1;
	}
	std::cout << "voidfill_test: all checks passed\n";
	return 0;
}
