/*
 *  voidfill_core.cc - The pure passes of the void fill (no SDL, no game state).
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

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <stdexcept>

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

namespace Void_fill_core {
	const std::array<uint8_t, 64>& Water_set::pick(int kind, uint32_t hash) const {
		const Water_set* ws = this;
		if (kind >= 1 && size_t(kind) <= more.size() && more[size_t(kind) - 1].usable()) {
			ws = &more[size_t(kind) - 1];
		}
		if (ws->cum.size() == ws->frames.size() && !ws->cum.empty() && ws->cum.back() > 0) {
			const uint32_t r = hash % ws->cum.back();
			return ws->frames[size_t(std::upper_bound(ws->cum.begin(), ws->cum.end(), r) - ws->cum.begin())];
		}
		return ws->frames[hash % ws->frames.size()];
	}

	Index_image Lattice(const std::vector<Index_image>& imgs, const Ridge_rows& spec, int n, uint32_t seed) {
		Index_image out;
		out.w = out.h = n * 128;
		out.px.assign(size_t(out.w) * out.h, 0);
		const size_t nb = spec.block.size();
		if (n < 1 || imgs.size() != nb || nb == 0) {
			return out;
		}
		auto ok = [&](int b) {
			return b >= 0 && size_t(b) < nb && imgs[size_t(b)].px.size() == 128 * 128;
		};
		// Usable rows: a row whose blocks all lack pictures is never laid.
		std::vector<int> rows;
		for (size_t r = 0; r < spec.row.size(); r++) {
			bool any = false;
			for (size_t k = 0; k < spec.row[r].block.size(); k++) {
				any = any || (ok(spec.row[r].block[k]) && spec.row[r].count[k] > 0);
			}
			if (any && spec.row[r].weight > 0) {
				rows.push_back(int(r));
			}
		}
		if (rows.empty()) {
			return out;
		}
		Rng  rng{seed ? seed : 1u};
		auto pick = [&](const std::vector<std::pair<int, uint32_t>>& c) {
			uint64_t total = 0;
			for (const auto& e : c) {
				total += e.second;
			}
			uint64_t r = total ? (uint64_t(rng.next()) * total) >> 32 : 0;
			for (const auto& e : c) {
				if (r < e.second) {
					return e.first;
				}
				r -= e.second;
			}
			return c.back().first;
		};
		auto row_of = [&](int main) {
			for (int r : rows) {
				if (spec.row[size_t(r)].main == main) {
					return r;
				}
			}
			return -1;
		};
		std::vector<int> seq;
		for (int j = 0; j < n; j++) {
			std::vector<std::pair<int, uint32_t>> c;
			const int                             prev = seq.empty() ? -1 : spec.row[size_t(seq.back())].main;
			for (const auto& l : spec.below) {
				const int r = row_of(l.b);
				if (l.a == prev && r >= 0 && l.w > 0) {
					// The last row: only types that lead back to the first row, when there are any.
					bool back = j < n - 1;
					for (const auto& m : spec.below) {
						back = back || (m.a == l.b && m.b == spec.row[size_t(seq[0])].main && m.w > 0);
					}
					if (back) {
						c.emplace_back(r, l.w);
					}
				}
			}
			if (c.empty()) {
				for (int r : rows) {
					if (spec.row[size_t(r)].main != prev || rows.size() == 1) {
						c.emplace_back(r, spec.row[size_t(r)].weight);
					}
				}
			}
			seq.push_back(pick(c));
		}
		for (int j = 0; j < n; j++) {
			const Ridge_rows::Row&                row = spec.row[size_t(seq[size_t(j)])];
			std::vector<std::pair<int, uint32_t>> c;
			for (size_t k = 0; k < row.block.size(); k++) {
				if (ok(row.block[k]) && row.count[k] > 0) {
					c.emplace_back(row.block[k], row.count[k]);
				}
			}
			for (int i = 0; i < n; i++) {
				const Index_image& im = imgs[size_t(pick(c))];
				for (int y = 0; y < 128; y++) {
					std::copy_n(&im.px[size_t(y) * 128], 128, &out.px[size_t(j * 128 + y) * out.w + size_t(i) * 128]);
				}
			}
		}
		return out;
	}
}    // namespace Void_fill_core

namespace Void_fill_core {
	void Build_chunk_layer(
			const uint8_t* cls_in, int tx0, int ty0, const Params& par, const Class_texture tex[2], const Water_set* water,
			Chunk_layer& out) {
		constexpr int gm = c_margin, gw = c_grid, gh = c_grid, n = c_chunk_tiles;
		// Water tiles are not snow or rock: the fade below sees them as empty.
		uint8_t cls[c_grid * c_grid];
		bool    any_water = false;
		for (int k = 0; k < gw * gh; k++) {
			cls[k] = cls_in[k] >= 3 ? 0 : cls_in[k];
		}
		for (int j = 0; j < n && water && water->usable(); j++) {
			for (int i = 0; i < n; i++) {
				any_water = any_water || cls_in[(j + gm) * gw + i + gm] >= 3;
			}
		}
		out.any = false;
		out.idx.clear();
		out.mode.clear();
		out.rim.clear();
		bool any = false;
		for (int k = 0; k < gw * gh && !any; k++) {
			any = cls[k] != 0;
		}
		if ((!any && !any_water) || tex[0].tex.px.empty() || tex[1].tex.px.empty()) {
			return;
		}
		// Share of rock among the masked tiles round each tile: two box passes (a triangle of 7 tiles
		// each way), so a snow area turns into a rock area over several tiles, not at one edge.
		std::vector<float> sr(size_t(gw) * gh), sw(sr.size()), tmp(sr.size());
		for (size_t k = 0; k < sr.size(); k++) {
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
		constexpr int      cgw = n + 1;
		std::vector<float> cov(size_t(cgw) * cgw, 0.f), rock(cov.size(), 0.f), fade(cov.size(), 0.f), noise(cov.size(), 0.f);
		for (int j = 0; j <= n; j++) {
			for (int i = 0; i <= n; i++) {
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
				const float wx = float(tx0 + i), wy = float(ty0 + j);
				noise[k] = 0.65f * Value_noise(wx / par.noise_tiles, wy / par.noise_tiles, par.seed)
						   + 0.35f
									 * Value_noise(
											 wx / (par.noise_tiles * 0.43f) + 17.f, wy / (par.noise_tiles * 0.43f) + 5.f,
											 par.seed + 3);
			}
		}
		out.idx.assign(size_t(c_chunk_px) * c_chunk_px, 0);
		out.mode.assign(out.idx.size(), layer_none);
		for (int tj = 0; tj < n; tj++) {
			for (int ti = 0; ti < n; ti++) {
				const size_t k00 = size_t(tj) * cgw + ti, k10 = k00 + 1, k01 = k00 + cgw, k11 = k01 + 1;
				if (std::max({cov[k00], cov[k10], cov[k01], cov[k11], fade[k00], fade[k10], fade[k01], fade[k11]}) < 0.03f) {
					continue;
				}
				for (int sy = 0; sy < 8; sy++) {
					const float fv = (sy + 0.5f) / 8;
					for (int sx = 0; sx < 8; sx++) {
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
						const int   wx = (tx0 + ti) * 8 + sx, wy = (ty0 + tj) * 8 + sy;
						const float h1 = float(Hash(uint32_t(wx), uint32_t(wy), 11) >> 8) / float(1 << 24);
						const float h2 = float(Hash(uint32_t(wx), uint32_t(wy), 29) >> 8) / float(1 << 24);
						// Next to the mask: black touching a rim is filled; black beside deliberate black fades out.
						// The fade edge is a coherent noise field (blobs a few pixels across), not a per-pixel
						// dither, so the edge reads as ragged snow and not as a dotted line.
						uint8_t mode = layer_solid;
						if (c < 0.999f) {
							const float t     = std::clamp((f - 0.1f) / 0.4f, 0.f, 1.f);
							const float alpha = t * t * (3 - 2 * t);
							const float edge  = 0.6f * Value_noise(wx / 7.f, wy / 7.f, par.seed + 21)
											   + 0.3f * Value_noise(wx / 3.f, wy / 3.f, par.seed + 23) + 0.1f * h2;
							mode = edge > alpha ? layer_rim : layer_solid;
						}
						// Snow or rock: a coherent blob field against the smoothed class share, not per-pixel salt and pepper.
						const float cn = 0.7f * Value_noise(wx / 48.f, wy / 48.f, par.seed + 9)
										 + 0.3f * Value_noise(wx / 17.f, wy / 17.f, par.seed + 13);
						int cl = bil(rock) > std::clamp((cn - 0.5f) * 1.8f + 0.5f + par.rock_bias, 0.02f, 1.5f) ? 1 : 0;
						if (par.lattice) {
							// Whole frames: each tile keeps its own class; beyond the mask the nearer share decides.
							const int own = cls[size_t(tj + gm) * gw + size_t(ti + gm)];
							cl            = own ? own - 1 : (bil(rock) > 0.5f ? 1 : 0);
						}
						const float   cs    = std::clamp(c, 0.0f, 1.0f);
						const float   shade = par.edge_shade + (1 - par.edge_shade) * cs * cs * (3 - 2 * cs);
						const float   b     = (1 + (bil(noise) - 0.5f) * 2 * par.noise_amount) * shade;
						const int     lv    = std::clamp(int(std::floor((b - c_level_min) / c_level_step + h1)), 0, c_levels - 1);
						const size_t  p     = size_t(tj * 8 + sy) * c_chunk_px + size_t(ti * 8 + sx);
						const uint8_t src   = tex[cl].tex.px[size_t(wy % par.tex_size) * par.tex_size + (wx % par.tex_size)];
						// A lattice picture is Origin's own art: no brightness steps over it.
						out.idx[p]  = par.lattice ? src : tex[cl].levels[lv][src];
						out.mode[p] = mode;
						if (mode == layer_rim) {
							// How far a drawn pixel may be: 4 to 24 pixels, varying in blobs, so a black gap
							// beside water or a rim closes with a ragged edge and not a ruled strip.
							const int reach = 4 + int(20.f * Value_noise(wx / 9.f, wy / 9.f, par.seed + 31));
							out.rim.push_back(uint32_t(p) | (uint32_t(reach) << 16));
						}
						out.any = true;
					}
				}
			}
		}
		// Water tiles: the sea flat's own pixels, tile for tile, so they join the real sea without a seam.
		for (int tj = 0; tj < n && any_water; tj++) {
			for (int ti = 0; ti < n; ti++) {
				if (cls_in[(tj + gm) * gw + ti + gm] < 3) {
					continue;
				}
				const int   wtx = tx0 + ti, wty = ty0 + tj;
				const auto& fr = water->pick(cls_in[(tj + gm) * gw + ti + gm] - 3, Hash(uint32_t(wtx), uint32_t(wty), 41));
				for (int sy = 0; sy < 8; sy++) {
					for (int sx = 0; sx < 8; sx++) {
						const size_t p = size_t(tj * 8 + sy) * c_chunk_px + size_t(ti * 8 + sx);
						out.idx[p]     = fr[size_t(sy * 8 + sx)];
						out.mode[p]    = layer_solid;
					}
				}
				out.any = true;
			}
		}
	}

	void Collect_rim(
			const Chunk_layer& layer, int ox, int oy, const Clip& clip, const uint8_t* bits, int pitch,
			const std::array<bool, 256>& dark, std::vector<Pending_pixel>& pending) {
		for (const uint32_t entry : layer.rim) {
			const uint32_t p     = entry & 0xFFFFu;
			const int      reach = entry >> 16 ? int(entry >> 16) : 10;
			const int      X = ox + int(p % c_chunk_px), Y = oy + int(p / c_chunk_px);
			if (X < clip.x0 || X >= clip.x1 || Y < clip.y0 || Y >= clip.y1 || !dark[bits[size_t(Y) * pitch + X]]) {
				continue;
			}
			bool near_rim = false;
			for (int d = 2; d <= reach && !near_rim; d += 2) {
				const int xs[4] = {X - d, X + d, X, X};
				const int ys[4] = {Y, Y, Y - d, Y + d};
				for (int q = 0; q < 4; q++) {
					if (xs[q] >= clip.x0 && xs[q] < clip.x1 && ys[q] >= clip.y0 && ys[q] < clip.y1
						&& !dark[bits[size_t(ys[q]) * pitch + xs[q]]]) {
						near_rim = true;
					}
				}
			}
			if (near_rim) {
				pending.push_back({uint32_t(size_t(Y) * pitch + X), layer.idx[p]});
			}
		}
	}

	void Paint_solid(
			const Chunk_layer& layer, int ox, int oy, const Clip& clip, uint8_t* bits, int pitch,
			const std::array<bool, 256>& dark) {
		if (!layer.any) {
			return;
		}
		const int xa = std::max(clip.x0, ox), xb = std::min(clip.x1, ox + c_chunk_px);
		const int ya = std::max(clip.y0, oy), yb = std::min(clip.y1, oy + c_chunk_px);
		for (int Y = ya; Y < yb; Y++) {
			const uint8_t* mode = &layer.mode[size_t(Y - oy) * c_chunk_px];
			const uint8_t* idx  = &layer.idx[size_t(Y - oy) * c_chunk_px];
			uint8_t*       row  = bits + size_t(Y) * pitch;
			for (int X = xa; X < xb; X++) {
				if (mode[X - ox] == layer_solid && dark[row[X]]) {
					row[X] = idx[X - ox];
				}
			}
		}
	}
}    // namespace Void_fill_core

namespace Void_fill_core {
	bool Parse_settings(const std::string& text, Settings& out) {
		out = Settings();
		out.frames.assign(2, {});
		std::istringstream in(text);
		std::string        line;
		while (std::getline(in, line)) {
			std::istringstream ls(line);
			std::string        key;
			if (!(ls >> key) || key[0] == '#') {
				continue;
			}
			if (key == "snow" || key == "rock" || key == "water") {
				std::string f;
				int         kind = 0;
				while (ls >> f) {
					const auto colon = f.find(':');
					if (colon == std::string::npos) {
						// "water K ...": the sea of kind K.
						try {
							kind = key == "water" ? std::stoi(f) : 0;
						} catch (const std::exception&) {
							return false;
						}
						if (kind < 0 || kind > 8) {
							return false;
						}
						continue;
					}
					try {
						const auto star = f.find('*');
						const int  shp  = std::stoi(f.substr(0, colon));
						const int  frm
								= std::stoi(f.substr(colon + 1, star == std::string::npos ? std::string::npos : star - colon - 1));
						const long wgt = star == std::string::npos ? 1 : std::stol(f.substr(star + 1));
						if (wgt < 0 || wgt > 1000000) {
							return false;
						}
						if (key != "water") {
							out.frames[key == "rock"].emplace_back(shp, frm);
						} else if (kind == 0) {
							out.water.emplace_back(shp, frm);
							out.water_w.push_back(uint32_t(wgt));
						} else {
							if (out.water_more.size() < size_t(kind)) {
								out.water_more.resize(size_t(kind));
							}
							out.water_more[size_t(kind - 1)].frames.emplace_back(shp, frm);
							out.water_more[size_t(kind - 1)].weight.push_back(uint32_t(wgt));
						}
					} catch (const std::exception&) {
						return false;
					}
				}
			} else if (key == "block" || key == "row" || key == "rowbelow") {
				std::string name;
				ls >> name;
				if (name != "snow" && name != "rock") {
					return false;
				}
				Ridge_rows& rr = out.lattice[name == "rock"];
				// "A*N": A and N (N is 1 when no weight is given).
				auto split = [](const std::string& t, std::string& head) {
					const auto star = t.find('*');
					head            = t.substr(0, star);
					const long w    = star == std::string::npos ? 1 : std::stol(t.substr(star + 1));
					if (w < 0 || w > 100000000) {
						throw std::out_of_range("weight");
					}
					return uint32_t(w);
				};
				auto block_index = [&](const std::string& t) {
					const int b = std::stoi(t);
					if (b < 0 || size_t(b) >= rr.block.size()) {
						throw std::out_of_range("block");
					}
					return b;
				};
				try {
					std::string f, head;
					if (key == "block") {
						if (!(ls >> f)) {
							return false;
						}
						split(f, head);    // the count is for the reader; rows carry the weights
						std::array<std::pair<int, int>, 4> b;
						size_t                             p = 0;
						for (int q = 0; q < 4; q++) {
							const size_t      comma = head.find(',', p);
							const std::string cell  = head.substr(p, comma == std::string::npos ? std::string::npos : comma - p);
							const size_t      colon = cell.find(':');
							if (colon == std::string::npos || (q < 3 && comma == std::string::npos)) {
								return false;
							}
							b[size_t(q)] = {std::stoi(cell.substr(0, colon)), std::stoi(cell.substr(colon + 1))};
							p            = comma + 1;
						}
						rr.block.push_back(b);
					} else if (key == "row") {
						Ridge_rows::Row row;
						if (!(ls >> f)) {
							return false;
						}
						row.weight = split(f, head);
						row.main   = block_index(head);
						while (ls >> f) {
							const uint32_t w = split(f, head);
							row.block.push_back(uint16_t(block_index(head)));
							row.count.push_back(w);
						}
						rr.row.push_back(std::move(row));
					} else {
						while (ls >> f) {
							const uint32_t w  = split(f, head);
							const auto     gt = head.find('>');
							if (gt == std::string::npos) {
								return false;
							}
							rr.below.push_back({block_index(head.substr(0, gt)), block_index(head.substr(gt + 1)), w});
						}
					}
				} catch (const std::exception&) {
					return false;
				}
			} else if (key == "map") {
				ls >> out.map_num;
			} else if (key == "size") {
				ls >> out.par.tex_size;
			} else if (key == "patch") {
				ls >> out.patch;
			} else if (key == "overlap") {
				ls >> out.overlap;
			} else if (key == "tries") {
				ls >> out.tries;
			} else if (key == "seed") {
				ls >> out.par.seed;
			} else if (key == "noise_tiles") {
				ls >> out.par.noise_tiles;
			} else if (key == "noise_amount") {
				ls >> out.par.noise_amount;
			} else if (key == "rock_bias") {
				ls >> out.par.rock_bias;
			} else if (key == "edge_shade") {
				ls >> out.par.edge_shade;
			}
		}
		if (out.lattice[0].usable() && out.lattice[1].usable()) {
			// Origin's blocks (128 x 128 pixels) in ridge rows: the picture is n blocks across.
			out.par.lattice = true;
			return out.par.tex_size >= 128 && out.par.tex_size % 128 == 0 && out.par.noise_tiles > 1;
		}
		const int stride = out.patch - out.overlap;
		return !out.frames[0].empty() && !out.frames[1].empty() && out.patch > 0 && out.overlap > 0 && stride > out.overlap
			   && out.tries > 0 && out.par.tex_size > 0 && out.par.tex_size % stride == 0 && out.par.noise_tiles > 1;
	}

	bool Mask::parse(const std::string& data, int map_num) {
		chunks_.clear();
		near_.clear();
		if (data.size() < 12 || (data.compare(0, 8, "SIRVFM01") != 0 && data.compare(0, 8, "SIRVFM02") != 0)) {
			return false;
		}
		const bool v2 = data[7] == '2';
		auto       u8 = [&](size_t p) {
            return static_cast<uint8_t>(data[p]);
		};
		const int    msk_map = u8(8) | (u8(9) << 8);
		const int    n       = u8(10) | (u8(11) << 8);
		const size_t rec_len = v2 ? 130 : 66;
		if (msk_map != map_num || data.size() != 12 + size_t(n) * rec_len) {
			return false;
		}
		chunks_.resize(size_t(c_world_chunks) * c_world_chunks);
		for (int k = 0; k < n; k++) {
			const size_t p  = 12 + size_t(k) * rec_len;
			const int    cx = u8(p), cy = u8(p + 1);
			if (cx >= c_world_chunks || cy >= c_world_chunks) {
				chunks_.clear();
				return false;
			}
			auto rec = std::make_unique<std::array<uint8_t, 128>>();
			for (int t = 0; t < 256; t++) {
				const int v
						= v2 ? (u8(p + 2 + size_t(t / 2)) >> ((t % 2) * 4)) & 15 : (u8(p + 2 + size_t(t / 4)) >> ((t % 4) * 2)) & 3;
				(*rec)[size_t(t / 2)] = uint8_t((*rec)[size_t(t / 2)] | (v << ((t % 2) * 4)));
			}
			chunks_[size_t(cy) * c_world_chunks + size_t(cx)] = std::move(rec);
		}
		// The fade reaches 7 tiles, so a chunk next to a mask chunk can show fill.
		near_.assign(chunks_.size(), 0);
		for (int cy = 0; cy < c_world_chunks; cy++) {
			for (int cx = 0; cx < c_world_chunks; cx++) {
				if (!chunks_[size_t(cy) * c_world_chunks + size_t(cx)]) {
					continue;
				}
				for (int dy = -1; dy <= 1; dy++) {
					for (int dx = -1; dx <= 1; dx++) {
						near_[size_t((cy + dy + c_world_chunks) % c_world_chunks) * c_world_chunks
							  + size_t((cx + dx + c_world_chunks) % c_world_chunks)]
								= 1;
					}
				}
			}
		}
		return true;
	}

	int Mask::tile_class(int tx, int ty) const {
		if (chunks_.empty()) {
			return 0;
		}
		tx              = (tx % c_world_tiles + c_world_tiles) % c_world_tiles;
		ty              = (ty % c_world_tiles + c_world_tiles) % c_world_tiles;
		const auto& rec = chunks_[size_t(ty / c_chunk_tiles) * c_world_chunks + size_t(tx / c_chunk_tiles)];
		if (!rec) {
			return 0;
		}
		const int k = (ty % c_chunk_tiles) * c_chunk_tiles + (tx % c_chunk_tiles);
		return ((*rec)[size_t(k / 2)] >> ((k % 2) * 4)) & 15;
	}
}    // namespace Void_fill_core
