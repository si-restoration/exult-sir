/*
 *  shadedweather.h - Weather in the "shaded light" renderer.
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

/*
 *  The weather Exult's effects show (overcast, clouds, fog, lightning,
 *  rain and snow) as changes of the shaded light: the sky's share of a
 *  pixel's light is dimmed by cloud patches, only where the pixel is open
 *  to the sky.
 *
 *  Like the rest of shaded light, everything is plain data: the sky map
 *  (R8 over the occlusion grid's columns, 255 = open, fading to 0 under
 *  cover), cloud masks (R8, one per cloud frame) and fixed-size records,
 *  so a shader can mirror the inline helpers below unchanged.
 */

#ifndef SHADEDWEATHER_H
#define SHADEDWEATHER_H 1

#include "shadedgrid.h"
#include "shadedlight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#ifdef _MSC_VER
#	include <intrin.h>
#endif

class Shape_frame;

/*
 *  One drifting cloud, as Clouds_effect has it: the world pixel of its
 *  sprite's origin (drawn at lift 0) and its frame.
 */
struct Shaded_cloud_source {
	long         wx, wy;
	Shape_frame* frame;
};

/*
 *  The weather the effects report, gathered every paint.
 */
struct Shaded_weather_input {
	std::vector<Shaded_cloud_source> clouds;
	bool                             clouds_effect = false;    // A Clouds_effect exists.
	bool                             fog           = false;    // A started Fog_effect.
	bool                             rain          = false;
	bool                             snow          = false;
	std::vector<Shaded_cloud_source> lit_clouds;    // The clouds as last lit (see Shaded_light::cloud_step_ms).
};

/*
 *  A cloud of the current paint (std430): world pixel of the sprite's
 *  origin and index into Shaded_weather_set::masks.
 */
struct Shaded_cloud {
	float   wx = 0.0f, wy = 0.0f;
	int32_t mask = 0;
	int32_t pad  = 0;
};

static_assert(sizeof(Shaded_cloud) == 16);

/*
 *  A soft coverage mask of a cloud frame (std430): w x h bytes at offset
 *  in Shaded_weather_set::mask_data, 0 = clear .. 255 = full cover; mask
 *  pixel (0, 0) is (x0, y0) pixels from the sprite's origin.
 */
struct Shaded_cloud_mask {
	int32_t  x0 = 0, y0 = 0, w = 0, h = 0;
	uint32_t offset = 0;
	int32_t  pad[3] = {0, 0, 0};
};

static_assert(sizeof(Shaded_cloud_mask) == 32);

// World pixels round the wrapped world.
constexpr int32_t shaded_world_pixels = c_num_tiles * c_tilesize;

/*
 *  Cloud cover on a grid of world pixels, so the light pass can sample it
 *  instead of working out the cover of every pixel.  Grid point (i, j) is
 *  the cover of world pixel (x0 + i * cell, y0 + j * cell); w x h is the
 *  pixel rectangle the map serves (x0, y0 are unwrapped, as the light pass's
 *  positions are).  With cell 1 a sample is exactly the per-pixel cover.
 */
struct Shaded_cloud_map {
	int                x0 = 0, y0 = 0, w = 0, h = 0, cell = 1;
	std::vector<float> cover;

	// Grid points per row and column.
	int grid_w() const {
		return w / cell + 2;
	}

	int grid_h() const {
		return h / cell + 2;
	}

	// Cover at world pixel position (world_x, world_y) (the pixel is the
	// floor), bilinear between grid points; -1 outside the rectangle.  The
	// world wraps: a position a world away is the same position.
	float sample(float world_x, float world_y) const {
		// shaded_world_pixels is named directly: MSVC 19.29 will not use a local constexpr in a lambda without a capture.
		auto rel = [](float v, int origin) {
			int d = static_cast<int>(std::floor(v)) - origin;
			while (d < 0) {
				d += shaded_world_pixels;
			}
			while (d >= shaded_world_pixels) {
				d -= shaded_world_pixels;
			}
			return d;
		};
		const int dx = rel(world_x, x0);
		const int dy = rel(world_y, y0);
		if (cover.empty() || dx >= w || dy >= h) {
			return -1.0f;
		}
		const int    gx = dx / cell, gy = dy / cell, gw = grid_w();
		const float  tx = static_cast<float>(dx - gx * cell) / static_cast<float>(cell);
		const float  ty = static_cast<float>(dy - gy * cell) / static_cast<float>(cell);
		const float* r0 = &cover[static_cast<size_t>(gy) * static_cast<size_t>(gw) + static_cast<size_t>(gx)];
		const float* r1 = r0 + gw;
		const float  a  = r0[0] + (r0[1] - r0[0]) * tx;
		const float  b  = r1[0] + (r1[1] - r1[0]) * tx;
		return a + (b - a) * ty;
	}
};

