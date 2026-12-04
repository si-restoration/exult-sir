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
#include <iostream>
#include <sstream>

using namespace Void_fill_core;

namespace {
	constexpr int c_max_layers = 192;    // kept layers; the unused ones go when it is more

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

void Void_fill::refresh_config() {
	Void_fill& vf = get();
	vf.state      = State::unknown;
	vf.cache.clear();
	vf.mask       = Mask();
	vf.classes[0] = vf.classes[1] = Class_texture();
	vf.water                      = Water_set();
	vf.set                        = Settings();
	vf.built                      = 0;
	vf.painted                    = 0;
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
	if (!Parse_settings(cfg_text, set) || !mask.parse(msk_data, set.map_num)) {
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
	// A frame as an index picture (the part nearest the hot spot when it is larger than want, 0 for any size).
	auto frame_image = [&](int shnum, int frnum, int want) {
		Index_image  im;
		Shape_frame* fr = shapes.get_shape(shnum, frnum);
		if (!fr || fr->get_width() < (want ? want : set.patch) || fr->get_height() < (want ? want : set.patch)) {
			return im;
		}
		const int     w = fr->get_width(), h = fr->get_height();
		Image_buffer8 buf(w, h);
		buf.fill8(255);
		fr->paint_rle(&buf, fr->get_xleft(), fr->get_yabove());
		const int ox = want ? w - want : 0, oy = want ? h - want : 0;
		im.w = want ? want : w;
		im.h = want ? want : h;
		im.px.resize(size_t(im.w) * im.h);
		bool whole = true;
		for (int y = 0; y < im.h; y++) {
			for (int x = 0; x < im.w; x++) {
				const uint8_t v             = buf.get_bits()[size_t(y + oy) * w + x + ox];
				im.px[size_t(y) * im.w + x] = v;
				whole                       = whole && v != 255;
			}
		}
		if (!whole) {
			im = Index_image();
		}
		return im;
	};
	for (int cl = 0; cl < 2; cl++) {
		if (set.par.lattice) {
			// Origin's own blocks of four mountain tops, laid in ridge rows (voidfill_core.h, Lattice).
			const Ridge_rows&        spec = set.lattice[cl];
			std::vector<Index_image> imgs;
			size_t                   have = 0;
			for (const auto& b : spec.block) {
				Index_image im;
				im.w = im.h = 128;
				im.px.assign(128 * 128, 0);
				bool whole = true;
				for (int q = 0; q < 4 && whole; q++) {
					const Index_image fr = frame_image(b[size_t(q)].first, b[size_t(q)].second, 64);
					whole                = !fr.px.empty();
					for (int y = 0; y < 64 && whole; y++) {
						std::copy_n(&fr.px[size_t(y) * 64], 64, &im.px[size_t((q / 2) * 64 + y) * 128 + size_t(q % 2) * 64]);
					}
				}
				if (!whole) {
					im = Index_image();
				}
				have += !im.px.empty();
				imgs.push_back(std::move(im));
			}
			if (!have) {
				std::cerr << "void fill: no usable mountain blocks, fill off" << std::endl;
				return;
			}
			classes[cl].tex = Lattice(imgs, spec, set.par.tex_size / 128, set.par.seed + uint32_t(cl) * 101u);
			continue;
		}
		std::vector<Index_image> src;
		for (const auto& [shnum, frnum] : set.frames[size_t(cl)]) {
			Index_image im = frame_image(shnum, frnum, 0);
			if (!im.px.empty()) {
				src.push_back(std::move(im));
			}
		}
		if (src.empty()) {
			std::cerr << "void fill: no usable source frames, fill off" << std::endl;
			return;
		}
		classes[cl].tex = Quilt(src, pal, set.par.tex_size, set.patch, set.overlap, set.tries, set.par.seed + uint32_t(cl) * 101u);
		for (int k = 0; k < c_levels; k++) {
			classes[cl].levels[size_t(k)] = Brightness_map(classes[cl].tex, pal, c_level_min + float(k) * c_level_step);
		}
	}
	// Sea tiles (optional): the 8 x 8 flat frames the data file lists, by kind.
	auto sea_frames = [&](const std::vector<std::pair<int, int>>& list, const std::vector<uint32_t>& weight, Water_set& ws) {
		uint32_t total = 0;
		for (size_t k = 0; k < list.size(); k++) {
			Shape_frame* fr = shapes.get_shape(list[k].first, list[k].second);
			if (!fr || fr->get_width() != 8 || fr->get_height() != 8 || weight[k] == 0) {
				continue;
			}
			Image_buffer8 buf(8, 8);
			buf.fill8(255);
			fr->paint(&buf, fr->get_xleft(), fr->get_yabove());
			std::array<uint8_t, 64> tile;
			std::copy(buf.get_bits(), buf.get_bits() + 64, tile.begin());
			if (std::find(tile.begin(), tile.end(), uint8_t(255)) == tile.end()) {
				ws.frames.push_back(tile);
				total += weight[k];
				ws.cum.push_back(total);
			}
		}
	};
	if (!set.water.empty()) {
		Water_set ws;
		sea_frames(set.water, set.water_w, ws);
		for (const Water_kind& k : set.water_more) {
			ws.more.emplace_back();
			sea_frames(k.frames, k.weight, ws.more.back());
		}
		if (ws.usable()) {
			water = std::move(ws);
		} else {
			std::cerr << "void fill: water frames unusable, water tiles stay black" << std::endl;
		}
	}
	state = State::ready;
}

const Chunk_layer* Void_fill::layer_for(int cx, int cy) {
	if (!mask.near_mask(cx, cy)) {
		return nullptr;
	}
	const uint32_t key = uint32_t(cy) * c_world_chunks + uint32_t(cx);
	Entry&         e   = cache[key];
	e.used             = frame;
	if (!e.built) {
		uint8_t cls[c_grid * c_grid];
		for (int j = 0; j < c_grid; j++) {
			for (int i = 0; i < c_grid; i++) {
				cls[j * c_grid + i]
						= uint8_t(mask.tile_class(cx * c_chunk_tiles + i - c_margin, cy * c_chunk_tiles + j - c_margin));
			}
		}
		Build_chunk_layer(cls, cx * c_chunk_tiles, cy * c_chunk_tiles, set.par, classes, &water, e.layer);
		e.built = true;
		built++;
	}
	return e.layer.any ? &e.layer : nullptr;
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
	if (gwin->get_map()->get_num() != set.map_num || gwin->get_render_skip_lift() < 6) {
		return;
	}
	Image_buffer8* ib = gwin->get_win()->get_ib8();
	const int      bw = int(ib->get_width()), bh = int(ib->get_height());
	const Clip     clip{std::max(x, 0), std::max(y, 0), std::min(x + w, bw), std::min(y + h, bh)};
	if (clip.x1 <= clip.x0 || clip.y1 <= clip.y0) {
		return;
	}
	frame++;
	const int stx = gwin->get_scrolltx(), sty = gwin->get_scrollty();
	const int lox = gwin->get_scrolltx_lo(), loy = gwin->get_scrollty_lo();
	// Screen tile columns and rows touched by the rectangle (screen tile T covers x = T * 8 - lo ...).
	const int ti0 = (clip.x0 + lox) / 8, ti1 = (clip.x1 - 1 + lox) / 8;
	const int tj0 = (clip.y0 + loy) / 8, tj1 = (clip.y1 - 1 + loy) / 8;

	struct Placed {
		const Chunk_layer* layer;
		int                ox, oy;
	};

	std::vector<Placed> placed;
	auto                wrap = [](int t) {
        return (t % c_world_tiles + c_world_tiles) % c_world_tiles;
	};
	// Walk the screen in runs of tiles that lie in one world chunk.
	for (int tj = tj0; tj <= tj1;) {
		const int wty = wrap(sty + tj);
		const int rj  = wty % c_chunk_tiles;
		for (int ti = ti0; ti <= ti1;) {
			const int wtx = wrap(stx + ti);
			const int ri  = wtx % c_chunk_tiles;
			if (const Chunk_layer* layer = layer_for(wtx / c_chunk_tiles, wty / c_chunk_tiles)) {
				placed.push_back({layer, (ti - ri) * 8 - lox, (tj - rj) * 8 - loy});
			}
			ti += c_chunk_tiles - ri;
		}
		tj += c_chunk_tiles - rj;
	}
	if (placed.empty()) {
		trim_cache();
		return;
	}
	painted++;
	// Ground plane, like paint_chunk_flats: shaded light (torches, night ambient) reaches the fill.
	if (Shaded_light* const shaded = Shaded_light::recording()) {
		shaded->record_plane(clip.x0, clip.y0, clip.x1 - clip.x0, clip.y1 - clip.y0, 0, shaded_face_ground);
	}
	uint8_t*  bits  = ib->get_bits();
	const int pitch = int(ib->get_line_width());
	// Rim pixels are decided on the picture as the world drew it, then everything is painted.
	pending.clear();
	for (const Placed& p : placed) {
		Collect_rim(*p.layer, p.ox, p.oy, clip, bits, pitch, dark, pending);
	}
	for (const Placed& p : placed) {
		Paint_solid(*p.layer, p.ox, p.oy, clip, bits, pitch, dark);
	}
	for (const Pending_pixel& q : pending) {
		bits[q.offset] = q.value;
	}
	trim_cache();
}

void Void_fill::trim_cache() {
	if (cache.size() <= size_t(c_max_layers)) {
		return;
	}
	for (auto it = cache.begin(); it != cache.end();) {
		it = it->second.used != frame ? cache.erase(it) : std::next(it);
	}
}
