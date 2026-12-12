/*
 *  gpuworld_spike.cc - R0 spike: Britannia Relit's lighting shaders run on an
 *  SDL GPU device, fed by our shaded-light recorder's buffers.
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
 *  The pass sequence (occlusion, blur, lighting, post), the sampler and
 *  uniform bindings, the texture formats and the sky and sun values below
 *  follow Britannia Relit's imagewin/lightrender.cc (Copyright (C) 2026
 *  Britannia Relit, GPL-2.0-or-later, https://github.com/britannia-relit/britannia-relit, commit
 *  f2fdb21680d1b3383d1d5e1d78c749745df64479).  Changed from there: the
 *  passes are driven directly on SDL_GPU (no SDL_Renderer), the inputs come
 *  from our recorder (EXULT_SHADED_SPIKE dump) and not from their gamerend.cc,
 *  and only the sun, the point lights and the grade are filled in.
 *
 *  Build and run: see build.sh.  Not part of the engine build (a spike).
 */
#include <SDL3/SDL.h>
#include <png.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "gpuworld_layout.h"
#include "shaders/blur.frag.msl.h"
#include "shaders/lighting.frag.msl.h"
#include "shaders/occlusion.frag.msl.h"
#include "shaders/post.frag.msl.h"

#include <sys/resource.h>

namespace {
	// Surface plane flags, as imagewin/gbuffer.h of Britannia Relit.
	enum : uint8_t { Face_top = 0, Face_east = 1, Face_south = 2, Unlit = 4, Ground = 8 };
	// Our recorder's faces (shadedlight.h).
	enum : uint8_t { Rec_none = 0, Rec_ground = 1, Rec_top = 2, Rec_south = 3, Rec_east = 4, Rec_rounded = 5, Rec_mask = 7 };

	struct Light {
		float x, y, z, radius, r, g, b, intensity;
		int   flags;
	};
	struct Scene {
		int                  w = 0, h = 0;
		float                sun[3] = {0, 0, 1};
		float                sun_k = 1, hour = 12, lift_ratio = 0.5f;
		int                  sun_active = 0;
		std::vector<uint8_t> index, facing, normal, palette;
		std::vector<uint16_t> height;
		std::vector<Light>   lights;
	};

	bool read_file(const std::string& path, void* out, size_t bytes) {
		std::ifstream f(path, std::ios::binary);
		f.read(static_cast<char*>(out), static_cast<std::streamsize>(bytes));
		return f && static_cast<size_t>(f.gcount()) == bytes;
	}

	bool load_scene(const std::string& prefix, Scene& s) {
		std::ifstream meta(prefix + "spike-meta.txt");
		if (!meta) {
			std::cerr << "no " << prefix << "spike-meta.txt\n";
			return false;
		}
		std::string line;
		while (std::getline(meta, line)) {
			std::istringstream in(line);
			std::string        key;
			in >> key;
			if (key == "size") {
				in >> s.w >> s.h;
			} else if (key == "hour") {
				std::string t;
				in >> s.hour >> t >> s.sun[0] >> s.sun[1] >> s.sun[2] >> t >> s.sun_k;
				in >> t;    // fade
				float fade;
				in >> fade >> t >> s.sun_active;
			} else if (key == "ppt") {
				std::string t;
				float       ppt = 8, ppl = 4;
				in >> ppt >> t >> ppl;
				// Our sun's z is in lifts per tile: to pixel units (a lift is ppl pixels, a tile ppt).
				s.lift_ratio = ppl / ppt;
			} else if (key == "light") {
				Light l{};
				in >> l.x >> l.y >> l.z >> l.radius >> l.r >> l.g >> l.b >> l.intensity >> l.flags;
				s.lights.push_back(l);
			}
		}
		const size_t n = static_cast<size_t>(s.w) * s.h;
		s.index.resize(n);
		s.facing.resize(n);
		s.normal.resize(n * 2);
		s.height.resize(n);
		s.palette.resize(768);
		return read_file(prefix + "spike-index.u8", s.index.data(), n) && read_file(prefix + "spike-facing.u8", s.facing.data(), n)
			   && read_file(prefix + "spike-normal.u8", s.normal.data(), n * 2)
			   && read_file(prefix + "spike-height.u16", s.height.data(), n * 2)
			   && read_file(prefix + "spike-palette.u8", s.palette.data(), 768);
	}

