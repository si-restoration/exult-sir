// Made from post.frag.spv.h by spv_to_msl.py; don't edit.
#pragma once
const char post_frag_msl[] = R"msl(
#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

template<typename T, size_t Num>
struct spvUnsafeArray
{
    T elements[Num ? Num : 1];
    
    thread T& operator [] (size_t pos) thread
    {
        return elements[pos];
    }
    constexpr const thread T& operator [] (size_t pos) const thread
    {
        return elements[pos];
    }
    
    device T& operator [] (size_t pos) device
    {
        return elements[pos];
    }
    constexpr const device T& operator [] (size_t pos) const device
    {
        return elements[pos];
    }
    
    constexpr const constant T& operator [] (size_t pos) const constant
    {
        return elements[pos];
    }
    
    threadgroup T& operator [] (size_t pos) threadgroup
    {
        return elements[pos];
    }
    constexpr const threadgroup T& operator [] (size_t pos) const threadgroup
    {
        return elements[pos];
    }
};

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

constant spvUnsafeArray<float2, 12> _582 = spvUnsafeArray<float2, 12>({ float2(-0.3260000050067901611328125, -0.4059999883174896240234375), float2(-0.839999973773956298828125, -0.07400000095367431640625), float2(-0.69599997997283935546875, 0.4569999873638153076171875), float2(-0.20299999415874481201171875, 0.620999991893768310546875), float2(0.96200001239776611328125, -0.194999992847442626953125), float2(0.472999989986419677734375, -0.4799999892711639404296875), float2(0.518999993801116943359375, 0.767000019550323486328125), float2(0.185000002384185791015625, -0.89300000667572021484375), float2(0.507000029087066650390625, 0.064000003039836883544921875), float2(0.89600002765655517578125, 0.412000000476837158203125), float2(-0.3219999969005584716796875, -0.933000028133392333984375), float2(-0.791999995708465576171875, -0.597999989986419677734375) });

struct main0_out
{
    float4 o_color [[color(0)]];
};

struct main0_in
{
    float2 v_uv [[user(locn1)]];
};

static inline __attribute__((always_inline))
int2 roof_size(texture2d<float> u_roof, sampler u_roofSmplr)
{
    int2 s = int2(u_roof.get_width(), u_roof.get_height());
    return int2(s.x, s.y / 2);
}

static inline __attribute__((always_inline))
bool terrain_raised(texture2d<float> u_roof, sampler u_roofSmplr)
{
    return u_roof.read(uint2(int2(0, roof_size(u_roof, u_roofSmplr).y)), 0).y > 0.5;
}

static inline __attribute__((always_inline))
float land_height(thread const float2& p, texture2d<float> u_roof, sampler u_roofSmplr, constant Frame& _138)
{
    float2 c = ((p + _138.env2.zw) / float2(8.0)) - _138.roofs.xy;
    int2 size = roof_size(u_roof, u_roofSmplr);
    c = fast::clamp(c, float2(0.0), float2(size - int2(1)) - float2(0.001000000047497451305389404296875));
    float2 i = floor(c);
    int2 t = int2(i) + int2(0, size.y);
    float2 f = c - i;
    float a = u_roof.read(uint2(t), 0).x;
    float b = u_roof.read(uint2((t + int2(1, 0))), 0).x;
    float d = u_roof.read(uint2((t + int2(0, 1))), 0).x;
    float e = u_roof.read(uint2((t + int2(1))), 0).x;
    return mix(mix(a, b, f.x), mix(d, e, f.x), f.y) * 63.75;
}

static inline __attribute__((always_inline))
float2 land_point(thread const float2& t, texture2d<float> u_roof, sampler u_roofSmplr, constant Frame& _138)
{
    if (!terrain_raised(u_roof, u_roofSmplr))
    {
        return t;
    }
    float2 param = t;
    float h = land_height(param, u_roof, u_roofSmplr, _138);
    float2 param_1 = t + float2(h);
    h = land_height(param_1, u_roof, u_roofSmplr, _138);
    float2 param_2 = t + float2(h);
    h = land_height(param_2, u_roof, u_roofSmplr, _138);
    return t + float2(h);
}