/*
 *  Which clouds can reach a world pixel.  A cloud's mask covers a rectangle of world pixels, so along each axis a
 *  bit per cloud (bit i: set.clouds[i]) is kept for each cell of shaded_cloud_cell_px pixels, wrapped round the world;
 *  a pixel's candidates are the clouds in both its column and its row.  The test is conservative (rectangles grown by
 *  a few pixels): the clouds it leaves out have a zero cover there, and the candidates are visited in cloud order, so
 *  the cover is exactly what the loop over all the clouds gives.  Up to 64 clouds; with more it is not valid.
 */
// Index of the lowest set bit of v (not 0).
inline int Shaded_lowest_bit(uint64_t v) {
#ifdef _MSC_VER
	unsigned long i = 0;
	_BitScanForward64(&i, v);
	return static_cast<int>(i);
#else
	return __builtin_ctzll(v);
#endif
}

constexpr int shaded_cloud_cell_shift = 5;
constexpr int shaded_cloud_cells_axis = shaded_world_pixels >> shaded_cloud_cell_shift;

struct Shaded_cloud_cells {
	bool                  valid = false;
	std::vector<uint64_t> cols;    // shaded_cloud_cells_axis entries when valid.
	std::vector<uint64_t> rows;
};

struct Shaded_moon_pass;

/*
 *  Everything the weather terms of the light pass read.
 */
struct Shaded_weather_set {
	const Shaded_grid_volume* grid = nullptr;    // Null: every pixel is open.
	// The sky map over the grid's columns: open_w x open_h, column (0, 0)
	// at world tile (open_tx, open_ty); 255 open .. 0 covered.
	int32_t                        open_w = 0, open_h = 0, open_tx = 0, open_ty = 0;
	std::vector<uint8_t>           open;
	std::vector<Shaded_cloud>      clouds;
	std::vector<Shaded_cloud_mask> masks;
	std::vector<uint8_t>           mask_data;
	// The coarse cover map (Shaded_cloud_map), or null for the per-pixel cover.
	const Shaded_cloud_map* cloud_map = nullptr;
	// Which clouds can reach a world pixel (Shaded_build_cloud_cells), so the per-pixel cover tests only those; not valid: it tests
	// all.
	Shaded_cloud_cells cloud_cells;
	// Lightning (FEAT-003): the flash map, -1 = none.
	Shaded_shadow_set flash;
	int32_t           flash_map = -1;
	// Rain and snow (FEAT-004): 1 per pixel painted by a drop.
	const uint8_t* particles = nullptr;
	// Sun and daylight (set when params.sun_active), over the sky map's
	// columns: the height in lifts of the sun's shadow ceiling above each
	// column (solid cover, and tree canopy with the opacity of the canopy
	// that casts it), and the daylight let into covered columns through
	// openings, 255 at an opening down to 0 at the reach.
	bool                 sun_on = false;
	std::vector<float>   sun_ceiling;
	std::vector<float>   sun_canopy;
	std::vector<uint8_t> sun_canopy_op;
	std::vector<uint8_t> day_open;
	// Per column, the highest sun ceiling and canopy opacity over the 3 x 3 columns round it (Shaded_cpu::build_sun_near;
	// empty: not built), so a point whose four columns cannot shade it is found without the blends.
	std::vector<float>   sun_near_max;
	std::vector<uint8_t> sun_near_op;
	bool                 sun_fast = true;    // Use sun_near_max (off: the plain blends, as the check compares).
	// The moons' pass (Shaded_light's moon_pass), or null: the light pass then does nothing for them.
	const Shaded_moon_pass* moon = nullptr;
};

/*
 *  The moonlight of a paint (set only while a moon is up and the option is on).  The brighter moon is traced as the
 *  sun is, through the unchanged Shaded_sun_term: view is the sun's parameters with the moon's direction and a sun_shade,
 *  sun_k, sun_fade and sun_indoor of 1, so its level is 1 where the moon reaches the pixel and 0 in shadow or under a
 *  roof; set holds the moon's own ceilings over the same grid.  The dimmer moon only adds fill by face and open sky.
 */
struct Shaded_moon_pass {
	bool                on    = false;
	bool                trace = false;    // Trace the brighter moon (off: face and open sky only).
	Shaded_light_params view{};
	Shaded_weather_set  set;
	float               k_bright = 0.0f;                    // Light the brighter moon adds, in lamp units.
	float               k_fill   = 0.0f;                    // The dimmer moon's.
	float               bright_rgb[3]{0.0f, 0.0f, 0.0f};    // Their colours, 0..1.
	float               fill_rgb[3]{0.0f, 0.0f, 0.0f};
	float               fill_x = 0.0f, fill_y = 0.0f, fill_z = 1.0f;    // The dimmer moon's direction (z in tiles).
};

