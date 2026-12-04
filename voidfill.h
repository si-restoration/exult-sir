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
#include "voidfill_core.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

/*
 *  Void fill. Where a mod's data file marks tiles of the overworld as
 *  "unfinished black rock", the pixels that are still black after the world has
 *  been painted get a snow or rock texture instead. The texture is synthesised
 *  once, at start-up, from frames of the player's own shapes (the data file
 *  names them); nothing is shipped. Off unless config/video/void_fill is yes
 *  and the data files (<PATCH>/void_fill.txt and <PATCH>/void_fill.msk) exist;
 *  with either missing, nothing is painted and the output equals stock.
 *
 *  The fill of each 16 x 16 tile chunk is built once, when the chunk first
 *  shows, and kept (voidfill_core.h); a frame only lays the kept layers over
 *  the pixels that are black.
 */
class Void_fill {
public:
	static Void_fill& get();
	// Paint the fill over the rectangle just painted by Game_render::paint_map.
	void paint(int x, int y, int w, int h);

	bool active() const {
		return state == State::ready;
	}

	// Read the option again (the Options window calls this); drops the kept layers.
	static void refresh_config();

	// Kept chunk layers and layers built so far (for the tests and the headless scenario).
	size_t cached_layers() const {
		return cache.size();
	}

	size_t layers_built() const {
		return built;
	}

	// Paints that laid at least one layer over the picture.
	size_t frames_painted() const {
		return painted;
	}

private:
	enum class State {
		unknown,
		off,
		ready
	};

	struct Entry {
		Void_fill_core::Chunk_layer layer;
		uint64_t                    used  = 0;
		bool                        built = false;
	};

	State                                      state = State::unknown;
	Void_fill_core::Settings                   set;
	Void_fill_core::Class_texture              classes[2];    // 0 snow (mask value 1), 1 rock (mask value 2).
	Void_fill_core::Water_set                  water;         // sea tiles for mask value 3 (empty: water tiles stay black).
	std::array<bool, 256>                      dark{};
	Void_fill_core::Mask                       mask;
	std::unordered_map<uint32_t, Entry>        cache;
	std::vector<Void_fill_core::Pending_pixel> pending;
	uint64_t                                   frame   = 0;
	size_t                                     built   = 0;
	size_t                                     painted = 0;
	void                                       init();
	const Void_fill_core::Chunk_layer*         layer_for(int cx, int cy);
	void                                       trim_cache();
};
#endif