static inline __attribute__((always_inline))
float land_mean(thread const float2& p, thread const float& R, thread const int& n, texture2d<float> u_roof, sampler u_roofSmplr, constant Frame& _138)
{
    float sum = 0.0;
    for (int i = 0; i < n; i++)
    {
        float r = R * sqrt((float(i) + 0.5) / float(n));
        float a = float(i) * 2.399960041046142578125;
        float2 param = p + (float2(cos(a), sin(a)) * r);
        sum += land_height(param, u_roof, u_roofSmplr, _138);
    }
    return sum / float(n);
}

static inline __attribute__((always_inline))
float3 depth_cues(thread float3& col, thread const float2& uv, texture2d<float> u_roof, sampler u_roofSmplr, constant Frame& _138)
{
    if (_138.env.x > 0.5)
    {
        return col;
    }
    float2 param = _138.view_rect.xy + (uv * _138.view_rect.zw);
    float2 p = land_point(param, u_roof, u_roofSmplr, _138);
    float2 param_1 = p;
    float param_2 = _138.depth_cue.z;
    int param_3 = 6;
    float near_z = land_mean(param_1, param_2, param_3, u_roof, u_roofSmplr, _138);
    float2 param_4 = p;
    float param_5 = _138.depth_cue.z * 5.0;
    int param_6 = 12;
    float far_z = land_mean(param_4, param_5, param_6, u_roof, u_roofSmplr, _138);
    float lum = dot(col, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
    if (_138.depth_cue.x < 0.0)
    {
        float d = near_z - far_z;
        return (float3(0.5 + (0.5 * precise::tanh(d / 3.0))) * 0.25) + float3(0.0, 0.0, fract(near_z / 16.0) * 0.100000001490116119384765625);
    }
    if (_138.depth_cue.x > 0.0)
    {
        float d_1 = near_z - far_z;
        float k = precise::tanh(d_1 / 2.0) * _138.depth_cue.x;
        if (k > 0.0)
        {
            col *= (1.0 + (0.300000011920928955078125 * k));
            col *= mix(float3(1.0), float3(1.03999996185302734375, 1.0099999904632568359375, 0.959999978542327880859375), float3(fast::min(k, 1.0)));
        }
        else
        {
            col *= mix(float3(1.0), float3(0.550000011920928955078125, 0.62000000476837158203125, 0.7799999713897705078125), float3(fast::min(-k, 1.0)));
        }
    }
    if (_138.depth_cue.y > 0.0)
    {
        float z0 = _138.depth_cue2.x;
        float down = smoothstep(0.0, _138.depth_cue.w, z0 - near_z) * _138.depth_cue.y;
        float up = smoothstep(0.0, _138.depth_cue.w, near_z - z0) * _138.depth_cue.y;
        float3 air = (float3((lum * 0.85000002384185791015625) + 0.0199999995529651641845703125) * float3(0.86000001430511474609375, 0.939999997615814208984375, 1.12000000476837158203125)) + (_138.sky.xyz * 0.02999999932944774627685546875);
        col = mix(col, air, float3(0.550000011920928955078125 * down));
        col *= mix(float3(1.0), float3(1.059999942779541015625, 1.0299999713897705078125, 0.9700000286102294921875), float3(up));
    }
    return col;
}

static inline __attribute__((always_inline))
float3 tonemap(thread const float3& c)
{
    float3 over = fast::max(c - float3(0.75), float3(0.0));
    return fast::min(c, float3(0.75)) + ((over * 0.25) / (over + float3(0.25)));
}

static inline __attribute__((always_inline))
float3 to_srgb(thread const float3& c)
{
    return powr(fast::max(c, float3(0.0)), float3(0.4545454680919647216796875));
}

static inline __attribute__((always_inline))
float3 finish(thread const float2& uv, texture2d<float> u_roof, sampler u_roofSmplr, constant Frame& _138, texture2d<float> u_lit, sampler u_litSmplr, texture2d<float> u_bloom1, sampler u_bloom1Smplr, texture2d<float> u_bloom2, sampler u_bloom2Smplr, texture3d<float> u_lut, sampler u_lutSmplr)
{
    float2 px = float2(1.0) / float2(int2(u_lit.get_width(), u_lit.get_height()));
    float edge = smoothstep(0.300000011920928955078125, 1.0, abs(uv.y - 0.5) * 2.0);
    float radius = (((_138.effects.y * _138.effects.w) / 768.0) * edge) * edge;
    float3 col = u_lit.sample(u_litSmplr, uv).xyz;
    if (radius > 0.300000011920928955078125)
    {
        float3 sum = col;
        for (int i = 0; i < 12; i++)
        {
            sum += u_lit.sample(u_litSmplr, (uv + ((_582[i] * radius) * px))).xyz;
        }
        col = sum / float3(13.0);
    }
    float2 guv = (_138.view_rect.xy + (uv * _138.view_rect.zw)) / _138.tex_size.xy;
    col += (((u_bloom1.sample(u_bloom1Smplr, guv).xyz * 0.60000002384185791015625) + (u_bloom2.sample(u_bloom2Smplr, guv).xyz * 0.89999997615814208984375)) * _138.effects.x);
    bool _639 = _138.depth_cue.x != 0.0;
    bool _646;
    if (!_639)
    {
        _646 = _138.depth_cue.y > 0.0;
    }
    else
    {
        _646 = _639;
    }
    if (_646)
    {
        float3 param = col;
        float2 param_1 = uv;
        float3 _653 = depth_cues(param, param_1, u_roof, u_roofSmplr, _138);
        col = _653;
    }
    float3 param_2 = col;
    col = tonemap(param_2);
    float lum = dot(col, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
    col *= mix(_138.grade_dark.xyz, _138.grade_light.xyz, float3(smoothstep(0.0199999995529651641845703125, 0.60000002384185791015625, lum)));
    lum = dot(col, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
    col = fast::max(mix(float3(lum), col, float3(_138.grade_dark.w)), float3(0.0));
    float3 param_3 = col;
    col = to_srgb(param_3);
    col = ((col - float3(0.5)) * _138.grade_light.w) + float3(0.5);
    float2 d = uv - float2(0.5);
    col *= (1.0 - (_138.effects.z * smoothstep(0.1500000059604644775390625, 0.60000002384185791015625, dot(d, d) * 1.60000002384185791015625)));
    if (_138.look.x > 0.0)
    {
        float3 c = (fast::clamp(col, float3(0.0), float3(1.0)) * ((_138.look.y - 1.0) / _138.look.y)) + float3(0.5 / _138.look.y);
        col = mix(col, u_lut.sample(u_lutSmplr, c).xyz, float3(_138.look.x));
    }
    return fast::clamp(col * _138.sky.w, float3(0.0), float3(1.0));
}

static inline __attribute__((always_inline))
float2 eye_uv(thread const float2& uv, thread const float& e, constant Frame& _138, texture2d<float> u_gbuf, sampler u_gbufSmplr)
{
    float2 t = _138.view_rect.xy + (uv * _138.view_rect.zw);
    float k = (0.5 * _138.fx2.z) * e;
    float z0 = _138.roofs.w * 4.0;
    int reach = int(ceil(abs(k) * 64.0)) + 1;
    float best_z = -1.0;
    float hole_z = 1000000000.0;
    float best_x = t.x;
    float hole_x = t.x;
    float hole_d = 1000000000.0;
    int _801 = -reach;
    for (int i = _801; i <= reach; i++)
    {
        float cx = floor(t.x) + float(i);
        float z = u_gbuf.read(uint2(int2(int(cx), int(t.y))), 0).x * 255.0;
        float sx = (cx + 0.5) + (k * (z - z0));
        float d = abs(sx - t.x);
        if ((d <= 0.5) && (z > best_z))
        {
            best_z = z;
            best_x = t.x - (k * (z - z0));
        }
        else
        {
            bool _865 = best_z < 0.0;
            bool _885;
            if (_865)
            {
                bool _871 = d < (hole_d - 0.25);
                bool _884;
                if (!_871)
                {
                    _884 = (abs(d - hole_d) <= 0.25) && (z < hole_z);
                }
                else
                {
                    _884 = _871;
                }
                _885 = _884;
            }
            else
            {
                _885 = _865;
            }
            if (_885)
            {
                hole_d = d;
                hole_z = z;
                hole_x = t.x - (k * (z - z0));
            }
        }
    }
    float x = (best_z >= 0.0) ? best_x : hole_x;
    return float2((x - _138.view_rect.x) / _138.view_rect.z, uv.y);
}

fragment main0_out main0(main0_in in [[stage_in]], constant Frame& _138 [[buffer(0)]], texture2d<float> u_lit [[texture(0)]], texture2d<float> u_bloom1 [[texture(1)]], texture2d<float> u_bloom2 [[texture(2)]], texture2d<float> u_gbuf [[texture(3)]], texture3d<float> u_lut [[texture(4)]], texture2d<float> u_roof [[texture(5)]], sampler u_litSmplr [[sampler(0)]], sampler u_bloom1Smplr [[sampler(1)]], sampler u_bloom2Smplr [[sampler(2)]], sampler u_gbufSmplr [[sampler(3)]], sampler u_lutSmplr [[sampler(4)]], sampler u_roofSmplr [[sampler(5)]])
{
    main0_out out = {};
    if (_138.fx2.z <= 0.0)
    {
        float2 param = in.v_uv;
        out.o_color = float4(finish(param, u_roof, u_roofSmplr, _138, u_lit, u_litSmplr, u_bloom1, u_bloom1Smplr, u_bloom2, u_bloom2Smplr, u_lut, u_lutSmplr), 1.0);
        return out;
    }
    float2 param_1 = in.v_uv;
    float param_2 = 1.0;
    float2 param_3 = eye_uv(param_1, param_2, _138, u_gbuf, u_gbufSmplr);
    float3 l = finish(param_3, u_roof, u_roofSmplr, _138, u_lit, u_litSmplr, u_bloom1, u_bloom1Smplr, u_bloom2, u_bloom2Smplr, u_lut, u_lutSmplr);
    float2 param_4 = in.v_uv;
    float param_5 = -1.0;
    float2 param_6 = eye_uv(param_4, param_5, _138, u_gbuf, u_gbufSmplr);
    float3 r = finish(param_6, u_roof, u_roofSmplr, _138, u_lit, u_litSmplr, u_bloom1, u_bloom1Smplr, u_bloom2, u_bloom2Smplr, u_lut, u_lutSmplr);
    float3x3 ml = float3x3(float3(0.456099987030029296875, -0.04008220136165618896484375, -0.015216100029647350311279296875), float3(0.500483989715576171875, -0.0378246009349822998046875, -0.02059710025787353515625), float3(0.17638100683689117431640625, -0.01575889997184276580810546875, -0.0054685599170625209808349609375));
    float3x3 mr = float3x3(float3(-0.043470598757266998291015625, 0.3784759938716888427734375, -0.072152696549892425537109375), float3(-0.08793880045413970947265625, 0.733640015125274658203125, -0.112961001694202423095703125), float3(-0.001555289956741034984588623046875, -0.01845029927790164947509765625, 1.22640001773834228515625));
    out.o_color = float4(fast::clamp((ml * l) + (mr * r), float3(0.0), float3(1.0)), 1.0);
    return out;
}

)msl";