	// The recorder's buffers as Britannia Relit's two planes (gbuffer.h).  Our height
	// map is 1/16 lift and a lift is 4 pixels, so z in world units = height / 4.
	// The entry height (G) is not recorded: 0 everywhere, so a shadow ray finds
	// every column solid from the ground (no light passes behind things).
	void make_planes(const Scene& s, std::vector<uint8_t>& surface, std::vector<uint8_t>& normals) {
		const size_t n = static_cast<size_t>(s.w) * s.h;
		surface.assign(n * 4, 0);
		normals.assign(n * 4, 0);
		for (size_t i = 0; i < n; i++) {
			const uint8_t face = s.facing[i] & Rec_mask;
			const int     z    = std::clamp<int>(static_cast<int>(std::lround(s.height[i] / 4.0)), 0, 255);
			uint8_t       flags = Face_top;
			uint8_t       mat   = 0;
			switch (face) {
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
				mat = 1;    // Organic: rounded.
				break;
			default:
				break;
			}
			surface[i * 4 + 0] = static_cast<uint8_t>(z);
			surface[i * 4 + 1] = 0;
			surface[i * 4 + 2] = flags;
			surface[i * 4 + 3] = mat;
			normals[i * 4 + 0] = s.normal[i * 2];
			normals[i * 4 + 1] = s.normal[i * 2 + 1];
		}
	}

	struct Gpu {
		SDL_GPUDevice*   dev = nullptr;
		SDL_GPUSampler*  sampler = nullptr;
		SDL_GPUShader*   vs = nullptr;
		SDL_GPUGraphicsPipeline *p_occ = nullptr, *p_blur = nullptr, *p_light = nullptr, *p_post = nullptr;
	};