/*
 *  Fill set.cloud_cells from its clouds and masks: for each cloud, the cells its mask's rectangle touches along each
 *  axis, grown by 2 pixels each way for the float rounding of the pixel test.  Not valid (the cover tests every
 *  cloud) when there are no clouds or more than 64.
 */
inline void Shaded_build_cloud_cells(Shaded_weather_set& set) {
	Shaded_cloud_cells& cells = set.cloud_cells;
	cells.valid               = false;
	if (set.clouds.empty() || set.clouds.size() > 64) {
		return;
	}
	cells.cols.assign(shaded_cloud_cells_axis, 0);
	cells.rows.assign(shaded_cloud_cells_axis, 0);
	auto mark = [](std::vector<uint64_t>& axis, float origin, int lo, int size, uint64_t bit) {
		// World pixels [origin + lo - 2, origin + lo + size + 2], wrapped.
		long first = (static_cast<long>(std::floor(origin)) + lo - 2) % shaded_world_pixels;
		first += first < 0 ? shaded_world_pixels : 0;
		const long last = first + size + 4;
		for (long c = first >> shaded_cloud_cell_shift; c <= (last >> shaded_cloud_cell_shift); c++) {
			axis[static_cast<size_t>(c % shaded_cloud_cells_axis)] |= bit;
		}
	};
	for (size_t i = 0; i < set.clouds.size(); i++) {
		const Shaded_cloud&      c   = set.clouds[i];
		const Shaded_cloud_mask& m   = set.masks[static_cast<size_t>(c.mask)];
		const uint64_t           bit = uint64_t(1) << i;
		mark(cells.cols, c.wx, m.x0, m.w, bit);
		mark(cells.rows, c.wy, m.y0, m.h, bit);
	}
	cells.valid = true;
}

/*
 *  The weather outputs of the light pass, indexed like the buffers (any
 *  may be null).
 */
struct Shaded_weather_out {
	uint8_t* sky   = nullptr;    // 0 = covered, else 1 + 254 * sky factor.
	uint8_t* fog   = nullptr;
	uint8_t* flash = nullptr;
	// The fog's amount and light on it, 0..255 (null: only the codes).
	uint8_t* fog_amt = nullptr;
	uint8_t* fog_lit = nullptr;
	// How much of the sun's light reaches the pixel, 0 (in its shade) to 255 (in the sun), for the sun's colour.
	uint8_t* sun = nullptr;
};

/*
 *  The sky map's column in front of a surface point p with normal n (half a tile along the normal's x and y), as
 *  Shaded_weather_open and Shaded_sun_term both take it: worked out once per pixel by the light pass and passed to both.
 *  ok is false without a grid or when the column is off it.
 */
struct Shaded_column_ref {
	float  qx = 0.0f, qy = 0.0f;
	int    tx = -1, ty = -1;
	size_t col = 0;
	bool   ok  = false;
};

// A grid column of world coordinate w (tiles), from the origin: into the world's 0 .. c_num_tiles - 1 (points are almost always
// inside it, so the division is for the rare one outside), or -1 off the grid's size.
inline int Shaded_grid_column(float w, int origin, int size) {
	int c = static_cast<int>(std::floor(w)) - origin;
	if (c < 0 || c >= c_num_tiles) {
		c %= c_num_tiles;
		c += c < 0 ? c_num_tiles : 0;
	}
	return c < size ? c : -1;
}

inline Shaded_column_ref Shaded_column_for(const Shaded_weather_set& set, const Shaded_point& p, const Shaded_normalf& n) {
	Shaded_column_ref ref;
	if (!set.grid || set.open_w <= 0 || set.open_h <= 0) {
		return ref;
	}
	ref.qx = p.x + 0.5f * n.x;
	ref.qy = p.y + 0.5f * n.y;
	ref.tx = Shaded_grid_column(ref.qx, set.open_tx, set.open_w);
	ref.ty = Shaded_grid_column(ref.qy, set.open_ty, set.open_h);
	ref.ok = ref.tx >= 0 && ref.ty >= 0;
	if (ref.ok) {
		ref.col = static_cast<size_t>(ref.ty) * static_cast<size_t>(set.open_w) + static_cast<size_t>(ref.tx);
	}
	return ref;
}

/*
 *  How open to the sky a surface point p with normal n is, 0..1.  The
 *  column sampled is the one in front of the face (half a tile along the
 *  normal's x and y).  At or above the column's cover (roof tops, open
 *  ground) it is 1; below it, the sky map bilinear over the 4 columns round
 *  that point, leaving out columns solid at p's lift (walls), so the sky
 *  light fades in at doorways and never comes through a wall.
 */
