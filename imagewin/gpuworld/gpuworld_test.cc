/*
 *  gpuworld_test.cc - Tests of gpuworld_core (no SDL, no GPU).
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
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "gpuworld_core.h"
#include "gpuworld_layout.h"

#include <cmath>
#include <cstdio>

namespace {
	int failures = 0;

	void Check(bool ok, const char* what) {
		if (!ok) {
			std::printf("FAIL: %s\n", what);
			failures++;
		}
	}

	using namespace Gpu_world_core;

	void Planes() {
		uint8_t s[4], n[4];
		Make_pixel(Rec_none, 100, 7, 9, s, n);
		Check(s[2] == Unlit, "no face is unlit");
		Make_pixel(Rec_ground, 0, 128, 128, s, n);
		Check(s[2] == (Face_top | Ground) && s[0] == 0, "ground flag, z 0");
		Make_pixel(Rec_south, 64, 1, 2, s, n);
		Check(s[2] == Face_south && s[0] == 16, "south face, height 64/16ths = 16 world units");
		Check(n[0] == 1 && n[1] == 2 && n[2] == 0, "normal copied");
		Make_pixel(Rec_east, 0, 0, 0, s, n);
		Check(s[2] == Face_east, "east face");
		Make_pixel(Rec_rounded, 0, 0, 0, s, n);
		Check(s[2] == Face_top && s[3] == Organic, "rounded is organic");
		Make_pixel(Rec_top, 65535, 0, 0, s, n);
		Check(s[0] == 255 && s[1] == 0, "z clamps to 255, entry 0");
		// The recorder's other bits above the face mask are ignored.
		Make_pixel(static_cast<uint8_t>(0x80 | Rec_east), 0, 0, 0, s, n);
		Check(s[2] == Face_east, "face mask");
		const uint8_t  facing[3] = {Rec_ground, Rec_south, Rec_none};
		const uint16_t height[3] = {0, 8, 0};
		const uint8_t  nxy[6]    = {128, 128, 5, 6, 128, 128};
		uint8_t        so[12], no[12];
		Make_row(3, facing, height, nxy, so, no);
		Check(so[4 + 0] == 2 && so[4 + 2] == Face_south && no[4] == 5 && no[5] == 6 && so[8 + 2] == Unlit, "row");
	}

	void Lights() {
		std::vector<Light> v;
		for (int i = 0; i < 70; i++) {
			Light l;
			l.radius    = 10;
			l.intensity = static_cast<float>(i + 1);
			v.push_back(l);
		}
		Light big;
		big.radius    = 100;
		big.intensity = 10;    // 100000 beats 70 * 100.
		v.push_back(big);
		Select_lights(v);
		Check(v.size() == 64, "at most 64 lights");
		Check(v[0].radius == 100, "strongest first");
		Check(v[1].intensity == 70 && v[63].intensity == 8, "then by intensity, weakest dropped");
		std::vector<Light> few(3);
		Select_lights(few);
		Check(few.size() == 3, "few lights are all kept");
		Check(Occlusion_passes(0) == 1 && Occlusion_passes(2) == 1 && Occlusion_passes(3) == 2 && Occlusion_passes(6) == 2
					  && Occlusion_passes(7) == 3 && Occlusion_passes(10) == 3 && Occlusion_passes(11) == 4
					  && Occlusion_passes(64) == 4,
			  "occlusion passes");
		Check(First_light(0) == 0 && First_light(1) == 2 && First_light(2) == 6 && First_light(3) == 10, "first light");
		Frame_blocks b;
		Light        a;
		a.x = 10, a.y = 20, a.z = 4, a.radius = 30, a.r = 1, a.g = 0.5f, a.b = 0.25f, a.intensity = 2;
		Fill_lights({a}, b);
		Check(b.lights[0] == 14 && b.lights[1] == 24 && b.lights[2] == 4 && b.lights[3] == 30, "light position and radius");
		Check(b.lights[4] == 2 && b.lights[5] == 1 && b.lights[6] == 0.5f && b.lights[7] == 0, "light colour x intensity");
		Set_pass(b, 6);
		Check(b.at(Layout_Frame::pass)[0] == 6, "pass first light");
	}

	float Len(const float* v) {
		return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
	}

	void Frames() {
		Frame_params p;
		p.width = 960, p.height = 600, p.lift_ratio = 0.5f, p.sun[0] = 0.6f, p.sun[1] = 0.4f, p.sun[2] = 1.2f, p.sun_active = true;
		p.light_count = 99;
		Frame_blocks b;
		Fill_frame(p, b);
		using namespace Layout_Frame;
		Check(b.at(tex_size)[0] == 960 && b.at(tex_size)[1] == 600 && b.at(view_rect)[2] == 960, "size");
		Check(std::fabs(Len(b.at(sun_dir)) - 1.0f) < 1e-4f, "sun direction is a unit vector");
		const float shadow = b.at(sun_dir)[3];
		Check(shadow >= 24 && shadow <= 600, "shadow length bounded");
		Check(b.at(sun_color)[0] > 2.0f && b.at(day_info)[0] == 1, "day: sun colour on");
		Check(b.at(bounce)[3] == 64, "light count clamped to 64");
		// Night: no sun colour, a darker sky.
		p.sun_active = false;
		Fill_frame(p, b);
		Check(b.at(sun_color)[0] == 0 && b.at(sun_color)[3] == 0 && b.at(day_info)[0] == 0, "night: sun colour zero");
		Check(b.at(sky)[0] < 0.1f, "night sky dark");
		// Sun below the horizon at dusk (k 0) is also off.
		p.sun_active = true, p.sun_k = 0;
		Fill_frame(p, b);
		Check(b.at(sun_color)[0] == 0, "sun_k 0: sun off");
		// A flat sun vector falls back to a default, and long shadows stay bounded.
		p.sun[0] = p.sun[1] = p.sun[2] = 0, p.sun_k = 1;
		Fill_frame(p, b);
		Check(std::fabs(Len(b.at(sun_dir)) - 1.0f) < 0.02f, "zero sun vector gets a default");
		p.sun[0] = 1, p.sun[1] = 0, p.sun[2] = 0.001f;
		Fill_frame(p, b);
		Check(b.at(sun_dir)[3] <= 600 && b.at(sun_dir)[3] >= 24, "low sun: shadow length bounded");
		p.sun[0] = 0, p.sun[1] = 0, p.sun[2] = 10;
		Fill_frame(p, b);
		Check(b.at(sun_dir)[3] >= 24 && b.at(sun_dir)[3] <= 600, "overhead sun: shadow length bounded");
		Check(b.frame.size() == static_cast<size_t>(vec4_count) * 4, "frame block size");
	}
}    // namespace

int main() {
	Planes();
	Lights();
	Frames();
	if (failures == 0) {
		std::printf("gpuworld_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
