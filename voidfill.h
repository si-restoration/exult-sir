/*
 *  voidfill.h - Fill of the "never bothered" black rock of Origin's mountains.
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
#ifndef VOIDFILL_H
#define VOIDFILL_H
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
class Image_buffer8;

/*
 *  Void fill. Where a mod's data file marks tiles of the overworld as
 *  "unfinished black rock", the pixels that are still black after the world has
 *  been painted get a snow or rock texture instead. The texture is synthesised
 *  once, at start-up, from frames of the player's own shapes (the data file
 *  names them); nothing is shipped. Off unless config/video/void_fill is yes
 *  and the data files (<PATCH>/void_fill.txt and <PATCH>/void_fill.msk) exist;
 *  with either missing, nothing is painted and the output equals stock.
 */
namespace Void_fill_core {
	// A palette-index picture (a source frame, or the synthesised texture).
	struct Index_image {
		int                  w = 0;
		int                  h = 0;
		std::vector<uint8_t> px;
	};

	// Palette colours in the game's 0..63 range, used to compare indices.
	struct Palette_rgb {
		std::array<uint8_t, 768> c{};
	};

	// Quilt a seamless (toroidal) size x size texture out of source pictures:
	// blocks of patch x patch pixels overlapping by overlap pixels, each block
	// the best of tries random candidates, joined along a minimum-error cut.
	// size must be a multiple of patch - overlap. Deterministic for a seed.
	Index_image Quilt(
			const std::vector<Index_image>& sources, const Palette_rgb& pal, int size, int patch, int overlap, int tries,
			uint32_t seed);
	// For every index used by tex, the used index nearest to its colour times
	// factor (other entries map to themselves).
	std::array<uint8_t, 256> Brightness_map(const Index_image& tex, const Palette_rgb& pal, float factor);
	// Smooth value noise in 0..1 at (x, y) in noise cells (lattice hashed from seed).
	float Value_noise(float x, float y, uint32_t seed);
}    // namespace Void_fill_core

class Void_fill {
public:
	static Void_fill& get();
	// Paint the fill over the rectangle just painted by Game_render::paint_map.
	void paint(int x, int y, int w, int h);

	bool active() const {
		return state == State::ready;
	}

private:
	enum class State {
		unknown,
		off,
		ready
	};
	constexpr static int c_levels = 12;

	struct Class_texture {
		Void_fill_core::Index_image                    tex;
		std::array<std::array<uint8_t, 256>, c_levels> levels{};
	};

	State                 state        = State::unknown;
	int                   map_num      = 0;
	int                   tex_size     = 1024;
	int                   patch        = 32;
	int                   overlap      = 8;
	int                   tries        = 96;
	float                 noise_tiles  = 40.0f;
	float                 noise_amount = 0.16f;
	float    rock_bias = 0.25f;
	float                 edge_shade   = 0.7f;
	uint32_t              seed         = 7;
	Class_texture         classes[2];    // 0 snow (mask value 1), 1 rock (mask value 2).
	std::array<bool, 256> dark{};
	// Chunk table of the mask: 2 bits per tile (0 none, 1 snow, 2 rock), 64 bytes a chunk.
	std::vector<std::unique_ptr<std::array<uint8_t, 64>>> chunks;
	std::vector<float>                                    cov, rock, noise, fade;
	std::vector<unsigned char>                            snap;    // per-frame corner grids
	void                                                  init();
	bool                                                  load_mask(const std::string& data);
	bool load_config(const std::string& text, std::vector<std::vector<std::pair<int, int>>>& frames);
	int  tile_class(int tx, int ty) const;
};
#endif