	const char* vertex_msl = R"msl(
#include <metal_stdlib>
using namespace metal;
struct VOut { float4 pos [[position]]; float4 color [[user(locn0)]]; float2 uv [[user(locn1)]]; };
vertex VOut main0(uint vid [[vertex_id]]) {
	float2 p = float2(float((vid << 1) & 2), float(vid & 2));
	VOut o;
	o.pos   = float4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);
	o.color = float4(1.0);
	o.uv    = p;
	return o;
}
)msl";

	SDL_GPUShader* make_shader(SDL_GPUDevice* dev, const char* msl, SDL_GPUShaderStage stage, Uint32 samplers, Uint32 uniforms) {
		SDL_GPUShaderCreateInfo info{};
		info.code                = reinterpret_cast<const Uint8*>(msl);
		info.code_size           = std::strlen(msl);
		info.entrypoint          = "main0";
		info.format              = SDL_GPU_SHADERFORMAT_MSL;
		info.stage               = stage;
		info.num_samplers        = samplers;
		info.num_uniform_buffers = uniforms;
		SDL_GPUShader* sh        = SDL_CreateGPUShader(dev, &info);
		if (!sh) {
			std::cerr << "shader: " << SDL_GetError() << "\n";
		}
		return sh;
	}

	SDL_GPUGraphicsPipeline* make_pipeline(Gpu& g, const char* msl, Uint32 samplers, SDL_GPUTextureFormat target) {
		SDL_GPUShader* fs = make_shader(g.dev, msl, SDL_GPU_SHADERSTAGE_FRAGMENT, samplers, 4);
		if (!fs) {
			return nullptr;
		}
		SDL_GPUColorTargetDescription ct{};
		ct.format = target;
		SDL_GPUGraphicsPipelineCreateInfo pi{};
		pi.vertex_shader                    = g.vs;
		pi.fragment_shader                  = fs;
		pi.primitive_type                   = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
		pi.target_info.color_target_descriptions = &ct;
		pi.target_info.num_color_targets    = 1;
		pi.rasterizer_state.fill_mode       = SDL_GPU_FILLMODE_FILL;
		pi.rasterizer_state.cull_mode       = SDL_GPU_CULLMODE_NONE;
		SDL_GPUGraphicsPipeline* p          = SDL_CreateGPUGraphicsPipeline(g.dev, &pi);
		if (!p) {
			std::cerr << "pipeline: " << SDL_GetError() << "\n";
		}
		SDL_ReleaseGPUShader(g.dev, fs);
		return p;
	}

	SDL_GPUTexture* make_tex(
			SDL_GPUDevice* dev, SDL_GPUTextureFormat f, int w, int h, bool target, int depth = 1, SDL_GPUTextureType type = SDL_GPU_TEXTURETYPE_2D) {
		SDL_GPUTextureCreateInfo ti{};
		ti.type                 = type;
		ti.format               = f;
		ti.usage                = SDL_GPU_TEXTUREUSAGE_SAMPLER | (target ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : 0);
		ti.width                = static_cast<Uint32>(std::max(w, 1));
		ti.height               = static_cast<Uint32>(std::max(h, 1));
		ti.layer_count_or_depth = static_cast<Uint32>(depth);
		ti.num_levels           = 1;
		SDL_GPUTexture* t       = SDL_CreateGPUTexture(dev, &ti);
		if (!t) {
			std::cerr << "texture: " << SDL_GetError() << "\n";
		}
		return t;
	}

	// Copy bytes to a texture (a transfer buffer per call; the spike times this as the upload).
	void upload(SDL_GPUDevice* dev, SDL_GPUCopyPass* cp, SDL_GPUTransferBuffer* tb, Uint32 offset, SDL_GPUTexture* t, int w, int h, int d = 1) {
		SDL_GPUTextureTransferInfo src{};
		src.transfer_buffer = tb;
		src.offset          = offset;
		SDL_GPUTextureRegion dst{};
		dst.texture = t;
		dst.w       = static_cast<Uint32>(w);
		dst.h       = static_cast<Uint32>(h);
		dst.d       = static_cast<Uint32>(d);
		SDL_UploadToGPUTexture(cp, &src, &dst, false);
		(void)dev;
	}

	using Vec4 = float[4];
	struct Frame_blocks {
		std::vector<float> frame = std::vector<float>(Layout_Frame::vec4_count * 4, 0.0f);
		std::vector<float> lights = std::vector<float>(Layout_Lights::vec4_count * 4, 0.0f);
		std::vector<float> scene = std::vector<float>(Layout_Scene::vec4_count * 4, 0.0f);
		std::vector<float> prints = std::vector<float>(Layout_Prints::vec4_count * 4, 0.0f);
		float*             f(int i) { return &frame[static_cast<size_t>(i) * 4]; }
	};

	// A day scene's frame values: Britannia Relit's compute_sky() for full daylight, no weather.
	void fill_frame(const Scene& s, Frame_blocks& b, int gw, int gh) {
		using namespace Layout_Frame;
		auto set = [&](int i, float x, float y, float z, float w) {
			float* p = b.f(i);
			p[0] = x, p[1] = y, p[2] = z, p[3] = w;
		};
		set(tex_size, static_cast<float>(gw), static_cast<float>(gh), 1.0f, std::getenv("SPIKE_VIEW") ? static_cast<float>(std::atoi(std::getenv("SPIKE_VIEW"))) : 0.0f);
		// Our sun_z is the sine of the elevation over tiles-per-lift: the unit vector is (x, y, z * lift_ratio).
		float dir[3] = {s.sun[0] * (std::getenv("SPIKE_SUN_FLIP") ? -1.0f : 1.0f), s.sun[1] * (std::getenv("SPIKE_SUN_FLIP") ? -1.0f : 1.0f), s.sun[2] * s.lift_ratio};
		const float len = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
		if (len < 1e-4f) {
			dir[0] = 0.3f, dir[1] = 0.4f, dir[2] = 0.86f;
		} else {
			for (float& c : dir) {
				c /= len;
			}
		}
		const float sz = std::clamp(dir[2], 0.05f, 1.0f);
		const float shadow_len = std::clamp(std::max(64.0f / std::tan(std::asin(sz)), 90.0f / sz), 24.0f, 600.0f);
		const bool  day        = s.sun_active != 0 && s.sun_k > 0.0f;
		const float k          = day ? 2.6f : 0.0f;
		set(sun_dir, dir[0], dir[1], dir[2], shadow_len);
		set(sun_color, 1.00f * k, 0.95f * k, 0.86f * k, day ? 0.95f : 0.0f);
		set(sky, day ? 0.20f : 0.07f, day ? 0.235f : 0.085f, day ? 0.31f : 0.16f, 1.0f);
		set(bounce, day ? 0.10f : 0.015f, day ? 0.085f : 0.015f, day ? 0.06f : 0.03f, static_cast<float>(std::min<size_t>(s.lights.size(), 64)));
		set(haze, 0, 0, 0, 0);
		set(pass, 0.0f, 1.0f, 0.0f, 0.0f);    // x: first light, y: contact shadow strength.
		set(view_rect, 0, 0, static_cast<float>(gw), static_cast<float>(gh));
		set(effects, 0.0f, 0.0f, 0.0f, static_cast<float>(gh));
		set(grade_dark, 0.93f, 0.92f, 1.06f, 1.10f);
		set(grade_light, 1.04f, 1.01f, 0.95f, 1.06f);
		set(day_info, day ? 1.0f : 0.0f, day ? 1.0f : 0.0f, dir[2], 0);
		set(moon2_dir, 0, 0, 1, 24);
		set(moon2_color, 0, 0, 0, 0);
		set(roofs, 0, 0, 0, 0);
		set(look, 0, 1, 0, 0);
		set(crt4, 0, 0, 1, 1);
		set(depth_cue, 0, 0, 0, 0);
		// Lights: position in the texture's world units (pixel + height), radius in pixels.
		int n = 0;
		for (const Light& l : s.lights) {
			if (n == 64) {
				break;
			}
			float* p = &b.lights[static_cast<size_t>(3 * n) * 4];
			p[0]     = l.x + l.z;
			p[1]     = l.y + l.z;
			p[2]     = l.z;
			p[3]     = l.radius;
			p[4]     = l.r * l.intensity;
			p[5]     = l.g * l.intensity;
			p[6]     = l.b * l.intensity;
			p[7]     = 0.0f;    // Steady, casts shadows.
			n++;
		}
	}

	bool write_png(const std::string& path, int w, int h, const uint8_t* rgba) {
		png_image img{};
		img.version = PNG_IMAGE_VERSION;
		img.width   = static_cast<png_uint_32>(w);
		img.height  = static_cast<png_uint_32>(h);
		img.format  = PNG_FORMAT_RGBA;
		return png_image_write_to_file(&img, path.c_str(), 0, rgba, w * 4, nullptr) != 0;
	}
	bool read_png(const std::string& path, int& w, int& h, std::vector<uint8_t>& rgba) {
		png_image img{};
		img.version = PNG_IMAGE_VERSION;
		if (!png_image_begin_read_from_file(&img, path.c_str())) {
			return false;
		}
		img.format = PNG_FORMAT_RGBA;
		w          = static_cast<int>(img.width);
		h          = static_cast<int>(img.height);
		rgba.resize(PNG_IMAGE_SIZE(img));
		return png_image_finish_read(&img, nullptr, rgba.data(), 0, nullptr) != 0;
	}

	double now_ms() {
		return static_cast<double>(SDL_GetPerformanceCounter()) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
	}
	double cpu_seconds() {
		rusage ru{};
		getrusage(RUSAGE_SELF, &ru);
		return static_cast<double>(ru.ru_utime.tv_sec + ru.ru_stime.tv_sec) + 1e-6 * static_cast<double>(ru.ru_utime.tv_usec + ru.ru_stime.tv_usec);
	}
	double percentile(std::vector<double> v, double p) {
		std::sort(v.begin(), v.end());
		return v.empty() ? 0.0 : v[std::min(v.size() - 1, static_cast<size_t>(p * static_cast<double>(v.size())))];
	}
}    // namespace