inline float Shaded_weather_open(const Shaded_weather_set& set, const Shaded_point& p, const Shaded_column_ref& ref) {
	const Shaded_grid_volume* vol = set.grid;
	if (!vol || set.open_w <= 0 || set.open_h <= 0) {
		return 1.0f;
	}
	auto column = [](float w, int origin, int size) {
		return Shaded_grid_column(w, origin, size);
	};
	if (!ref.ok) {
		return 1.0f;    // Off the grid: nothing known to cover it.
	}
	const float  qx  = ref.qx;
	const float  qy  = ref.qy;
	const size_t col = ref.col;
	if (p.z + 1.0f / 32.0f >= static_cast<float>(vol->sky[col])) {
		return 1.0f;
	}
	const int   lift = std::clamp(static_cast<int>(std::floor(p.z)), 0, vol->size_z - 1);
	const float gx   = qx - 0.5f;
	const float gy   = qy - 0.5f;
	const float fx   = gx - std::floor(gx);
	const float fy   = gy - std::floor(gy);
	const int   cx   = column(gx, set.open_tx, set.open_w);
	const int   cy   = column(gy, set.open_ty, set.open_h);
	float       wsum = 0.0f;
	float       vsum = 0.0f;
	for (int i = 0; i < 4; i++) {
		// Neighbours past the grid's edge are left out.
		const int x = cx < 0 ? -1 : cx + (i & 1);
		const int y = cy < 0 ? -1 : cy + (i >> 1);
		if (x < 0 || y < 0 || x >= set.open_w || y >= set.open_h || vol->opacity(x, y, lift) >= shaded_grid_sky_threshold) {
			continue;
		}
		const float w = ((i & 1) ? fx : 1.0f - fx) * ((i & 2) ? fy : 1.0f - fy);
		wsum += w;
		vsum += w * static_cast<float>(set.open[static_cast<size_t>(y) * static_cast<size_t>(set.open_w) + static_cast<size_t>(x)]);
	}
	if (wsum <= 1e-6f) {
		return static_cast<float>(set.open[col]) / 255.0f;
	}
	return vsum / (wsum * 255.0f);
}

inline float Shaded_weather_open(const Shaded_weather_set& set, const Shaded_point& p, const Shaded_normalf& n) {
	return Shaded_weather_open(set, p, Shaded_column_for(set, p, n));
}

/*
 *  Cloud cover over world point p, 0..1: p's ground projection (a cloud
 *  sprite is drawn at lift 0) in each cloud's mask, summed and capped at 1
 *  (darkening multiplied per cloud goes black where many overlap).
 */
inline float Shaded_cloud_cover_pixels(const Shaded_weather_set& set, const Shaded_point& p);

inline float Shaded_cloud_cover(const Shaded_weather_set& set, const Shaded_point& p) {
	if (set.cloud_map) {
		// Outside the map's rectangle (-1) the per-pixel cover below.
		const float c = set.cloud_map->sample(p.x * static_cast<float>(c_tilesize), p.y * static_cast<float>(c_tilesize));
		if (c >= 0.0f) {
			return c;
		}
	}
	return Shaded_cloud_cover_pixels(set, p);
}

inline float Shaded_cloud_cover_pixels(const Shaded_weather_set& set, const Shaded_point& p) {
	constexpr static auto world = static_cast<float>(shaded_world_pixels);
	// Shortest way round the wrapped world, in pixels.
	auto wrap = [](float d) {
		// Subtraction rather than fmod: the compiler may call fmod even when d is inside one world (no errno on macOS).
		while (d >= world) {
			d -= world;
		}
		while (d <= -world) {
			d += world;
		}
		if (d > world * 0.5f) {
			d -= world;
		} else if (d < -world * 0.5f) {
			d += world;
		}
		return d;
	};
	float cover = 0.0f;
	// One cloud's share of the cover at p (negative: p is outside it).
	auto share = [&](const Shaded_cloud& c) {
		const Shaded_cloud_mask& m = set.masks[static_cast<size_t>(c.mask)];
		// Most pixels are outside most clouds: test x before working out y.
		const float u  = wrap(p.x * static_cast<float>(c_tilesize) - c.wx);
		const int   mx = static_cast<int>(std::floor(u)) - m.x0;
		if (mx < 0 || mx >= m.w) {
			return -1.0f;
		}
		const float v  = wrap(p.y * static_cast<float>(c_tilesize) - c.wy);
		const int   my = static_cast<int>(std::floor(v)) - m.y0;
		if (my < 0 || my >= m.h) {
			return -1.0f;
		}
		return static_cast<float>(
					   set.mask_data[m.offset + static_cast<size_t>(my) * static_cast<size_t>(m.w) + static_cast<size_t>(mx)])
			   / 255.0f;
	};
	if (set.cloud_cells.valid) {
		// Only the clouds that can reach p's cell, in cloud order.
		auto cell = [](float world) {
			int c = static_cast<int>(std::floor(world * static_cast<float>(c_tilesize)));
			if (c < 0 || c >= shaded_world_pixels) {
				c %= shaded_world_pixels;
				c += c < 0 ? shaded_world_pixels : 0;
			}
			return c >> shaded_cloud_cell_shift;
		};
		uint64_t bits = set.cloud_cells.cols[static_cast<size_t>(cell(p.x))] & set.cloud_cells.rows[static_cast<size_t>(cell(p.y))];
		while (bits) {
			const float s = share(set.clouds[static_cast<size_t>(Shaded_lowest_bit(bits))]);
			bits &= bits - 1;
			if (s < 0.0f) {
				continue;
			}
			cover += s;
			if (cover >= 1.0f) {
				return 1.0f;
			}
		}
		return cover;
	}
	for (const Shaded_cloud& c : set.clouds) {
		const float s = share(c);
		if (s < 0.0f) {
			continue;
		}
		cover += s;
		if (cover >= 1.0f) {
			return 1.0f;
		}
	}
	return cover;
}

