// Made from blur.frag.spv.h by spv_to_msl.py; don't edit.
#pragma once
const char blur_frag_msl[] = R"msl(
#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Frame
{
    float4 tex_size;
    float4 sun_dir;
    float4 sun_color;
    float4 sky;
    float4 bounce;
    float4 haze;
    float4 pass;
    float4 view_rect;
    float4 effects;
    float4 grade_dark;
    float4 grade_light;
    float4 weather;
    float4 sky_extra;
    float4 env;
    float4 env2;
    float4 counts;
    float4 extra;
    float4 roofs;
    float4 fx0;
    float4 fx1;
    float4 fx2;
    float4 motes[32];
    float4 smokes[16];
    float4 wisps[4];
    float4 impacts[16];
    float4 fountains[8];
    float4 breath_info;
    float4 breaths[48];
    float4 river_info;
    float4 winter;
    float4 moon2_dir;
    float4 moon2_color;
    float4 moon_disc[2];
    float4 moon_tint[2];
    float4 day_info;
    float4 sea;
    float4 sea_info;
    float4 look;
    float4 wake_info;
    float4 crt;
    float4 crt2;
    float4 crt3;
    float4 crt4;
    float4 depth_cue;
    float4 depth_cue2;
};

struct Lights
{
    float4 lights[192];
};

struct Scene
{
    float4 leaves[48];
    float4 walkers[48];
    float4 drips[32];
    float4 carpets[4];
    float4 dragons[8];
    float4 wakes[96];
};

struct Prints
{
    float4 prints[64];
    float4 openings[64];
};

struct main0_out
{
    float4 o_color [[color(0)]];
};

struct main0_in
{
    float2 v_uv [[user(locn1)]];
};

static inline __attribute__((always_inline))
float3 normal_of(thread const float4& n)
{
    float2 xy = fast::clamp(((n.xy * 255.0) - float2(128.0)) / float2(127.0), float2(-1.0), float2(1.0));
    return float3(xy, sqrt(fast::max(0.0, 1.0 - dot(xy, xy))));
}

static inline __attribute__((always_inline))
int flags_of(thread const float4& g)
{
    return int((g.z * 255.0) + 0.5);
}

fragment main0_out main0(main0_in in [[stage_in]], constant Frame& _79 [[buffer(0)]], texture2d<float> u_occlusion [[texture(1)]], texture2d<float> u_gbuf [[texture(2)]], texture2d<float> u_nbuf [[texture(3)]], sampler u_occlusionSmplr [[sampler(1)]], sampler u_gbufSmplr [[sampler(2)]], sampler u_nbufSmplr [[sampler(3)]])
{
    main0_out out = {};
    int2 size = int2(_79.tex_size.xy);
    int2 texel = int2(floor(in.v_uv * _79.tex_size.xy));
    float4 g0 = u_gbuf.read(uint2(texel), 0);
    float z0 = g0.x * 255.0;
    float4 param = u_nbuf.read(uint2(texel), 0);
    float3 n0 = normal_of(param);
    float4 param_1 = g0;
    int unlit0 = flags_of(param_1) & 4;
    float4 sum = float4(0.0);
    float wsum = 0.0;
    for (int dy = -2; dy <= 2; dy++)
    {
        for (int dx = -2; dx <= 2; dx++)
        {
            int2 q = clamp(texel + int2(dx, dy), int2(0), size - int2(1));
            float4 g = u_gbuf.read(uint2(q), 0);
            float4 param_2 = g;
            if ((flags_of(param_2) & 4) != unlit0)
            {
                continue;
            }
            float4 param_3 = u_nbuf.read(uint2(q), 0);
            float3 n = normal_of(param_3);
            float w = (exp((-0.300000011920928955078125) * float((dx * dx) + (dy * dy))) * exp((-0.4000000059604644775390625) * abs((g.x * 255.0) - z0))) * powr(fast::max(dot(n, n0), 0.0), 8.0);
            sum += (u_occlusion.read(uint2(q), 0) * w);
            wsum += w;
        }
    }
    float4 _230;
    if (wsum > 0.0)
    {
        _230 = sum / float4(wsum);
    }
    else
    {
        _230 = u_occlusion.read(uint2(texel), 0);
    }
    out.o_color = _230;
    return out;
}

)msl";