int main(int argc, char** argv) {
	if (argc < 3) {
		std::cerr << "usage: gpuworld_spike DUMP_PREFIX OUT_DIR [CPU_RESULT.png] [frames]\n";
		return 2;
	}
	const std::string prefix = argv[1];
	const std::string out    = argv[2];
	const std::string cpu_png = argc > 3 ? argv[3] : "";
	const int         frames  = argc > 4 ? std::atoi(argv[4]) : 100;
	Scene             s;
	if (!load_scene(prefix, s)) {
		return 1;
	}
	const int w = s.w, h = s.h;
	std::cout << "scene " << w << "x" << h << ", " << s.lights.size() << " lights, sun " << s.sun[0] << "," << s.sun[1] << "," << s.sun[2]
			  << " k " << s.sun_k << " active " << s.sun_active << "\n";

	if (!SDL_Init(SDL_INIT_VIDEO)) {
		std::cerr << "SDL_Init: " << SDL_GetError() << "\n";
		return 1;
	}
	Gpu g;
	g.dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
	if (!g.dev) {
		std::cerr << "SDL_CreateGPUDevice: " << SDL_GetError() << "\n";
		return 1;
	}
	std::cout << "device " << SDL_GetGPUDeviceDriver(g.dev) << "\n";
	SDL_GPUSamplerCreateInfo sci{};
	sci.min_filter     = SDL_GPU_FILTER_NEAREST;
	sci.mag_filter     = SDL_GPU_FILTER_NEAREST;
	sci.mipmap_mode    = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
	sci.address_mode_u = sci.address_mode_v = sci.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
	g.sampler          = SDL_CreateGPUSampler(g.dev, &sci);
	g.vs               = make_shader(g.dev, vertex_msl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
	const double t_pipe0 = now_ms();
	g.p_occ   = make_pipeline(g, occlusion_frag_msl, 5, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
	g.p_blur  = make_pipeline(g, blur_frag_msl, 4, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
	g.p_light = make_pipeline(g, lighting_frag_msl, 16, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT);
	g.p_post  = make_pipeline(g, post_frag_msl, 6, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
	if (!g.p_occ || !g.p_blur || !g.p_light || !g.p_post) {
		return 1;
	}
	const double pipeline_ms = now_ms() - t_pipe0;
	std::cout << "pipelines built in " << pipeline_ms << " ms\n";

	const auto RGBA8 = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
	SDL_GPUTexture* index_tex   = make_tex(g.dev, SDL_GPU_TEXTUREFORMAT_R8_UNORM, w, h, false);
	SDL_GPUTexture* surface_tex = make_tex(g.dev, RGBA8, w, h, false);
	SDL_GPUTexture* normal_tex  = make_tex(g.dev, RGBA8, w, h, false);
	SDL_GPUTexture* palette_tex = make_tex(g.dev, RGBA8, 256, 2, false);
	// "None" layers: 1 in the effects and glass planes is "no effect"; the rest zero.
	SDL_GPUTexture* fx_tex    = make_tex(g.dev, SDL_GPU_TEXTUREFORMAT_R8_UNORM, w, h, false);    // (Whole size: a read past a 1x1 texture is 0, which is not "none".)
	SDL_GPUTexture* glass_tex = make_tex(g.dev, SDL_GPU_TEXTUREFORMAT_R8_UNORM, w, h, false);
	SDL_GPUTexture* zero_tex  = make_tex(g.dev, RGBA8, 1, 1, false);      // mask, ceiling, roof, ao.
	SDL_GPUTexture* zero_r8   = make_tex(g.dev, SDL_GPU_TEXTUREFORMAT_R8_UNORM, 1, 1, false);    // prints.
	SDL_GPUTexture* lut_tex   = make_tex(g.dev, RGBA8, 1, 1, false, 1, SDL_GPU_TEXTURETYPE_3D);
	SDL_GPUTexture* occ[4];
	SDL_GPUTexture* blr[4];
	for (int i = 0; i < 4; i++) {
		SDL_GPUTextureCreateInfo ti{};
		ti.type = SDL_GPU_TEXTURETYPE_2D;
		ti.format = RGBA8;
		ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
		ti.width = static_cast<Uint32>(w);
		ti.height = static_cast<Uint32>(h);
		ti.layer_count_or_depth = 1;
		ti.num_levels = 1;
		occ[i] = SDL_CreateGPUTexture(g.dev, &ti);
		blr[i] = SDL_CreateGPUTexture(g.dev, &ti);
	}
	SDL_GPUTextureCreateInfo ti{};
	ti.type = SDL_GPU_TEXTURETYPE_2D;
	ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
	ti.width = static_cast<Uint32>(w);
	ti.height = static_cast<Uint32>(h);
	ti.layer_count_or_depth = 1;
	ti.num_levels = 1;
	ti.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
	SDL_GPUTexture* lit_tex = SDL_CreateGPUTexture(g.dev, &ti);
	ti.format = RGBA8;
	SDL_GPUTexture* final_tex = SDL_CreateGPUTexture(g.dev, &ti);
	SDL_GPUTexture* dummy_glow = zero_tex;

	// Upload data.
	std::vector<uint8_t> surface, normals;
	make_planes(s, surface, normals);
	std::vector<uint8_t> pal(256 * 2 * 4);
	for (int i = 0; i < 256; i++) {
		for (int c = 0; c < 3; c++) {
			pal[i * 4 + c]         = s.palette[3 * i + c];
			pal[(256 + i) * 4 + c] = s.palette[3 * i + c];
		}
		pal[i * 4 + 3] = pal[(256 + i) * 4 + 3] = 255;
	}
	const size_t n = static_cast<size_t>(w) * h;
	SDL_GPUTransferBufferCreateInfo tbi{};
	tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
	tbi.size  = static_cast<Uint32>(n + n * 4 * 2 + pal.size() + 64);
	SDL_GPUTransferBuffer* up = SDL_CreateGPUTransferBuffer(g.dev, &tbi);
	const Uint32 off_index = 0, off_surface = static_cast<Uint32>(n), off_normal = static_cast<Uint32>(n + n * 4),
				 off_pal = static_cast<Uint32>(n + n * 8);
	auto fill_upload = [&]() {
		auto* p = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(g.dev, up, false));
		std::memcpy(p + off_index, s.index.data(), n);
		std::memcpy(p + off_surface, surface.data(), n * 4);
		std::memcpy(p + off_normal, normals.data(), n * 4);
		std::memcpy(p + off_pal, pal.data(), pal.size());
		SDL_UnmapGPUTransferBuffer(g.dev, up);
	};
	auto do_upload = [&](SDL_GPUCommandBuffer* cb) {
		SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cb);
		upload(g.dev, cp, up, off_index, index_tex, w, h);
		upload(g.dev, cp, up, off_surface, surface_tex, w, h);
		upload(g.dev, cp, up, off_normal, normal_tex, w, h);
		upload(g.dev, cp, up, off_pal, palette_tex, 256, 2);
		SDL_EndGPUCopyPass(cp);
	};
	{    // The one-texel placeholders.
		SDL_GPUTransferBufferCreateInfo ci{};
		ci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
		ci.size  = static_cast<Uint32>(n + 64);
		SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(g.dev, &ci);
		auto* p = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(g.dev, tb, false));
		std::memset(p, 0, n + 64);
		std::memset(p, 255, n);    // fx, glass: 255 = none (lighting.frag tests e != 255).
		SDL_UnmapGPUTransferBuffer(g.dev, tb);
		SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g.dev);
		SDL_GPUCopyPass*      cp = SDL_BeginGPUCopyPass(cb);
		upload(g.dev, cp, tb, 0, fx_tex, w, h);
		upload(g.dev, cp, tb, 0, glass_tex, w, h);
		upload(g.dev, cp, tb, static_cast<Uint32>(n), zero_tex, 1, 1);
		upload(g.dev, cp, tb, static_cast<Uint32>(n + 8), zero_r8, 1, 1);
		upload(g.dev, cp, tb, static_cast<Uint32>(n + 16), lut_tex, 1, 1, 1);
		SDL_EndGPUCopyPass(cp);
		SDL_SubmitGPUCommandBuffer(cb);
		SDL_WaitForGPUIdle(g.dev);
		SDL_ReleaseGPUTransferBuffer(g.dev, tb);
	}

	Frame_blocks blocks;
	fill_frame(s, blocks, w, h);
	const int light_count = static_cast<int>(std::min<size_t>(s.lights.size(), 64));
	// Occlusion passes: 0 (sun, contact, lights 0-1), then 2, 6 and 10 as far as there are lights.
	const int occ_passes = light_count > 10 ? 4 : light_count > 6 ? 3 : light_count > 2 ? 2 : 1;
	const int first_light[4] = {0, 2, 6, 10};
	SDL_GPUTexture* gbuf = surface_tex;

	auto push = [&](SDL_GPUCommandBuffer* cb, float pass_first) {
		blocks.f(Layout_Frame::pass)[0] = pass_first;
		SDL_PushGPUFragmentUniformData(cb, 0, blocks.frame.data(), static_cast<Uint32>(blocks.frame.size() * 4));
		SDL_PushGPUFragmentUniformData(cb, 1, blocks.lights.data(), static_cast<Uint32>(blocks.lights.size() * 4));
		SDL_PushGPUFragmentUniformData(cb, 2, blocks.scene.data(), static_cast<Uint32>(blocks.scene.size() * 4));
		SDL_PushGPUFragmentUniformData(cb, 3, blocks.prints.data(), static_cast<Uint32>(blocks.prints.size() * 4));
	};
	auto draw = [&](SDL_GPUCommandBuffer* cb, SDL_GPUGraphicsPipeline* pipe, SDL_GPUTexture* target, const std::vector<SDL_GPUTexture*>& ins,
					float pass_first) {
		SDL_GPUColorTargetInfo ct{};
		ct.texture  = target;
		ct.load_op  = SDL_GPU_LOADOP_DONT_CARE;
		ct.store_op = SDL_GPU_STOREOP_STORE;
		SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cb, &ct, 1, nullptr);
		SDL_BindGPUGraphicsPipeline(rp, pipe);
		std::vector<SDL_GPUTextureSamplerBinding> bind(ins.size());
		for (size_t i = 0; i < ins.size(); i++) {
			bind[i] = {ins[i], g.sampler};
		}
		SDL_BindGPUFragmentSamplers(rp, 0, bind.data(), static_cast<Uint32>(bind.size()));
		push(cb, pass_first);
		SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
		SDL_EndGPURenderPass(rp);
	};
	// One whole frame: occlusion + blur (per light group), lighting, post.
	auto passes = [&](SDL_GPUCommandBuffer* cb) {
		for (int i = 0; i < occ_passes; i++) {
			// occlusion: 0 placeholder, 1 gbuf, 2 nbuf, 3 ceiling, 4 roof.
			draw(cb, g.p_occ, occ[i], {zero_tex, gbuf, normal_tex, zero_tex, zero_tex}, static_cast<float>(first_light[i]));
			// blur: 1 occlusion, 2 gbuf, 3 nbuf.
			draw(cb, g.p_blur, blr[i], {zero_tex, occ[i], gbuf, normal_tex}, 0.0f);
		}
		SDL_GPUTexture* b[4];
		for (int i = 0; i < 4; i++) {
			b[i] = i < occ_passes ? blr[i] : zero_tex;    // (A pass not run is never read: the shader checks the light count.)
		}
		// lighting: 0 placeholder, 1 index, 2 gbuf, 3 nbuf, 4 palette, 5-8 occ0-3, 9 fx, 10 mask, 11 glass,
		// 12 ceiling, 13 roof, 14 prints, 15 ao.
		draw(cb, g.p_light, lit_tex,
			 {zero_tex, index_tex, gbuf, normal_tex, palette_tex, b[0], b[1], b[2], b[3], fx_tex, zero_tex, glass_tex, zero_tex, zero_tex, zero_r8,
			  zero_tex},
			 0.0f);
		// post: 0 lit, 1-2 bloom, 3 gbuf, 4 lut, 5 roof.
		draw(cb, g.p_post, final_tex, {lit_tex, dummy_glow, dummy_glow, gbuf, lut_tex, zero_tex}, 0.0f);
	};

	// Read a render target back as RGBA8.
	auto readback = [&](SDL_GPUTexture* tex, std::vector<uint8_t>& rgba) {
		SDL_GPUTransferBufferCreateInfo ci{};
		ci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
		ci.size  = static_cast<Uint32>(n * 4);
		SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(g.dev, &ci);
		SDL_GPUCommandBuffer*  cb = SDL_AcquireGPUCommandBuffer(g.dev);
		SDL_GPUCopyPass*       cp = SDL_BeginGPUCopyPass(cb);
		SDL_GPUTextureRegion   r{};
		r.texture = tex;
		r.w       = static_cast<Uint32>(w);
		r.h       = static_cast<Uint32>(h);
		r.d       = 1;
		SDL_GPUTextureTransferInfo dst{};
		dst.transfer_buffer = tb;
		SDL_DownloadFromGPUTexture(cp, &r, &dst);
		SDL_EndGPUCopyPass(cp);
		SDL_SubmitGPUCommandBuffer(cb);
		SDL_WaitForGPUIdle(g.dev);
		rgba.resize(n * 4);
		std::memcpy(rgba.data(), SDL_MapGPUTransferBuffer(g.dev, tb, false), n * 4);
		SDL_UnmapGPUTransferBuffer(g.dev, tb);
		SDL_ReleaseGPUTransferBuffer(g.dev, tb);
	};
	auto run_frame = [&](bool with_upload) {
		if (with_upload) {
			fill_upload();
		}
		SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g.dev);
		if (with_upload) {
			do_upload(cb);
		}
		passes(cb);
		SDL_SubmitGPUCommandBuffer(cb);
		SDL_WaitForGPUIdle(g.dev);
	};

	std::ostringstream report;
	report << "scene " << w << "x" << h << " lights " << s.lights.size() << " occlusion passes " << occ_passes << " device "
		   << SDL_GetGPUDeviceDriver(g.dev) << "\n";
	report << "pipelines_ms " << pipeline_ms << "\n";
	// First frame: includes the driver's lazy shader compile.
	double t0 = now_ms();
	run_frame(true);
	report << "first_frame_ms " << now_ms() - t0 << "\n";
	run_frame(true);
	std::vector<uint8_t> gpu, occ0;
	readback(final_tex, gpu);
	readback(blr[0], occ0);
	write_png(out + "/gpu-result.png", w, h, gpu.data());
	{
		std::vector<uint8_t> o(n * 4);
		for (size_t i = 0; i < n; i++) {    // Sun visibility (R) as grey, contact (G) as grey.
			o[i * 4] = o[i * 4 + 1] = o[i * 4 + 2] = occ0[i * 4];
			o[i * 4 + 3]                            = 255;
		}
		write_png(out + "/gpu-sun-visibility.png", w, h, o.data());
	}
	// Compare with the CPU result.
	if (!cpu_png.empty()) {
		int cw = 0, ch = 0;
		std::vector<uint8_t> cpu;
		if (read_png(cpu_png, cw, ch, cpu) && cw == w && ch == h) {
			std::vector<double> lc(n), lg(n);
			double sad = 0, sse = 0;
			size_t within = 0;
			for (size_t i = 0; i < n; i++) {
				int mx = 0;
				for (int c = 0; c < 3; c++) {
					const int d = std::abs(int(cpu[i * 4 + c]) - int(gpu[i * 4 + c]));
					sad += d;
					sse += double(d) * d;
					mx = std::max(mx, d);
				}
				within += mx <= 32;
				lc[i] = 0.2126 * cpu[i * 4] + 0.7152 * cpu[i * 4 + 1] + 0.0722 * cpu[i * 4 + 2];
				lg[i] = 0.2126 * gpu[i * 4] + 0.7152 * gpu[i * 4 + 1] + 0.0722 * gpu[i * 4 + 2];
			}
			double mc = 0, mg = 0;
			for (size_t i = 0; i < n; i++) {
				mc += lc[i], mg += lg[i];
			}
			mc /= double(n), mg /= double(n);
			double vc = 0, vg = 0, cov = 0;
			for (size_t i = 0; i < n; i++) {
				vc += (lc[i] - mc) * (lc[i] - mc);
				vg += (lg[i] - mg) * (lg[i] - mg);
				cov += (lc[i] - mc) * (lg[i] - mg);
			}
			const double corr = cov / std::sqrt(vc * vg + 1e-9);
			// After matching mean and spread: how far the two differ in shape alone.
			const double sc = std::sqrt(vc / double(n)), sg = std::sqrt(vg / double(n));
			double nsad = 0;
			size_t nwithin = 0;
			for (size_t i = 0; i < n; i++) {
				const double d = std::abs((lc[i] - mc) / (sc + 1e-9) - (lg[i] - mg) / (sg + 1e-9)) * sc;
				nsad += d;
				nwithin += d <= 16.0;
			}
			report << "cpu_vs_gpu mean_abs_diff_per_channel " << sad / double(n * 3) << " rmse " << std::sqrt(sse / double(n * 3))
				   << " pixels_within_32 " << 100.0 * double(within) / double(n) << "%\n";
			report << "luma mean cpu " << mc << " gpu " << mg << " stddev cpu " << sc << " gpu " << sg << " pearson " << corr << "\n";
			report << "luma_normalised mean_abs_diff " << nsad / double(n) << " pixels_within_16 " << 100.0 * double(nwithin) / double(n) << "%\n";
			// Diff image and side by side: CPU | GPU | amplified difference.
			std::vector<uint8_t> side(static_cast<size_t>(w) * 3 * h * 4);
			for (int y = 0; y < h; y++) {
				for (int x = 0; x < w; x++) {
					const size_t i = static_cast<size_t>(y) * w + x;
					for (int c = 0; c < 4; c++) {
						side[(static_cast<size_t>(y) * w * 3 + x) * 4 + c]         = cpu[i * 4 + c];
						side[(static_cast<size_t>(y) * w * 3 + w + x) * 4 + c]     = gpu[i * 4 + c];
						const int d = c < 3 ? std::min(255, 3 * std::abs(int(cpu[i * 4 + c]) - int(gpu[i * 4 + c]))) : 255;
						side[(static_cast<size_t>(y) * w * 3 + 2 * w + x) * 4 + c] = static_cast<uint8_t>(d);
					}
				}
			}
			write_png(out + "/parity-cpu-gpu-diff.png", w * 3, h, side.data());
		} else {
			report << "cpu png unreadable or a different size\n";
		}
	}
	// Timings.
	auto stats = [&](const char* name, bool with_upload, bool run_passes) {
		std::vector<double> v;
		for (int i = 0; i < frames + 5; i++) {
			const double a = now_ms();
			if (run_passes) {
				run_frame(with_upload);
			} else {
				fill_upload();
				SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g.dev);
				do_upload(cb);
				SDL_SubmitGPUCommandBuffer(cb);
				SDL_WaitForGPUIdle(g.dev);
			}
			if (i >= 5) {
				v.push_back(now_ms() - a);
			}
		}
		report << name << " p50_ms " << percentile(v, 0.5) << " p95_ms " << percentile(v, 0.95) << " max_ms " << percentile(v, 1.0) << "\n";
	};
	stats("gpu_frame_with_upload", true, true);
	stats("gpu_frame_no_upload", false, true);
	stats("gpu_upload_only", true, false);
	{    // Each pass alone (diagnostic: a wait between them).
		struct Part { const char* name; double sum = 0; int count = 0; };
		Part parts[4] = {{"occlusion"}, {"blur"}, {"lighting"}, {"post"}};
		for (int it = 0; it < 20; it++) {
			for (int i = 0; i < occ_passes; i++) {
				SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g.dev);
				double a = now_ms();
				draw(cb, g.p_occ, occ[i], {zero_tex, gbuf, normal_tex, zero_tex, zero_tex}, static_cast<float>(first_light[i]));
				SDL_SubmitGPUCommandBuffer(cb);
				SDL_WaitForGPUIdle(g.dev);
				if (it >= 2) {
					parts[0].sum += now_ms() - a, parts[0].count++;
				}
				cb = SDL_AcquireGPUCommandBuffer(g.dev);
				a  = now_ms();
				draw(cb, g.p_blur, blr[i], {zero_tex, occ[i], gbuf, normal_tex}, 0.0f);
				SDL_SubmitGPUCommandBuffer(cb);
				SDL_WaitForGPUIdle(g.dev);
				if (it >= 2) {
					parts[1].sum += now_ms() - a, parts[1].count++;
				}
			}
			SDL_GPUTexture* b[4];
			for (int i = 0; i < 4; i++) {
				b[i] = i < occ_passes ? blr[i] : zero_tex;
			}
			SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g.dev);
			double a = now_ms();
			draw(cb, g.p_light, lit_tex,
				 {zero_tex, index_tex, gbuf, normal_tex, palette_tex, b[0], b[1], b[2], b[3], fx_tex, zero_tex, glass_tex, zero_tex, zero_tex,
				  zero_r8, zero_tex},
				 0.0f);
			SDL_SubmitGPUCommandBuffer(cb);
			SDL_WaitForGPUIdle(g.dev);
			if (it >= 2) {
				parts[2].sum += now_ms() - a, parts[2].count++;
			}
			cb = SDL_AcquireGPUCommandBuffer(g.dev);
			a  = now_ms();
			draw(cb, g.p_post, final_tex, {lit_tex, dummy_glow, dummy_glow, gbuf, lut_tex, zero_tex}, 0.0f);
			SDL_SubmitGPUCommandBuffer(cb);
			SDL_WaitForGPUIdle(g.dev);
			if (it >= 2) {
				parts[3].sum += now_ms() - a, parts[3].count++;
			}
		}
		for (const Part& p : parts) {
			report << "pass_" << p.name << "_mean_ms " << p.sum / std::max(p.count, 1) << " (per draw, with a wait)\n";
		}
	}
	// CPU use of the process at animation rate (20 frames a second) for 8 s.
	auto cpu_use = [&](const char* name, bool with_upload) {
		const double wall0 = now_ms() / 1000.0, cpu0 = cpu_seconds();
		int          done = 0;
		while (now_ms() / 1000.0 - wall0 < 8.0) {
			const double a = now_ms();
			run_frame(with_upload);
			done++;
			const double spare = 50.0 - (now_ms() - a);
			if (spare > 0) {
				SDL_Delay(static_cast<Uint32>(spare));
			}
		}
		const double wall = now_ms() / 1000.0 - wall0;
		report << name << " cpu_percent_of_one_core " << 100.0 * (cpu_seconds() - cpu0) / wall << " frames " << done << " in " << wall << " s\n";
	};
	cpu_use("idle_cpu_20fps_redraw_no_upload", false);
	cpu_use("idle_cpu_20fps_redraw_with_upload", true);
	std::cout << report.str();
	std::ofstream(out + "/gpu-timings.txt") << report.str();
	return 0;
}