// Fog tables: 64 rows of 256, row code fk + 8 * fl (fog amount fk / 8, fog
// light fl / 7, both 0..7).
constexpr int shaded_fog_rows       = 64;
constexpr int shaded_fog_table_size = shaded_fog_rows * 256;

// Fog patches: value noise on a 32 x 32 lattice (wrapping), made once.
constexpr int shaded_fog_noise_size = 32;

inline std::array<float, shaded_fog_noise_size * shaded_fog_noise_size> Shaded_make_fog_noise() {
	std::array<float, shaded_fog_noise_size * shaded_fog_noise_size> t{};
	uint32_t                                                         h = 2463534242u;
	for (float& v : t) {
		h ^= h << 13;    // xorshift32, fixed seed.
		h ^= h >> 17;
		h ^= h << 5;
		v = static_cast<float>(h & 0xffffu) / 65535.0f;
	}
	return t;
}

inline const std::array<float, shaded_fog_noise_size * shaded_fog_noise_size> shaded_fog_noise = Shaded_make_fog_noise();

// Smooth value noise 0..1 at (x, y) lattice cells.
inline float Shaded_fog_noise_at(float x, float y) {
	const float fx     = std::floor(x);
	const float fy     = std::floor(y);
	float       u      = x - fx;
	float       v      = y - fy;
	u                  = u * u * (3.0f - 2.0f * u);
	v                  = v * v * (3.0f - 2.0f * v);
	constexpr int mask = shaded_fog_noise_size - 1;
	const int     x0   = static_cast<int>(fx) & mask;
	const int     y0   = static_cast<int>(fy) & mask;
	const int     x1   = (x0 + 1) & mask;
	const int     y1   = (y0 + 1) & mask;
	auto          at   = [](int cx, int cy) {
        return shaded_fog_noise[static_cast<size_t>(cy * shaded_fog_noise_size + cx)];
	};
	const float top = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * u;
	const float bot = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * u;
	return top + (bot - top) * v;
}

/*
 *  Density multiplier of the fog patches at world point p (tiles): 1 on
 *  average, 1 +- fog_variation at most, from large patches (8 tiles) and a
 *  few smaller ones (3 tiles), moved by the drift.
 */
inline float Shaded_fog_patch(const Shaded_light_params& params, const Shaded_point& p) {
	if (params.fog_variation <= 0.0f) {
		return 1.0f;
	}
	const float x = p.x + params.fog_drift_x;
	const float y = p.y + params.fog_drift_y;
	const float n
			= 0.7f * Shaded_fog_noise_at(x * 0.125f, y * 0.125f) + 0.3f * Shaded_fog_noise_at(x * 0.32f + 7.0f, y * 0.32f + 3.0f);
	return std::clamp(1.0f + params.fog_variation * (2.0f * n - 1.0f) * 1.4f, 0.0f, 2.0f);
}

/*
 *  How much fog is in front of point p (lifts above ground, tiles), as
 *  open to the sky as open, 0..7/8.  Thin at the Avatar (fog_near of the
 *  density at fog_clear tiles and less), thickening with the horizontal
 *  distance beyond (fog_distance tiles to 63 %), reaching fog_mix (the FOG
 *  palette's share) far off.  Height thins it by at most fog_depth (over
 *  fog_height lifts), so ground and objects get nearly the same fog; the
 *  patches vary it in the world's own tiles.
 */
