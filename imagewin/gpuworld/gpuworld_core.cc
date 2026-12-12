/*
 *  gpuworld_core.cc - See gpuworld_core.h.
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
 *  Sky, sun and grade values: Britannia Relit's compute_sky() for full
 *  daylight (Copyright (C) 2026 Britannia Relit, GPL-2.0-or-later, commit
 *  f2fdb21680d1b3383d1d5e1d78c749745df64479).
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "gpuworld_core.h"

#include "gpuworld_layout.h"

#include <algorithm>
#include <cmath>

namespace Gpu_world_core {
	void Make_pixel(uint8_t facing, uint16_t height, uint8_t nx, uint8_t ny, uint8_t* surface, uint8_t* normals) {
		const int z     = std::clamp<int>(static_cast<int>(std::lround(height / 4.0)), 0, 255);
		uint8_t   flags = Face_top;
		uint8_t   mat   = Solid;
		switch (facing & Rec_mask) {
		case Rec_none:
			flags = Unlit;
			break;
		case Rec_ground:
			flags = Face_top | Ground;
			break;
		case Rec_south:
			flags = Face_south;
			break;
		case Rec_east:
			flags = Face_east;
			break;
		case Rec_rounded:
			mat = Organic;
			break;
		default:
			break;
		}
		surface[0] = static_cast<uint8_t>(z);
		surface[1] = 0;
		surface[2] = flags;
		surface[3] = mat;
		normals[0] = nx;
		normals[1] = ny;
		normals[2] = 0;
		normals[3] = 0;
	}

	void Make_row(
			int count, const uint8_t* facing, const uint16_t* height, const uint8_t* normal_xy, uint8_t* surface,
			uint8_t* normals) {
		for (int i = 0; i < count; i++) {
			Make_pixel(facing[i], height[i], normal_xy[i * 2], normal_xy[i * 2 + 1], surface + i * 4, normals + i * 4);
		}
	}

	void Select_lights(std::vector<Light>& lights, size_t max) {
		auto power = [](const Light& l) {
			return l.intensity * l.radius * l.radius;
		};
		std::stable_sort(lights.begin(), lights.end(), [&](const Light& a, const Light& b) {
			return power(a) > power(b);
		});
		if (lights.size() > max) {
			lights.resize(max);
		}
	}

	int Occlusion_passes(int light_count) {
		// Pass 0 (sun, contact shadow, lights 0-1), then 2, 6 and 10 as far as there are lights.
		return light_count > 10 ? 4 : light_count > 6 ? 3 : light_count > 2 ? 2 : 1;
	}

	int First_light(int pass) {
		static const int first[max_occ_passes] = {0, 2, 6, 10};
		return first[std::clamp(pass, 0, max_occ_passes - 1)];
	}

	Frame_blocks::Frame_blocks()
			: frame(Layout_Frame::vec4_count * 4, 0.0f), lights(Layout_Lights::vec4_count * 4, 0.0f),
			  scene(Layout_Scene::vec4_count * 4, 0.0f), prints(Layout_Prints::vec4_count * 4, 0.0f) {}

	void Fill_frame(const Frame_params& p, Frame_blocks& b) {
		using namespace Layout_Frame;
		auto set = [&](int i, float x, float y, float z, float w) {
			float* v = b.at(i);
			v[0] = x, v[1] = y, v[2] = z, v[3] = w;
		};
		const float gw = static_cast<float>(p.width), gh = static_cast<float>(p.height);
		set(tex_size, gw, gh, 1.0f, static_cast<float>(p.view_mode));
		// Our sun z is the sine of the elevation over tiles-per-lift: the unit vector is (x, y, z * lift_ratio).
		float       dir[3] = {p.sun[0], p.sun[1], p.sun[2] * p.lift_ratio};
		const float len    = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
		if (len < 1e-4f) {
			dir[0] = 0.3f, dir[1] = 0.4f, dir[2] = 0.86f;
		} else {
			for (float& c : dir) {
				c /= len;
			}
		}
		const float sz         = std::clamp(dir[2], 0.05f, 1.0f);
		const float shadow_len = std::clamp(std::max(64.0f / std::tan(std::asin(sz)), 90.0f / sz), 24.0f, 600.0f);
		const bool  day        = p.sun_active && p.sun_k > 0.0f;
		const float k          = day ? 2.6f : 0.0f;
		set(sun_dir, dir[0], dir[1], dir[2], shadow_len);
		set(sun_color, 1.00f * k, 0.95f * k, 0.86f * k, day ? 0.95f : 0.0f);
		set(sky, day ? 0.20f : 0.07f, day ? 0.235f : 0.085f, day ? 0.31f : 0.16f, 1.0f);
		set(bounce, day ? 0.10f : 0.015f, day ? 0.085f : 0.015f, day ? 0.06f : 0.03f,
			static_cast<float>(std::clamp(p.light_count, 0, max_lights)));
		set(haze, 0, 0, 0, 0);
		set(pass, 0.0f, 1.0f, 0.0f, 0.0f);    // x: first light, y: contact shadow strength.
		set(view_rect, 0, 0, gw, gh);
		set(effects, 0.0f, 0.0f, 0.0f, gh);
		set(grade_dark, 0.93f, 0.92f, 1.06f, 1.10f);
		set(grade_light, 1.04f, 1.01f, 0.95f, 1.06f);
		set(day_info, day ? 1.0f : 0.0f, day ? 1.0f : 0.0f, dir[2], 0);
		set(moon2_dir, 0, 0, 1, 24);
		set(moon2_color, 0, 0, 0, 0);
		set(roofs, 0, 0, 0, 0);
		set(look, 0, 1, 0, 0);
		set(crt4, 0, 0, 1, 1);
		set(depth_cue, 0, 0, 0, 0);
	}

	void Fill_lights(const std::vector<Light>& lights, Frame_blocks& b) {
		std::fill(b.lights.begin(), b.lights.end(), 0.0f);
		int n = 0;
		for (const Light& l : lights) {
			if (n == max_lights) {
				break;
			}
			// Position in the texture's world units (pixel + height), radius in pixels.
			float* v = &b.lights[static_cast<size_t>(3 * n) * 4];
			v[0]     = l.x + l.z;
			v[1]     = l.y + l.z;
			v[2]     = l.z;
			v[3]     = l.radius;
			v[4]     = l.r * l.intensity;
			v[5]     = l.g * l.intensity;
			v[6]     = l.b * l.intensity;
			v[7]     = 0.0f;    // Steady, casts shadows.
			n++;
		}
	}

	void Set_pass(Frame_blocks& b, float first_light) {
		b.at(Layout_Frame::pass)[0] = first_light;
	}
}    // namespace Gpu_world_core
