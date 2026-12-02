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
#ifndef WORLDMAP_ART_H
#define WORLDMAP_ART_H
#include <cstdint>
#include <vector>
class World_store;
/*
 *  The world map's painted look (docs/world_map.md): two self-contained
 *  passes with explicit inputs and outputs, no SDL and no game state, so
 *  they can be split across cores or moved to a GPU later.
 *    grade_backdrop     recolours the cheat-map picture for a style.
 *    compose_fog_soft   puts soft, dithered fog over the unexplored chunks.
 *  Pictures are 8-bit indices into a palette; the fog pass returns an image
 *  'ss' times larger each way. Index 255 is the picture's transparent value
 *  and passes through unchanged.
 */
enum class Art_style {
	classic,     // The stock picture, plain fog.
	enhanced,    // Warm parchment ramp with paper noise, blank parchment fog.
	modern       // Cool ramp with relief, pale mist fog with cloud noise.
};

// A palette of 224 usable entries (the cycling colours from 0xE0 are never chosen) and a lookup from RGB to
// the nearest entry. The lookup fills in as colours are asked for.
class Art_palette {
public:
	constexpr static int usable   = 224;
	uint32_t             rgb[256] = {};
	uint8_t              nearest(int r, int g, int b) const;

	uint8_t nearest(uint32_t want) const {
		return nearest(int((want >> 16) & 0xff), int((want >> 8) & 0xff), int(want & 0xff));
	}

private:
	mutable std::vector<int16_t> cells;
};

// Grade 'pix' (w x h) for 'style'. Classic copies it.
void grade_backdrop(const uint8_t* pix, int w, int h, const Art_palette& pal, Art_style style, std::vector<uint8_t>& out);
/*
 *  'graded' is the output of grade_backdrop. The result is (w*ss) x (h*ss). A source pixel in an unrevealed chunk
 *  gives fog and never a backdrop pixel; the soft edge lives inside revealed chunks (alpha from a blurred chunk
 *  mask, bilinear upsample, 4x4 Bayer dither to the palette). Pixel x maps to a tile as in compose_fog
 *  (worldmap_store.h). 'classic_fog' is the plain fog index used for Classic.
 */
void compose_fog_soft(
		const uint8_t* graded, int w, int h, int border, const World_store& store, int map, Art_style style, const Art_palette& pal,
		uint8_t classic_fog, int ss, std::vector<uint8_t>& out);
#endif