inline float Shaded_fog_factor(const Shaded_light_params& params, const Shaded_point& p, float open) {
	if (open <= 0.0f || params.fog_density <= 0.0f) {
		return 0.0f;
	}
	constexpr static auto tiles = static_cast<float>(c_num_tiles);
	// Shortest way round the wrapped world, in tiles.
	auto wrap = [](float d) {
		while (d >= tiles) {
			d -= tiles;
		}
		while (d <= -tiles) {
			d += tiles;
		}
		if (d > tiles * 0.5f) {
			d -= tiles;
		} else if (d < -tiles * 0.5f) {
			d += tiles;
		}
		return d;
	};
	const float dx   = wrap(p.x - params.avatar_x);
	const float dy   = wrap(p.y - params.avatar_y);
	const float past = std::max(std::sqrt(dx * dx + dy * dy) - params.fog_clear, 0.0f);
	const float fade = 1.0f - std::exp(-past / std::max(params.fog_distance, 0.01f));
	const float d    = params.fog_near + (1.0f - params.fog_near) * fade;
	const float lift = 1.0f - std::exp(-std::max(p.z, 0.0f) / std::max(params.fog_height, 0.01f));
	const float h    = 1.0f - params.fog_depth * lift;
	return std::clamp(open * params.fog_density * params.fog_mix * d * h * Shaded_fog_patch(params, p), 0.0f, 7.0f / 8.0f);
}

// Lightning: flash tables of 8 rows of 256 (flash level 0..7), the
// flash's elevation, and the lift its shadow traces end at (the top of
// the occlusion grid).
constexpr int   shaded_flash_rows       = 8;
constexpr int   shaded_flash_table_size = shaded_flash_rows * 256;
constexpr float shaded_flash_elevation  = 50.0f;    // Degrees.
constexpr float shaded_flash_top        = static_cast<float>(shaded_grid_lifts);
constexpr int   shaded_flash_dump_first = 100;    // Number of the first flash dump.

/*
 *  The light level of a rain drop or snowflake pixel: the surface level
 *  beneath it (surface) under cover, the light scattered at its screen
 *  position (scattered: the sky and the lamps, no facing, no shadows) in
 *  the open, and between them as open (0..1) as the surface is.
 */
inline float Shaded_particle_level(float surface, float scattered, float open) {
	return surface + (scattered - surface) * open;
}

namespace Shaded_cpu {
	// The sky map of a grid volume (size_x x size_y): 255 for columns open
	// to the sky, and under cover 255 * (1 - d / fade_tiles) (at least 0)
	// with d the chamfer distance in tiles to the nearest open column,
	// reached only through columns clear at lift 1 (walls and closed doors
	// stop it).
	void build_sky_open(const Shaded_grid_volume& vol, float fade_tiles, std::vector<uint8_t>& open);
	// The soft coverage mask of an RLE frame (xleft, yabove, w x h): 255
	// for every painted pixel, padded by blur and box-blurred twice with
	// radius blur.  Appends the pixels to data and describes them in mask.
	void build_cloud_mask(
			const unsigned char* rle, int xleft, int yabove, int w, int h, int blur, std::vector<uint8_t>& data,
			Shaded_cloud_mask& mask);
	// The cover map of the pixel rectangle (x0, y0, w, h) with grid spacing
	// cell, from the per-pixel cover of set's clouds (set.cloud_map is
	// ignored).  A pure function of its inputs.
	void build_cloud_map(const Shaded_weather_set& set, int x0, int y0, int w, int h, int cell, Shaded_cloud_map& out);
	// The fog tables (shaded_fog_table_size bytes) from DAY and the game's
	// FOG palette (raw 6-bit colours): FOG fitted per channel as
	// a * DAY + b by least squares over the relit indices gives the fog's
	// share fog_mix = 1 - mean a (0.05..0.95) and colour b / fog_mix.  Row
	// fk + 8 * fl maps each relit DAY index to the DAY colour nearest (CIELAB,
	// lightness and hue weighted 4) DAY * (1 - fk / 8) + colour * (fl / 7) * (fk / 8); rows with fk = 0,
	// index 0 and the cycling colours are left as they are.
	void build_fog_tables(const uint8_t* day768, const uint8_t* fog768, float& fog_mix, float colour[3], uint8_t* table);
	// The grid's transmittance for the flash from p to target (both in
	// world tiles, tiles, lifts): a grid ray with its end cells skipped,
	// as for the lamps.
	float flash_grid_transmittance(const Shaded_grid_volume& vol, const Shaded_point& p, const Shaded_point& target);
	// The flash tables (shaded_flash_table_size bytes) from DAY and the
	// game's LIGHTNING palette (raw 6-bit colours): row k maps each relit
	// DAY index i to the DAY colour nearest (CIELAB, lightness weighted 4)
	// DAY[i] mixed k / 7 of the way to LIGHTNING[i]; row 0, index 0 and
	// the cycling colours are left as they are.
	void build_flash_table(const uint8_t* day768, const uint8_t* lightning768, uint8_t* table);
	// Mark every pixel an RLE frame (a drop or flake) paints at (xoff,
	// yoff), translucent ones too, as 1 in particle_mask, clipped to clip.
	void mark_spans(Shaded_scene_buffers& buf, const Shaded_rect& clip, const unsigned char* rle, int xoff, int yoff);
	// The sun's shadow ceilings over a volume's columns (size_x x size_y).
	// (dx, dy) is the unit direction towards the sun in the ground plane
	// and slope the lifts its ray climbs per tile.  A column's ceiling is
	// the highest, over the columns towards the sun, of their cover height
	// less what the ray has climbed to reach their near edge: a point of
	// the column below it is in shadow.  Solid cover is vol.sky (roofs,
	// walls); canopy_op is the opacity of the tallest canopy over a
	// column, and canopy the ceiling of that.  The ceilings start at -8
	// lifts (all clear).  Each column looks at most max_tiles tiles
	// towards the sun, so the cost is columns times that.
	void build_sun_ceiling(
			const Shaded_grid_volume& vol, float dx, float dy, float slope, int max_tiles, std::vector<float>& solid,
			std::vector<float>& canopy, std::vector<uint8_t>& canopy_op);
	// The highest solid ceiling and canopy opacity over the 3 x 3 columns round each column (clamped at the edges) of a
	// w x h grid: what Shaded_sun_term reads to skip the blends where nothing near can shade a point.
	void build_sun_near(
			int w, int h, const std::vector<float>& solid, const std::vector<uint8_t>& canopy_op, std::vector<float>& near_max,
			std::vector<uint8_t>& near_op);
	// The daylight map: 255 at a column open to the sky, falling to 0 at
	// reach tiles by the chamfer distance through covered columns clear at
	// lift 1 (open doors, doorways, bars as the grid's rules make them) and
	// through walls with an opening in them (windows, shutters: a column
	// with a clear gap between solid cells), which cost window_cost
	// tiles more to cross.
	void build_day_open(const Shaded_grid_volume& vol, float reach_tiles, float window_cost, std::vector<uint8_t>& open);
}    // namespace Shaded_cpu

