// Made from lighting.frag.spv.h by spv_to_msl.py; don't edit.
#pragma once
const char lighting_frag_msl[] = R"msl(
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

// Implementation of the GLSL mod() function, which is slightly different than Metal fmod()
template<typename Tx, typename Ty>
inline Tx mod(Tx x, Ty y)
{
    return x - y * floor(x / y);
}

// Implementation of signed integer mod accurate to SPIR-V specification
template<typename Tx, typename Ty>
inline Tx spvSMod(Tx x, Ty y)
{
    Tx remainder = x - y * (x / y);
    return select(Tx(remainder + y), remainder, remainder == 0 || (x >= 0) == (y >= 0));
}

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

struct Scene
{
    float4 leaves[48];
    float4 walkers[48];
    float4 drips[32];
    float4 carpets[4];
    float4 dragons[8];
    float4 wakes[96];
};

struct Lights
{
    float4 lights[192];
};

struct Prints
{
    float4 prints[64];
    float4 openings[64];
};

constant spvUnsafeArray<float3, 13> _6044 = spvUnsafeArray<float3, 13>({ float3(0.60000002384185791015625), float3(0.20000000298023223876953125, 0.800000011920928955078125, 0.20000000298023223876953125), float3(0.800000011920928955078125, 0.300000011920928955078125, 0.20000000298023223876953125), float3(1.0, 0.800000011920928955078125, 0.60000002384185791015625), float3(0.100000001490116119384765625, 0.300000011920928955078125, 1.0), float3(0.300000011920928955078125, 0.4000000059604644775390625, 0.100000001490116119384765625), float3(0.0, 0.5, 0.20000000298023223876953125), float3(0.60000002384185791015625, 1.0, 0.0), float3(1.0, 0.89999997615814208984375, 0.300000011920928955078125), float3(0.20000000298023223876953125, 0.0, 0.300000011920928955078125), float3(0.89999997615814208984375, 0.20000000298023223876953125, 0.89999997615814208984375), float3(0.20000000298023223876953125, 0.800000011920928955078125, 0.85000002384185791015625), float3(0.85000002384185791015625, 0.5, 0.1500000059604644775390625) });

struct main0_out
{
    float4 o_color [[color(0)]];
};

struct main0_in
{
    float2 v_uv [[user(locn1)]];
};

static inline __attribute__((always_inline))
float4 show(thread const float3& c)
{
    return float4(c, 1.0);
}

static inline __attribute__((always_inline))
int flags_of(thread const float4& g)
{
    return int((g.z * 255.0) + 0.5);
}

static inline __attribute__((always_inline))
float3 normal_of(thread const float4& n)
{
    float2 xy = fast::clamp(((n.xy * 255.0) - float2(128.0)) / float2(127.0), float2(-1.0), float2(1.0));
    return float3(xy, sqrt(fast::max(0.0, 1.0 - dot(xy, xy))));
}

static inline __attribute__((always_inline))
float hash12(thread const float2& p)
{
    float3 p3 = fract(p.xyx * 0.103100001811981201171875);
    p3 += float3(dot(p3, p3.yzx + float3(33.3300018310546875)));
    return fract((p3.x + p3.y) * p3.z);
}

static inline __attribute__((always_inline))
float _noise(thread const float2& p)
{
    float2 i = floor(p);
    float2 f = fract(p);
    f = (f * f) * (float2(3.0) - (f * 2.0));
    float2 param = i;
    float2 param_1 = i + float2(1.0, 0.0);
    float2 param_2 = i + float2(0.0, 1.0);
    float2 param_3 = i + float2(1.0);
    return mix(mix(hash12(param), hash12(param_1), f.x), mix(hash12(param_2), hash12(param_3), f.x), f.y);
}

static inline __attribute__((always_inline))
float fbm(thread float2& p)
{
    float sum = 0.0;
    float amp = 0.5;
    for (int i = 0; i < 4; i++)
    {
        float2 param = p;
        sum += (amp * _noise(param));
        p *= 2.0299999713897705078125;
        amp *= 0.5;
    }
    return sum;
}

static inline __attribute__((always_inline))
float3 to_linear(thread const float3& c)
{
    return powr(c, float3(2.2000000476837158203125));
}

static inline __attribute__((always_inline))
float hash11(thread float& p)
{
    p = fract(p * 0.103100001811981201171875);
    p *= (p + 33.3300018310546875);
    p *= (p + p);
    return fract(p);
}

static inline __attribute__((always_inline))
int dragon_count(constant Frame& _509)
{
    return int(_509.breath_info.y + 0.5);
}

static inline __attribute__((always_inline))
int dragon_near(thread const float2& pos, constant Frame& _509, constant Scene& _625)
{
    int best = -1;
    float bd = 6400.0;
    for (int i = 0; i < dragon_count(_509); i++)
    {
        float2 d = (_625.dragons[2 * i].xy - float2(_625.dragons[2 * i].z)) - pos;
        float dd = dot(d, d);
        if (dd < bd)
        {
            bd = dd;
            best = i;
        }
    }
    return best;
}

