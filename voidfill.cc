/*
 *  voidfill.cc - Fill of the "never bothered" black rock of Origin's mountains.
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
#include "voidfill.h"

#include "Configuration.h"
#include "databuf.h"
#include "fnames.h"
#include "gamemap.h"
#include "gamewin.h"
#include "ibuf8.h"
#include "iwin8.h"
#include "palette.h"
#include "shadedlight.h"
#include "shapeid.h"
#include "utils.h"
#include "vgafile.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <sstream>

namespace Void_fill_core {
	namespace {
		uint32_t Hash(uint32_t a, uint32_t b, uint32_t seed) {
			uint32_t h = seed * 0x9E3779B1u + a * 0x85EBCA6Bu + b * 0xC2B2AE35u;
			h ^= h >> 15;
			h *= 0x2C1B3C6Du;
			h ^= h >> 12;
			h *= 0x297A2D39u;
			h ^= h >> 15;
			return h;
		}

		struct Rng {
			uint32_t s;

			uint32_t next() {
				s ^= s << 13;
				s ^= s >> 17;
				s ^= s << 5;
				return s;
			}

			int below(int n) {
				return static_cast<int>(next() % static_cast<uint32_t>(n));
			}
		};

		inline int Colour_distance(const Palette_rgb& pal, int a, int b) {
			int d = 0;
			for (int k = 0; k < 3; k++) {
				const int e = int(pal.c[3 * a + k]) - int(pal.c[3 * b + k]);
				d += e * e;
			}
			return d;
		}

		// Minimum-error cut along a strip: err[line * depth_n + depth]. Returns, for each line,
		// the depth where the new block takes over (depths below it keep the existing pixels).
		std::vector<int> Min_cut(const std::vector<int>& err, int lines, int depth_n) {
			std::vector<int> cost(err), from(size_t(lines) * depth_n, 0);
			for (int l = 1; l < lines; l++) {
				for (int d = 0; d < depth_n; d++) {
					int best = std::numeric_limits<int>::max();
					int arg  = d;
					for (int dd = std::max(0, d - 1); dd <= std::min(depth_n - 1, d + 1); dd++) {
						if (cost[size_t(l - 1) * depth_n + dd] < best) {
							best = cost[size_t(l - 1) * depth_n + dd];
							arg  = dd;
						}
					}
					cost[size_t(l) * depth_n + d] += best;
					from[size_t(l) * depth_n + d] = arg;
				}
			}
			std::vector<int> cut(lines);
			int              d = 0;
			for (int k = 1; k < depth_n; k++) {
				if (cost[size_t(lines - 1) * depth_n + k] < cost[size_t(lines - 1) * depth_n + d]) {
					d = k;
				}
			}
			for (int l = lines - 1; l >= 0; l--) {
				cut[l] = d;
				d      = from[size_t(l) * depth_n + d];
			}
			return cut;
		}
	}    // namespace

	Index_image Quilt(
			const std::vector<Index_image>& sources, const Palette_rgb& pal, int size, int patch, int overlap, int tries,
			uint32_t seed) {
		Index_image out;
		out.w = out.h = size;
		out.px.assign(size_t(size) * size, 0);
		const int stride = patch - overlap;
		if (sources.empty() || stride <= overlap || size % stride != 0) {
			return out;
		}
		const int cnt = size / stride;
		Rng       rng{seed ? seed : 1u};
		auto      at = [&](int x, int y) -> uint8_t& {
			return out.px[size_t((y % size + size) % size) * size + ((x % size + size) % size)];
		};
		std::vector<uint8_t> cand(size_t(patch) * patch), best(size_t(patch) * patch);
		std::vector<char>    overlap_mask(size_t(patch) * patch), keep(size_t(patch) * patch);
		for (int j = 0; j < cnt; j++) {
			for (int i = 0; i < cnt; i++) {
				const int  x0 = i * stride, y0 = j * stride;
				const bool sideL = i > 0, sideR = i == cnt - 1, sideT = j > 0, sideB = j == cnt - 1;
				std::fill(overlap_mask.begin(), overlap_mask.end(), 0);
				bool any = false;
				for (int r = 0; r < patch; r++) {
					for (int c = 0; c < patch; c++) {
						const bool in = (sideL && c < overlap) || (sideR && c >= patch - overlap) || (sideT && r < overlap)
										|| (sideB && r >= patch - overlap);
						overlap_mask[size_t(r) * patch + c] = in;
						any                                 = any || in;
					}
				}
				// Best of several random candidates, by the colour error over the overlap.
				long long best_err = std::numeric_limits<long long>::max();
				for (int t = 0; t < (any ? tries : 1); t++) {
					const Index_image& s  = sources[rng.below(int(sources.size()))];
					const int          ox = rng.below(s.w - patch + 1), oy = rng.below(s.h - patch + 1);
					long long          err = 0;
					for (int r = 0; r < patch; r++) {
						for (int c = 0; c < patch; c++) {
							const uint8_t v             = s.px[size_t(oy + r) * s.w + ox + c];
							cand[size_t(r) * patch + c] = v;
							if (overlap_mask[size_t(r) * patch + c]) {
								err += Colour_distance(pal, v, at(x0 + c, y0 + r));
							}
						}
					}
					err = err * (1000 + rng.below(120));
					if (err < best_err) {
						best_err = err;
						best     = cand;
					}
				}
				// Cuts: pixels on the existing side of each overlap strip are kept.
				std::fill(keep.begin(), keep.end(), 0);
				auto side = [&](bool on, bool vertical, bool far_edge) {
					if (!on) {
						return;
					}
					std::vector<int> err(size_t(patch) * overlap);
					auto             pos = [&](int line, int depth, int& r, int& c) {
						const int d = far_edge ? patch - 1 - depth : depth;
						if (vertical) {
							r = line;
							c = d;
						} else {
							r = d;
							c = line;
						}
					};
					for (int line = 0; line < patch; line++) {
						for (int depth = 0; depth < overlap; depth++) {
							int r, c;
							pos(line, depth, r, c);
							err[size_t(line) * overlap + depth]
									= Colour_distance(pal, best[size_t(r) * patch + c], at(x0 + c, y0 + r));
						}
					}
					const std::vector<int> cut = Min_cut(err, patch, overlap);
					for (int line = 0; line < patch; line++) {
						for (int depth = 0; depth < cut[line]; depth++) {
							int r, c;
							pos(line, depth, r, c);
							keep[size_t(r) * patch + c] = 1;
						}
					}
				};
				side(sideL, true, false);
				side(sideR, true, true);
				side(sideT, false, false);
				side(sideB, false, true);
				for (int r = 0; r < patch; r++) {
					for (int c = 0; c < patch; c++) {
						if (!keep[size_t(r) * patch + c]) {
							at(x0 + c, y0 + r) = best[size_t(r) * patch + c];
						}
					}
				}
			}
		}
		return out;
	}

	std::array<uint8_t, 256> Brightness_map(const Index_image& tex, const Palette_rgb& pal, float factor) {
		std::array<uint8_t, 256> map{};
		std::array<bool, 256>    used{};
		for (int i = 0; i < 256; i++) {
			map[i] = uint8_t(i);
		}
		for (const uint8_t p : tex.px) {
			used[p] = true;
		}
		for (int i = 0; i < 256; i++) {
			if (!used[i]) {
				continue;
			}
			float target[3];
			for (int k = 0; k < 3; k++) {
				target[k] = std::min(63.0f, pal.c[3 * i + k] * factor);
			}
			float best = std::numeric_limits<float>::max();
			for (int j = 0; j < 256; j++) {
				if (!used[j]) {
					continue;
				}
				float d = 0;
				for (int k = 0; k < 3; k++) {
					const float e = pal.c[3 * j + k] - target[k];
					d += e * e;
				}
				if (d < best) {
					best   = d;
					map[i] = uint8_t(j);
				}
			}
		}
		return map;
	}

	float Value_noise(float x, float y, uint32_t seed) {
		const float fx = std::floor(x), fy = std::floor(y);
		const int   ix = int(fx), iy = int(fy);
		float       u = x - fx, v = y - fy;
		u        = u * u * (3 - 2 * u);
		v        = v * v * (3 - 2 * v);
		auto lat = [&](int a, int b) {
			return float(Hash(uint32_t(a), uint32_t(b), seed) >> 8) / float(1 << 24);
		};
		const float a = lat(ix, iy) + (lat(ix + 1, iy) - lat(ix, iy)) * u;
		const float b = lat(ix, iy + 1) + (lat(ix + 1, iy + 1) - lat(ix, iy + 1)) * u;
		return a + (b - a) * v;
	}
}    // namespace Void_fill_core

using namespace Void_fill_core;

namespace {
	constexpr int   c_world_tiles = 3072;
	constexpr int   c_chunk_w     = 192;
	constexpr float c_level_min   = 0.55f;
	constexpr float c_level_step  = 0.055f;

	std::string Read_all(const char* name) {
		std::string out;
		if (is_system_path_defined("<PATCH>") && U7exists(name)) {
			IFileDataSource ds(name, false);
			if (ds.good()) {
				ds.read(out, ds.getSize());
			}
		}
		return out;
	}
}    // namespace

Void_fill& Void_fill::get() {
	static Void_fill instance;
	return instance;
}

bool Void_fill::load_config(const std::string& text, std::vector<std::vector<std::pair<int, int>>>& frames) {
	frames.assign(2, {});
	std::istringstream in(text);
	std::string        line;
	while (std::getline(in, line)) {
		std::istringstream ls(line);
		std::string        key;
		if (!(ls >> key) || key[0] == '#') {
			continue;
		}
		if (key == "snow" || key == "rock") {
			std::string f;
			while (ls >> f) {
				const auto colon = f.find(':');
				if (colon == std::string::npos) {
					continue;
				}
				frames[key == "rock"].emplace_back(std::stoi(f.substr(0, colon)), std::stoi(f.substr(colon + 1)));
			}
		} else if (key == "map") {
			ls >> map_num;
		} else if (key == "size") {
			ls >> tex_size;
		} else if (key == "patch") {
			ls >> patch;
		} else if (key == "overlap") {
			ls >> overlap;
		} else if (key == "tries") {
			ls >> tries;
		} else if (key == "seed") {
			ls >> seed;
		} else if (key == "noise_tiles") {
			ls >> noise_tiles;
		} else if (key == "noise_amount") {
			ls >> noise_amount;
		} else if (key == "rock_bias") {
			ls >> rock_bias;
		} else if (key == "edge_shade") {
			ls >> edge_shade;
		}
	}
	const int stride = patch - overlap;
	return !frames[0].empty() && !frames[1].empty() && stride > overlap && overlap > 0 && tex_size > 0 && tex_size % stride == 0
		   && noise_tiles > 1;
}

bool Void_fill::load_mask(const std::string& data) {
	if (data.size() < 12 || data.compare(0, 8, "SIRVFM01") != 0) {
		return false;
	}
	auto u8 = [&](size_t p) {
		return static_cast<uint8_t>(data[p]);
	};
	const int msk_map = u8(8) | (u8(9) << 8);
	const int n       = u8(10) | (u8(11) << 8);
	if (msk_map != map_num || data.size() != 12 + size_t(n) * 66) {
		return false;
	}
	chunks.clear();
	chunks.resize(size_t(c_chunk_w) * c_chunk_w);
	for (int k = 0; k < n; k++) {
		const size_t p  = 12 + size_t(k) * 66;
		const int    cx = u8(p), cy = u8(p + 1);
		if (cx >= c_chunk_w || cy >= c_chunk_w) {
			return false;
		}
		auto rec = std::make_unique<std::array<uint8_t, 64>>();
		for (int b = 0; b < 64; b++) {
			(*rec)[b] = u8(p + 2 + b);
		}
		chunks[size_t(cy) * c_chunk_w + cx] = std::move(rec);
	}
	return true;
}

int Void_fill::tile_class(int tx, int ty) const {
	tx              = (tx % c_world_tiles + c_world_tiles) % c_world_tiles;
	ty              = (ty % c_world_tiles + c_world_tiles) % c_world_tiles;
	const auto& rec = chunks[size_t(ty / 16) * c_chunk_w + tx / 16];
	if (!rec) {
		return 0;
	}
	const int k = (ty % 16) * 16 + (tx % 16);
	return ((*rec)[k / 4] >> ((k % 4) * 2)) & 3;
}

void Void_fill::init() {
	state     = State::off;
	bool want = false;
	config->value("config/video/void_fill", want, false);
	if (!want) {
		return;
	}
	const std::string cfg_text = Read_all("<PATCH>/void_fill.txt");
	const std::string msk_data = Read_all("<PATCH>/void_fill.msk");
	if (cfg_text.empty() || msk_data.empty()) {
		return;
	}
	std::vector<std::vector<std::pair<int, int>>> frames;
	if (!load_config(cfg_text, frames) || !load_mask(msk_data)) {
		std::cerr << "void fill: bad data files, fill off" << std::endl;
		return;
	}
	// Reference colours: palette 0 (daylight), whatever the clock is showing.
	Palette ref;
	ref.load_index(0);
	Palette_rgb pal;
	for (int i = 0; i < 256; i++) {
		pal.c[3 * i]     = ref.get_red(i);
		pal.c[3 * i + 1] = ref.get_green(i);
		pal.c[3 * i + 2] = ref.get_blue(i);
		dark[i]          = std::max({pal.c[3 * i], pal.c[3 * i + 1], pal.c[3 * i + 2]}) <= 12;
	}
	Shapes_vga_file& shapes = Shape_manager::get_instance()->get_shapes();
	for (int cl = 0; cl < 2; cl++) {
		std::vector<Index_image> src;
		for (const auto& [shnum, frnum] : frames[cl]) {
			Shape_frame* fr = shapes.get_shape(shnum, frnum);
			if (!fr || fr->get_width() < patch || fr->get_height() < patch) {
				continue;
			}
			Index_image im;
			im.w = fr->get_width();
			im.h = fr->get_height();
			Image_buffer8 buf(im.w, im.h);
			buf.fill8(255);
			fr->paint_rle(&buf, fr->get_xleft(), fr->get_yabove());
			im.px.assign(buf.get_bits(), buf.get_bits() + size_t(im.w) * im.h);
			bool whole = true;
			for (uint8_t v : im.px) {
				whole = whole && v != 255;
			}
			if (whole) {
				src.push_back(std::move(im));
			}
		}
		if (src.empty()) {
			std::cerr << "void fill: no usable source frames, fill off" << std::endl;
			return;
		}
		classes[cl].tex = Quilt(src, pal, tex_size, patch, overlap, tries, seed + uint32_t(cl) * 101u);
		for (int k = 0; k < c_levels; k++) {
			classes[cl].levels[k] = Brightness_map(classes[cl].tex, pal, c_level_min + k * c_level_step);
		}
	}
	state = State::ready;
}

void Void_fill::paint(int x, int y, int w, int h) {
	if (state == State::unknown) {
		init();
	}
	if (state != State::ready) {
		return;
	}
	Game_window* gwin = Game_window::get_instance();
	// Outdoors only: under a roof the lift-5 tops are skipped and the black is cave rock.
	if (gwin->get_map()->get_num() != map_num || gwin->get_render_skip_lift() < 6) {
		return;
	}
	Image_buffer8* ib = gwin->get_win()->get_ib8();
	const int      bw = int(ib->get_width()), bh = int(ib->get_height());
	const int      x0 = std::max(x, 0), y0 = std::max(y, 0), x1 = std::min(x + w, bw), y1 = std::min(y + h, bh);
	if (x1 <= x0 || y1 <= y0) {
		return;
	}
	const int stx = gwin->get_scrolltx(), sty = gwin->get_scrollty();
	const int lox = gwin->get_scrolltx_lo(), loy = gwin->get_scrollty_lo();
	// Tile columns and rows touched by the rectangle (screen tile i covers x = i * 8 - lo ...).
	const int ti0 = (x0 + lox) / 8, ti1 = (x1 - 1 + lox) / 8;
	const int tj0 = (y0 + loy) / 8, tj1 = (y1 - 1 + loy) / 8;
	const int nx = ti1 - ti0 + 1, ny = tj1 - tj0 + 1;
	// Mask classes of the tiles round the rectangle (margin gm, for the smoothing of the class field).
	constexpr int        gm = 7;
	const int            gw = nx + 2 * gm, gh = ny + 2 * gm;
	std::vector<uint8_t> cls(size_t(gw) * gh);
	bool                 any = false;
	for (int j = 0; j < gh; j++) {
		for (int i = 0; i < gw; i++) {
			const int c             = tile_class(stx + ti0 + i - gm, sty + tj0 + j - gm);
			cls[size_t(j) * gw + i] = uint8_t(c);
			any                     = any || c != 0;
		}
	}
	if (!any) {
		return;
	}
	// Ground plane, like paint_chunk_flats: shaded light (torches, night ambient) reaches the fill.
	if (Shaded_light* const shaded = Shaded_light::recording()) {
		shaded->record_plane(x0, y0, x1 - x0, y1 - y0, 0, shaded_face_ground);
	}
	// Share of rock among the masked tiles round each tile: two box passes (a triangle of 7 tiles
	// each way), so a snow area turns into a rock area over several tiles, not at one edge.
	std::vector<float> sr(cls.size()), sw(cls.size()), tmp(cls.size());
	for (size_t k = 0; k < cls.size(); k++) {
		sr[k] = cls[k] == 2 ? 1.f : 0.f;
		sw[k] = cls[k] != 0 ? 1.f : 0.f;
	}
	auto blur = [&](std::vector<float>& g) {
		for (int pass = 0; pass < 2; pass++) {
			for (int j = 0; j < gh; j++) {
				for (int i = 0; i < gw; i++) {
					float sum = 0;
					for (int d = -3; d <= 3; d++) {
						sum += g[size_t(j) * gw + std::clamp(i + d, 0, gw - 1)];
					}
					tmp[size_t(j) * gw + i] = sum / 7;
				}
			}
			for (int j = 0; j < gh; j++) {
				for (int i = 0; i < gw; i++) {
					float sum = 0;
					for (int d = -3; d <= 3; d++) {
						sum += tmp[size_t(std::clamp(j + d, 0, gh - 1)) * gw + i];
					}
					g[size_t(j) * gw + i] = sum / 7;
				}
			}
		}
	};
	blur(sr);
	blur(sw);
	const int cgw = nx + 1;
	cov.assign(size_t(cgw) * (ny + 1), 0.f);
	rock.assign(cov.size(), 0.f);
	fade.assign(cov.size(), 0.f);
	noise.assign(cov.size(), 0.f);
	for (int j = 0; j <= ny; j++) {
		for (int i = 0; i <= nx; i++) {
			// Corner (i, j) is shared by tiles (i-1, j-1) .. (i, j).
			int   masked = 0;
			float rsum = 0, wsum = 0;
			for (int dj = 0; dj < 2; dj++) {
				for (int di = 0; di < 2; di++) {
					const size_t g = size_t(j + dj - 1 + gm) * gw + (i + di - 1 + gm);
					wsum += sw[g];
					if (cls[g] != 0) {
						masked++;
						rsum += sr[g] / std::max(sw[g], 1e-4f);
					}
				}
			}
			const size_t k = size_t(j) * cgw + i;
			cov[k]         = masked / 4.0f;
			rock[k]        = masked ? rsum / masked : 0.f;
			fade[k]        = wsum / 4;
			const float wx = float(stx + ti0 + i), wy = float(sty + tj0 + j);
			noise[k] = 0.65f * Value_noise(wx / noise_tiles, wy / noise_tiles, seed)
					   + 0.35f * Value_noise(wx / (noise_tiles * 0.43f) + 17.f, wy / (noise_tiles * 0.43f) + 5.f, seed + 3);
		}
	}
	unsigned char* bits  = ib->get_bits();
	const int      pitch = int(ib->get_line_width());
	// The picture as the world left it, to tell the black at a rim from the black beside the mask.
	snap.resize(size_t(pitch) * bh);
	for (int Y = y0; Y < y1; Y++) {
		std::copy(bits + size_t(Y) * pitch, bits + size_t(Y) * pitch + bw, snap.begin() + size_t(Y) * pitch);
	}
	for (int tj = 0; tj < ny; tj++) {
		for (int ti = 0; ti < nx; ti++) {
			const size_t k00 = size_t(tj) * cgw + ti, k10 = k00 + 1, k01 = k00 + cgw, k11 = k01 + 1;
			if (std::max({cov[k00], cov[k10], cov[k01], cov[k11], fade[k00], fade[k10], fade[k01], fade[k11]}) < 0.03f) {
				continue;
			}
			for (int sy = 0; sy < 8; sy++) {
				const int Y = (tj + tj0) * 8 - loy + sy;
				if (Y < y0 || Y >= y1) {
					continue;
				}
				const float fv = (sy + 0.5f) / 8;
				for (int sx = 0; sx < 8; sx++) {
					const int X = (ti + ti0) * 8 - lox + sx;
					if (X < x0 || X >= x1) {
						continue;
					}
					unsigned char& px = bits[size_t(Y) * pitch + X];
					if (!dark[snap[size_t(Y) * pitch + X]]) {
						continue;
					}
					const float fu  = (sx + 0.5f) / 8;
					auto        bil = [&](const std::vector<float>& g) {
						const float a = g[k00] + (g[k10] - g[k00]) * fu;
						const float b = g[k01] + (g[k11] - g[k01]) * fu;
						return a + (b - a) * fv;
					};
					const float c = bil(cov);
					const float f = bil(fade);
					if (c <= 0 && f < 0.05f) {
						continue;
					}
					float alpha = 1.0f;
					if (c < 0.999f) {
						// Next to the mask: black touching a rim is filled; black beside deliberate black fades out.
						bool near_rim = false;
						for (int d = 2; d <= 10 && !near_rim; d += 2) {
							const int xs[4] = {X - d, X + d, X, X};
							const int ys[4] = {Y, Y, Y - d, Y + d};
							for (int q = 0; q < 4; q++) {
								if (xs[q] >= x0 && xs[q] < x1 && ys[q] >= y0 && ys[q] < y1
									&& !dark[snap[size_t(ys[q]) * pitch + xs[q]]]) {
									near_rim = true;
								}
							}
						}
						if (!near_rim) {
							const float t = std::clamp((f - 0.1f) / 0.4f, 0.f, 1.f);
							alpha         = t * t * (3 - 2 * t);
						}
					}
					const int   wx = (stx + ti0 + ti) * 8 + sx, wy = (sty + tj0 + tj) * 8 + sy;
					const float h1 = float(Hash(uint32_t(wx), uint32_t(wy), 11) >> 8) / float(1 << 24);
					const float h2 = float(Hash(uint32_t(wx), uint32_t(wy), 29) >> 8) / float(1 << 24);
					if (h2 > alpha) {
						continue;
					}
					// Snow or rock: a coherent blob field against the smoothed class share, not per-pixel salt and pepper.
					const float cn    = 0.7f * Value_noise(wx / 48.f, wy / 48.f, seed + 9)
										+ 0.3f * Value_noise(wx / 17.f, wy / 17.f, seed + 13);
					const int   cl    = bil(rock) > std::clamp((cn - 0.5f) * 1.8f + 0.5f + rock_bias, 0.02f, 1.5f) ? 1 : 0;
					const float cs    = std::clamp(c, 0.0f, 1.0f);
					const float shade = edge_shade + (1 - edge_shade) * cs * cs * (3 - 2 * cs);
					const float b     = (1 + (bil(noise) - 0.5f) * 2 * noise_amount) * shade;
					const int   lv    = std::clamp(int(std::floor((b - c_level_min) / c_level_step + h1)), 0, c_levels - 1);
					px = classes[cl].levels[lv][classes[cl].tex.px[size_t(wy % tex_size) * tex_size + (wx % tex_size)]];
				}
			}
		}
	}
}
