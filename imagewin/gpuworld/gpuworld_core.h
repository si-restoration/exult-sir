/*
 *  gpuworld_core.h - The parts of the Relit tier that need no SDL: the recorder's
 *  planes as Britannia Relit's two planes, light selection and the uniform blocks.
 *  Tested alone (gpuworld_test.cc), so the GPU passes can be split or moved later.
 *
 *  Copyright (C) 2026  The Exult Team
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
 *  The plane layout, the uniform blocks and the sky and sun values follow
 *  Britannia Relit's imagewin/gbuffer.h and lightrender.cc (Copyright (C) 2026
 *  Britannia Relit, GPL-2.0-or-later, https://github.com/britannia-relit/britannia-relit,
 *  commit f2fdb21680d1b3383d1d5e1d78c749745df64479).  Changed from there: the
 *  inputs come from our shaded-light recorder, and only the sun, the point
 *  lights and the grade are filled in.
 */
#ifndef GPUWORLD_CORE_H
#define GPUWORLD_CORE_H
#include <cstddef>
#include <cstdint>
#include <vector>

namespace Gpu_world_core {
	// Surface plane flags, as imagewin/gbuffer.h of Britannia Relit.
	enum Surface_flags : uint8_t {
		Face_top   = 0,
		Face_east  = 1,
		Face_south = 2,
		Unlit      = 4,
		Ground     = 8
	};

	// Our recorder's faces (shadedlight.h: shaded_face_*).
	enum Recorder_face : uint8_t {
		Rec_none    = 0,
		Rec_ground  = 1,
		Rec_top     = 2,
		Rec_south   = 3,
		Rec_east    = 4,
		Rec_rounded = 5,
		Rec_mask    = 7
	};

	// Material codes of the surface plane's A channel.
	enum Material : uint8_t {
		Solid   = 0,
		Organic = 1
	};

	constexpr int max_lights      = 64;
	constexpr int max_occ_passes  = 4;
	constexpr int lights_per_pass = 4;    // Pass k traces lights first_light[k] up to the next.

	// One pixel's recorder values as the surface plane (Z front, Z entry, flags,
	// material, each a byte) and the normal plane (x, y, 0, 0).  Our height map
	// is 1/16 lift and a lift is 4 pixels, so z in world units = height / 4.
	// The entry height is not recorded yet: 0, so a shadow ray finds every column
	// solid from the ground.
	void Make_pixel(uint8_t facing, uint16_t height, uint8_t nx, uint8_t ny, uint8_t* surface, uint8_t* normals);
	// A row of count pixels.  normal_xy holds 2 bytes a pixel (128 = flat).
	void Make_row(
			int count, const uint8_t* facing, const uint16_t* height, const uint8_t* normal_xy, uint8_t* surface, uint8_t* normals);

	struct Light {
		float x = 0, y = 0, z = 0;    // Pixel position and height (pixel units).
		float radius = 0;             // Pixels.
		float r = 1, g = 1, b = 1, intensity = 1;
		int   flags = 0;
	};

	// Keeps the strongest max lights (intensity * radius^2), in that order; the
	// rest are dropped.  Ties keep their order.
	void Select_lights(std::vector<Light>& lights, size_t max = max_lights);
	// Which traced pass a light belongs to, and how many occlusion passes n lights need.
	int Occlusion_passes(int light_count);
	int First_light(int pass);

	// The sun and the frame, in the recorder's units.
	struct Frame_params {
		int   width = 0, height = 0;
		float sun[3]      = {0, 0, 1};    // Our sun vector: x, y tiles, z lifts per tile.
		float sun_k       = 1;
		float lift_ratio  = 0.5f;    // Pixels per lift over pixels per tile.
		bool  sun_active  = false;
		int   light_count = 0;
		int   view_mode   = 0;    // Debug view of the shaders (0 = normal).
	};

	// The uniform blocks of frame.glsl (vec4 counts from gpuworld_layout.h).
	struct Frame_blocks {
		Frame_blocks();
		std::vector<float> frame, lights, scene, prints;

		float* at(int vec4) {
			return &frame[static_cast<size_t>(vec4) * 4];
		}
	};

	void Fill_frame(const Frame_params& p, Frame_blocks& b);
	// Packs the lights (position + height shift, radius, colour x intensity) into the lights block.
	void Fill_lights(const std::vector<Light>& lights, Frame_blocks& b);
	// Sets the first light the occlusion pass traces.
	void Set_pass(Frame_blocks& b, float first_light);
}    // namespace Gpu_world_core
#endif