static inline __attribute__((always_inline))
float3 dragon_glow(thread const float3& albedo, thread const float& glow, thread const float2& pos, thread const int& kind, constant Frame& _509, constant Scene& _625)
{
    float t = _509.tex_size.z;
    float2 param = pos;
    int i = dragon_near(param, _509, _625);
    float flare = 0.0;
    float phase = t * 1.10000002384185791015625;
    float seed = 0.37000000476837158203125;
    bool asleep = false;
    if (i >= 0)
    {
        float4 B = _625.dragons[(2 * i) + 1];
        flare = _625.dragons[2 * i].w;
        asleep = B.z >= 1.0;
        seed = fract(B.z);
        phase = B.w;
    }
    float burn = (0.800000011920928955078125 + (0.20000000298023223876953125 * sin((t * 1.7000000476837158203125) + (seed * 9.0)))) + (0.699999988079071044921875 * flare);
    if (kind == 10)
    {
        bool _1380 = albedo.x > 0.839999973773956298828125;
        bool _1386;
        if (_1380)
        {
            _1386 = albedo.y < 0.4000000059604644775390625;
        }
        else
        {
            _1386 = _1380;
        }
        bool _1392;
        if (_1386)
        {
            _1392 = albedo.z < 0.5;
        }
        else
        {
            _1392 = _1386;
        }
        if (_1392)
        {
            return ((float3(1.0, 0.1599999964237213134765625, 0.119999997317790985107421875) * glow) * burn) * 1.39999997615814208984375;
        }
        bool _1405 = albedo.x > 0.550000011920928955078125;
        bool _1414;
        if (_1405)
        {
            _1414 = albedo.y < (0.699999988079071044921875 * albedo.x);
        }
        else
        {
            _1414 = _1405;
        }
        bool _1421;
        if (_1414)
        {
            _1421 = albedo.z < 0.3499999940395355224609375;
        }
        else
        {
            _1421 = _1414;
        }
        bool red = _1421;
        if (red)
        {
            float2 param_1 = ((pos * 0.1599999964237213134765625) + float2((-phase) * 0.5, phase * 0.25)) + float2(seed * 7.0);
            float wave = _noise(param_1);
            float breath = 0.5 + (0.5 * sin(phase + (wave * 2.5)));
            float heat = ((asleep ? 0.25 : 0.449999988079071044921875) + (0.550000011920928955078125 * breath)) * (1.0 + (1.2000000476837158203125 * flare));
            float3 param_2 = albedo;
            float3 hot = mix(to_linear(param_2), float3(1.0, 0.4000000059604644775390625, 0.0599999986588954925537109375), float3((0.5 * breath) + (0.4000000059604644775390625 * flare)));
            float lum = dot(albedo, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
            return (((hot * glow) * heat) * (0.4000000059604644775390625 + (0.60000002384185791015625 * lum))) * 1.2999999523162841796875;
        }
        float3 param_3 = albedo;
        return (((mix(to_linear(param_3), float3(1.0, 0.5, 0.100000001490116119384765625), float3(0.60000002384185791015625)) * glow) * 0.119999997317790985107421875) * flare) * smoothstep(0.300000011920928955078125, 0.699999988079071044921875, albedo.y);
    }
    bool _1505 = albedo.y > 0.3499999940395355224609375;
    bool _1515;
    if (_1505)
    {
        _1515 = albedo.y > (1.7999999523162841796875 * albedo.x);
    }
    else
    {
        _1515 = _1505;
    }
    bool _1524;
    if (_1515)
    {
        _1524 = albedo.y > (1.7999999523162841796875 * albedo.z);
    }
    else
    {
        _1524 = _1515;
    }
    if (_1524)
    {
        return ((float3(0.3499999940395355224609375, 1.0, 0.119999997317790985107421875) * glow) * burn) * 1.60000002384185791015625;
    }
    bool _1538 = albedo.x > 0.5;
    bool _1548;
    if (_1538)
    {
        _1548 = albedo.y > (0.64999997615814208984375 * albedo.x);
    }
    else
    {
        _1548 = _1538;
    }
    bool _1557;
    if (_1548)
    {
        _1557 = albedo.y < (0.949999988079071044921875 * albedo.x);
    }
    else
    {
        _1557 = _1548;
    }
    bool _1566;
    if (_1557)
    {
        _1566 = albedo.z < (0.449999988079071044921875 * albedo.y);
    }
    else
    {
        _1566 = _1557;
    }
    bool gold = _1566;
    if (gold)
    {
        float2 param_4 = ((pos * 0.1599999964237213134765625) + float2((-phase) * 0.5, phase * 0.25)) + float2(seed * 7.0);
        float wave_1 = _noise(param_4);
        float breath_1 = 0.5 + (0.5 * sin(phase + (wave_1 * 2.5)));
        float heat_1 = ((asleep ? 0.25 : 0.449999988079071044921875) + (0.550000011920928955078125 * breath_1)) * (1.0 + (1.2000000476837158203125 * flare));
        float3 param_5 = albedo;
        float3 hot_1 = mix(to_linear(param_5), float3(1.0, 0.449999988079071044921875, 0.100000001490116119384765625), float3((0.5 * breath_1) + (0.4000000059604644775390625 * flare)));
        float lum_1 = dot(albedo, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        return (((hot_1 * glow) * heat_1) * (0.3499999940395355224609375 + (0.64999997615814208984375 * lum_1))) * 1.2000000476837158203125;
    }
    bool _1633 = albedo.x > 0.60000002384185791015625;
    bool _1643;
    if (_1633)
    {
        _1643 = albedo.y > (0.2800000011920928955078125 * albedo.x);
    }
    else
    {
        _1643 = _1633;
    }
    bool _1652;
    if (_1643)
    {
        _1652 = albedo.y < (0.64999997615814208984375 * albedo.x);
    }
    else
    {
        _1652 = _1643;
    }
    bool _1658;
    if (_1652)
    {
        _1658 = albedo.z < 0.300000011920928955078125;
    }
    else
    {
        _1658 = _1652;
    }
    bool ember = _1658;
    if (ember)
    {
        float3 param_6 = albedo;
        return ((to_linear(param_6) * glow) * (0.119999997317790985107421875 + (0.5 * flare))) * (0.89999997615814208984375 + (0.100000001490116119384765625 * sin((t * 3.0) + pos.x)));
    }
    float3 param_7 = albedo;
    return (((to_linear(param_7) * glow) * 0.4000000059604644775390625) * flare) * smoothstep(0.300000011920928955078125, 0.699999988079071044921875, albedo.x);
}

static inline __attribute__((always_inline))
float3 hue_colour(thread const float& h)
{
    float3 c = fast::clamp(abs((fract(float3(h) + float3(0.0, 0.666666686534881591796875, 0.3333333432674407958984375)) * 6.0) - float3(3.0)) - float3(1.0), float3(0.0), float3(1.0));
    float3 param = mix(float3(1.0), c, float3(0.60000002384185791015625));
    return to_linear(param);
}

static inline __attribute__((always_inline))
float3 magic_glow(thread const float3& albedo, thread const int& kind, thread const float& glow, thread float2& sp, constant Frame& _509, constant Scene& _625)
{
    sp += _509.env2.zw;
    float t = _509.tex_size.z;
    float lum = dot(albedo, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
    if (kind == 3)
    {
        float2 c = sp * 0.180000007152557373046875;
        float a = t * 0.60000002384185791015625;
        float2 r = float2x2(float2(cos(a), sin(a)), float2(-sin(a), cos(a))) * c;
        float2 param = r + float2(t * 0.300000011920928955078125, (-t) * 0.20000000298023223876953125);
        float _1770 = fbm(param);
        float swirl = _1770;
        float2 param_1 = (sp * 0.2199999988079071044921875) + float2(t * 0.89999997615814208984375, t * 0.4000000059604644775390625);
        float ripple = powr(1.0 - abs((_noise(param_1) * 2.0) - 1.0), 6.0);
        float3 param_2 = albedo;
        return (((to_linear(param_2) * glow) * (0.4000000059604644775390625 + (0.800000011920928955078125 * swirl))) * 1.10000002384185791015625) + (((float3(0.60000002384185791015625, 0.75, 1.0) * ripple) * glow) * 0.3499999940395355224609375);
    }
    else
    {
        if (kind == 4)
        {
            float2 param_3 = (sp * 0.300000011920928955078125) + float2(t * 2.2999999523162841796875, (-t) * 1.7000000476837158203125);
            float a1 = powr(1.0 - abs((_noise(param_3) * 2.0) - 1.0), 40.0);
            float2 param_4 = ((sp * 0.550000011920928955078125) - float2(t * 3.099999904632568359375, t * 2.2000000476837158203125)) + float2(9.0);
            float a2 = powr(1.0 - abs((_noise(param_4) * 2.0) - 1.0), 40.0);
            float param_5 = floor(t * 14.0);
            float _1854 = hash11(param_5);
            float fl = 0.699999988079071044921875 + (0.300000011920928955078125 * step(0.5, _1854));
            float2 param_6 = (sp * 0.070000000298023223876953125) + float2(t * 1.2999999523162841796875, (-t) * 0.89999997615814208984375);
            float on = smoothstep(0.550000011920928955078125, 0.800000011920928955078125, _noise(param_6));
            return ((float3(0.550000011920928955078125, 0.699999988079071044921875, 1.0) * glow) * ((0.02999999932944774627685546875 + (0.0599999986588954925537109375 * lum)) + ((1.39999997615814208984375 * (a1 + a2)) * on))) * fl;
        }
        else
        {
            if (kind == 7)
            {
                float2 q = sp * 0.119999997317790985107421875;
                float2 param_7 = (q * 0.699999988079071044921875) + float2(t * 0.1500000059604644775390625);
                float2 param_8 = ((q * 0.699999988079071044921875) + float2(5.30000019073486328125)) - float2(t * 0.119999997317790985107421875);
                q += (float2(_noise(param_7), _noise(param_8)) * 0.800000011920928955078125);
                float2 param_9 = q + float2(t * 0.25, (-t) * 0.180000007152557373046875);
                float v1 = powr(1.0 - abs((_noise(param_9) * 2.0) - 1.0), 10.0);
                float2 param_10 = ((q * 1.89999997615814208984375) - float2(t * 0.20000000298023223876953125, t * 0.300000011920928955078125)) + float2(7.0);
                float v2 = powr(1.0 - abs((_noise(param_10) * 2.0) - 1.0), 14.0);
                float2 param_11 = sp * 0.02999999932944774627685546875;
                float pulse = 0.5 + (0.5 * sin((t * 0.89999997615814208984375) + (_noise(param_11) * 4.0)));
                float2 param_12 = (sp * 0.0500000007450580596923828125) + float2(t * 0.0500000007450580596923828125, (-t) * 0.039999999105930328369140625);
                float _1980 = fbm(param_12);
                float deep = _1980;
                float3 col = mix(float3(0.5, 0.0, 0.039999999105930328369140625), float3(0.2199999988079071044921875, 0.0199999995529651641845703125, 0.5), float3(smoothstep(0.3499999940395355224609375, 0.75, deep)));
                float veins = smoothstep(0.3499999940395355224609375, 1.0, v1) + (0.5 * smoothstep(0.449999988079071044921875, 1.0, v2));
                return (col * glow) * (((veins * 0.60000002384185791015625) * pulse) + ((0.014999999664723873138427734375 * smoothstep(0.449999988079071044921875, 0.85000002384185791015625, deep)) * pulse));
            }
            else
            {
                if (kind == 8)
                {
                    float bright = fast::max(albedo.x, fast::max(albedo.y, albedo.z));
                    float2 param_13 = floor(sp);
                    float tw = hash12(param_13);
                    float twink = 0.449999988079071044921875 + (0.550000011920928955078125 * smoothstep(-0.300000011920928955078125, 1.0, sin((t * (1.2999999523162841796875 + (2.5 * tw))) + (tw * 40.0))));
                    float3 param_14 = albedo;
                    return (((to_linear(param_14) * glow) * smoothstep(0.300000011920928955078125, 0.699999988079071044921875, bright)) * twink) * 1.60000002384185791015625;
                }
                else
                {
                    if ((kind == 9) || (kind == 10))
                    {
                        float3 param_15 = albedo;
                        float param_16 = glow;
                        float2 param_17 = sp - _509.env2.zw;
                        int param_18 = kind;
                        return dragon_glow(param_15, param_16, param_17, param_18, _509, _625);
                    }
                    else
                    {
                        if ((kind == 5) || (kind == 6))
                        {
                            float speed = (kind == 5) ? 0.3499999940395355224609375 : 0.1500000059604644775390625;
                            float2 param_19 = (sp * 0.100000001490116119384765625) + float2(t * speed, ((-t) * speed) * 0.60000002384185791015625);
                            float _2105 = fbm(param_19);
                            float2 param_20 = (sp * 0.300000011920928955078125) - float2((t * speed) * 2.0);
                            float m = _2105 + (0.4000000059604644775390625 * _noise(param_20));
                            float3 col_1 = select(float3(0.699999988079071044921875, 0.4000000059604644775390625, 1.0), float3(0.25, 1.0, 0.20000000298023223876953125), bool3(kind == 5));
                            return ((col_1 * glow) * (0.039999999105930328369140625 + (0.5 * smoothstep(0.550000011920928955078125, 1.0, m)))) * 0.3499999940395355224609375;
                        }
                    }
                }
            }
        }
    }
    float3 _2139;
    if (kind == 2)
    {
        float3 param_21 = albedo;
        _2139 = to_linear(param_21) * 1.39999997615814208984375;
    }
    else
    {
        float param_22 = float(kind - 16) / 240.0;
        _2139 = hue_colour(param_22);
    }
    float3 col_2 = _2139;
    float2 param_23 = sp * 0.0500000007450580596923828125;
    float pulse_1 = 0.699999988079071044921875 + (0.300000011920928955078125 * sin((t * 2.2000000476837158203125) + (_noise(param_23) * 6.0)));
    float2 param_24 = (sp * 0.449999988079071044921875) + float2(t * 0.800000011920928955078125, (-t) * 1.2000000476837158203125);
    float shimmer = 0.800000011920928955078125 + (0.4000000059604644775390625 * _noise(param_24));
    float amount = 0.300000011920928955078125 + (0.699999988079071044921875 * lum);
    if (kind == 2)
    {
        float bright_1 = fast::max(albedo.x, fast::max(albedo.y, albedo.z));
        float chroma = bright_1 - fast::min(albedo.x, fast::min(albedo.y, albedo.z));
        amount = smoothstep(0.3499999940395355224609375, 0.75, bright_1) * smoothstep(0.100000001490116119384765625, 0.300000011920928955078125, chroma);
    }
    return ((((col_2 * glow) * amount) * pulse_1) * shimmer) * 0.699999988079071044921875;
}

static inline __attribute__((always_inline))
float daylight(constant Frame& _509)
{
    return smoothstep(0.20000000298023223876953125, 1.2000000476837158203125, _509.day_info.x);
}

static inline __attribute__((always_inline))
float3 emission(thread const float3& albedo, thread const float4& n, thread const bool& unlit, thread const float2& sp, constant Frame& _509, constant Scene& _625)
{
    float _747;
    if (unlit)
    {
        _747 = 0.5;
    }
    else
    {
        _747 = (n.z * 255.0) / 32.0;
    }
    float glow = _747;
    int kind = int((n.w * 255.0) + 0.5);
    if (((!unlit) && (kind >= 2)) && (glow > 0.0))
    {
        float3 param = albedo;
        int param_1 = kind;
        float param_2 = glow;
        float2 param_3 = sp;
        float3 _781 = magic_glow(param, param_1, param_2, param_3, _509, _625);
        return _781 * mix(1.0, 0.60000002384185791015625, daylight(_509));
    }
    if ((!unlit) && (kind == 1))
    {
        float lum = dot(albedo, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        return (float3(1.0, 0.7400000095367431640625, 0.4699999988079071044921875) * glow) * (0.25 + (0.75 * lum));
    }
    float bright = fast::max(albedo.x, fast::max(albedo.y, albedo.z));
    float chroma = bright - fast::min(albedo.x, fast::min(albedo.y, albedo.z));
    float _832;
    if (unlit)
    {
        _832 = smoothstep(0.5, 0.89999997615814208984375, bright);
    }
    else
    {
        _832 = smoothstep(0.4000000059604644775390625, 0.800000011920928955078125, bright) * smoothstep(0.119999997317790985107421875, 0.300000011920928955078125, chroma);
    }
    float mask = _832;
    float3 _851;
    if (glow > 0.0)
    {
        float3 param_4 = albedo;
        _851 = (to_linear(param_4) * glow) * mask;
    }
    else
    {
        _851 = float3(0.0);
    }
    return _851;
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
float terrain_under(thread const float2& p, constant Frame& _509, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float2 c = ((p + _509.env2.zw) / float2(8.0)) - _509.roofs.xy;
    int2 size = roof_size(u_roof, u_roofSmplr);
    float2 i = floor(c);
    bool _2978 = any(i < float2(0.0));
    bool _2989;
    if (!_2978)
    {
        _2989 = i.x >= float(size.x - 1);
    }
    else
    {
        _2989 = _2978;
    }
    bool _3000;
    if (!_2989)
    {
        _3000 = i.y >= float(size.y - 1);
    }
    else
    {
        _3000 = _2989;
    }
    if (_3000)
    {
        return 0.0;
    }
    int2 t = int2(i) + int2(0, size.y);
    float2 f = c - i;
    float a = u_roof.read(uint2(t), 0).x;
    float b = u_roof.read(uint2((t + int2(1, 0))), 0).x;
    float d = u_roof.read(uint2((t + int2(0, 1))), 0).x;
    float e = u_roof.read(uint2((t + int2(1))), 0).x;
    return mix(mix(a, b, f.x), mix(d, e, f.x), f.y) * 63.75;
}

static inline __attribute__((always_inline))
float land_under(thread const float4& g, thread const int2& texel, constant Frame& _509, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float _3077;
    if (terrain_raised(u_roof, u_roofSmplr))
    {
        _3077 = g.x * 255.0;
    }
    else
    {
        _3077 = 0.0;
    }
    float2 param = (float2(texel) + float2(0.5)) + float2(_3077);
    return terrain_under(param, _509, u_roof, u_roofSmplr);
}

static inline __attribute__((always_inline))
float above_terrain(thread const float4& g, thread const int2& texel, constant Frame& _509, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float4 param = g;
    int2 param_1 = texel;
    return (g.x * 255.0) - land_under(param, param_1, _509, u_roof, u_roofSmplr);
}

static inline __attribute__((always_inline))
int light_count(constant Frame& _509)
{
    return int(_509.bounce.w + 0.5);
}

static inline __attribute__((always_inline))
void upsample(thread const float2& pos, thread const float& z, thread spvUnsafeArray<float4, 4>& occ, thread float& ao, thread float& moon2, constant Frame& _509, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_occ0, sampler u_occ0Smplr, texture2d<float> u_occ1, sampler u_occ1Smplr, texture2d<float> u_occ2, sampler u_occ2Smplr, texture2d<float> u_occ3, sampler u_occ3Smplr, texture2d<float> u_ao, sampler u_aoSmplr)
{
    int2 size = int2(_509.tex_size.xy);
    float2 p = pos - float2(0.5);
    int2 i0 = int2(floor(p));
    float2 f = p - float2(i0);
    for (int k = 0; k < 4; k++)
    {
        occ[k] = float4(0.0);
    }
    ao = 0.0;
    moon2 = 0.0;
    bool want_ao = _509.fx2.w > 0.0;
    bool want_moon2 = _509.moon2_color.w > 0.0;
    int _3794;
    if (light_count(_509) > 10)
    {
        _3794 = 4;
    }
    else
    {
        _3794 = (light_count(_509) > 6) ? 3 : 2;
    }
    int passes = _3794;
    float wsum = 0.0;
    float _3830;
    float _3843;
    for (int j = 0; j < 4; j++)
    {
        int2 o = int2(j & 1, j >> 1);
        int2 q = clamp(i0 + o, int2(0), size - int2(1));
        if (o.x == 1)
        {
            _3830 = f.x;
        }
        else
        {
            _3830 = 1.0 - f.x;
        }
        if (o.y == 1)
        {
            _3843 = f.y;
        }
        else
        {
            _3843 = 1.0 - f.y;
        }
        float wb = _3830 * _3843;
        float zq = u_gbuf.read(uint2(q), 0).x * 255.0;
        float w = (wb * exp((-0.5) * abs(zq - z))) + 9.9999997473787516355514526367188e-05;
        occ[0] += (u_occ0.read(uint2(q), 0) * w);
        occ[1] += (u_occ1.read(uint2(q), 0) * w);
        if (passes > 2)
        {
            occ[2] += (u_occ2.read(uint2(q), 0) * w);
        }
        if (passes > 3)
        {
            occ[3] += (u_occ3.read(uint2(q), 0) * w);
        }
        if (want_ao || want_moon2)
        {
            float2 a = u_ao.read(uint2(q), 0).xy;
            ao += (a.x * w);
            moon2 += (a.y * w);
        }
        wsum += w;
    }
    for (int k_1 = 0; k_1 < 4; k_1++)
    {
        occ[k_1] /= float4(wsum);
    }
    float _3968;
    if (want_ao)
    {
        _3968 = ao / wsum;
    }
    else
    {
        _3968 = 1.0;
    }
    ao = _3968;
    float _3977;
    if (want_moon2)
    {
        _3977 = moon2 / wsum;
    }
    else
    {
        _3977 = 1.0;
    }
    moon2 = _3977;
}

static inline __attribute__((always_inline))
int material_of(thread const float4& g)
{
    return int((g.w * 255.0) + 0.5) & 15;
}

static inline __attribute__((always_inline))
bool fx_wind(constant Frame& _509)
{
    return _509.fx0.y > 0.5;
}

static inline __attribute__((always_inline))
float2 wind(constant Frame& _509)
{
    float t = _509.tex_size.z;
    return float2(0.949999988079071044921875, -0.300000011920928955078125) * (((2.0 + (1.2000000476837158203125 * sin(t * 0.070000000298023223876953125))) + (0.60000002384185791015625 * sin((t * 0.23000000417232513427734375) + 1.2999999523162841796875))) + (4.0 * _509.winter.x));
}

static inline __attribute__((always_inline))
float2 wind_travel(constant Frame& _509)
{
    float t = _509.tex_size.z;
    return float2(0.949999988079071044921875, -0.300000011920928955078125) * ((((2.0 * t) - (17.142856597900390625 * cos(t * 0.070000000298023223876953125))) - (2.6086957454681396484375 * cos((t * 0.23000000417232513427734375) + 1.2999999523162841796875))) + (4.0 * _509.winter.y));
}

static inline __attribute__((always_inline))
bool fx_detail(constant Frame& _509)
{
    return _509.fx2.y > 0.5;
}

static inline __attribute__((always_inline))
float art_lum(thread const int2& t, constant Frame& _509, texture2d<float> u_palette, sampler u_paletteSmplr, texture2d<float> u_index, sampler u_indexSmplr)
{
    int2 size = int2(_509.tex_size.xy);
    return dot(u_palette.read(uint2(int2(int((u_index.read(uint2(clamp(t, int2(0), size - int2(1))), 0).x * 255.0) + 0.5), 0)), 0).xyz, float3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
}

static inline __attribute__((always_inline))
bool rounded_mat(thread const int& material)
{
    return (material == 1) || (material == 13);
}

static inline __attribute__((always_inline))
bool water_twinkle(thread const int& index, thread const float3& albedo)
{
    bool _1238 = (index >= 224) && (index <= 231);
    bool _1252;
    if (!_1238)
    {
        _1252 = fast::min(albedo.x, fast::min(albedo.y, albedo.z)) > 0.449999988079071044921875;
    }
    else
    {
        _1252 = _1238;
    }
    return _1252;
}

static inline __attribute__((always_inline))
bool is_water(thread const int& material, thread const float3& albedo)
{
    bool _1207 = (material == 4) || (material == 5);
    bool _1217;
    if (_1207)
    {
        _1217 = albedo.z > (albedo.x * 1.10000002384185791015625);
    }
    else
    {
        _1217 = _1207;
    }
    bool _1229;
    if (_1217)
    {
        _1229 = (albedo.z + 0.039999999105930328369140625) > (albedo.y * 0.85000002384185791015625);
    }
    else
    {
        _1229 = _1217;
    }
    return _1229;
}

static inline __attribute__((always_inline))
float roof_above(thread const float3& P, constant Frame& _509, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float2 t = floor((P.xy + _509.env2.zw) / float2(8.0)) - _509.roofs.xy;
    int2 size = roof_size(u_roof, u_roofSmplr);
    bool _3120 = any(t < float2(0.0));
    bool _3130;
    if (!_3120)
    {
        _3130 = t.x >= float(size.x);
    }
    else
    {
        _3130 = _3120;
    }
    bool _3140;
    if (!_3130)
    {
        _3140 = t.y >= float(size.y);
    }
    else
    {
        _3140 = _3130;
    }
    if (_3140)
    {
        return 10000.0;
    }
    float2 v = floor((u_roof.read(uint2(int2(t)), 0).xy * 255.0) + float2(0.5));
    float _3159;
    if (v.y < 255.0)
    {
        _3159 = mod(v.y, 64.0);
    }
    else
    {
        _3159 = v.y;
    }
    v.y = _3159;
    bool _3173 = _509.roofs.w > 0.5;
    bool _3183;
    if (_3173)
    {
        _3183 = P.z >= ((_509.roofs.w * 4.0) - 2.0);
    }
    else
    {
        _3183 = _3173;
    }
    float _3184;
    if (_3183)
    {
        _3184 = v.y;
    }
    else
    {
        _3184 = v.x;
    }
    float r = _3184;
    float _3196;
    if (r > 254.5)
    {
        _3196 = 10000.0;
    }
    else
    {
        _3196 = r * 4.0;
    }
    return _3196;
}

static inline __attribute__((always_inline))
bool roof_over(thread const float3& P, constant Frame& _509, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float3 param = P;
    return roof_above(param, _509, u_roof, u_roofSmplr) < 1000.0;
}

static inline __attribute__((always_inline))
bool under_roof(thread const float3& P, constant Frame& _509, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float3 param = P;
    bool _4462 = roof_above(param, _509, u_roof, u_roofSmplr) > (P.z + 2.0);
    bool _4468;
    if (_4462)
    {
        float3 param_1 = P;
        _4468 = roof_over(param_1, _509, u_roof, u_roofSmplr);
    }
    else
    {
        _4468 = _4462;
    }
    return _4468;
}

static inline __attribute__((always_inline))
float stone_height(thread const int2& t, constant Frame& _509, texture2d<float> u_palette, sampler u_paletteSmplr, texture2d<float> u_index, sampler u_indexSmplr)
{
    int2 size = int2(_509.tex_size.xy);
    float c = dot(u_palette.read(uint2(int2(int((u_index.read(uint2(clamp(t, int2(0), size - int2(1))), 0).x * 255.0) + 0.5), 0)), 0).xyz, float3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
    float avg = 0.0;
    int _4149;
    int _4160;
    for (int k = 0; k < 4; k++)
    {
        if (k == 0)
        {
            _4149 = 2;
        }
        else
        {
            _4149 = (k == 1) ? (-2) : 0;
        }
        if (k == 2)
        {
            _4160 = 2;
        }
        else
        {
            _4160 = (k == 3) ? (-2) : 0;
        }
        int2 o = int2(_4149, _4160);
        avg += dot(u_palette.read(uint2(int2(int((u_index.read(uint2(clamp(t + o, int2(0), size - int2(1))), 0).x * 255.0) + 0.5), 0)), 0).xyz, float3(0.2989999949932098388671875, 0.58700001239776611328125, 0.114000000059604644775390625));
    }
    return c - (avg * 0.25);
}

static inline __attribute__((always_inline))
bool fx_wet(constant Frame& _509)
{
    return _509.fx1.z > 0.5;
}

static inline __attribute__((always_inline))
float seep(thread const float3& Pw, thread const int& face, thread const float& time, thread float2& film)
{
    float _4556;
    if (face == 1)
    {
        _4556 = Pw.y;
    }
    else
    {
        _4556 = Pw.x;
    }
    float across = _4556;
    float2 param = float2(across * 0.039999999105930328369140625, Pw.z * 0.0599999986588954925537109375) + float2(5.0);
    float u = across + (2.5 * _noise(param));
    float2 param_1 = float2(u * 0.300000011920928955078125, (Pw.z * 0.0350000001490116119384765625) + 3.0);
    float streak = smoothstep(0.4199999868869781494140625, 0.7200000286102294921875, _noise(param_1));
    float2 param_2 = (float2(across, Pw.z) * 0.02500000037252902984619140625) + float2(9.0);
    float patch_ = smoothstep(0.300000011920928955078125, 0.699999988079071044921875, _noise(param_2));
    float2 q = float2(u * 0.60000002384185791015625, (Pw.z * 0.25) + (time * (0.60000002384185791015625 + (0.800000011920928955078125 * streak))));
    float2 param_3 = q;
    float n0 = _noise(param_3);
    float2 param_4 = q + float2(0.3499999940395355224609375, 0.0);
    float2 param_5 = q + float2(0.0, 0.3499999940395355224609375);
    film = (float2(_noise(param_4) - n0, _noise(param_5) - n0) / float2(0.3499999940395355224609375)) * (0.300000011920928955078125 + (0.699999988079071044921875 * streak));
    return mix(0.300000011920928955078125, 1.0, streak) * mix(0.699999988079071044921875, 1.0, patch_);
}

static inline __attribute__((always_inline))
bool sheltered(thread const float3& P, constant Frame& _509, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float3 param = P;
    bool _3214 = roof_over(param, _509, u_roof, u_roofSmplr);
    bool _3224;
    if (_3214)
    {
        float3 param_1 = P;
        _3224 = roof_above(param_1, _509, u_roof, u_roofSmplr) > (P.z - 1.0);
    }
    else
    {
        _3224 = _3214;
    }
    return _3224;
}

static inline __attribute__((always_inline))
float puddle_level(thread const float2& p, thread const float& wet)
{
    float2 param = (p * 0.054999999701976776123046875) + float2(11.0);
    float2 param_1 = (p * 0.054999999701976776123046875) + float2(37.0);
    float2 warp = float2(_noise(param), _noise(param_1)) * 5.0;
    float2 param_2 = ((p + warp) * 0.039999999105930328369140625) + float2(3.7000000476837158203125);
    float _2356 = fbm(param_2);
    float2 param_3 = p * 0.0599999986588954925537109375;
    float hollow = _2356 + (0.1500000059604644775390625 * _noise(param_3));
    float w = smoothstep(0.25, 0.89999997615814208984375, wet);
    float level0 = mix(-0.449999988079071044921875, 0.20999999344348907470703125, smoothstep(0.550000011920928955078125, 0.819999992847442626953125, hollow));
    float2 param_4 = (p * 0.2199999988079071044921875) + float2(13.0);
    level0 += ((_noise(param_4) - 0.5) * 0.0350000001490116119384765625);
    return (level0 * w) - (0.449999988079071044921875 * (1.0 - w));
}

static inline __attribute__((always_inline))
bool cave_drip(thread const float2& cell, thread float2& site, thread float& period, thread float& seed)
{
    float2 param = cell + float2(91.6999969482421875);
    seed = hash12(param);
    float2 param_1 = cell + float2(2.2999999523162841796875);
    float2 param_2 = cell + float2(6.099999904632568359375);
    site = ((cell + float2(0.20000000298023223876953125)) + (float2(hash12(param_1), hash12(param_2)) * 0.60000002384185791015625)) * 46.0;
    period = 2.5 + (3.0 * seed);
    return seed <= 0.3499999940395355224609375;
}

static inline __attribute__((always_inline))
float cave_pool_level(thread const float2& p)
{
    float2 param = (p * 0.007000000216066837310791015625) + float2(17.0);
    float wet = 0.449999988079071044921875 + (0.37000000476837158203125 * smoothstep(0.449999988079071044921875, 0.800000011920928955078125, _noise(param)));
    float2 param_1 = p;
    float param_2 = wet;
    float level0 = puddle_level(param_1, param_2);
    float2 c0 = floor(p / float2(46.0));
    float2 param_4;
    float param_5;
    float param_6;
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            float2 param_3 = c0 + float2(float(x), float(y));
            bool _2887 = cave_drip(param_3, param_4, param_5, param_6);
            float2 site = param_4;
            float period = param_5;
            float seed = param_6;
            if ((!_2887) || (seed > 0.2700000107288360595703125))
            {
                continue;
            }
            float param_7 = seed * 311.0;
            float _2904 = hash11(param_7);
            float r = 8.0 + (10.0 * _2904);
            float2 param_8 = (p * 0.20999999344348907470703125) + float2(seed * 40.0);
            float d = length((p - site) * float2(1.0, 1.2999999523162841796875)) + (3.5 * (_noise(param_8) - 0.5));
            level0 = fast::max(level0, mix(0.1599999964237213134765625, -0.449999988079071044921875, smoothstep(0.3499999940395355224609375 * r, r, d)));
        }
    }
    return level0;
}

static inline __attribute__((always_inline))
float puddle_water(thread const float& h, thread const float& level0)
{
    return smoothstep(-0.017999999225139617919921875, 0.0350000001490116119384765625, level0 - h);
}

static inline __attribute__((always_inline))
float3 world_at(thread const int2& texel, thread const float4& g)
{
    float z = g.x * 255.0;
    return float3((float(texel.x) + 0.5) + z, (float(texel.y) + 0.5) + z, z);
}

static inline __attribute__((always_inline))
bool crystal_at(thread const int2& q, thread float3& Pq, thread float3& Nq, thread float3& tint, thread float2& seed, constant Frame& _509, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_nbuf, sampler u_nbufSmplr)
{
    float4 gq = u_gbuf.read(uint2(q), 0);
    float4 param = gq;
    int f = flags_of(param);
    float4 param_1 = gq;
    bool _4658 = material_of(param_1) != 11;
    bool _4665;
    if (!_4658)
    {
        _4665 = (f & 20) != 0;
    }
    else
    {
        _4665 = _4658;
    }
    bool _4672;
    if (!_4665)
    {
        _4672 = (f & 3) == 0;
    }
    else
    {
        _4672 = _4665;
    }
    if (_4672)
    {
        return false;
    }
    int2 param_2 = q;
    float4 param_3 = gq;
    Pq = world_at(param_2, param_3);
    if (Pq.z > (_509.env.w + 1.0))
    {
        return false;
    }
    bool east = (f & 3) == 1;
    float3 W = floor(Pq + float3(_509.env2.zw, 0.0));
    float2 _4706;
    if (east)
    {
        _4706 = W.yz;
    }
    else
    {
        _4706 = W.xz;
    }
    float2 wall = _4706;
    float2 param_4 = ((wall * float2(0.02999999932944774627685546875, 0.0500000007450580596923828125)) + float2(0.0199999995529651641845703125 * wall.y, 0.0)) + float2(23.0);
    float vein = 1.0 - abs((_noise(param_4) * 2.0) - 1.0);
    float2 param_5 = (wall * 0.01200000010430812835693359375) + float2(41.0);
    float rich = smoothstep(0.800000011920928955078125, 0.949999988079071044921875, vein) * smoothstep(0.3499999940395355224609375, 0.60000002384185791015625, _noise(param_5));
    float _4747;
    if (east)
    {
        _4747 = W.x;
    }
    else
    {
        _4747 = W.y;
    }
    seed = wall + (float2(0.17299999296665191650390625, 0.619000017642974853515625) * _4747);
    float2 param_6 = seed;
    if (hash12(param_6) > (0.00999999977648258209228515625 + (0.20000000298023223876953125 * rich)))
    {
        return false;
    }
    float4 param_7 = u_nbuf.read(uint2(q), 0);
    Nq = normal_of(param_7);
    float2 param_8 = (wall * 0.00999999977648258209228515625) + float2(61.0);
    float k = _noise(param_8);
    float3 _4788;
    if (k < 0.36000001430511474609375)
    {
        _4788 = float3(0.800000011920928955078125, 0.579999983310699462890625, 1.0);
    }
    else
    {
        _4788 = select(float3(1.0), float3(0.60000002384185791015625, 0.86000001430511474609375, 1.0), bool3(k > 0.660000026226043701171875));
    }
    tint = _4788;
    return true;
}

static inline __attribute__((always_inline))
float snow_on_ground(thread const float2& w, constant Frame& _509)
{
    float2 param = w * 0.0500000007450580596923828125;
    float _1192 = fbm(param);
    return _509.weather.w * smoothstep(0.1500000059604644775390625, 0.550000011920928955078125, (0.60000002384185791015625 * _1192) + (0.60000002384185791015625 * _509.weather.w));
}

static inline __attribute__((always_inline))
bool laden_of(thread const float4& g)
{
    return (int((g.w * 255.0) + 0.5) & 64) != 0;
}

static inline __attribute__((always_inline))
bool dusted_of(thread const float4& g)
{
    return (int((g.w * 255.0) + 0.5) & 128) != 0;
}

static inline __attribute__((always_inline))
bool solid_off_view(thread const float3& Q, thread float3& trace_from, thread bool& hit_foliage, constant Frame& _509, texture2d<float> u_roof, sampler u_roofSmplr)
{
    bool _3229 = Q.z < 0.0;
    bool _3246;
    if (!_3229)
    {
        _3246 = dot(Q.xy - trace_from.xy, Q.xy - trace_from.xy) < 144.0;
    }
    else
    {
        _3246 = _3229;
    }
    if (_3246)
    {
        return false;
    }
    float2 t = floor((Q.xy + _509.env2.zw) / float2(8.0)) - _509.roofs.xy;
    int2 size = roof_size(u_roof, u_roofSmplr);
    bool _3268 = any(t < float2(0.0));
    bool _3278;
    if (!_3268)
    {
        _3278 = t.x >= float(size.x);
    }
    else
    {
        _3278 = _3268;
    }
    bool _3288;
    if (!_3278)
    {
        _3288 = t.y >= float(size.y);
    }
    else
    {
        _3288 = _3278;
    }
    if (_3288)
    {
        return false;
    }
    float _3294;
    if (terrain_raised(u_roof, u_roofSmplr))
    {
        float2 param = Q.xy;
        _3294 = terrain_under(param, _509, u_roof, u_roofSmplr);
    }
    else
    {
        _3294 = 0.0;
    }
    float land = _3294;
    float4 v = u_roof.read(uint2(int2(t)), 0) * 255.0;
    int lift = int(fast::max(Q.z - land, 0.0) / 4.0);
    int bits = int(v.z + 0.5) | (int(v.w + 0.5) << 8);
    bool _3330 = lift >= 16;
    bool _3339;
    if (!_3330)
    {
        _3339 = ((bits >> lift) & 1) == 0;
    }
    else
    {
        _3339 = _3330;
    }
    if (_3339)
    {
        return false;
    }
    float4 l = u_roof.read(uint2((int2(t) + int2(0, size.y))), 0) * 255.0;
    int leaves = int(l.z + 0.5) | (int(l.w + 0.5) << 8);
    hit_foliage = ((leaves >> lift) & 1) != 0;
    return true;
}

static inline __attribute__((always_inline))
bool raised_of(thread const float4& g)
{
    return (int((g.w * 255.0) + 0.5) & 16) != 0;
}

static inline __attribute__((always_inline))
bool solid_in(thread const float4& g, thread const float3& Q)
{
    float4 param = g;
    int fl = flags_of(param);
    if ((fl & 4) != 0)
    {
        return false;
    }
    float zfront = g.x * 255.0;
    if (Q.z >= (zfront - 0.5))
    {
        return false;
    }
    bool _3612 = (fl & 3) == 0;
    bool _3618;
    if (_3612)
    {
        _3618 = (fl & 16) == 0;
    }
    else
    {
        _3618 = _3612;
    }
    if (_3618)
    {
        float4 param_1 = g;
        bool _3624 = !raised_of(param_1);
        bool _3633;
        if (!_3624)
        {
            _3633 = Q.z > (zfront - 2.0);
        }
        else
        {
            _3633 = _3624;
        }
        return _3633;
    }
    return Q.z > ((g.y * 255.0) - 2.0);
}

static inline __attribute__((always_inline))
bool solid_at(thread const float3& Q, thread bool& from_under_roof, thread bool& trace_off_view, thread float3& trace_from, thread bool& trace_from_person, thread bool& trace_skip_ceiling, thread bool& hit_foliage, thread bool& hit_person, thread float3& hit_surface, constant Frame& _509, texture2d<float> u_roof, sampler u_roofSmplr, texture2d<float> u_ceil, sampler u_ceilSmplr, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_nbuf, sampler u_nbufSmplr)
{
    hit_foliage = false;
    hit_person = false;
    hit_surface = float3(-10000.0);
    float2 sp = Q.xy - float2(Q.z);
    bool _3383 = sp.x < 0.0;
    bool _3390;
    if (!_3383)
    {
        _3390 = sp.y < 0.0;
    }
    else
    {
        _3390 = _3383;
    }
    bool _3399;
    if (!_3390)
    {
        _3399 = sp.x >= _509.tex_size.x;
    }
    else
    {
        _3399 = _3390;
    }
    bool _3408;
    if (!_3399)
    {
        _3408 = sp.y >= _509.tex_size.y;
    }
    else
    {
        _3408 = _3399;
    }
    bool offview = _3408;
    bool raised_land = terrain_raised(u_roof, u_roofSmplr);
    bool _3422;
    if (raised_land)
    {
        float2 param = Q.xy;
        _3422 = Q.z < (terrain_under(param, _509, u_roof, u_roofSmplr) - 1.0);
    }
    else
    {
        _3422 = raised_land;
    }
    if (_3422)
    {
        return true;
    }
    if (from_under_roof)
    {
        float3 param_1 = Q;
        float r = roof_above(param_1, _509, u_roof, u_roofSmplr);
        bool _3434 = r < 1000.0;
        bool _3442;
        if (_3434)
        {
            _3442 = Q.z >= (r - 0.5);
        }
        else
        {
            _3442 = _3434;
        }
        bool _3450;
        if (_3442)
        {
            _3450 = Q.z <= (r + 40.0);
        }
        else
        {
            _3450 = _3442;
        }
        if (_3450)
        {
            return true;
        }
    }
    if (offview)
    {
        bool _3463;
        if (trace_off_view)
        {
            float3 param_2 = Q;
            bool _3462 = solid_off_view(param_2, trace_from, hit_foliage, _509, u_roof, u_roofSmplr);
            _3463 = _3462;
        }
        else
        {
            _3463 = trace_off_view;
        }
        return _3463;
    }
    float4 c = u_ceil.read(uint2(int2(sp)), 0);
    bool _3473 = !trace_skip_ceiling;
    bool _3481;
    if (_3473)
    {
        float4 param_3 = c;
        _3481 = (flags_of(param_3) & 4) == 0;
    }
    else
    {
        _3481 = _3473;
    }
    bool _3491;
    if (_3481)
    {
        _3491 = Q.z < ((c.x * 255.0) + 0.5);
    }
    else
    {
        _3491 = _3481;
    }
    bool _3501;
    if (_3491)
    {
        _3501 = Q.z > ((c.y * 255.0) - 3.0);
    }
    else
    {
        _3501 = _3491;
    }
    bool _3517;
    if (_3501)
    {
        bool _3515;
        if (trace_from_person)
        {
            _3515 = trace_from.z > ((c.y * 255.0) - 3.0);
        }
        else
        {
            _3515 = trace_from_person;
        }
        _3517 = !_3515;
    }
    else
    {
        _3517 = _3501;
    }
    if (_3517)
    {
        return true;
    }
    float4 g = u_gbuf.read(uint2(int2(sp)), 0);
    bool _3536;
    if (raised_land)
    {
        float4 param_4 = g;
        _3536 = (flags_of(param_4) & 8) != 0;
    }
    else
    {
        _3536 = raised_land;
    }
    if (_3536)
    {
        return false;
    }
    float4 param_5 = g;
    float3 param_6 = Q;
    if (!solid_in(param_5, param_6))
    {
        return false;
    }
    float4 param_7 = g;
    int m = material_of(param_7);
    hit_foliage = (m == 6) || (m == 1);
    bool _3572;
    if (hit_foliage)
    {
        _3572 = int((u_nbuf.read(uint2(int2(sp)), 0).w * 255.0) + 0.5) == 12;
    }
    else
    {
        _3572 = hit_foliage;
    }
    if (_3572)
    {
        hit_foliage = false;
    }
    float4 param_8 = g;
    hit_person = (flags_of(param_8) & 16) != 0;
    int2 param_9 = int2(sp);
    float4 param_10 = g;
    hit_surface = world_at(param_9, param_10);
    return true;
}

static inline __attribute__((always_inline))
bool walling(thread const int& material)
{
    return (material == 0) || (material == 11);
}

static inline __attribute__((always_inline))
bool walkway(thread const float4& g)
{
    float4 param = g;
    int m = material_of(param);
    float4 param_1 = g;
    bool _2409 = (flags_of(param_1) & 8) != 0;
    bool _2424;
    if (_2409)
    {
        bool _2413 = m == 0;
        bool _2420;
        if (_2413)
        {
            float4 param_2 = g;
            _2420 = !dusted_of(param_2);
        }
        else
        {
            _2420 = _2413;
        }
        _2424 = _2420 || (m == 12);
    }
    else
    {
        _2424 = _2409;
    }
    return _2424;
}

static inline __attribute__((always_inline))
float ice_level(thread const float2& p, thread const float& ice)
{
    float w = smoothstep(0.02999999932944774627685546875, 0.300000011920928955078125, ice);
    float level0 = -0.449999988079071044921875;
    if (w <= 0.0)
    {
        return level0;
    }
    float2 c0 = floor(p / float2(64.0));
    for (int j = 0; j < 9; j++)
    {
        float2 cell = c0 + float2(float(spvSMod(j, 3) - 1), float((j / 3) - 1));
        float2 param = cell + float2(61.700000762939453125);
        float seed = hash12(param);
        if (seed > 0.4199999868869781494140625)
        {
            continue;
        }
        float2 param_1 = cell + float2(1.2999999523162841796875);
        float2 param_2 = cell + float2(8.1000003814697265625);
        float2 site = ((cell + float2(0.25)) + (float2(hash12(param_1), hash12(param_2)) * 0.5)) * 64.0;
        float2 param_3 = cell + float2(4.69999980926513671875);
        float r = (10.0 + (13.0 * hash12(param_3))) * (0.4000000059604644775390625 + (0.60000002384185791015625 * w));
        float2 param_4 = cell + float2(2.2000000476837158203125);
        float a = hash12(param_4) * 3.141590118408203125;
        float2 param_5 = cell + float2(9.3999996185302734375);
        float2 d = (float2x2(float2(cos(a), sin(a)), float2(-sin(a), cos(a))) * (p - site)) * float2(1.0, 1.2000000476837158203125 + (0.60000002384185791015625 * hash12(param_5)));
        float2 param_6 = (p * 0.12999999523162841796875) + float2(seed * 50.0);
        float2 param_7 = p * 0.4000000059604644775390625;
        float dist = (length(d) + (6.0 * (_noise(param_6) - 0.5))) + (2.5 * (_noise(param_7) - 0.5));
        level0 = fast::max(level0, mix(0.2199999988079071044921875, -0.449999988079071044921875, smoothstep(0.5 * r, r, dist)));
    }
    float2 param_8 = (p * 0.20000000298023223876953125) + float2(29.0);
    return level0 + ((_noise(param_8) - 0.5) * 0.02999999932944774627685546875);
}

static inline __attribute__((always_inline))
float cell_edges(thread const float2& p)
{
    float2 i = floor(p);
    float2 f = fract(p);
    float d1 = 8.0;
    float d2 = 8.0;
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            float2 o = float2(float(x), float(y));
            float2 param = i + o;
            float2 param_1 = (i + o) + float2(19.1000003814697265625);
            float2 r = (o + float2(hash12(param), hash12(param_1))) - f;
            float d = dot(r, r);
            if (d < d1)
            {
                d2 = d1;
                d1 = d;
            }
            else
            {
                if (d < d2)
                {
                    d2 = d;
                }
            }
        }
    }
    return sqrt(d2) - sqrt(d1);
}

static inline __attribute__((always_inline))
float ice_at(thread const float2& p, thread const float& stone, thread float& frost, constant Frame& _509)
{
    frost = 0.0;
    float2 param = p;
    float param_1 = _509.winter.z;
    float level0 = ice_level(param, param_1);
    float param_2 = stone;
    float param_3 = level0;
    float cover = puddle_water(param_2, param_3);
    if (cover <= 0.0)
    {
        return 0.0;
    }
    float thick = level0 - stone;
    float rim = 1.0 - smoothstep(0.01200000010430812835693359375, 0.0599999986588954925537109375, thick);
    float2 param_4 = p * 0.070000000298023223876953125;
    float2 param_5 = (p * 0.070000000298023223876953125) + float2(5.0);
    float2 wq = (p * 0.100000001490116119384765625) + (float2(_noise(param_4), _noise(param_5)) * 0.89999997615814208984375);
    float2 param_6 = (p * 0.02500000037252902984619140625) + float2(77.0);
    float cracked = smoothstep(0.5, 0.699999988079071044921875, _noise(param_6));
    float2 param_7 = wq;
    float crack = (1.0 - smoothstep(0.014999999664723873138427734375, 0.0599999986588954925537109375, cell_edges(param_7))) * cracked;
    float2 bp = p * 0.60000002384185791015625;
    float2 param_8 = floor(bp) + float2(3.2999999523162841796875);
    float bubble = step(0.9900000095367431640625 - (0.119999997317790985107421875 * rim), hash12(param_8)) * (1.0 - smoothstep(0.1500000059604644775390625, 0.449999988079071044921875, length(fract(bp) - float2(0.5))));
    float2 param_9 = (p * 0.699999988079071044921875) + float2(13.0);
    float2 param_10 = p * 1.89999997615814208984375;
    float feather = smoothstep(0.550000011920928955078125, 0.800000011920928955078125, (0.60000002384185791015625 * _noise(param_9)) + (0.4000000059604644775390625 * _noise(param_10))) * (1.0 - smoothstep(0.0199999995529651641845703125, 0.100000001490116119384765625, thick));
    float2 param_11 = p;
    float2 param_12 = (p * 0.119999997317790985107421875) + float2(31.0);
    float powder = (snow_on_ground(param_11, _509) * 0.4000000059604644775390625) * smoothstep(0.449999988079071044921875, 0.75, _noise(param_12));
    frost = fast::clamp(fast::max(fast::max(rim * 0.85000002384185791015625, crack * 0.60000002384185791015625), fast::max(fast::max(bubble * 0.60000002384185791015625, feather * 0.550000011920928955078125), powder)), 0.0, 1.0);
    return cover;
}

static inline __attribute__((always_inline))
bool sandy(thread const int& material)
{
    return (material == 8) || (material == 12);
}

static inline __attribute__((always_inline))
bool fx_footsteps(constant Frame& _509)
{
    return _509.fx1.y > 0.5;
}

static inline __attribute__((always_inline))
float print_at(thread const float2& w, texture2d<float> u_prints, sampler u_printsSmplr)
{
    int2 t = int2(mod(floor(w), float2(float(int2(u_prints.get_width(), u_prints.get_height()).x))));
    return u_prints.read(uint2(t), 0).x;
}

static inline __attribute__((always_inline))
bool on_solid(thread const float3& P, constant Frame& _509, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float2 t = floor((P.xy + _509.env2.zw) / float2(8.0)) - _509.roofs.xy;
    int2 size = roof_size(u_roof, u_roofSmplr);
    bool _4489 = any(t < float2(0.0));
    bool _4499;
    if (!_4489)
    {
        _4499 = t.x >= float(size.x);
    }
    else
    {
        _4499 = _4489;
    }
    bool _4509;
    if (!_4499)
    {
        _4509 = t.y >= float(size.y);
    }
    else
    {
        _4509 = _4499;
    }
    if (_4509)
    {
        return false;
    }
    float4 v = u_roof.read(uint2(int2(t)), 0) * 255.0;
    int lift = int(floor((P.z / 4.0) - 0.5));
    int bits = int(v.z + 0.5) | (int(v.w + 0.5) << 8);
    bool _4542 = (lift >= 0) && (lift < 16);
    bool _4550;
    if (_4542)
    {
        _4550 = ((bits >> lift) & 1) != 0;
    }
    else
    {
        _4550 = _4542;
    }
    return _4550;
}

static inline __attribute__((always_inline))
float gold_of(thread const float3& a)
{
    return (smoothstep(0.4000000059604644775390625, 0.60000002384185791015625, a.x) * step(a.z, 0.86000001430511474609375 * a.x)) * step(a.y, a.x + 0.00999999977648258209228515625);
}

static inline __attribute__((always_inline))
float diffuse(thread const float3& N, thread const float3& L, thread const float& wrap)
{
    return fast::max((dot(N, L) + wrap) / (1.0 + wrap), 0.0);
}

static inline __attribute__((always_inline))
float canopy_shade(thread const float3& Pw, thread const float3& L, thread const float& time, thread const float& soft, thread const float& blur, constant Frame& _509)
{
    float2 q = Pw.xy + (L.xy * ((110.0 - Pw.z) / fast::max(L.z, 0.25)));
    float2 param = (q * 0.00449999980628490447998046875) + float2(3.099999904632568359375);
    float _4252 = fbm(param);
    float patch_ = smoothstep(0.449999988079071044921875 - (0.0500000007450580596923828125 * blur), 0.5 + (0.0500000007450580596923828125 * blur), _4252);
    if (patch_ <= 0.0)
    {
        return 0.0;
    }
    float2 W = wind(_509);
    float2 sway = W * ((0.5 * sin((time * 0.800000011920928955078125) + (q.x * 0.00999999977648258209228515625))) + (0.300000011920928955078125 * sin((time * 2.099999904632568359375) + (q.y * 0.0130000002682209014892578125))));
    float2 qb = q + (sway * 0.60000002384185791015625);
    float2 ql = q + (sway * 1.39999997615814208984375);
    float fine = 1.0 - smoothstep(0.0, 0.60000002384185791015625, blur);
    float2 param_1 = ql * 0.01200000010430812835693359375;
    float2 param_2 = (ql * 0.01200000010430812835693359375) + float2(5.19999980926513671875);
    float2 wq = (ql * 0.02999999932944774627685546875) + (float2(_noise(param_1), _noise(param_2)) * 1.39999997615814208984375);
    float2 param_3 = ql * 0.1599999964237213134765625;
    float2 param_4 = (ql * 0.4000000059604644775390625) + float2(3.0);
    float rag = (0.2199999988079071044921875 * _noise(param_3)) + (0.119999997317790985107421875 * _noise(param_4));
    float2 param_5 = wq;
    float _4331 = fbm(param_5);
    float edge_ = _4331 + mix(0.17000000178813934326171875, rag, fine);
    float w = (0.0350000001490116119384765625 + (0.0500000007450580596923828125 * soft)) + (0.14000000059604644775390625 * blur);
    float clump = smoothstep(0.564999997615814208984375 - w, 0.564999997615814208984375 + w, edge_);
    float2 param_6 = (ql * 0.17000000178813934326171875) + float2(9.0);
    float gaps = ((smoothstep(0.709999978542327880859375, 0.790000021457672119140625, _noise(param_6)) * smoothstep(0.61000001430511474609375, 0.680000007152557373046875, edge_)) * (1.0 - soft)) * fine;
    float leaves = clump * (1.0 - gaps);
    float2 param_7 = (qb * 0.008000000379979610443115234375) + float2(2.0);
    float2 param_8 = (qb * 0.008000000379979610443115234375) + float2(7.69999980926513671875);
    float2 bq = (qb * 0.01200000010430812835693359375) + (float2(_noise(param_7), _noise(param_8)) * 1.2000000476837158203125);
    float2 param_9 = bq;
    float ridge = 1.0 - abs((_noise(param_9) * 2.0) - 1.0);
    float2 param_10 = (qb * 0.006000000052154064178466796875) + float2(4.0);
    float bough = (smoothstep((0.930000007152557373046875 - (0.0500000007450580596923828125 * clump)) - (0.20000000298023223876953125 * blur), 0.9700000286102294921875, ridge) * smoothstep(0.20000000298023223876953125, 0.5, _noise(param_10))) * (1.0 - (0.5 * blur));
    return fast::clamp(fast::max(leaves, bough), 0.0, 1.0) * patch_;
}

static inline __attribute__((always_inline))
float peak_snow_of(thread const int& material, thread const int& flags, thread const float3& albedo)
{
    bool _941 = material != 13;
    bool _948;
    if (!_941)
    {
        _948 = (flags & 64) == 0;
    }
    else
    {
        _948 = _941;
    }
    if (_948)
    {
        return 0.0;
    }
    float sat = fast::max(albedo.x, fast::max(albedo.y, albedo.z)) - fast::min(albedo.x, fast::min(albedo.y, albedo.z));
    return smoothstep(0.62000000476837158203125, 0.7200000286102294921875, dot(albedo, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875))) * (1.0 - smoothstep(0.07999999821186065673828125, 0.1599999964237213134765625, sat));
}

static inline __attribute__((always_inline))
float peak_glint(thread const float2& w, thread const float& time)
{
    float flash = 0.0;
    float2 _1005;
    float _1012;
    float _1022;
    float _1076;
    for (int k = 0; k < 9; k++)
    {
        int arm = (k + 3) / 4;
        int way = spvSMod(k + 3, 4);
        if (k == 0)
        {
            _1005 = float2(0.0);
        }
        else
        {
            if (way == 0)
            {
                _1012 = 1.0;
            }
            else
            {
                _1012 = (way == 1) ? (-1.0) : 0.0;
            }
            if (way == 2)
            {
                _1022 = 1.0;
            }
            else
            {
                _1022 = (way == 3) ? (-1.0) : 0.0;
            }
            _1005 = float2(_1012, _1022) * float(arm);
        }
        float2 o = _1005;
        float2 cell = w - o;
        float2 param = cell + float2(57.09999847412109375);
        float h = hash12(param);
        if (h > 0.959999978542327880859375)
        {
            float2 param_1 = cell + float2(3.900000095367431640625);
            float tw = 0.5 + (0.5 * sin((time * (1.2000000476837158203125 + (2.5 * hash12(param_1)))) + (h * 300.0)));
            if (arm == 0)
            {
                _1076 = 2.400000095367431640625;
            }
            else
            {
                _1076 = (arm == 1) ? 0.800000011920928955078125 : 0.300000011920928955078125;
            }
            flash = fast::max(flash, powr(tw, 8.0) * _1076);
        }
    }
    return flash;
}

static inline __attribute__((always_inline))
float falloff(thread const float& dist, thread const float& radius)
{
    float x = dist / radius;
    float window = fast::clamp(1.0 - (x * x), 0.0, 1.0);
    float k = 0.20000000298023223876953125 * radius;
    return (((window * window) * (k * k)) / ((k * k) + (dist * dist))) * 1.39999997615814208984375;
}

static inline __attribute__((always_inline))
float light_flicker(thread const float4& lc)
{
    float _576;
    if (lc.w < 0.0)
    {
        _576 = (-1.0) - lc.w;
    }
    else
    {
        _576 = lc.w;
    }
    return _576;
}

static inline __attribute__((always_inline))
float light_vis(thread const int& i, thread const spvUnsafeArray<float4, 4>& occ)
{
    float _3646;
    if (i < 2)
    {
        _3646 = occ[0][2 + i];
    }
    else
    {
        float _3656;
        if (i < 6)
        {
            _3656 = occ[1][i - 2];
        }
        else
        {
            float _3666;
            if (i < 10)
            {
                _3666 = occ[2][i - 6];
            }
            else
            {
                float _3676;
                if (i < 14)
                {
                    _3676 = occ[3][i - 10];
                }
                else
                {
                    _3676 = 1.0;
                }
                _3666 = _3676;
            }
            _3656 = _3666;
        }
        _3646 = _3656;
    }
    return _3646;
}

static inline __attribute__((always_inline))
bool fx_indoor(constant Frame& _509)
{
    return _509.fx1.w > 0.5;
}

static inline __attribute__((always_inline))
float3 key_light_up(constant Frame& _509)
{
    return (_509.sun_color.xyz * fast::max(_509.sun_dir.z, 0.0)) + (_509.moon2_color.xyz * fast::max(_509.moon2_dir.z, 0.0));
}

static inline __attribute__((always_inline))
float3 mirrored_lights(thread const float2& pos, thread const float& rough, thread const float2& jitter, constant Frame& _509, constant Lights& _2242)
{
    float3 sum = float3(0.0);
    for (int i = 0; i < min(light_count(_509), 16); i++)
    {
        float4 lp = _2242.lights[3 * i];
        float4 lc = _2242.lights[(3 * i) + 1];
        float2 d = (pos + jitter) - (lp.xy + float2(lp.z));
        float a = dot(d, float2(0.707099974155426025390625));
        float b = dot(d, float2(0.707099974155426025390625, -0.707099974155426025390625));
        float len = (1.5 + (0.20000000298023223876953125 * lp.z)) * (1.0 + (2.5 * rough));
        float wid = 0.89999997615814208984375 + (2.5 * rough);
        float g = exp((((-a) * a) / (len * len)) - ((b * b) / (wid * wid)));
        sum += (((lc.xyz * g) / float3(1.0 + (0.039999999105930328369140625 * lp.z))) / float3(1.0 + (2.0 * rough)));
    }
    return sum;
}

static inline __attribute__((always_inline))
bool fx_rim(constant Frame& _509)
{
    return _509.fx2.x > 0.5;
}

static inline __attribute__((always_inline))
float light_vis_at(thread const int& i, thread const int2& q, texture2d<float> u_occ0, sampler u_occ0Smplr, texture2d<float> u_occ1, sampler u_occ1Smplr, texture2d<float> u_occ2, sampler u_occ2Smplr, texture2d<float> u_occ3, sampler u_occ3Smplr)
{
    float _3692;
    if (i < 2)
    {
        _3692 = u_occ0.read(uint2(q), 0)[2 + i];
    }
    else
    {
        float _3706;
        if (i < 6)
        {
            _3706 = u_occ1.read(uint2(q), 0)[i - 2];
        }
        else
        {
            float _3720;
            if (i < 10)
            {
                _3720 = u_occ2.read(uint2(q), 0)[i - 6];
            }
            else
            {
                float _3734;
                if (i < 14)
                {
                    _3734 = u_occ3.read(uint2(q), 0)[i - 10];
                }
                else
                {
                    _3734 = 1.0;
                }
                _3720 = _3734;
            }
            _3706 = _3720;
        }
        _3692 = _3706;
    }
    return _3692;
}

static inline __attribute__((always_inline))
float3 crystal_glint(thread const int2& q, thread const float3& Pq, thread const float3& Nq, thread const float2& seed, constant Frame& _509, constant Lights& _2242, texture2d<float> u_occ0, sampler u_occ0Smplr, texture2d<float> u_occ1, sampler u_occ1Smplr, texture2d<float> u_occ2, sampler u_occ2Smplr, texture2d<float> u_occ3, sampler u_occ3Smplr)
{
    float t = _509.tex_size.z;
    spvUnsafeArray<float3, 3> Nf;
    for (int k = 0; k < 3; k++)
    {
        float2 param = (seed + float2(3.099999904632568359375)) + float2(5.69999980926513671875 * float(k));
        float2 param_1 = (seed + float2(7.900000095367431640625)) + float2(3.2999999523162841796875 * float(k));
        float2 param_2 = (seed + float2(13.30000019073486328125)) + float2(2.099999904632568359375 * float(k));
        float3 r = float3(hash12(param), hash12(param_1), hash12(param_2));
        Nf[k] = fast::normalize(Nq + (((r * 2.0) - float3(1.0)) * 0.800000011920928955078125));
    }
    float3 sum = float3(0.0);
    for (int i = 0; i < min(light_count(_509), 14); i++)
    {
        float4 lp = _2242.lights[3 * i];
        float4 lc = _2242.lights[(3 * i) + 1];
        float3 d = lp.xyz - Pq;
        float dist = length(d);
        if (dist >= lp.w)
        {
            continue;
        }
        float4 param_3 = lc;
        float3 wob = float3(sin((t * 5.30000019073486328125) + (float(i) * 1.7000000476837158203125)), sin((t * 4.099999904632568359375) + (float(i) * 2.900000095367431640625)), sin((t * 6.69999980926513671875) + (float(i) * 0.60000002384185791015625))) * ((0.5 + light_flicker(param_3)) * 3.5);
        float3 H = fast::normalize(fast::normalize(d + wob) + float3(0.57735002040863037109375));
        int param_4 = i;
        int2 param_5 = q;
        float vis = light_vis_at(param_4, param_5, u_occ0, u_occ0Smplr, u_occ1, u_occ1Smplr, u_occ2, u_occ2Smplr, u_occ3, u_occ3Smplr);
        float s = fast::max(fast::max(dot(Nf[0], H), dot(Nf[1], H)), dot(Nf[2], H));
        float param_6 = dist;
        float param_7 = lp.w;
        sum += (((lc.xyz * falloff(param_6, param_7)) * vis) * powr(fast::max(s, 0.0), 70.0));
    }
    return sum;
}

static inline __attribute__((always_inline))
float3 crystal_sparkles(thread const float2& pos, constant Frame& _509, constant Lights& _2242, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_nbuf, sampler u_nbufSmplr, texture2d<float> u_occ0, sampler u_occ0Smplr, texture2d<float> u_occ1, sampler u_occ1Smplr, texture2d<float> u_occ2, sampler u_occ2Smplr, texture2d<float> u_occ3, sampler u_occ3Smplr)
{
    int2 size = int2(_509.tex_size.xy);
    int2 c = int2(floor(pos));
    float2 f = (pos - float2(c)) - float2(0.5);
    bool row = abs(f.y) < 0.300000011920928955078125;
    bool col = abs(f.x) < 0.300000011920928955078125;
    float3 sum = float3(0.0);
    int _5024;
    int _5036;
    int _5047;
    int2 _5060;
    int2 _5068;
    float3 param_1;
    float3 param_2;
    float3 param_3;
    float2 param_4;
    for (int k = 0; k < 13; k++)
    {
        if (k == 0)
        {
            _5024 = 0;
        }
        else
        {
            _5024 = ((k - 1) / 6) + 1;
        }
        int a = _5024;
        if (k == 0)
        {
            _5036 = 0;
        }
        else
        {
            _5036 = spvSMod(k - 1, 6);
        }
        int s = _5036;
        if (s < 3)
        {
            _5047 = s + 1;
        }
        else
        {
            _5047 = 2 - s;
        }
        int o = _5047;
        if (a == 1)
        {
            _5060 = int2(o, 0);
        }
        else
        {
            if (a == 2)
            {
                _5068 = int2(0, o);
            }
            else
            {
                _5068 = int2(0);
            }
            _5060 = _5068;
        }
        int2 q = c + _5060;
        bool _5081 = (a == 1) && (!row);
        bool _5090;
        if (!_5081)
        {
            _5090 = (a == 2) && (!col);
        }
        else
        {
            _5090 = _5081;
        }
        bool _5097;
        if (!_5090)
        {
            _5097 = any(q < int2(0));
        }
        else
        {
            _5097 = _5090;
        }
        bool _5105;
        if (!_5097)
        {
            _5105 = any(q >= size);
        }
        else
        {
            _5105 = _5097;
        }
        if (_5105)
        {
            continue;
        }
        int2 param = q;
        bool _5119 = crystal_at(param, param_1, param_2, param_3, param_4, _509, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr);
        float3 Pq = param_1;
        float3 Nq = param_2;
        float3 tint = param_3;
        float2 seed = param_4;
        if (!_5119)
        {
            continue;
        }
        int2 param_5 = q;
        float3 param_6 = Pq;
        float3 param_7 = Nq;
        float2 param_8 = seed;
        float3 g = crystal_glint(param_5, param_6, param_7, param_8, _509, _2242, u_occ0, u_occ0Smplr, u_occ1, u_occ1Smplr, u_occ2, u_occ2Smplr, u_occ3, u_occ3Smplr);
        float lum = dot(g, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        if (lum < 0.00999999977648258209228515625)
        {
            continue;
        }
        g *= mix(float3(1.0), tint * 1.2999999523162841796875, float3(0.60000002384185791015625));
        float2 rel = pos - (float2(q) + float2(0.5));
        float len = 0.449999988079071044921875 * fast::clamp(0.60000002384185791015625 + (1.60000002384185791015625 * sqrt(lum)), 0.60000002384185791015625, 3.0);
        float core = exp((-dot(rel, rel)) / 0.100000001490116119384765625) * 3.5;
        float across = exp((-abs(rel.x)) / len) * (1.0 - smoothstep(0.07999999821186065673828125, 0.300000011920928955078125, abs(rel.y)));
        float down = exp((-abs(rel.y)) / len) * (1.0 - smoothstep(0.07999999821186065673828125, 0.300000011920928955078125, abs(rel.x)));
        sum += (g * (core + (1.2000000476837158203125 * fast::max(across, down))));
    }
    return sum;
}

static inline __attribute__((always_inline))
bool gold_glint_at(thread const int2& q, thread float3& Pq, thread float2& seed, constant Frame& _509, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_nbuf, sampler u_nbufSmplr, texture2d<float> u_palette, sampler u_paletteSmplr, texture2d<float> u_index, sampler u_indexSmplr)
{
    if (int((u_nbuf.read(uint2(q), 0).w * 255.0) + 0.5) != 11)
    {
        return false;
    }
    float4 gq = u_gbuf.read(uint2(q), 0);
    float3 a = u_palette.read(uint2(int2(int((u_index.read(uint2(q), 0).x * 255.0) + 0.5), 0)), 0).xyz;
    float4 param = gq;
    bool _5252 = (flags_of(param) & 4) != 0;
    bool _5260;
    if (!_5252)
    {
        float3 param_1 = a;
        _5260 = gold_of(param_1) < 0.5;
    }
    else
    {
        _5260 = _5252;
    }
    bool _5267;
    if (!_5260)
    {
        _5267 = dot(a, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) < 0.699999988079071044921875;
    }
    else
    {
        _5267 = _5260;
    }
    if (_5267)
    {
        return false;
    }
    int2 param_2 = q;
    float4 param_3 = gq;
    Pq = world_at(param_2, param_3);
    seed = floor(Pq.xy + _509.env2.zw);
    float2 param_4 = seed + float2(3.7000000476837158203125);
    return hash12(param_4) < 0.5;
}

static inline __attribute__((always_inline))
float3 gold_sparkles(thread const float2& pos, constant Frame& _509, constant Lights& _2242, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_nbuf, sampler u_nbufSmplr, texture2d<float> u_occ0, sampler u_occ0Smplr, texture2d<float> u_occ1, sampler u_occ1Smplr, texture2d<float> u_occ2, sampler u_occ2Smplr, texture2d<float> u_occ3, sampler u_occ3Smplr, texture2d<float> u_palette, sampler u_paletteSmplr, texture2d<float> u_index, sampler u_indexSmplr)
{
    int2 size = int2(_509.tex_size.xy);
    int2 c = int2(floor(pos));
    float2 f = (pos - float2(c)) - float2(0.5);
    bool row = abs(f.y) < 0.300000011920928955078125;
    bool col = abs(f.x) < 0.300000011920928955078125;
    float t = _509.tex_size.z;
    float3 sum = float3(0.0);
    int _5332;
    int _5344;
    int _5355;
    int2 _5368;
    int2 _5376;
    float3 param_1;
    float2 param_2;
    for (int k = 0; k < 13; k++)
    {
        if (k == 0)
        {
            _5332 = 0;
        }
        else
        {
            _5332 = ((k - 1) / 6) + 1;
        }
        int a = _5332;
        if (k == 0)
        {
            _5344 = 0;
        }
        else
        {
            _5344 = spvSMod(k - 1, 6);
        }
        int s = _5344;
        if (s < 3)
        {
            _5355 = s + 1;
        }
        else
        {
            _5355 = 2 - s;
        }
        int o = _5355;
        if (a == 1)
        {
            _5368 = int2(o, 0);
        }
        else
        {
            if (a == 2)
            {
                _5376 = int2(0, o);
            }
            else
            {
                _5376 = int2(0);
            }
            _5368 = _5376;
        }
        int2 q = c + _5368;
        bool _5389 = (a == 1) && (!row);
        bool _5398;
        if (!_5389)
        {
            _5398 = (a == 2) && (!col);
        }
        else
        {
            _5398 = _5389;
        }
        bool _5405;
        if (!_5398)
        {
            _5405 = any(q < int2(0));
        }
        else
        {
            _5405 = _5398;
        }
        bool _5413;
        if (!_5405)
        {
            _5413 = any(q >= size);
        }
        else
        {
            _5413 = _5405;
        }
        if (_5413)
        {
            continue;
        }
        int2 param = q;
        bool _5423 = gold_glint_at(param, param_1, param_2, _509, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, u_palette, u_paletteSmplr, u_index, u_indexSmplr);
        float3 Pq = param_1;
        float2 seed = param_2;
        if (!_5423)
        {
            continue;
        }
        float2 param_3 = seed + float2(41.299999237060546875);
        float h = hash12(param_3);
        float flash = powr(0.5 + (0.5 * sin((t * (1.60000002384185791015625 + (2.599999904632568359375 * h))) + (h * 211.0))), 48.0);
        if (flash < 0.0040000001899898052215576171875)
        {
            continue;
        }
        float3 L = float3(0.0);
        if (_509.env.x < 0.5)
        {
            L += (_509.sun_color.xyz * mix(1.0, u_occ0.read(uint2(q), 0).x, _509.sun_color.w));
        }
        for (int i = 0; i < min(light_count(_509), 14); i++)
        {
            float4 lp = _2242.lights[3 * i];
            float dist = length(lp.xyz - Pq);
            if (dist < lp.w)
            {
                float param_4 = dist;
                float param_5 = lp.w;
                int param_6 = i;
                int2 param_7 = q;
                L += ((_2242.lights[(3 * i) + 1].xyz * falloff(param_4, param_5)) * light_vis_at(param_6, param_7, u_occ0, u_occ0Smplr, u_occ1, u_occ1Smplr, u_occ2, u_occ2Smplr, u_occ3, u_occ3Smplr));
            }
        }
        float3 g = (L * flash) * float3(1.0, 0.86000001430511474609375, 0.60000002384185791015625);
        float lum = dot(g, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        float2 rel = pos - (float2(q) + float2(0.5));
        float len = 0.60000002384185791015625 * fast::clamp(0.60000002384185791015625 + (1.60000002384185791015625 * sqrt(lum)), 0.60000002384185791015625, 3.0);
        float core = exp((-dot(rel, rel)) / 0.100000001490116119384765625) * 3.5;
        float across = exp((-abs(rel.x)) / len) * (1.0 - smoothstep(0.07999999821186065673828125, 0.300000011920928955078125, abs(rel.y)));
        float down = exp((-abs(rel.y)) / len) * (1.0 - smoothstep(0.07999999821186065673828125, 0.300000011920928955078125, abs(rel.x)));
        sum += (g * (core + (1.39999997615814208984375 * fast::max(across, down))));
    }
    return sum;
}

static inline __attribute__((always_inline))
float rain_ripples(thread const float3& P, thread const float& t, thread const float& amount)
{
    float2 cell = floor(P.xy / float2(7.0));
    float2 param = cell;
    float seed = hash12(param);
    if (seed > (amount * 0.449999988079071044921875))
    {
        return 0.0;
    }
    float phase = fract((t / 0.60000002384185791015625) + (seed * 7.0));
    float2 param_1 = cell + float2(3.099999904632568359375);
    float2 param_2 = cell + float2(7.69999980926513671875);
    float2 centre = (cell + float2(hash12(param_1), hash12(param_2))) * 7.0;
    float dist = length(P.xy - centre);
    float ring = 1.0 - smoothstep(0.0, 0.60000002384185791015625, abs(dist - (phase * 2.5)));
    return ((0.60000002384185791015625 * ring) * (1.0 - phase)) * (1.0 - phase);
}

static inline __attribute__((always_inline))
float rain_spray(thread const float3& P, thread const float& t, thread const float& amount)
{
    float2 cell = floor(P.xy / float2(6.0));
    float2 param = cell + float2(0.37000000476837158203125);
    float seed = hash12(param);
    if (seed > (amount * 0.5))
    {
        return 0.0;
    }
    float phase = fract((t / 0.449999988079071044921875) + (seed * 5.0));
    if (phase > 0.4000000059604644775390625)
    {
        return 0.0;
    }
    float burst = phase / 0.4000000059604644775390625;
    float2 param_1 = cell + float2(1.89999997615814208984375);
    float2 param_2 = cell + float2(4.30000019073486328125);
    float2 centre = (cell + float2(hash12(param_1), hash12(param_2))) * 6.0;
    float sum = 0.0;
    for (int k = 0; k < 3; k++)
    {
        float a = (seed * 6.28299999237060546875) + (float(k) * 2.0940001010894775390625);
        float2 droplet = (centre + ((float2(cos(a), sin(a)) * burst) * 2.2000000476837158203125)) - (((float2(1.0) * burst) * (1.0 - burst)) * 2.5);
        sum += (1.0 - smoothstep(0.1500000059604644775390625, 0.550000011920928955078125, length(P.xy - droplet)));
    }
    return fast::min(sum, 1.0) * (1.0 - burst);
}

fragment main0_out main0(main0_in in [[stage_in]], constant Frame& _509 [[buffer(0)]], constant Lights& _2242 [[buffer(1)]], constant Scene& _625 [[buffer(2)]], constant Prints& _9921 [[buffer(3)]], texture2d<float> u_index [[texture(1)]], texture2d<float> u_gbuf [[texture(2)]], texture2d<float> u_nbuf [[texture(3)]], texture2d<float> u_palette [[texture(4)]], texture2d<float> u_occ0 [[texture(5)]], texture2d<float> u_occ1 [[texture(6)]], texture2d<float> u_occ2 [[texture(7)]], texture2d<float> u_occ3 [[texture(8)]], texture2d<float> u_fx [[texture(9)]], texture2d<float> u_mask [[texture(10)]], texture2d<float> u_glass [[texture(11)]], texture2d<float> u_ceil [[texture(12)]], texture2d<float> u_roof [[texture(13)]], texture2d<float> u_prints [[texture(14)]], texture2d<float> u_ao [[texture(15)]], sampler u_indexSmplr [[sampler(1)]], sampler u_gbufSmplr [[sampler(2)]], sampler u_nbufSmplr [[sampler(3)]], sampler u_paletteSmplr [[sampler(4)]], sampler u_occ0Smplr [[sampler(5)]], sampler u_occ1Smplr [[sampler(6)]], sampler u_occ2Smplr [[sampler(7)]], sampler u_occ3Smplr [[sampler(8)]], sampler u_fxSmplr [[sampler(9)]], sampler u_maskSmplr [[sampler(10)]], sampler u_glassSmplr [[sampler(11)]], sampler u_ceilSmplr [[sampler(12)]], sampler u_roofSmplr [[sampler(13)]], sampler u_printsSmplr [[sampler(14)]], sampler u_aoSmplr [[sampler(15)]])
{
    main0_out out = {};
    bool from_under_roof = false;
    bool trace_off_view = false;
    float3 trace_from = float3(0.0);
    bool trace_from_person = false;
    bool trace_skip_ceiling = false;
    bool hit_foliage = false;
    bool hit_person = false;
    float3 hit_surface = float3(-10000.0);
    float2 size = _509.tex_size.xy;
    float2 pos = in.v_uv * size;
    int2 texel = int2(floor(pos));
    int index = int((u_index.read(uint2(texel), 0).x * 255.0) + 0.5);
    float3 albedo = u_palette.read(uint2(int2(index, 0)), 0).xyz;
    int view = int(_509.tex_size.w + 0.5);
    if (view == 1)
    {
        int e = int((u_fx.read(uint2(texel), 0).x * 255.0) + 0.5);
        int gl = int((u_glass.read(uint2(texel), 0).x * 255.0) + 0.5);
        int _5668;
        if (e != 255)
        {
            _5668 = e;
        }
        else
        {
            _5668 = (gl != 255) ? gl : index;
        }
        float3 param = u_palette.read(uint2(int2(_5668, 1)), 0).xyz;
        out.o_color = show(param);
        return out;
    }
    float4 g = u_gbuf.read(uint2(texel), 0);
    float4 nrm = u_nbuf.read(uint2(texel), 0);
    float4 param_1 = g;
    int flags = flags_of(param_1);
    bool unlit = (flags & 4) != 0;
    float4 param_2 = nrm;
    float3 N = normal_of(param_2);
    float3 param_3 = albedo;
    float4 param_4 = nrm;
    bool param_5 = unlit;
    float2 param_6 = pos;
    float3 glow = emission(param_3, param_4, param_5, param_6, _509, _625);
    if (view == 2)
    {
        float4 _5723;
        if (unlit)
        {
            float3 param_7 = float3(0.300000011920928955078125, 0.0, 0.300000011920928955078125);
            _5723 = show(param_7);
        }
        else
        {
            float3 param_8 = float3((g.x * 255.0) / 80.0);
            _5723 = show(param_8);
        }
        out.o_color = _5723;
        return out;
    }
    else
    {
        if (view == 3)
        {
            float4 _5746;
            if (unlit)
            {
                float3 param_9 = float3(0.300000011920928955078125, 0.0, 0.300000011920928955078125);
                _5746 = show(param_9);
            }
            else
            {
                float3 param_10 = float3(0.5 + (0.5 * N.x), N.z, 0.5 + (0.5 * N.y));
                _5746 = show(param_10);
            }
            out.o_color = _5746;
            return out;
        }
        else
        {
            if (view == 7)
            {
                float3 param_11 = glow;
                float3 param_12 = tonemap(param_11);
                float3 param_13 = to_srgb(param_12);
                out.o_color = show(param_13);
                return out;
            }
            else
            {
                if (view == 17)
                {
                    float4 param_14 = g;
                    int2 param_15 = texel;
                    float a = above_terrain(param_14, param_15, _509, u_roof, u_roofSmplr);
                    float3 _5794;
                    if (abs(a) < 3.0)
                    {
                        _5794 = float3(0.100000001490116119384765625, 0.800000011920928955078125, 0.20000000298023223876953125);
                    }
                    else
                    {
                        float3 _5801;
                        if (a > 0.0)
                        {
                            _5801 = float3(fast::min((a / 40.0) + 0.300000011920928955078125, 1.0), 0.100000001490116119384765625, 0.100000001490116119384765625);
                        }
                        else
                        {
                            _5801 = float3(0.100000001490116119384765625, 0.20000000298023223876953125, 1.0);
                        }
                        _5794 = _5801;
                    }
                    float3 param_16 = _5794;
                    out.o_color = show(param_16);
                    return out;
                }
                else
                {
                    if (view == 16)
                    {
                        float4 param_17 = g;
                        int2 param_18 = texel;
                        float h = land_under(param_17, param_18, _509, u_roof, u_roofSmplr);
                        float l = h / 4.0;
                        float line = abs(fract(l - 0.5) - 0.5) / fast::max(fwidth(l), 0.001000000047497451305389404296875);
                        float3 grey = float3(dot(albedo, float3(0.300000011920928955078125, 0.589999973773956298828125, 0.10999999940395355224609375)));
                        float3 tint = mix(float3(0.25, 0.550000011920928955078125, 0.300000011920928955078125), float3(0.800000011920928955078125, 0.62000000476837158203125, 0.300000011920928955078125), float3(fast::clamp(l / 4.0, 0.0, 1.0)));
                        tint = mix(tint, float3(0.949999988079071044921875), float3(fast::clamp((l / 4.0) - 1.0, 0.0, 1.0)));
                        float3 _5867;
                        if (h > 0.0500000007450580596923828125)
                        {
                            _5867 = mix(grey, tint, float3(0.64999997615814208984375)) * ((line < 1.0) ? 0.550000011920928955078125 : 1.0);
                        }
                        else
                        {
                            _5867 = grey * 0.75;
                        }
                        float3 c = _5867;
                        float3 param_19 = c;
                        out.o_color = show(param_19);
                        return out;
                    }
                }
            }
        }
    }
    if (unlit)
    {
        float4 _5891;
        if (view == 0)
        {
            float3 param_20 = albedo;
            _5891 = float4(to_linear(param_20) + glow, 1.0);
        }
        else
        {
            float3 param_21 = albedo;
            _5891 = show(param_21);
        }
        out.o_color = _5891;
        return out;
    }
    float z = g.x * 255.0;
    float3 P = float3(pos.x + z, pos.y + z, z);
    float4 param_22 = g;
    int2 param_23 = texel;
    float land = land_under(param_22, param_23, _509, u_roof, u_roofSmplr);
    float zl = z - land;
    float3 Pw = P + float3(_509.env2.zw, 0.0);
    float2 param_24 = pos;
    float param_25 = z;
    spvUnsafeArray<float4, 4> param_26;
    float param_27;
    float param_28;
    upsample(param_24, param_25, param_26, param_27, param_28, _509, u_gbuf, u_gbufSmplr, u_occ0, u_occ0Smplr, u_occ1, u_occ1Smplr, u_occ2, u_occ2Smplr, u_occ3, u_occ3Smplr, u_ao, u_aoSmplr);
    spvUnsafeArray<float4, 4> occ = param_26;
    float ao = param_27;
    float occ_moon2 = param_28;
    float contact = occ[0].y;
    if (view == 5)
    {
        float3 param_29 = float3(occ[0].x);
        out.o_color = show(param_29);
        return out;
    }
    else
    {
        if (view == 6)
        {
            float3 param_30 = float3(contact);
            out.o_color = show(param_30);
            return out;
        }
        else
        {
            if (view == 10)
            {
                float3 param_31 = float3(ao);
                out.o_color = show(param_31);
                return out;
            }
            else
            {
                if (view == 15)
                {
                    float3 param_32 = float3(occ_moon2);
                    out.o_color = show(param_32);
                    return out;
                }
                else
                {
                    if (view == 8)
                    {
                        float3 param_33 = float3(occ[0].z, occ[0].z * 0.5, 0.0) + (float3(0.0, 0.0, 0.300000011920928955078125) * float(light_count(_509) == 0));
                        out.o_color = show(param_33);
                        return out;
                    }
                }
            }
        }
    }
    float4 param_34 = g;
    int material = material_of(param_34);
    if (view == 9)
    {
        float3 c_1 = _6044[clamp(material, 0, 12)] * (((flags & 8) != 0) ? 0.60000002384185791015625 : 1.0);
        float3 param_35 = c_1 * (0.60000002384185791015625 + (0.4000000059604644775390625 * dot(albedo, float3(0.3300000131130218505859375))));
        out.o_color = show(param_35);
        return out;
    }
    if (material == 9)
    {
        float star = smoothstep(0.300000011920928955078125, 0.60000002384185791015625, fast::max(albedo.x, fast::max(albedo.y, albedo.z)));
        float3 param_36 = albedo;
        out.o_color = float4(((to_linear(param_36) * 0.3499999940395355224609375) * star) + glow, 1.0);
        return out;
    }
    float tossed = 0.0;
    float meadow = -1.0;
    bool _6097 = material == 7;
    bool _6106;
    if (_6097)
    {
        float4 param_37 = g;
        int2 param_38 = texel;
        _6106 = above_terrain(param_37, param_38, _509, u_roof, u_roofSmplr) < 3.0;
    }
    else
    {
        _6106 = _6097;
    }
    if (_6106)
    {
        float2 param_39 = (Pw.xy * 0.008000000379979610443115234375) + float2(7.30000019073486328125);
        float _6116 = fbm(param_39);
        float2 param_40 = Pw.xy * 0.0500000007450580596923828125;
        meadow = smoothstep(0.300000011920928955078125, 0.7200000286102294921875, (_6116 * 0.75) + (_noise(param_40) * 0.3499999940395355224609375));
    }
    float3 N_still = N;
    bool _6129 = material == 6;
    bool _6133;
    if (_6129)
    {
        _6133 = fx_wind(_509);
    }
    else
    {
        _6133 = _6129;
    }
    if (_6133)
    {
        float2 W = wind(_509);
        float2 Wd = fast::normalize(W);
        float2 param_41 = (Pw.xy * 0.0199999995529651641845703125) - (wind_travel(_509) * 0.0599999986588954925537109375);
        float _6150 = fbm(param_41);
        float gust = smoothstep(0.37999999523162841796875, 0.62000000476837158203125, _6150);
        float wave = sin((_509.tex_size.z * 1.7000000476837158203125) - (dot(Pw.xy, Wd) * 0.0900000035762786865234375));
        float2 param_42 = (Pw.xy * 0.699999988079071044921875) + float2(_509.tex_size.z * 3.099999904632568359375, (-_509.tex_size.z) * 2.2999999523162841796875);
        float flutter = _noise(param_42) - 0.5;
        tossed = (0.5 + (0.5 * wave)) * (0.25 + (0.75 * gust));
        float3 _6210 = N;
        float2 _6212 = _6210.xy + ((((Wd * tossed) * 0.5) + (((float2(-Wd.y, Wd.x) * flutter) * 0.60000002384185791015625) * (0.300000011920928955078125 + (0.699999988079071044921875 * gust)))) * (1.0 + (0.699999988079071044921875 * _509.winter.x)));
        N.x = _6212.x;
        N.y = _6212.y;
        N = fast::normalize(N);
    }
    float relief = 0.0;
    bool _6235 = ((((fx_detail(_509) && (material != 3)) && (material != 7)) && (material != 4)) && (material != 5)) && (material != 9);
    bool _6241;
    if (_6235)
    {
        _6241 = (flags & 16) == 0;
    }
    else
    {
        _6241 = _6235;
    }
    if (_6241)
    {
        int2 param_43 = texel;
        float h0 = art_lum(param_43, _509, u_palette, u_paletteSmplr, u_index, u_indexSmplr);
        int _6267;
        int _6274;
        int _6284;
        int _6291;
        spvUnsafeArray<float, 8> g_1;
        float _6340;
        for (int k = 0; k < 8; k++)
        {
            int r = (k < 4) ? 1 : 2;
            int kk = k & 3;
            if (kk == 0)
            {
                _6267 = r;
            }
            else
            {
                if (kk == 1)
                {
                    _6274 = -r;
                }
                else
                {
                    _6274 = 0;
                }
                _6267 = _6274;
            }
            if (kk == 2)
            {
                _6284 = r;
            }
            else
            {
                if (kk == 3)
                {
                    _6291 = -r;
                }
                else
                {
                    _6291 = 0;
                }
                _6284 = _6291;
            }
            int2 q = texel + int2(_6267, _6284);
            float4 gq = u_gbuf.read(uint2(clamp(q, int2(0), int2(size) - int2(1))), 0);
            bool _6318 = abs((gq.x * 255.0) - z) < 2.5;
            bool _6326;
            if (_6318)
            {
                float4 param_44 = gq;
                _6326 = material_of(param_44) == material;
            }
            else
            {
                _6326 = _6318;
            }
            bool _6334;
            if (_6326)
            {
                float4 param_45 = gq;
                _6334 = (flags_of(param_45) & 4) == 0;
            }
            else
            {
                _6334 = _6326;
            }
            bool same = _6334;
            if (same)
            {
                int2 param_46 = q;
                _6340 = art_lum(param_46, _509, u_palette, u_paletteSmplr, u_index, u_indexSmplr);
            }
            else
            {
                _6340 = h0;
            }
            g_1[k] = _6340;
        }
        bool paving = ((flags & 8) != 0) && (material == 0);
        bool _6361 = material == 6;
        bool _6368;
        if (!_6361)
        {
            int param_47 = material;
            _6368 = rounded_mat(param_47);
        }
        else
        {
            _6368 = _6361;
        }
        float _6369;
        if (_6368)
        {
            _6369 = 1.2000000476837158203125;
        }
        else
        {
            _6369 = paving ? 1.39999997615814208984375 : 2.400000095367431640625;
        }
        float k_ = _6369;
        float2 grad = float2((g_1[0] - g_1[1]) + (0.5 * (g_1[4] - g_1[5])), (g_1[2] - g_1[3]) + (0.5 * (g_1[6] - g_1[7]))) * 0.5;
        grad = fast::clamp(grad * k_, float2(-1.0), float2(1.0));
        int face = flags & 3;
        if (face == 0)
        {
            float3 _6416 = N;
            float2 _6418 = _6416.xy - grad;
            N.x = _6418.x;
            N.y = _6418.y;
            float3 _6424 = N_still;
            float2 _6426 = _6424.xy - grad;
            N_still.x = _6426.x;
            N_still.y = _6426.y;
        }
        else
        {
            if (face == 1)
            {
                N.y -= grad.x;
                N.z += grad.y;
                N_still.y -= grad.x;
                N_still.z += grad.y;
            }
            else
            {
                N.x -= grad.x;
                N.z += grad.y;
                N_still.x -= grad.x;
                N_still.z += grad.y;
            }
        }
        N = fast::normalize(N);
        N_still = fast::normalize(N_still);
        relief = fast::clamp((h0 - (0.25 * (((g_1[0] + g_1[1]) + g_1[2]) + g_1[3]))) * 4.0, -1.0, 1.0);
    }
    int param_48 = material;
    float wrap = ((rounded_mat(param_48) || (material == 6)) || (material == 3)) ? 0.3499999940395355224609375 : 0.0;
    float time = _509.tex_size.z;
    bool water = u_mask.read(uint2(texel), 0).x > 0.5;
    float sat_ = fast::max(albedo.x, fast::max(albedo.y, albedo.z)) - fast::min(albedo.x, fast::min(albedo.y, albedo.z));
    bool _6549 = (g.x * 255.0) < 3.0;
    bool _6555;
    if (_6549)
    {
        _6555 = _509.sky_extra.y > 0.5;
    }
    else
    {
        _6555 = _6549;
    }
    bool low_ = _6555;
    bool _6557 = material == 4;
    bool _6568;
    if (_6557)
    {
        int param_49 = index;
        float3 param_50 = albedo;
        _6568 = water_twinkle(param_49, param_50) || (sat_ < 0.100000001490116119384765625);
    }
    else
    {
        _6568 = _6557;
    }
    bool _6582;
    if (!_6568)
    {
        bool _6573 = material == 5;
        bool _6581;
        if (_6573)
        {
            int param_51 = index;
            float3 param_52 = albedo;
            _6581 = water_twinkle(param_51, param_52);
        }
        else
        {
            _6581 = _6573;
        }
        _6582 = _6581;
    }
    else
    {
        _6582 = _6568;
    }
    if ((_6582 && (!water)) && low_)
    {
        float3 avg = float3(0.0);
        float n = 0.0;
        for (int k_1 = 0; k_1 < 8; k_1++)
        {
            for (int r_1 = 1; r_1 <= 3; r_1 += 2)
            {
                int2 q_1 = clamp(texel + int2(round(float2(cos(float(k_1) * 0.785398006439208984375), sin(float(k_1) * 0.785398006439208984375)) * float(r_1))), int2(0), int2(size) - int2(1));
                int e_1 = int((u_index.read(uint2(q_1), 0).x * 255.0) + 0.5);
                float3 c_2 = u_palette.read(uint2(int2(e_1, 0)), 0).xyz;
                int param_53 = e_1;
                float3 param_54 = c_2;
                bool _6652 = !water_twinkle(param_53, param_54);
                bool _6661;
                if (_6652)
                {
                    _6661 = u_mask.read(uint2(q_1), 0).x < 0.5;
                }
                else
                {
                    _6661 = _6652;
                }
                bool _6672;
                if (_6661)
                {
                    float4 param_55 = u_gbuf.read(uint2(q_1), 0);
                    _6672 = (flags_of(param_55) & 4) == 0;
                }
                else
                {
                    _6672 = _6661;
                }
                if (_6672)
                {
                    avg += c_2;
                    n += 1.0;
                }
            }
        }
        if (n > 0.0)
        {
            albedo = avg / float3(n);
        }
    }
    if (((material == 4) && (!water)) && low_)
    {
        float3 inland = float3(0.0);
        float3 local = float3(0.0);
        float ni = 0.0;
        float nl = 0.0;
        for (int k_2 = 0; k_2 < 8; k_2++)
        {
            float2 d = float2(cos(float(k_2) * 0.785398006439208984375), sin(float(k_2) * 0.785398006439208984375));
            for (int r_2 = 0; r_2 < 2; r_2++)
            {
                int2 q_2 = clamp(texel + int2(round(d * ((r_2 == 0) ? 3.0 : 9.0))), int2(0), int2(size) - int2(1));
                float4 gq_1 = u_gbuf.read(uint2(q_2), 0);
                float3 c_3 = u_palette.read(uint2(int2(int((u_index.read(uint2(q_2), 0).x * 255.0) + 0.5), 0)), 0).xyz;
                float4 param_56 = gq_1;
                bool _6769 = (flags_of(param_56) & 4) != 0;
                bool _6779;
                if (!_6769)
                {
                    float4 param_57 = gq_1;
                    int2 param_58 = q_2;
                    _6779 = above_terrain(param_57, param_58, _509, u_roof, u_roofSmplr) > 3.0;
                }
                else
                {
                    _6779 = _6769;
                }
                if (_6779)
                {
                    continue;
                }
                float4 param_59 = gq_1;
                if (material_of(param_59) == 4)
                {
                    int param_60 = 4;
                    float3 param_61 = c_3;
                    if (!is_water(param_60, param_61))
                    {
                        local += c_3;
                        nl += 1.0;
                    }
                }
                else
                {
                    inland += c_3;
                    ni += 1.0;
                }
            }
        }
        if ((ni > 0.0) && (nl > 0.0))
        {
            float3 ratio = fast::clamp((inland / float3(ni)) / fast::max(local / float3(nl), float3(0.0199999995529651641845703125)), float3(0.699999988079071044921875), float3(1.5));
            albedo = fast::clamp(albedo * ratio, float3(0.0), float3(1.0));
        }
    }
    bool _6843 = (material == 4) && (!water);
    bool _6850;
    if (_6843)
    {
        _6850 = (g.x * 255.0) >= 3.0;
    }
    else
    {
        _6850 = _6843;
    }
    bool _6856;
    if (_6850)
    {
        _6856 = _509.sky_extra.y > 0.5;
    }
    else
    {
        _6856 = _6850;
    }
    bool _6864;
    if (_6856)
    {
        int param_62 = material;
        float3 param_63 = albedo;
        _6864 = is_water(param_62, param_63);
    }
    else
    {
        _6864 = _6856;
    }
    if (_6864)
    {
        float2 q_3 = float2(Pw.x - Pw.y, Pw.x + Pw.y);
        float2 param_64 = float2(q_3.x * 0.60000002384185791015625, (q_3.y * 0.1500000059604644775390625) - (time * 6.0));
        float rush = _noise(param_64);
        albedo = mix(float3(0.449999988079071044921875, 0.62000000476837158203125, 0.660000026226043701171875), float3(0.920000016689300537109375, 0.959999978542327880859375, 0.9700000286102294921875), float3(0.3499999940395355224609375 + (0.60000002384185791015625 * rush)));
    }
    if (water)
    {
        N = float3(0.0, 0.0, 1.0);
        contact = mix(1.0, contact, 0.4000000059604644775390625);
        ao = mix(1.0, ao, 0.4000000059604644775390625);
    }
    float3 param_65 = albedo;
    float3 base = to_linear(param_65);
    base = mix(base, (base * float3(1.2000000476837158203125, 1.2799999713897705078125, 1.12000000476837158203125)) + float3(0.008000000379979610443115234375), float3(tossed * 0.60000002384185791015625));
    if (meadow >= 0.0)
    {
        base *= mix(float3(0.839999973773956298828125, 0.920000016689300537109375, 0.819999992847442626953125), float3(1.059999942779541015625, 1.019999980926513671875, 0.86000001430511474609375), float3(meadow));
    }
    bool on_land = ((flags & 8) != 0) && (zl < 3.0);
    float _6946;
    if (on_land)
    {
        _6946 = 1.0;
    }
    else
    {
        _6946 = smoothstep(0.550000011920928955078125, 0.949999988079071044921875, N.z);
    }
    float up = _6946;
    int param_66 = material;
    bool soft = (rounded_mat(param_66) || (material == 6)) || (material == 3);
    bool roof = material == 2;
    bool ground = ((!soft) && (!roof)) && (up > 0.89999997615814208984375);
    bool _6987 = (((fx_detail(_509) && ground) && (!water)) && (zl < 3.0)) && (material == 0);
    bool _6994;
    if (_6987)
    {
        float3 param_67 = P;
        _6994 = !under_roof(param_67, _509, u_roof, u_roofSmplr);
    }
    else
    {
        _6994 = _6987;
    }
    if (_6994)
    {
        float lum = dot(base, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        float2 param_68 = Pw.xy * 0.00999999977648258209228515625;
        float _7004 = fbm(param_68);
        base *= mix(0.800000011920928955078125, 1.12000000476837158203125, smoothstep(0.20000000298023223876953125, 0.800000011920928955078125, _7004));
        float2 param_69 = (Pw.xy * 0.02999999932944774627685546875) + float2(3.7000000476837158203125);
        float _7019 = fbm(param_69);
        base *= mix(float3(1.08000004291534423828125, 1.0, 0.86000001430511474609375), float3(0.920000016689300537109375, 0.980000019073486328125, 1.08000004291534423828125), float3(smoothstep(0.25, 0.75, _7019)));
        float2 param_70 = (Pw.xy * 0.0199999995529651641845703125) + float2(61.0);
        float _7032 = fbm(param_70);
        base *= mix(float3(1.0), float3(1.0, 0.89999997615814208984375, 0.699999988079071044921875), float3(0.449999988079071044921875 * smoothstep(0.5, 0.75, _7032)));
        float2 param_71 = (Pw.xy * 0.0599999986588954925537109375) + float2(17.0);
        float _7045 = fbm(param_71);
        base *= (1.0 - (0.20000000298023223876953125 * smoothstep(0.550000011920928955078125, 0.800000011920928955078125, _7045)));
        float near = 1.0 - smoothstep(0.60000002384185791015625, 0.87999999523162841796875, contact);
        int2 param_72 = texel;
        float joint = smoothstep(0.0199999995529651641845703125, -0.119999997317790985107421875, stone_height(param_72, _509, u_palette, u_paletteSmplr, u_index, u_indexSmplr));
        float2 param_73 = (Pw.xy * 0.0500000007450580596923828125) + float2(11.0);
        float _7069 = fbm(param_73);
        float patch_ = smoothstep(0.3499999940395355224609375, 0.64999997615814208984375, _7069);
        float damp_ = near * (0.60000002384185791015625 + (0.4000000059604644775390625 * patch_));
        base *= (1.0 - (0.2199999988079071044921875 * damp_));
        float moss = fast::clamp((damp_ * (0.449999988079071044921875 + (0.550000011920928955078125 * joint))) * 1.2999999523162841796875, 0.0, 1.0);
        base = mix(base, float3(lum) * float3(0.5, 0.7200000286102294921875, 0.300000011920928955078125), float3(0.60000002384185791015625 * moss));
        float2 param_74 = (Pw.xy * 0.01200000010430812835693359375) + float2(5.0);
        float _7108 = fbm(param_74);
        float worn = (smoothstep(0.87999999523162841796875, 1.0, contact) * smoothstep(0.3499999940395355224609375, 0.64999997615814208984375, _7108)) * (1.0 - joint);
        base = mix(base, mix(float3(lum), base, float3(0.699999988079071044921875)) * 1.08000004291534423828125, float3(0.449999988079071044921875 * worn));
        float2 cell = floor(Pw.xy * 0.5);
        float2 param_75 = (Pw.xy * 0.07999999821186065673828125) + float2(51.0);
        float _7141 = fbm(param_75);
        float drift = (near * near) * smoothstep(0.449999988079071044921875, 0.699999988079071044921875, _7141);
        float2 param_76 = cell;
        bool _7149 = hash12(param_76) < (0.60000002384185791015625 * drift);
        bool _7160;
        if (_7149)
        {
            float2 param_77 = floor(Pw.xy) + float2(0.5);
            _7160 = hash12(param_77) > 0.300000011920928955078125;
        }
        else
        {
            _7160 = _7149;
        }
        if (_7160)
        {
            float2 param_78 = cell + float2(7.099999904632568359375);
            float h_1 = hash12(param_78);
            float3 _7173;
            if (h_1 < 0.699999988079071044921875)
            {
                float2 param_79 = cell + float2(3.2999999523162841796875);
                _7173 = mix(float3(0.4199999868869781494140625, 0.17000000178813934326171875, 0.039999999105930328369140625), float3(0.660000026226043701171875, 0.3400000035762786865234375, 0.07999999821186065673828125), float3(hash12(param_79)));
            }
            else
            {
                _7173 = float3(0.60000002384185791015625, 0.519999980926513671875, 0.2599999904632568359375);
            }
            float3 c_4 = _7173;
            float3 param_80 = c_4;
            float2 param_81 = cell + float2(9.8999996185302734375);
            base = to_linear(param_80) * mix(0.75, 1.0499999523162841796875, hash12(param_81));
        }
    }
    if (fx_detail(_509) && roof)
    {
        float lum_1 = dot(base, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        float2 param_82 = (Pw.xy * 0.008000000379979610443115234375) + float2(21.0);
        float _7218 = fbm(param_82);
        base *= mix(0.86000001430511474609375, 1.08000004291534423828125, _7218);
        float north = smoothstep(0.0500000007450580596923828125, -0.449999988079071044921875, N.y);
        float2 param_83 = (Pw.xy * 0.02999999932944774627685546875) + float2(31.0);
        float _7233 = fbm(param_83);
        float moss_1 = smoothstep(0.449999988079071044921875, 0.7200000286102294921875, _7233) * (0.449999988079071044921875 + (0.550000011920928955078125 * north));
        base = mix(base, float3(lum_1) * float3(0.550000011920928955078125, 0.7400000095367431640625, 0.36000001430511474609375), float3(0.550000011920928955078125 * moss_1));
    }
    float _7250;
    if (soft)
    {
        _7250 = 0.0;
    }
    else
    {
        float2 param_84 = Pw.xy * 0.1500000059604644775390625;
        _7250 = _509.env.z * mix(1.0, 0.5 * smoothstep(0.550000011920928955078125, 0.75, _noise(param_84)), up);
    }
    float damp = _7250;
    float2 film = float2(0.0);
    bool _7274 = (_509.env.x > 0.5) && (material == 11);
    bool _7280;
    if (_7274)
    {
        _7280 = (flags & 3) != 0;
    }
    else
    {
        _7280 = _7274;
    }
    bool _7284;
    if (_7280)
    {
        _7284 = fx_wet(_509);
    }
    else
    {
        _7284 = _7280;
    }
    bool seeping = _7284 && (!water);
    if (seeping)
    {
        float3 param_85 = Pw;
        int param_86 = flags & 3;
        float param_87 = time;
        float2 param_88;
        float _7299 = seep(param_85, param_86, param_87, param_88);
        film = param_88;
        damp = _7299;
    }
    bool _7308;
    if (!water)
    {
        _7308 = !fx_wet(_509);
    }
    else
    {
        _7308 = water;
    }
    float _7309;
    if (_7308)
    {
        _7309 = 0.0;
    }
    else
    {
        _7309 = _509.weather.z;
    }
    float rain_wet = _7309;
    bool _7317 = rain_wet > 0.0;
    bool _7323;
    if (_7317)
    {
        float3 param_89 = P;
        _7323 = sheltered(param_89, _509, u_roof, u_roofSmplr);
    }
    else
    {
        _7323 = _7317;
    }
    if (_7323)
    {
        rain_wet = 0.0;
    }
    float _7328;
    if (water)
    {
        _7328 = 0.0;
    }
    else
    {
        float _7334;
        if (soft)
        {
            _7334 = 0.300000011920928955078125;
        }
        else
        {
            float _7339;
            if (roof)
            {
                _7339 = 0.85000002384185791015625;
            }
            else
            {
                _7339 = mix(0.3499999940395355224609375, 1.0, up);
            }
            _7334 = _7339;
        }
        _7328 = fast::max(rain_wet * _7334, damp);
    }
    float wet = _7328;
    float _7355;
    if (material == 3)
    {
        _7355 = 0.300000011920928955078125;
    }
    else
    {
        float _7360;
        if (soft)
        {
            _7360 = 0.819999992847442626953125;
        }
        else
        {
            float _7365;
            if (roof)
            {
                _7365 = 0.89999997615814208984375;
            }
            else
            {
                _7365 = mix(0.550000011920928955078125, 1.0, up);
            }
            _7360 = _7365;
        }
        _7355 = _7360;
    }
    float soaked = rain_wet * _7355;
    float puddle = 0.0;
    if (ground && (!water))
    {
        float2 param_90 = Pw.xy * 0.0599999986588954925537109375;
        float retention = smoothstep(0.3499999940395355224609375, 0.64999997615814208984375, _noise(param_90));
        wet *= mix(0.449999988079071044921875, 1.0, retention);
        soaked *= mix(0.7799999713897705078125, 1.0, retention);
        bool _7399 = zl < 3.0;
        bool _7407;
        if (_7399)
        {
            _7407 = (material == 0) || (material == 10);
        }
        else
        {
            _7407 = _7399;
        }
        bool _7411;
        if (_7407)
        {
            _7411 = fx_wet(_509);
        }
        else
        {
            _7411 = _7407;
        }
        if (_7411)
        {
            float _7418;
            if (_509.env.x > 0.5)
            {
                float2 param_91 = Pw.xy;
                _7418 = cave_pool_level(param_91);
            }
            else
            {
                float2 param_92 = Pw.xy;
                float param_93 = wet;
                _7418 = puddle_level(param_92, param_93);
            }
            float level0 = _7418;
            if (_509.env.x > 0.5)
            {
                wet = fast::max(wet, 0.699999988079071044921875 * smoothstep(-0.300000011920928955078125, 0.0, level0));
            }
            int2 param_94 = texel;
            float param_95 = stone_height(param_94, _509, u_palette, u_paletteSmplr, u_index, u_indexSmplr);
            float param_96 = level0;
            puddle = puddle_water(param_95, param_96);
            N = fast::normalize(mix(N, float3(0.0, 0.0, 1.0), float3(puddle * 0.64999997615814208984375)));
            base *= mix(1.0, 0.7200000286102294921875, smoothstep(-0.20000000298023223876953125, 0.0500000007450580596923828125, level0));
        }
    }
    if ((material == 5) && (!water))
    {
        base = mix(float3(dot(base, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875))), base, float3(0.800000011920928955078125)) * float3(0.949999988079071044921875, 0.949999988079071044921875, 0.819999992847442626953125);
        float2 param_97 = Pw.xy * 0.0900000035762786865234375;
        wet = fast::max(wet, 0.449999988079071044921875 + (0.3499999940395355224609375 * smoothstep(0.300000011920928955078125, 0.699999988079071044921875, _noise(param_97))));
    }
    if (view == 12)
    {
        float3 c_5 = (float3(0.0, wet, puddle) * 0.800000011920928955078125) + (albedo * 0.20000000298023223876953125);
        int2 param_98 = texel;
        float3 param_99;
        float3 param_100;
        float3 param_101;
        float2 param_102;
        bool _7509 = crystal_at(param_98, param_99, param_100, param_101, param_102, _509, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr);
        float3 Pc = param_99;
        float3 Nc = param_100;
        float3 tc = param_101;
        float2 sc = param_102;
        float3 param_103 = select(c_5, float3(1.0), bool3(_7509));
        out.o_color = show(param_103);
        return out;
    }
    bool _7524 = water || (material == 3);
    bool _7531;
    if (!_7524)
    {
        _7531 = (flags & 64) != 0;
    }
    else
    {
        _7531 = _7524;
    }
    bool _7544;
    if (!_7531)
    {
        bool _7537 = _509.weather.w > 0.0;
        bool _7543;
        if (_7537)
        {
            float3 param_104 = P;
            _7543 = sheltered(param_104, _509, u_roof, u_roofSmplr);
        }
        else
        {
            _7543 = _7537;
        }
        _7544 = _7543;
    }
    else
    {
        _7544 = _7531;
    }
    float _7545;
    if (_7544)
    {
        _7545 = 0.0;
    }
    else
    {
        float _7550;
        if (on_land)
        {
            _7550 = 1.0;
        }
        else
        {
            _7550 = smoothstep(0.550000011920928955078125, 0.949999988079071044921875, N_still.z);
        }
        float2 param_105 = Pw.xy;
        _7545 = _7550 * snow_on_ground(param_105, _509);
    }
    float snowy = _7545;
    float4 param_106 = g;
    bool _7566 = laden_of(param_106);
    bool _7572;
    if (_7566)
    {
        _7572 = _509.weather.w > 0.0;
    }
    else
    {
        _7572 = _7566;
    }
    bool _7575 = _7572 && (!water);
    bool _7581;
    if (_7575)
    {
        _7581 = (flags & 64) == 0;
    }
    else
    {
        _7581 = _7575;
    }
    bool _7588;
    if (_7581)
    {
        float3 param_107 = P;
        _7588 = !sheltered(param_107, _509, u_roof, u_roofSmplr);
    }
    else
    {
        _7588 = _7581;
    }
    if (_7588)
    {
        int2 param_108 = texel;
        int2 param_109 = texel + int2(1, 0);
        int2 param_110 = texel - int2(1, 0);
        int2 param_111 = texel + int2(0, 1);
        int2 param_112 = texel - int2(0, 1);
        float lum_2 = (0.4000000059604644775390625 * art_lum(param_108, _509, u_palette, u_paletteSmplr, u_index, u_indexSmplr)) + (0.1500000059604644775390625 * (((art_lum(param_109, _509, u_palette, u_paletteSmplr, u_index, u_indexSmplr) + art_lum(param_110, _509, u_palette, u_paletteSmplr, u_index, u_indexSmplr)) + art_lum(param_111, _509, u_palette, u_paletteSmplr, u_index, u_indexSmplr)) + art_lum(param_112, _509, u_palette, u_paletteSmplr, u_index, u_indexSmplr)));
        float2 param_113 = (Pw.xy * 0.300000011920928955078125) + float2(4.0);
        lum_2 += (0.07999999821186065673828125 * (_noise(param_113) - 0.5));
        float tiers = smoothstep(0.0900000035762786865234375, 0.1599999964237213134765625, lum_2);
        float faces = smoothstep(-0.100000001490116119384765625, 0.5, N_still.z);
        float2 param_114 = Pw.xy;
        snowy = fast::max(snowy, ((0.949999988079071044921875 * tiers) * faces) * snow_on_ground(param_114, _509));
    }
    bool _7648 = snowy > 0.0;
    bool _7654;
    if (_7648)
    {
        int param_115 = material;
        _7654 = rounded_mat(param_115);
    }
    else
    {
        _7654 = _7648;
    }
    bool _7660;
    if (_7654)
    {
        _7660 = (flags & 8) == 0;
    }
    else
    {
        _7660 = _7654;
    }
    if (_7660)
    {
        float2 param_116 = (Pw.xy * 0.3499999940395355224609375) + float2(6.0);
        float2 param_117 = Pw.xy * 0.89999997615814208984375;
        float rag = (_noise(param_116) * 0.60000002384185791015625) + (_noise(param_117) * 0.4000000059604644775390625);
        snowy *= smoothstep(0.62000000476837158203125 + (0.25 * rag), 0.9700000286102294921875, N_still.z);
    }
    bool _7688 = snowy > 0.0;
    bool _7694;
    if (_7688)
    {
        float4 param_118 = g;
        _7694 = dusted_of(param_118);
    }
    else
    {
        _7694 = _7688;
    }
    if (_7694)
    {
        float2 param_119 = (Pw.xy * 0.5) + float2(1.7000000476837158203125);
        snowy *= mix(0.119999997317790985107421875, 0.5, smoothstep(0.300000011920928955078125, 0.699999988079071044921875, _noise(param_119)));
    }
    float slush = 0.0;
    bool _7710 = snowy > 0.0;
    bool _7716;
    if (_7710)
    {
        _7716 = (flags & 3) == 0;
    }
    else
    {
        _7716 = _7710;
    }
    if ((_7716 && (zl < 3.0)) && (!water))
    {
        float dw = 99.0;
        for (int k_3 = 0; k_3 < 8; k_3++)
        {
            float2 d_1 = float2(cos(float(k_3) * 0.785399973392486572265625), sin(float(k_3) * 0.785399973392486572265625));
            for (int r_3 = 1; r_3 <= 4; r_3++)
            {
                float dist = float(r_3) * 2.0;
                if (dist >= dw)
                {
                    break;
                }
                int2 q_4 = clamp(texel + int2(round(d_1 * dist)), int2(0), int2(size) - int2(1));
                if (u_mask.read(uint2(q_4), 0).x > 0.5)
                {
                    dw = dist;
                    break;
                }
            }
        }
        float2 param_120 = (Pw.xy * 0.20000000298023223876953125) + float2(2.5);
        slush = 1.0 - smoothstep(2.0, 4.5 + (3.0 * _noise(param_120)), dw);
        snowy *= (1.0 - (0.699999988079071044921875 * slush));
        wet = fast::max(wet, 0.89999997615814208984375 * slush);
    }
    float drift_1 = 0.0;
    float2 drift_n = float2(0.0);
    bool _7823 = ((_509.weather.w > 0.0500000007450580596923828125) && (!water)) && (material != 3);
    bool _7830;
    if (_7823)
    {
        _7830 = (flags & 80) == 0;
    }
    else
    {
        _7830 = _7823;
    }
    if (_7830)
    {
        from_under_roof = false;
        trace_from_person = false;
        int face_ = flags & 3;
        float deep = smoothstep(0.0500000007450580596923828125, 0.449999988079071044921875, _509.weather.w);
        if (((face_ == 0) && (snowy > 0.0)) && (zl < 3.0))
        {
            float2 param_121 = (Pw.xy * 0.100000001490116119384765625) + float2(4.0);
            float reach = mix(5.0, 12.0, _noise(param_121));
            float best = 99.0;
            float2 to = float2(0.0);
            for (int k_4 = 0; k_4 < 8; k_4++)
            {
                float2 d_2 = float2(cos(float(k_4) * 0.785399973392486572265625), sin(float(k_4) * 0.785399973392486572265625));
                for (int r_4 = 1; r_4 <= 4; r_4++)
                {
                    float dist_1 = float(r_4) * 3.0;
                    if (dist_1 >= best)
                    {
                        break;
                    }
                    float3 param_122 = float3(P.xy + (d_2 * dist_1), 9.0);
                    bool _7908 = solid_at(param_122, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _509, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr);
                    if (_7908 && (!hit_person))
                    {
                        best = dist_1;
                        to = d_2;
                        break;
                    }
                }
            }
            drift_1 = (1.0 - smoothstep(reach * 0.3499999940395355224609375, reach, best)) * deep;
            snowy = fast::max(snowy, drift_1);
            drift_n = (((-to) * 0.4000000059604644775390625) * drift_1) * (1.0 - smoothstep(0.0, reach, best));
        }
        else
        {
            bool _7944 = face_ != 0;
            bool _7952;
            if (_7944)
            {
                _7952 = (P.z - land) < 10.0;
            }
            else
            {
                _7952 = _7944;
            }
            bool _7961;
            if (_7952)
            {
                int param_123 = material;
                _7961 = walling(param_123) || (material == 6);
            }
            else
            {
                _7961 = _7952;
            }
            bool _7968;
            if (_7961)
            {
                float4 param_124 = g;
                _7968 = !dusted_of(param_124);
            }
            else
            {
                _7968 = _7961;
            }
            if (_7968)
            {
                float3 front = float3(P.xy + select(float2(0.0, 3.0), float2(3.0, 0.0), bool2(face_ == 1)), 0.0);
                int2 ft = clamp(int2(front.xy), int2(0), int2(size) - int2(1));
                float3 param_125 = front;
                bool _7996 = !sheltered(param_125, _509, u_roof, u_roofSmplr);
                bool _8005;
                if (_7996)
                {
                    _8005 = u_mask.read(uint2(ft), 0).x < 0.5;
                }
                else
                {
                    _8005 = _7996;
                }
                if (_8005)
                {
                    float2 param_126 = (Pw.xy * 0.180000007152557373046875) + float2(2.0);
                    float2 param_127 = Pw.xy * 0.60000002384185791015625;
                    float h_2 = ((1.5 + (4.0 * _noise(param_126))) + (1.2000000476837158203125 * _noise(param_127))) * deep;
                    float2 param_128 = front.xy + _509.env2.zw;
                    float band = (1.0 - smoothstep(h_2 - 1.0, h_2 + 0.5, P.z - land)) * smoothstep(0.20000000298023223876953125, 0.60000002384185791015625, snow_on_ground(param_128, _509) + (deep * 0.4000000059604644775390625));
                    snowy = fast::max(snowy, band);
                    float3 bank = fast::normalize(float3((face_ == 1) ? 0.60000002384185791015625 : 0.0, (face_ == 1) ? 0.0 : 0.60000002384185791015625, 1.0));
                    N = fast::normalize(mix(N, bank, float3(band)));
                }
            }
        }
    }
    bool _8071 = _509.weather.w > 0.0500000007450580596923828125;
    bool _8083;
    if (_8071)
    {
        bool _8075 = material == 3;
        bool _8082;
        if (!_8075)
        {
            _8082 = (flags & 16) != 0;
        }
        else
        {
            _8082 = _8075;
        }
        _8083 = _8082;
    }
    else
    {
        _8083 = _8071;
    }
    bool _8086 = _8083 && (zl < 6.0);
    bool _8093;
    if (_8086)
    {
        float3 param_129 = P;
        _8093 = !sheltered(param_129, _509, u_roof, u_roofSmplr);
    }
    else
    {
        _8093 = _8086;
    }
    if (_8093)
    {
        float2 param_130 = Pw.xy * 0.449999988079071044921875;
        float2 param_131 = (Pw.xy * 1.2999999523162841796875) + float2(5.0);
        float h_3 = ((1.2000000476837158203125 + (1.39999997615814208984375 * _noise(param_130))) + (0.800000011920928955078125 * _noise(param_131))) * smoothstep(0.0500000007450580596923828125, 0.449999988079071044921875, _509.weather.w);
        float2 param_132 = Pw.xy;
        float in_ = (1.0 - smoothstep(h_3 - 0.60000002384185791015625, h_3 + 0.4000000059604644775390625, zl)) * smoothstep(0.20000000298023223876953125, 0.60000002384185791015625, snow_on_ground(param_132, _509));
        float2 param_133 = (Pw.xy * 0.89999997615814208984375) + float2(3.0);
        float bits = mix(0.449999988079071044921875, 1.0, smoothstep(0.300000011920928955078125, 0.64999997615814208984375, _noise(param_133)));
        snowy = (0.800000011920928955078125 * in_) * bits;
    }
    float iced = 0.0;
    float frost = 0.0;
    bool _8157 = (((_509.winter.z > 0.0) && ground) && (!water)) && (zl < 3.0);
    bool _8163;
    if (_8157)
    {
        float4 param_134 = g;
        _8163 = walkway(param_134);
    }
    else
    {
        _8163 = _8157;
    }
    bool _8167;
    if (_8163)
    {
        _8167 = fx_wet(_509);
    }
    else
    {
        _8167 = _8163;
    }
    bool _8173;
    if (_8167)
    {
        _8173 = _509.env.x < 0.5;
    }
    else
    {
        _8173 = _8167;
    }
    bool _8180;
    if (_8173)
    {
        float3 param_135 = P;
        _8180 = !sheltered(param_135, _509, u_roof, u_roofSmplr);
    }
    else
    {
        _8180 = _8173;
    }
    if (_8180)
    {
        int2 param_136 = texel;
        float2 param_137 = Pw.xy;
        float param_138 = stone_height(param_136, _509, u_palette, u_paletteSmplr, u_index, u_indexSmplr);
        float param_139;
        float _8191 = ice_at(param_137, param_138, param_139, _509);
        frost = param_139;
        iced = _8191;
        if (iced > 0.0)
        {
            snowy = mix(snowy, fast::max(frost, drift_1), iced);
            base = mix(base, base * float3(0.60000002384185791015625, 0.660000026226043701171875, 0.7599999904632568359375), float3(iced * (1.0 - frost)));
            N = fast::normalize(mix(N, float3(0.0, 0.0, 1.0), float3(iced * 0.920000016689300537109375)));
            wet *= (1.0 - iced);
            soaked *= (1.0 - iced);
            puddle *= (1.0 - iced);
        }
    }
    if (view == 14)
    {
        float4 param_140 = g;
        float3 _8240;
        if (walkway(param_140))
        {
            _8240 = mix(float3(0.100000001490116119384765625, 0.300000011920928955078125, 0.100000001490116119384765625), mix(float3(0.0, 0.3499999940395355224609375, 1.0), float3(1.0), float3(frost)), float3(iced));
        }
        else
        {
            _8240 = float3(0.0);
        }
        float3 c_6 = _8240;
        float3 param_141 = c_6 + (albedo * 0.25);
        out.o_color = show(param_141);
        return out;
    }
    float lip_shade = 1.0;
    bool _8263 = _509.weather.w > 0.300000011920928955078125;
    bool _8269;
    if (_8263)
    {
        _8269 = (flags & 80) == 0;
    }
    else
    {
        _8269 = _8263;
    }
    bool _8278;
    if (_8269)
    {
        int param_142 = material;
        _8278 = walling(param_142) || (material == 2);
    }
    else
    {
        _8278 = _8269;
    }
    bool _8284;
    if (_8278)
    {
        _8284 = (flags & 3) != 0;
    }
    else
    {
        _8284 = _8278;
    }
    if (_8284 && (!water))
    {
        int2 step_ = select(int2(0, -1), int2(-1, 0), bool2((flags & 3) == 1));
        for (int k_5 = 1; k_5 <= 2; k_5++)
        {
            int2 q_5 = clamp(texel + (step_ * int2(k_5)), int2(0), int2(size) - int2(1));
            float4 gq_2 = u_gbuf.read(uint2(q_5), 0);
            float4 param_143 = gq_2;
            int fq = flags_of(param_143);
            float zq = gq_2.x * 255.0;
            if ((fq & 3) != 0)
            {
                continue;
            }
            float3 Pq = float3((float2(q_5) + float2(0.5)) + float2(zq), zq);
            float4 param_144 = gq_2;
            int mq = material_of(param_144);
            bool _8356 = (fq & 84) == 0;
            bool _8365;
            if (_8356)
            {
                int param_145 = mq;
                _8365 = walling(param_145) || (mq == 2);
            }
            else
            {
                _8365 = _8356;
            }
            bool _8372;
            if (_8365)
            {
                _8372 = zq >= (z - 0.5);
            }
            else
            {
                _8372 = _8365;
            }
            bool _8379;
            if (_8372)
            {
                _8379 = (zq - z) < 4.0;
            }
            else
            {
                _8379 = _8372;
            }
            bool _8386;
            if (_8379)
            {
                float3 param_146 = Pq;
                _8386 = !sheltered(param_146, _509, u_roof, u_roofSmplr);
            }
            else
            {
                _8386 = _8379;
            }
            if (_8386)
            {
                float2 param_147 = Pq.xy + _509.env2.zw;
                float s_ = snow_on_ground(param_147, _509) * smoothstep(0.300000011920928955078125, 0.60000002384185791015625, _509.weather.w);
                bool _8403 = k_5 == 1;
                bool _8414;
                if (_8403)
                {
                    float2 param_148 = (Pw.xy * 0.5) + float2(9.0);
                    _8414 = _noise(param_148) > 0.449999988079071044921875;
                }
                else
                {
                    _8414 = _8403;
                }
                if (_8414)
                {
                    snowy = fast::max(snowy, s_);
                }
                else
                {
                    lip_shade = mix(1.0, (k_5 == 1) ? 0.699999988079071044921875 : 0.800000011920928955078125, s_);
                }
            }
            break;
        }
    }
    float damp_1 = 1.0;
    bool _8432 = _509.weather.w > 0.0500000007450580596923828125;
    bool _8451;
    if (_8432)
    {
        int param_149 = material;
        bool _8437 = walling(param_149);
        bool _8444;
        if (!_8437)
        {
            int param_150 = material;
            _8444 = rounded_mat(param_150);
        }
        else
        {
            _8444 = _8437;
        }
        _8451 = (_8444 || (material == 6)) || (material == 2);
    }
    else
    {
        _8451 = _8432;
    }
    bool _8457;
    if (_8451)
    {
        _8457 = (flags & 80) == 0;
    }
    else
    {
        _8457 = _8451;
    }
    bool _8460 = _8457 && (!water);
    bool _8477;
    if (_8460)
    {
        float3 param_151 = float3(P.xy + (N.xy * 4.0), P.z);
        _8477 = !sheltered(param_151, _509, u_roof, u_roofSmplr);
    }
    else
    {
        _8477 = _8460;
    }
    if (_8477)
    {
        damp_1 = 1.0 - ((0.2199999988079071044921875 * smoothstep(0.0500000007450580596923828125, 0.449999988079071044921875, _509.weather.w)) * (1.0 - up));
    }
    float snow_detail = 1.0;
    bool _8490 = snowy > 0.0;
    bool _8494;
    if (_8490)
    {
        _8494 = fx_detail(_509);
    }
    else
    {
        _8494 = _8490;
    }
    if ((_8494 && (material != 7)) && (material != 3))
    {
        float art = dot(albedo, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        float texture_ = mix(0.839999973773956298828125, 1.0, smoothstep(0.07999999821186065673828125, 0.64999997615814208984375, art));
        texture_ *= (1.0 + (0.100000001490116119384765625 * fast::min(relief, 0.0)));
        snow_detail = mix(texture_, 1.0, smoothstep(0.20000000298023223876953125, 0.85000002384185791015625, drift_1));
    }
    float peak = fast::max(base.x, fast::max(base.y, base.z));
    float3 pigment = base / float3(fast::max(peak, 0.001000000047497451305389404296875));
    bool _8537 = material == 7;
    bool _8544;
    if (!_8537)
    {
        int param_152 = material;
        _8544 = sandy(param_152);
    }
    else
    {
        _8544 = _8537;
    }
    float _8545;
    if (_8544)
    {
        _8545 = 0.319999992847442626953125;
    }
    else
    {
        _8545 = soft ? 0.23999999463558197021484375 : 0.300000011920928955078125;
    }
    float absorption = _8545;
    base *= mix(float3(1.0), pigment, float3(0.2199999988079071044921875 * soaked));
    base *= (1.0 - fast::max(0.3499999940395355224609375 * wet, absorption * soaked));
    base = mix(base * damp_1, float3(0.4920000135898590087890625, 0.5099999904632568359375, 0.540000021457672119140625), float3(snowy));
    float pressed = 0.0;
    bool _8582 = snowy > 0.0;
    bool _8593;
    if (_8582)
    {
        bool _8586 = material == 7;
        bool _8592;
        if (!_8586)
        {
            _8592 = !fx_detail(_509);
        }
        else
        {
            _8592 = _8586;
        }
        _8593 = _8592;
    }
    else
    {
        _8593 = _8582;
    }
    if (_8593)
    {
        float2 sp = Pw.xy * float2(0.1599999964237213134765625, 0.23999999463558197021484375);
        float2 param_153 = sp;
        float _8604 = fbm(param_153);
        float h0_1 = _8604;
        float2 param_154 = sp + float2(0.23999999463558197021484375, 0.0);
        float _8610 = fbm(param_154);
        float hx = _8610;
        float2 param_155 = sp + float2(0.0, 0.36000001430511474609375);
        float _8616 = fbm(param_155);
        float hy = _8616;
        float3 Ns = fast::normalize(float3(((-(hx - h0_1)) / 1.5) * 2.2000000476837158203125, ((-(hy - h0_1)) / 1.5) * 2.2000000476837158203125, 1.0));
        N = fast::normalize(mix(N, Ns, float3(snowy * up)));
    }
    if (drift_1 > 0.0)
    {
        N = fast::normalize(mix(N, float3(0.0, 0.0, 1.0), float3(0.60000002384185791015625 * drift_1)) + float3(drift_n, 0.0));
    }
    bool _8667 = ((((snowy > 0.5) && ground) && (material != 2)) && (zl < 3.0)) && (!water);
    bool _8671;
    if (_8667)
    {
        _8671 = fx_footsteps(_509);
    }
    else
    {
        _8671 = _8667;
    }
    if (_8671 && (iced < 0.5))
    {
        float2 param_156 = Pw.xy;
        pressed = print_at(param_156, u_prints, u_printsSmplr);
        float2 param_157 = Pw.xy + float2(1.0, 0.0);
        float2 param_158 = Pw.xy - float2(1.0, 0.0);
        float2 param_159 = Pw.xy + float2(0.0, 1.0);
        float2 param_160 = Pw.xy - float2(0.0, 1.0);
        float2 dp = float2(print_at(param_157, u_prints, u_printsSmplr) - print_at(param_158, u_prints, u_printsSmplr), print_at(param_159, u_prints, u_printsSmplr) - print_at(param_160, u_prints, u_printsSmplr));
        bool _8706 = pressed > 0.0;
        bool _8714;
        if (!_8706)
        {
            _8714 = dot(dp, dp) > 0.0;
        }
        else
        {
            _8714 = _8706;
        }
        if (_8714)
        {
            N = fast::normalize(N + float3((dp * 0.449999988079071044921875) * snowy, 0.0));
            base = mix(base, base * 0.87999999523162841796875, float3(pressed * snowy));
        }
    }
    wet *= (1.0 - snowy);
    float3 shine = float3(0.0);
    float _8744;
    if (_509.env.x > 0.5)
    {
        _8744 = 90.0;
    }
    else
    {
        _8744 = ground ? 160.0 : 40.0;
    }
    float spec_light = _8744;
    if (snowy > 0.0)
    {
        contact = mix(contact, contact * contact, snowy);
    }
    bool _8764 = material == 3;
    bool _8770;
    if (_8764)
    {
        _8770 = _509.fx2.w > 0.0;
    }
    else
    {
        _8770 = _8764;
    }
    if (_8770)
    {
        int2 feet = clamp(int2(floor(pos + float2(z, z + 3.0))), int2(0), int2(_509.tex_size.xy) - int2(1));
        ao = u_ao.read(uint2(feet), 0).x;
    }
    float enclosed = fast::clamp(_509.fx2.w * (1.0 - ao), 0.0, 0.89999997615814208984375);
    float3 light = (((_509.sky.xyz * (0.64999997615814208984375 + (0.3499999940395355224609375 * N.z))) + (_509.bounce.xyz * (1.0 - (0.5 * N.z)))) * contact) * (1.0 - enclosed);
    light *= mix(float3(1.0), float3(0.4799999892711639404296875, 0.579999983310699462890625, 0.89999997615814208984375), float3(snowy));
    bool _8833 = _509.env.x < 0.5;
    bool _8839;
    if (_8833)
    {
        _8839 = _509.roofs.z > 0.5;
    }
    else
    {
        _8839 = _8833;
    }
    if (_8839)
    {
        float2 out_ = P.xy + (N.xy * 6.0);
        float open_ = 0.0;
        float seen = 0.0;
        float2 _8862;
        float _8868;
        float _8879;
        for (int k_6 = 0; k_6 < 5; k_6++)
        {
            if (k_6 == 0)
            {
                _8862 = float2(0.0);
            }
            else
            {
                if (k_6 == 1)
                {
                    _8868 = 5.0;
                }
                else
                {
                    _8868 = (k_6 == 2) ? (-5.0) : 0.0;
                }
                if (k_6 == 3)
                {
                    _8879 = 5.0;
                }
                else
                {
                    _8879 = (k_6 == 4) ? (-5.0) : 0.0;
                }
                _8862 = float2(_8868, _8879);
            }
            float2 o = _8862;
            float3 Q = float3(out_ + o, P.z);
            float3 param_161 = Q;
            float r_5 = roof_above(param_161, _509, u_roof, u_roofSmplr);
            bool _8903 = r_5 < 1000.0;
            bool _8911;
            if (_8903)
            {
                _8911 = r_5 <= (P.z + 1.0);
            }
            else
            {
                _8911 = _8903;
            }
            bool _8917;
            if (_8911)
            {
                float3 param_162 = Q;
                _8917 = on_solid(param_162, _509, u_roof, u_roofSmplr);
            }
            else
            {
                _8917 = _8911;
            }
            if (_8917)
            {
                continue;
            }
            seen += 1.0;
            bool _8924 = r_5 < 1000.0;
            bool _8932;
            if (_8924)
            {
                _8932 = r_5 > (P.z + 1.0);
            }
            else
            {
                _8932 = _8924;
            }
            open_ += (_8932 ? 0.0 : 1.0);
        }
        float _8940;
        if (seen > 0.0)
        {
            _8940 = open_ / seen;
        }
        else
        {
            _8940 = 1.0;
        }
        light *= mix(0.4799999892711639404296875, 1.2000000476837158203125, smoothstep(0.0, 1.0, _8940));
    }
    float direct_contact = mix(1.0, contact, 0.3499999940395355224609375) * (1.0 - (0.449999988079071044921875 * enclosed));
    float on_snow = smoothstep(0.300000011920928955078125, 0.800000011920928955078125, snowy);
    float cover = _509.winter.w;
    float canopy = 1.0 - smoothstep(0.60000002384185791015625, 1.0, cover);
    float3 sun = float3(0.0);
    float3 sheen = float3(0.0);
    bool _8977 = int((nrm.w * 255.0) + 0.5) == 11;
    bool _8981;
    if (_8977)
    {
        _8981 = fx_detail(_509);
    }
    else
    {
        _8981 = _8977;
    }
    float _8982;
    if (_8981)
    {
        float3 param_163 = albedo;
        _8982 = gold_of(param_163);
    }
    else
    {
        _8982 = 0.0;
    }
    float gold_k = _8982;
    float3 Ng = N;
    float3 gold_shine = float3(0.0);
    float3 gold_hot = float3(0.0);
    if (gold_k > 0.0)
    {
        float2 cell_1 = floor(Pw.xy);
        float2 param_164 = cell_1 + float2(71.3000030517578125);
        float2 param_165 = cell_1 + float2(19.8999996185302734375);
        Ng = fast::normalize(N + float3(((float2(hash12(param_164), hash12(param_165)) * 2.0) - float2(1.0)) * 0.5, 0.0));
    }
    float4 _9036;
    float4 _9048;
    float _9091;
    for (int k_7 = 0; k_7 < 2; k_7++)
    {
        if (k_7 == 0)
        {
            _9036 = _509.sun_dir;
        }
        else
        {
            _9036 = _509.moon2_dir;
        }
        float4 Ld = _9036;
        if (k_7 == 0)
        {
            _9048 = _509.sun_color;
        }
        else
        {
            _9048 = _509.moon2_color;
        }
        float4 Lc = _9048;
        bool _9058 = k_7 == 1;
        bool _9070;
        if (_9058)
        {
            _9070 = ((Lc.x + Lc.y) + Lc.z) <= 0.0;
        }
        else
        {
            _9070 = _9058;
        }
        if (_9070)
        {
            break;
        }
        float3 L = fast::normalize(Ld.xyz);
        float3 param_166 = N;
        float3 param_167 = L;
        float param_168 = wrap;
        float ndl = diffuse(param_166, param_167, param_168);
        if (k_7 == 0)
        {
            _9091 = occ[0].x;
        }
        else
        {
            _9091 = occ_moon2;
        }
        float3 s = (Lc.xyz * mix(1.0, _9091, Lc.w)) * direct_contact;
        bool _9107 = _509.sky_extra.x > 0.00999999977648258209228515625;
        bool _9113;
        if (_9107)
        {
            _9113 = _509.env.x < 0.5;
        }
        else
        {
            _9113 = _9107;
        }
        if (_9113)
        {
            float2 drift_2 = float2(8.55000019073486328125, -2.7000000476837158203125) * (time + _509.breath_info.w);
            float2 q_6 = (Pw.xy + (L.xy * ((260.0 - Pw.z) / fast::max(L.z, 0.25)))) - drift_2;
            float2 w = q_6 * 0.00319999991916120052337646484375;
            float2 param_169 = (w * 0.699999988079071044921875) + float2(3.099999904632568359375);
            float _9151 = fbm(param_169);
            float2 param_170 = (w * 0.699999988079071044921875) + float2(8.30000019073486328125);
            float _9158 = fbm(param_170);
            w += (float2(_9151, _9158) * 0.89999997615814208984375);
            float2 param_171 = w;
            float _9166 = fbm(param_171);
            float2 param_172 = q_6 * 0.02999999932944774627685546875;
            float c_7 = _9166 + (0.0599999986588954925537109375 * _noise(param_172));
            float lo = mix(0.63999998569488525390625, 0.4000000059604644775390625, _509.sky_extra.x);
            float cloud = smoothstep(lo, lo + 0.100000001490116119384765625, c_7) * smoothstep(0.0, 0.20000000298023223876953125, _509.sky_extra.x);
            s *= (1.0 - (mix(0.62000000476837158203125, 0.7799999713897705078125, _509.sky_extra.x) * cloud));
        }
        bool _9196 = fx_detail(_509);
        bool _9202;
        if (_9196)
        {
            _9202 = _509.env.x < 0.5;
        }
        else
        {
            _9202 = _9196;
        }
        bool _9208;
        if (_9202)
        {
            _9208 = L.z > 0.07999999821186065673828125;
        }
        else
        {
            _9208 = _9202;
        }
        bool _9213 = (_9208 && (canopy > 0.0)) && ground;
        bool _9221;
        if (_9213)
        {
            _9221 = (material == 0) || (on_snow > 0.0);
        }
        else
        {
            _9221 = _9213;
        }
        bool _9227 = (_9221 && (zl < 3.0)) && (!water);
        bool _9234;
        if (_9227)
        {
            float3 param_173 = P;
            _9234 = !under_roof(param_173, _509, u_roof, u_roofSmplr);
        }
        else
        {
            _9234 = _9227;
        }
        if (_9234)
        {
            float reach_1 = (material == 0) ? 1.0 : on_snow;
            float3 param_174 = Pw;
            float3 param_175 = L;
            float param_176 = time;
            float param_177 = on_snow;
            float param_178 = smoothstep(0.0, 0.85000002384185791015625, cover);
            s *= (1.0 - (((mix(0.62000000476837158203125, 0.5, on_snow) * reach_1) * canopy) * canopy_shade(param_174, param_175, param_176, param_177, param_178, _509)));
        }
        light += ((s * ndl) * mix(float3(1.0), float3(0.81120002269744873046875, 0.787800014019012451171875, 0.740999996662139892578125), float3(snowy)));
        float sun_h = fast::max(dot(N, fast::normalize(L + float3(0.57735002040863037109375))), 0.0);
        shine += (s * powr(sun_h, 60.0));
        int param_179 = material;
        bool _9299 = (walling(param_179) || (material == 2)) || (material == 10);
        bool _9303;
        if (_9299)
        {
            _9303 = fx_detail(_509);
        }
        else
        {
            _9303 = _9299;
        }
        if (_9303)
        {
            sheen += (((s * powr(sun_h, 10.0)) * 0.300000011920928955078125) * smoothstep(-0.100000001490116119384765625, 0.60000002384185791015625, relief));
        }
        if (gold_k > 0.0)
        {
            float gh = fast::max(dot(Ng, fast::normalize(L + float3(0.57735002040863037109375))), 0.0);
            gold_shine += ((s * 0.5) * powr(gh, 8.0));
            gold_hot += (s * powr(gh, 40.0));
        }
        if (k_7 == 0)
        {
            sun = s;
        }
    }
    sheen *= (1.0 - snowy);
    float3 glitter = float3(0.0);
    if (((snowy > 0.4000000059604644775390625) && (pressed < 0.300000011920928955078125)) && (material != 3))
    {
        float2 cell_2 = floor(Pw.xy);
        float2 param_180 = cell_2 + float2(31.700000762939453125);
        float h_4 = hash12(param_180);
        if (h_4 > 0.99199998378753662109375)
        {
            float2 param_181 = cell_2 + float2(7.30000019073486328125);
            float tw = 0.5 + (0.5 * sin((time * (1.2000000476837158203125 + (2.5 * hash12(param_181)))) + (h_4 * 300.0)));
            float day = smoothstep(0.60000002384185791015625, 1.39999997615814208984375, _509.day_info.y);
            glitter = (((sun * powr(tw, 12.0)) * 0.85000002384185791015625) * smoothstep(0.4000000059604644775390625, 0.800000011920928955078125, snowy)) * day;
        }
    }
    float _9411;
    if (snowy < 0.4000000059604644775390625)
    {
        int param_182 = material;
        int param_183 = flags;
        float3 param_184 = albedo;
        _9411 = peak_snow_of(param_182, param_183, param_184);
    }
    else
    {
        _9411 = 0.0;
    }
    float peak_snow = _9411;
    if (peak_snow > 0.0)
    {
        float day_1 = smoothstep(0.60000002384185791015625, 1.39999997615814208984375, _509.day_info.y);
        float2 param_185 = floor(Pw.xy);
        float param_186 = time;
        glitter += ((((sun * peak_glint(param_185, param_186)) * peak_snow) * day_1) * smoothstep(0.5, 0.85000002384185791015625, N.z));
    }
    int count = light_count(_509);
    bool _9458 = P.z > (_509.env.w + 1.0);
    bool _9464;
    if (_9458)
    {
        _9464 = (flags & 16) == 0;
    }
    else
    {
        _9464 = _9458;
    }
    bool outside = _9464;
    if (outside)
    {
        count = 0;
        wet = 0.0;
    }
    float3 film_shine = float3(0.0);
    float3 Nw = N;
    float3 Nr = N;
    if (seeping)
    {
        float3 across = select(float3(1.0, 0.0, 0.0), float3(0.0, 1.0, 0.0), bool3((flags & 3) == 1));
        float3 tilt = (across * film.x) + float3(0.0, 0.0, film.y);
        Nw = fast::normalize(N + (tilt * 0.300000011920928955078125));
        Nr = fast::normalize(N + (tilt * 1.10000002384185791015625));
    }
    int dkind = int((nrm.w * 255.0) + 0.5);
    bool _9511 = material == 3;
    bool _9519;
    if (_9511)
    {
        _9519 = (dkind == 9) || (dkind == 10);
    }
    else
    {
        _9519 = _9511;
    }
    bool dragon = _9519;
    float3 dragon_lit = float3(0.0);
    for (int i = 0; i < count; i++)
    {
        float4 lp = _2242.lights[3 * i];
        float4 lc = _2242.lights[(3 * i) + 1];
        float3 d_3 = lp.xyz - P;
        float dist_2 = length(d_3);
        if (dist_2 >= lp.w)
        {
            continue;
        }
        float3 Ld_1 = d_3 / float3(fast::max(dist_2, 0.001000000047497451305389404296875));
        float3 param_187 = N;
        float3 param_188 = Ld_1;
        float param_189 = wrap;
        float nd = diffuse(param_187, param_188, param_189);
        if (material == 3)
        {
            float3 Nf = fast::normalize(float3(N.xy, 0.0) + float3(9.9999997473787516355514526367188e-05, 0.0, 0.0));
            nd = fast::max(nd, 0.100000001490116119384765625 + (0.89999997615814208984375 * fast::max(dot(Nf, fast::normalize(float3(Ld_1.xy, 0.0) + float3(9.9999997473787516355514526367188e-05, 0.0, 0.0))), 0.0)));
        }
        float param_190 = dist_2;
        float param_191 = lp.w;
        float att = falloff(param_190, param_191);
        float4 param_192 = lc;
        float fl = 1.0 - (light_flicker(param_192) * ((0.100000001490116119384765625 * sin((time * 9.0) + (float(i) * 1.7000000476837158203125))) + (0.0599999986588954925537109375 * sin((time * 23.0) + (float(i) * 4.099999904632568359375)))));
        int param_193 = i;
        spvUnsafeArray<float4, 4> param_194 = occ;
        float vis = light_vis(param_193, param_194);
        float3 lit = lc.xyz * (((att * fl) * vis) * direct_contact);
        light += (lit * nd);
        shine += (lit * powr(fast::max(dot(N, fast::normalize(Ld_1 + float3(0.57735002040863037109375))), 0.0), spec_light));
        if (dragon)
        {
            dragon_lit += lit;
        }
        if (gold_k > 0.0)
        {
            float gh_1 = fast::max(dot(Ng, fast::normalize(Ld_1 + float3(0.57735002040863037109375))), 0.0);
            gold_shine += ((lit * 0.5) * powr(gh_1, 8.0));
            gold_hot += (lit * powr(gh_1, 40.0));
        }
        if (seeping)
        {
            float3 H = fast::normalize(Ld_1 + float3(0.57735002040863037109375));
            film_shine += (lit * ((0.20000000298023223876953125 * powr(fast::max(dot(Nw, H), 0.0), 20.0)) + powr(fast::max(dot(Nr, H), 0.0), 160.0)));
        }
    }
    if (dragon)
    {
        float _9723;
        if (dkind == 10)
        {
            _9723 = smoothstep(0.60000002384185791015625, 0.85000002384185791015625, albedo.y) * (1.0 - smoothstep(0.300000011920928955078125, 0.5, albedo.x));
        }
        else
        {
            _9723 = (smoothstep(0.550000011920928955078125, 0.800000011920928955078125, albedo.x) * (1.0 - smoothstep(0.3499999940395355224609375, 0.60000002384185791015625, albedo.z))) * step(albedo.y, 0.75 * albedo.x);
        }
        float tip = _9723;
        if (tip > 0.0)
        {
            float2 param_195 = pos;
            int di = dragon_near(param_195, _509, _625);
            float _9762;
            if (di >= 0)
            {
                _9762 = _625.dragons[2 * di].w;
            }
            else
            {
                _9762 = 0.0;
            }
            float flare = _9762;
            float2 cell_3 = floor(pos);
            float2 param_196 = (cell_3 * 1.7000000476837158203125) + float2(11.0);
            float h_5 = hash12(param_196);
            float tw_1 = sin((time * (1.5 + (3.0 * h_5))) + (h_5 * 60.0));
            float2 param_197 = cell_3 + float2(5.30000019073486328125);
            float flash = powr(fast::max(tw_1, 0.0), 14.0) * step(0.3499999940395355224609375, hash12(param_197));
            float3 lc_1 = ((sun * 0.800000011920928955078125) + (dragon_lit * 1.2000000476837158203125)) + ((_509.sky.xyz + _509.bounce.xyz) * 0.300000011920928955078125);
            glitter += ((((lc_1 * flash) * tip) * 1.2999999523162841796875) * (1.0 + (2.0 * flare)));
        }
    }
    if (gold_k > 0.0)
    {
        float lum_3 = dot(albedo, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        float3 param_198 = albedo;
        float3 tint_1 = mix(float3(1.0, 0.7799999713897705078125, 0.36000001430511474609375), to_linear(param_198) * 1.39999997615814208984375, float3(0.4000000059604644775390625));
        float3 hot = mix(tint_1, float3(1.0, 0.939999997615814208984375, 0.800000011920928955078125), float3(0.60000002384185791015625));
        glitter += (((((gold_shine + (_509.sky.xyz * 0.119999997317790985107421875)) * tint_1) + ((gold_hot * hot) * 2.2000000476837158203125)) * gold_k) * (0.25 + (0.75 * smoothstep(0.449999988079071044921875, 0.89999997615814208984375, lum_3))));
    }
    bool _9877 = (_509.extra.z > 0.5) && (!outside);
    bool _9883;
    if (_9877)
    {
        _9883 = _509.env.x < 0.5;
    }
    else
    {
        _9883 = _9877;
    }
    bool _9887;
    if (_9883)
    {
        _9887 = fx_indoor(_509);
    }
    else
    {
        _9887 = _9883;
    }
    if (_9887)
    {
        float3 Lout = (_509.sky.xyz * 1.2999999523162841796875) + (key_light_up(_509) * 0.2700000107288360595703125);
        float day_2 = daylight(_509);
        float win_e = 0.0;
        float shut_e = 0.0;
        float shut_t = 0.0;
        float _9963;
        float E;
        bool _10189;
        for (int i_1 = 0; i_1 < int(_509.extra.z + 0.5); i_1++)
        {
            float4 A = _9921.openings[2 * i_1];
            float4 B = _9921.openings[(2 * i_1) + 1];
            float3 in3 = float3(B.xy, 0.0);
            bool win = B.w > 0.0;
            float3 O = float3(A.xy, A.z + (B.z * 0.5));
            float3 d_4 = O - P;
            float dist_3 = length(d_4);
            if (win)
            {
                _9963 = mix(48.0, 160.0, day_2);
            }
            else
            {
                _9963 = 64.0;
            }
            float reach_2 = _9963;
            bool _9972 = dist_3 > reach_2;
            bool _9985;
            if (!_9972)
            {
                _9985 = dot(P.xy - A.xy, B.xy) < (-1.0);
            }
            else
            {
                _9985 = _9972;
            }
            if (_9985)
            {
                continue;
            }
            float3 toO = d_4 / float3(fast::max(dist_3, 0.001000000047497451305389404296875));
            float cos_s = fast::max(dot(in3, -toO), 0.0);
            float3 param_199 = N;
            float3 param_200 = toO;
            float param_201 = wrap;
            float cos_r = diffuse(param_199, param_200, param_201);
            if (win)
            {
                float k_8 = 1.0 - smoothstep(0.0, reach_2, dist_3);
                E = (((0.5 + (0.5 * cos_s)) * (0.5 + (0.5 * cos_r))) * k_8) * (0.699999988079071044921875 + (A.w * 0.02999999932944774627685546875));
            }
            else
            {
                E = ((((2.0 * A.w) * B.z) * cos_s) * cos_r) / (3.141590118408203125 * ((dist_3 * dist_3) + 24.0));
            }
            if (E < 0.004999999888241291046142578125)
            {
                continue;
            }
            float3 P1 = P + (N * 1.0);
            trace_from = P;
            float2 lat = float2(-B.y, B.x);
            float2 wcell = floor(P.xy + _509.env2.zw);
            float jit = fract(52.98291778564453125 * fract(dot(wcell, float2(0.067110560834407806396484375, 0.005837149918079376220703125)))) - 0.5;
            float jit2 = fract(52.98291778564453125 * fract(dot(wcell + float2(23.0, 61.0), float2(0.005837149918079376220703125, 0.067110560834407806396484375))));
            int n_1 = int(fast::clamp(dist_3 / 6.0, 2.0, 16.0));
            float vis_1 = 0.0;
            for (int t = 0; t < 3; t++)
            {
                float3 Ot = O + float3(lat * ((((float(t) - 1.0) + jit) * 0.699999988079071044921875) * A.w), ((float(t) - 1.0) * 0.20000000298023223876953125) * B.z);
                float3 O1 = Ot - (fast::normalize(Ot - P) * 3.0);
                float v = 1.0;
                for (int k_9 = 1; k_9 < n_1; k_9++)
                {
                    float3 Q_1 = mix(P1, O1, float3(((float(k_9) - jit2) + 0.5) / float(n_1)));
                    int2 qt = int2(floor(Q_1.xy - float2(Q_1.z)));
                    bool _10179 = all(qt >= int2(0));
                    bool _10187;
                    if (_10179)
                    {
                        _10187 = all(qt < int2(size));
                    }
                    else
                    {
                        _10187 = _10179;
                    }
                    bool on = _10187;
                    if (on)
                    {
                        float4 param_202 = u_gbuf.read(uint2(qt), 0);
                        float3 param_203 = Q_1;
                        _10189 = solid_in(param_202, param_203);
                    }
                    else
                    {
                        float3 param_204 = Q_1;
                        bool _10203 = solid_off_view(param_204, trace_from, hit_foliage, _509, u_roof, u_roofSmplr);
                        _10189 = _10203;
                    }
                    if (_10189)
                    {
                        v = 0.0;
                        break;
                    }
                }
                vis_1 += v;
            }
            vis_1 /= 3.0;
            bool _10224;
            if (win)
            {
                _10224 = B.w < 0.999000012874603271484375;
            }
            else
            {
                _10224 = win;
            }
            if (_10224)
            {
                shut_e += (E * vis_1);
                shut_t += ((E * vis_1) * B.w);
            }
            else
            {
                if (win)
                {
                    win_e += (E * vis_1);
                }
                else
                {
                    light += (((Lout * E) * vis_1) * 3.5);
                }
            }
        }
        float open_lit = 1.0 - exp((-win_e) * 1.60000002384185791015625);
        float all_lit = 1.0 - exp((-(win_e + shut_e)) * 1.60000002384185791015625);
        light += ((Lout * 1.2999999523162841796875) * (open_lit + (((all_lit - open_lit) * shut_t) / fast::max(shut_e, 9.9999997473787516355514526367188e-05))));
    }
    if (view == 4)
    {
        float3 param_205 = light * 0.5;
        float3 param_206 = tonemap(param_205);
        float3 param_207 = to_srgb(param_206);
        out.o_color = show(param_207);
        return out;
    }
    if (water)
    {
        out.o_color = float4(light, 1.0);
        return out;
    }
    if (material == 3)
    {
        light = fast::max(light, float3(0.100000001490116119384765625, 0.0949999988079071044921875, 0.0900000035762786865234375));
    }
    float3 col = ((base * light) + glow) + (sheen * mix(float3(1.0), base * 2.0, float3(0.5)));
    if (snowy > 0.0)
    {
        float l_ = dot(col, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        float over = fast::max(l_ - 0.550000011920928955078125, 0.0);
        float lc_2 = fast::min(l_, 0.550000011920928955078125) + ((0.319999992847442626953125 * over) / (over + 0.319999992847442626953125));
        col = mix(col, col * (lc_2 / fast::max(l_, 9.9999997473787516355514526367188e-05)), float3(snowy));
        col *= mix(1.0, snow_detail, snowy);
    }
    if (peak_snow > 0.0)
    {
        float l_1 = dot(col, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        float over_1 = fast::max(l_1 - 0.550000011920928955078125, 0.0);
        float lc_3 = fast::min(l_1, 0.550000011920928955078125) + ((0.2800000011920928955078125 * over_1) / (over_1 + 0.2800000011920928955078125));
        col = mix(col, col * (lc_3 / fast::max(l_1, 9.9999997473787516355514526367188e-05)), float3(peak_snow));
    }
    col = (col * lip_shade) + glitter;
    col += (((shine * iced) * (1.0 - frost)) * 0.800000011920928955078125);
    bool _10423 = ((((puddle == 0.0) && ground) && (wet > 0.20000000298023223876953125)) && (zl < 3.0)) && (material != 7);
    bool _10427;
    if (_10423)
    {
        _10427 = fx_wet(_509);
    }
    else
    {
        _10427 = _10423;
    }
    if (_10427)
    {
        float tops = smoothstep(0.4199999868869781494140625, 0.62000000476837158203125, dot(albedo, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)));
        float2 param_208 = pos;
        float param_209 = 0.5;
        float2 param_210 = float2(0.0);
        col += (((mirrored_lights(param_208, param_209, param_210, _509, _2242) * 0.02999999932944774627685546875) * tops) * smoothstep(0.20000000298023223876953125, 0.800000011920928955078125, wet));
    }
    bool _10448 = material == 3;
    bool _10452;
    if (_10448)
    {
        _10452 = fx_rim(_509);
    }
    else
    {
        _10452 = _10448;
    }
    if (_10452)
    {
        float3 rim = float3(0.0);
        for (int i_2 = 0; i_2 < min(count, 14); i_2++)
        {
            float4 lp_1 = _2242.lights[3 * i_2];
            float4 lc_4 = _2242.lights[(3 * i_2) + 1];
            float3 d_5 = lp_1.xyz - P;
            float dist_4 = length(d_5);
            if ((dist_4 >= (lp_1.w * 0.60000002384185791015625)) || (dist_4 < 1.0))
            {
                continue;
            }
            float2 ls = (lp_1.xy - float2(lp_1.z)) - pos;
            if (dot(ls, ls) < 1.0)
            {
                continue;
            }
            int2 q_7 = clamp(int2(floor(pos + (fast::normalize(ls) * 1.60000002384185791015625))), int2(0), int2(size) - int2(1));
            float4 gq_3 = u_gbuf.read(uint2(q_7), 0);
            int2 qb = clamp(int2(floor(pos - (fast::normalize(ls) * 2.0))), int2(0), int2(size) - int2(1));
            float4 param_211 = gq_3;
            bool _10548 = (flags_of(param_211) & 16) == 0;
            bool _10559;
            if (_10548)
            {
                float4 param_212 = u_gbuf.read(uint2(qb), 0);
                _10559 = (flags_of(param_212) & 16) != 0;
            }
            else
            {
                _10559 = _10548;
            }
            bool edge = _10559;
            if (!edge)
            {
                continue;
            }
            int param_213 = i_2;
            int2 param_214 = q_7;
            float vis_2 = light_vis_at(param_213, param_214, u_occ0, u_occ0Smplr, u_occ1, u_occ1Smplr, u_occ2, u_occ2Smplr, u_occ3, u_occ3Smplr);
            vis_2 = fast::max(vis_2, 0.5);
            float behind = 0.5 - (0.5 * dot(d_5 / float3(dist_4), float3(0.57735002040863037109375)));
            float param_215 = dist_4;
            float param_216 = lp_1.w;
            rim += (((lc_4.xyz * falloff(param_215, param_216)) * vis_2) * (0.4000000059604644775390625 + (1.2000000476837158203125 * behind)));
        }
        col += (rim * 0.300000011920928955078125);
    }
    int gi = int((u_glass.read(uint2(texel), 0).x * 255.0) + 0.5);
    if (gi != 255)
    {
        float3 ga = u_palette.read(uint2(int2(gi, 0)), 0).xyz;
        float lum_4 = dot(ga, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
        float chroma = fast::max(ga.x, fast::max(ga.y, ga.z)) - fast::min(ga.x, fast::min(ga.y, ga.z));
        float alpha = mix(0.3499999940395355224609375, 0.85000002384185791015625, smoothstep(0.119999997317790985107421875, 0.3499999940395355224609375, chroma));
        alpha = fast::max(alpha, 1.0 - smoothstep(0.07999999821186065673828125, 0.20000000298023223876953125, lum_4));
        alpha = fast::max(alpha, smoothstep(0.800000011920928955078125, 0.949999988079071044921875, lum_4));
        float3 param_217 = ga;
        float3 lin = to_linear(param_217);
        float3 behind_1 = col * mix(float3(1.0), ((lin / float3(fast::max(lum_4, 0.0500000007450580596923828125))) * 0.699999988079071044921875) + float3(0.300000011920928955078125), float3(0.3499999940395355224609375 * (1.0 - alpha)));
        float3 glass = (lin * light) * mix(1.10000002384185791015625, 1.5, smoothstep(0.119999997317790985107421875, 0.3499999940395355224609375, chroma));
        col = mix(behind_1, glass, float3(alpha));
        float spec = smoothstep(0.75, 0.949999988079071044921875, lum_4);
        col += ((((_509.sky.xyz + _509.bounce.xyz) + (light * 0.800000011920928955078125)) * spec) * 0.89999997615814208984375);
    }
    float _10711;
    if (ground)
    {
        _10711 = 0.25 + (0.75 * smoothstep(0.4199999868869781494140625, 0.62000000476837158203125, dot(albedo, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875))));
    }
    else
    {
        _10711 = 1.0;
    }
    float stone_tops = _10711;
    col += (((((_509.sky.xyz * 0.119999997317790985107421875) * mix(1.0, 0.3499999940395355224609375, rain_wet)) * (0.4000000059604644775390625 + (0.60000002384185791015625 * up))) + ((shine * (ground ? 0.800000011920928955078125 : 1.60000002384185791015625)) * stone_tops)) * (soft ? 0.0 : wet));
    col += ((film_shine * wet) * 2.5);
    bool _10753 = _509.env.x > 0.5;
    bool _10757;
    if (_10753)
    {
        _10757 = fx_detail(_509);
    }
    else
    {
        _10757 = _10753;
    }
    if (_10757 && (count > 0))
    {
        float2 param_218 = pos;
        col += crystal_sparkles(param_218, _509, _2242, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, u_occ0, u_occ0Smplr, u_occ1, u_occ1Smplr, u_occ2, u_occ2Smplr, u_occ3, u_occ3Smplr);
    }
    bool _10770 = _509.breath_info.z > 0.5;
    bool _10774;
    if (_10770)
    {
        _10774 = fx_detail(_509);
    }
    else
    {
        _10774 = _10770;
    }
    if (_10774)
    {
        float2 param_219 = pos;
        col += gold_sparkles(param_219, _509, _2242, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, u_occ0, u_occ0Smplr, u_occ1, u_occ1Smplr, u_occ2, u_occ2Smplr, u_occ3, u_occ3Smplr, u_palette, u_paletteSmplr, u_index, u_indexSmplr);
    }
    bool _10784 = _509.weather.x > 0.0;
    bool _10791;
    if (_10784)
    {
        float3 param_220 = P;
        _10791 = !sheltered(param_220, _509, u_roof, u_roofSmplr);
    }
    else
    {
        _10791 = _10784;
    }
    if (_10791)
    {
        float _10796;
        if (ground)
        {
            float3 param_221 = Pw;
            float param_222 = time;
            float param_223 = _509.weather.x;
            _10796 = rain_ripples(param_221, param_222, param_223);
        }
        else
        {
            float _10809;
            if (roof)
            {
                float3 param_224 = Pw;
                float param_225 = time;
                float param_226 = _509.weather.x;
                _10809 = rain_spray(param_224, param_225, param_226);
            }
            else
            {
                _10809 = 0.0;
            }
            _10796 = _10809;
        }
        float splash = _10796;
        col += (((((_509.sky.xyz + _509.bounce.xyz) + (light * 0.4000000059604644775390625)) * 0.60000002384185791015625) * splash) * _509.weather.x);
    }
    out.o_color = float4(col, 1.0);
    return out;
}

)msl";