/*
 *  Daylight (sun shadows, and the daylight let into covered places) at a
 *  surface point p with normal n, as the light pass has it.  level (0..1)
 *  multiplies the sky light of the pixel: 1 for a sunlit surface, down to
 *  1 - sun_shade in the sun's shadow, and indoors to 1 - sun_indoor where
 *  no daylight comes in.  lamp (0..1) scales the lamps' light there: they
 *  are off by day in the open.  cloud is the sky light's cloud term (1 =
 *  clear, less under a cloud), which weakens the sun's shade too.
 *
 *  Outdoors (the surface is at or above the cover over it): the sun is
 *  seen where the ceiling over its column is below it, softly, and where
 *  the face is turned to the sun.  Under cover: the daylight map's
 *  spill, and the sun's beam through an opening, found with a grid ray.
 */
struct Shaded_sun_result {
	float level = 1.0f;
	float lamp  = 1.0f;
};

// The sun's direction as a unit vector in tiles (x, y, z).
inline Shaded_normalf Shaded_sun_direction(const Shaded_light_params& params) {
	return Shaded_normalf{params.sun_x, params.sun_y, params.sun_z * params.tiles_per_lift};
}

// The face factor, 1 for a surface turned to the sun (ground and tops
// included), 0 for one turned away or at a grazing angle.
inline float Shaded_sun_face(const Shaded_light_params& params, const Shaded_normalf& n) {
	const Shaded_normalf l     = Shaded_sun_direction(params);
	const float          ndotl = n.x * l.x + n.y * l.y + n.z * l.z;
	return std::clamp(ndotl / std::max(l.z, 0.2f), 0.0f, 1.0f);
}

