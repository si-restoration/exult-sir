/*
 *  voidfill_core.h - The pure passes of the void fill (no SDL, no game state).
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
#ifndef VOIDFILL_CORE_H
#define VOIDFILL_CORE_H
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/*
 *  Every function here takes pictures, tables and numbers and returns pictures
 *  or writes into a buffer it is given: nothing reads the game or the screen.
 *  Per-pixel work is therefore free to move to worker threads or a GPU pass
 *  (engineering policy rule 12).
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

	constexpr int   c_levels     = 12;
	constexpr float c_level_min  = 0.55f;
	constexpr float c_level_step = 0.055f;

	// A texture and its brightness levels (level k is the texture at c_level_min + k * c_level_step).
	struct Class_texture {
		Index_image                                    tex;
		std::array<std::array<uint8_t, 256>, c_levels> levels{};
	};

	// The sea flat as tiles: 8 x 8 frames, one picked per water mask tile by a hash of its position (a frame listed
	// twice is twice as likely). Empty when the data names no water.
	// With cum (cumulative weights, one per frame) a frame is picked in proportion to its weight.
	// more[k - 1] is the sea of kind k (mask value 3 + k): the look of the sea differs by region in Origin's map (plain,
	// waves, shore); a kind with no frames uses this set.
	struct Water_set {
		std::vector<std::array<uint8_t, 64>> frames;
		std::vector<uint32_t>                cum;
		std::vector<Water_set>               more;

		bool usable() const {
			return !frames.empty();
		}

		// The frame for a tile of the given kind, by a hash of the tile.
		const std::array<uint8_t, 64>& pick(int kind, uint32_t hash) const;
	};

	// Origin lays its mountain ranges out of BLOCKS: 2 x 2 mountain tops of 64 x 64 (16 x 16 tiles, on the chunk grid),
	// laid in rows; a row is mostly one block (a ridge row) and the row below it is another. The data file gives the
	// blocks, the rows and the order of rows, as counted in Origin's map:
	//   block K TL,TR,BL,BR*N   (K snow or rock; the blocks of K are numbered in the order of their lines)
	//   row K D*N X*n ...       N rows are mostly block D; such a row holds block X n times
	//   rowbelow K A>B*N        a row of mostly B lies below a row of mostly A, N times
	struct Ridge_rows {
		struct Row {
			int                   main   = 0;
			uint32_t              weight = 0;
			std::vector<uint16_t> block;    // blocks of the row
			std::vector<uint32_t> count;    // and how often
		};

		struct Below {
			int      a, b;
			uint32_t w;
		};

		std::vector<std::array<std::pair<int, int>, 4>> block;    // shape, frame: top left, top right, bottom left, bottom right
		std::vector<Row>                                row;
		std::vector<Below>                              below;

		bool usable() const {
			return !block.empty() && !row.empty();
		}
	};

	// Lay a seamless (toroidal) picture of n x n blocks (n * 128 pixels across). imgs[i] is the 128 x 128 picture of
	// block i (empty: never used). Row by row: the row type follows rowbelow from the row above (by weight; when the
	// data has no link, any other row type by its weight), the last row preferring a type that leads back to the first;
	// each block of a row is drawn from that row's blocks by count. Deterministic for a seed.
	Index_image Lattice(const std::vector<Index_image>& imgs, const Ridge_rows& spec, int n, uint32_t seed);

	// A sea kind named by the data: frames and weights.
	struct Water_kind {
		std::vector<std::pair<int, int>> frames;
		std::vector<uint32_t>            weight;
	};

	// The tuning of the layer builder (read from <PATCH>/void_fill.txt).
	struct Params {
		int      tex_size     = 1024;
		float    noise_tiles  = 40.0f;
		float    noise_amount = 0.16f;
		float    rock_bias    = 0.25f;
		float    edge_shade   = 0.7f;
		uint32_t seed         = 7;
		bool     lattice      = false;    // textures are Origin's blocks in ridge rows (Lattice), not quilted
	};

	constexpr int c_chunk_tiles  = 16;                              // a chunk is 16 x 16 tiles
	constexpr int c_chunk_px     = c_chunk_tiles * 8;               // 128 x 128 pixels
	constexpr int c_margin       = 7;                               // tiles of mask context round a chunk
	constexpr int c_grid         = c_chunk_tiles + 2 * c_margin;    // 30 x 30 tile classes
	constexpr int c_world_tiles  = 3072;                            // tiles across a map
	constexpr int c_world_chunks = c_world_tiles / c_chunk_tiles;

	// <PATCH>/void_fill.txt: the frames the textures are quilted from and the tuning.
	struct Settings {
		int                                           map_num = 0;
		int                                           patch   = 32;
		int                                           overlap = 8;
		int                                           tries   = 96;
		Params                                        par;
		std::vector<std::vector<std::pair<int, int>>> frames;        // [0] snow, [1] rock: shape, frame
		std::vector<std::pair<int, int>>              water;         // optional "water shape:frame ..." lines (sea flat frames)
		std::vector<uint32_t>                         water_w;       // weights of water (S:F*W; 1 when no weight is given)
		std::vector<Water_kind>                       water_more;    // "water K list": sea of kind K >= 1
		Ridge_rows                                    lattice[2];    // [0] snow, [1] rock
	};

	// Parse the text of void_fill.txt. False when a list is empty or the numbers cannot work.
	bool Parse_settings(const std::string& text, Settings& out);

	// <PATCH>/void_fill.msk: the tiles to fill, 2 bits each (0 none, 1 snow, 2 rock, 3 + k water of kind k), by chunk.
	// Two formats: SIRVFM01 (2 bits a tile, 0 to 3) and SIRVFM02 (4 bits a tile).
	class Mask {
	public:
		// Parse the file for map map_num. False (and the mask is left empty) on a bad header, a wrong
		// map, a wrong size or a chunk outside the map.
		bool parse(const std::string& data, int map_num);
		// Class of a tile (any tile number; the map wraps).
		int tile_class(int tx, int ty) const;

		// True when chunk (cx, cy) or one of its eight neighbours holds mask tiles.
		bool near_mask(int cx, int cy) const {
			return !near_.empty() && near_[size_t(cy) * c_world_chunks + size_t(cx)] != 0;
		}

		bool empty() const {
			return near_.empty();
		}

	private:
		std::vector<std::unique_ptr<std::array<uint8_t, 128>>> chunks_;    // 4 bits a tile
		std::vector<uint8_t>                                   near_;
	};

	// How a layer pixel is applied.
	enum Layer_mode : uint8_t {
		layer_none  = 0,    // nothing
		layer_solid = 1,    // paint where the world is black
		layer_rim   = 2     // paint where the world is black and a drawn (not black) pixel is within its reach
	};

	// The fill of one chunk: for each of its 128 x 128 pixels the palette index and the mode.
	// A function of the mask alone (not of what the world drew), so it is built once and kept.
	struct Chunk_layer {
		bool                  any = false;
		std::vector<uint8_t>  idx;     // c_chunk_px^2 palette indices
		std::vector<uint8_t>  mode;    // c_chunk_px^2 Layer_mode values
		std::vector<uint32_t> rim;     // layer_rim pixels: y * c_chunk_px + x in the low 16 bits, reach in pixels above (0 = 10)
	};

	// Build the layer of the chunk whose first tile is (tx0, ty0) (multiples of 16, inside the world).
	// cls holds c_grid x c_grid mask classes (0 none, 1 snow, 2 rock, 3 water) of the tiles from
	// (tx0 - c_margin, ty0 - c_margin). tex[0] is the snow texture and tex[1] the rock texture. Water tiles
	// are painted whole from water (when it is usable) and do not take part in the snow and rock fade.
	void Build_chunk_layer(
			const uint8_t* cls, int tx0, int ty0, const Params& par, const Class_texture tex[2], const Water_set* water,
			Chunk_layer& out);

	// The screen rectangle a call may touch, in buffer pixels (x1 and y1 exclusive).
	struct Clip {
		int x0, y0, x1, y1;
	};

	struct Pending_pixel {
		uint32_t offset;
		uint8_t  value;
	};

	// Phase 1 of painting a layer whose pixel (0, 0) sits at buffer pixel (ox, oy): decide the rim pixels
	// against the picture as the world drew it (dark[i] tells black from drawn) and note them in pending.
	// Writes nothing to bits, so every layer is decided before any is painted.
	void Collect_rim(
			const Chunk_layer& layer, int ox, int oy, const Clip& clip, const uint8_t* bits, int pitch,
			const std::array<bool, 256>& dark, std::vector<Pending_pixel>& pending);
	// Phase 2: paint the solid pixels of the layer that fall on black.
	void Paint_solid(
			const Chunk_layer& layer, int ox, int oy, const Clip& clip, uint8_t* bits, int pitch,
			const std::array<bool, 256>& dark);
}    // namespace Void_fill_core
#endif
