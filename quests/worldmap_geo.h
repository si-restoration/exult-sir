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
#ifndef WORLDMAP_GEO_H
#define WORLDMAP_GEO_H
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

/*
 *  Where the world lies on the map picture, and which part of the world is the overworld
 *  (docs/world_map.md). Read from worldmap_<game>.txt (format in the header of data/worldmap_si.txt).
 *  Pure logic: no game or SDL types. Without a file nothing is valid and the map falls back to the
 *  plain cheat-map layout.
 */
struct Geo_point {
	std::string name;
	int         tx = 0, ty = 0;
	float       px = 0, py = 0;
};

struct Geo_block {
	std::string name;
	int         cx0 = 0, cy0 = 0, cx1 = 0, cy1 = 0;    // Chunks, corners included.
};

struct Geo_entrance {
	int sx = 0, sy = 0;    // Surface tile.
	int dx = 0, dy = 0;    // Where it leads.
};

class World_geo {
public:
	// Parse text; bad lines go to 'errors' as "name:line: message" and are skipped. True when the file gives
	// a usable calibration (two or more points that are not in a line).
	bool parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors);
	bool parse(std::istream& in, const std::string& name, std::vector<std::string>& errors);

	bool valid() const {
		return ok;
	}

	void clear();
	// The picture size the file's numbers are for, and the world part of it.
	int picture_w = 201, picture_h = 200;
	// Used by the art pass only while there is no calibration: border pixels of the old cheat-map layout.
	int legacy_border = 0;
	int inner_x0 = 12, inner_y0 = 12, inner_x1 = 188, inner_y1 = 188;

	const std::vector<Geo_point>& points() const {
		return pts;
	}

	// Painted decoration inside the world part (the banner, the compass): never fogged. Picture pixels.
	const std::vector<Geo_block>& decor() const {
		return dec;
	}

	bool in_decor(int x, int y, int w, int h) const;

	const std::vector<Geo_block>& blocks() const {
		return blks;
	}

	const std::vector<Geo_entrance>& entrances() const {
		return ents;
	}

	// A tile on a picture of w x h pixels (the file's numbers scaled), and back.
	void to_picture(int tx, int ty, int w, int h, float& px, float& py) const;
	void to_tile(float px, float py, int w, int h, int& tx, int& ty) const;
	// The pixel is inside the world part of the picture.
	bool in_world_pixel(int x, int y, int w, int h) const;
	// The chunk lies in a block (not overworld).
	bool in_block(int cx, int cy) const;
	// The tile is on the overworld: on the picture's world part and in no block.
	bool is_overworld(int tx, int ty) const;
	// The surface tile of the entrance that leads nearest to (tx, ty); false when there are none.
	bool nearest_entrance(int tx, int ty, int& sx, int& sy) const;
	// Fit quality over the points, in picture pixels of the file's size.
	float rms_error() const;
	float max_error() const;

private:
	bool                      ok = false;
	std::vector<Geo_point>    pts;
	std::vector<Geo_block>    blks;
	std::vector<Geo_block>    dec;    // Reuses the block shape: corners in picture pixels; name "round" = ellipse.
	std::vector<Geo_entrance> ents;
	float                     ax = 0, bx = 0, ay = 0, by = 0;    // px = ax + bx * tx, py = ay + by * ty.
	bool                      fit();
};
#endif