inline Shaded_sun_result Shaded_sun_term(
		const Shaded_light_params& params, const Shaded_weather_set& set, const Shaded_point& p, const Shaded_normalf& n,
		float cloud, const Shaded_column_ref& ref) {
	Shaded_sun_result         out;
	const float               face_lit = Shaded_sun_face(params, n);
	const float               face     = 1.0f - params.sun_face * (1.0f - face_lit);
	const Shaded_grid_volume* vol      = set.grid;
	const bool                have     = vol && set.open_w > 0 && set.open_h > 0
					  && set.sun_ceiling.size() >= static_cast<size_t>(set.open_w) * static_cast<size_t>(set.open_h);
	out.lamp = 1.0f - params.sun_fade;
	if (!have) {
		// Nothing known of the world round it: lit, by its face alone.
		out.level = 1.0f - params.sun_shade * params.sun_k * (1.0f - face) * cloud;
		return out;
	}
	auto column = [](float w, int origin, int size) {
		return Shaded_grid_column(w, origin, size);
	};
	if (!ref.ok) {
		out.level = 1.0f - params.sun_shade * params.sun_k * (1.0f - face) * cloud;
		return out;
	}
	const float  qx      = ref.qx;
	const float  qy      = ref.qy;
	const auto   w       = static_cast<size_t>(set.open_w);
	const size_t col     = ref.col;
	const bool   covered = p.z + 1.0f / 32.0f < static_cast<float>(vol->sky[col]);
	const float  soft    = std::max(params.sun_soft * params.sun_slope, 0.35f);    // Lifts of the penumbra.
	if (!covered && set.sun_fast && !set.sun_near_max.empty() && set.sun_near_op[col] == 0
		&& set.sun_near_max[col] <= p.z - 0.5f * soft - 0.01f) {
		// In the open, with every column the blend reads at least half a penumbra below the point and no canopy over
		// them: the point sees the sun in full (the sun's visibility is exactly 1: the clamp of a value past 1).
		out.level = 1.0f - params.sun_shade * params.sun_k * (1.0f - face) * cloud;
		return out;
	}
	// The four columns round the point (centres at +0.5), clamped at the
	// grid's edge.
	const float  gx  = qx - 0.5f;
	const float  gy  = qy - 0.5f;
	const float  fx  = gx - std::floor(gx);
	const float  fy  = gy - std::floor(gy);
	const int    cx  = std::clamp(column(gx, set.open_tx, set.open_w), 0, set.open_w - 1);
	const int    cy  = std::clamp(column(gy, set.open_ty, set.open_h), 0, set.open_h - 1);
	const int    cx1 = std::min(cx + 1, set.open_w - 1);
	const int    cy1 = std::min(cy + 1, set.open_h - 1);
	const size_t idx[4]
			= {static_cast<size_t>(cy) * w + static_cast<size_t>(cx), static_cast<size_t>(cy) * w + static_cast<size_t>(cx1),
			   static_cast<size_t>(cy1) * w + static_cast<size_t>(cx), static_cast<size_t>(cy1) * w + static_cast<size_t>(cx1)};
	const float tap[4] = {(1.0f - fx) * (1.0f - fy), fx * (1.0f - fy), (1.0f - fx) * fy, fx * fy};
	auto        blend  = [&](auto&& get) {
        return tap[0] * get(idx[0]) + tap[1] * get(idx[1]) + tap[2] * get(idx[2]) + tap[3] * get(idx[3]);
	};
	if (covered) {
		// Under cover: no sun, but what comes in through openings.
		float day = 0.0f;
		if (!set.day_open.empty()) {
			const float spill = blend([&](size_t i) {
									return static_cast<float>(set.day_open[i]);
								})
								/ 255.0f;
			day = 0.8f * spill * spill;
			if (params.sun_beams > 0.0f && spill > 0.0f && params.sun_z > 0.0f && p.z < shaded_flash_top) {
				// The beam: the grid's transmittance from the surface up
				// the sun's ray, which an opening lets through.
				const float        s = (shaded_flash_top - p.z) / params.sun_z;
				const Shaded_point from{p.x + 0.25f * n.x, p.y + 0.25f * n.y, p.z + 0.05f};
				const Shaded_point target{from.x + params.sun_x * s, from.y + params.sun_y * s, shaded_flash_top};
				const float        beam = Shaded_cpu::flash_grid_transmittance(*vol, from, target);
				day                     = std::max(day, std::min(beam * face, 1.0f) * params.sun_beams);
			}
		}
		out.level = 1.0f - params.sun_indoor * params.sun_fade * (1.0f - std::min(day, 1.0f));
		out.lamp  = 1.0f;
		return out;
	}
	auto seen = [&](float ceiling) {
		return std::clamp(0.5f - (ceiling - p.z) / soft, 0.0f, 1.0f);
	};
	float vis = seen(blend([&](size_t i) {
		return set.sun_ceiling[i];
	}));
	if (set.sun_canopy.size() == set.sun_ceiling.size()) {
		const float op = blend([&](size_t i) {
							 return static_cast<float>(set.sun_canopy_op[i]);
						 })
						 / 255.0f;
		const float cv = seen(blend([&](size_t i) {
			return set.sun_canopy[i];
		}));
		vis *= 1.0f - std::min(op * 1.5f, 1.0f) * (1.0f - cv);
	}
	out.level = 1.0f - params.sun_shade * params.sun_k * (1.0f - vis * face) * cloud;
	return out;
}

inline Shaded_sun_result Shaded_sun_term(
		const Shaded_light_params& params, const Shaded_weather_set& set, const Shaded_point& p, const Shaded_normalf& n,
		float cloud) {
	return Shaded_sun_term(params, set, p, n, cloud, Shaded_column_for(set, p, n));
}

// Synthetic tests over hand-built volumes; prints SHADED-WEATHER: TEST
// lines.  With the game's DAY and FOG palettes (raw 6-bit colours), also
// how well the fitted fog tables reproduce FOG, and with LIGHTNING the
// flash table's identities.  Returns the number of failures.
int Shaded_weather_selftest(
		const uint8_t* day768 = nullptr, const uint8_t* fog768 = nullptr, const uint8_t* lightning768 = nullptr);

#endif
