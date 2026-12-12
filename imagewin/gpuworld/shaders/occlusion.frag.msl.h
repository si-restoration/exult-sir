// Made from occlusion.frag.spv.h by spv_to_msl.py; don't edit.
#pragma once
const char occlusion_frag_msl[] = R"msl(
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

constant spvUnsafeArray<int, 16> _653 = spvUnsafeArray<int, 16>({ 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 });

struct main0_out
{
    float4 o_color [[color(0)]];
};

struct main0_in
{
    float2 v_uv [[user(locn1)]];
};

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
float3 world_at(thread const int2& texel, thread const float4& g)
{
    float z = g.x * 255.0;
    return float3((float(texel.x) + 0.5) + z, (float(texel.y) + 0.5) + z, z);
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
float terrain_under(thread const float2& p, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float2 c = ((p + _249.env2.zw) / float2(8.0)) - _249.roofs.xy;
    int2 size = roof_size(u_roof, u_roofSmplr);
    float2 i = floor(c);
    bool _405 = any(i < float2(0.0));
    bool _417;
    if (!_405)
    {
        _417 = i.x >= float(size.x - 1);
    }
    else
    {
        _417 = _405;
    }
    bool _428;
    if (!_417)
    {
        _428 = i.y >= float(size.y - 1);
    }
    else
    {
        _428 = _417;
    }
    if (_428)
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
float land_under(thread const float4& g, thread const int2& texel, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float _505;
    if (terrain_raised(u_roof, u_roofSmplr))
    {
        _505 = g.x * 255.0;
    }
    else
    {
        _505 = 0.0;
    }
    float2 param = (float2(texel) + float2(0.5)) + float2(_505);
    return terrain_under(param, _249, u_roof, u_roofSmplr);
}

static inline __attribute__((always_inline))
float2 disc_point(thread const float3& P, constant Frame& _249)
{
    int2 w = int2(floor(P.xy + _249.env2.zw)) & int2(3);
    float i = float(_653[(w.y * 4) + w.x]);
    float a = i * 2.3999631404876708984375;
    return float2(cos(a), sin(a)) * sqrt((i + 0.5) / 16.0);
}

static inline __attribute__((always_inline))
float roof_above(thread const float3& P, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float2 t = floor((P.xy + _249.env2.zw) / float2(8.0)) - _249.roofs.xy;
    int2 size = roof_size(u_roof, u_roofSmplr);
    bool _537 = any(t < float2(0.0));
    bool _547;
    if (!_537)
    {
        _547 = t.x >= float(size.x);
    }
    else
    {
        _547 = _537;
    }
    bool _557;
    if (!_547)
    {
        _557 = t.y >= float(size.y);
    }
    else
    {
        _557 = _547;
    }
    if (_557)
    {
        return 10000.0;
    }
    float2 v = floor((u_roof.read(uint2(int2(t)), 0).xy * 255.0) + float2(0.5));
    float _576;
    if (v.y < 255.0)
    {
        _576 = mod(v.y, 64.0);
    }
    else
    {
        _576 = v.y;
    }
    v.y = _576;
    bool _591 = _249.roofs.w > 0.5;
    bool _601;
    if (_591)
    {
        _601 = P.z >= ((_249.roofs.w * 4.0) - 2.0);
    }
    else
    {
        _601 = _591;
    }
    float _602;
    if (_601)
    {
        _602 = v.y;
    }
    else
    {
        _602 = v.x;
    }
    float r = _602;
    float _614;
    if (r > 254.5)
    {
        _614 = 10000.0;
    }
    else
    {
        _614 = r * 4.0;
    }
    return _614;
}

static inline __attribute__((always_inline))
bool roof_over(thread const float3& P, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr)
{
    float3 param = P;
    return roof_above(param, _249, u_roof, u_roofSmplr) < 1000.0;
}

static inline __attribute__((always_inline))
bool solid_off_view(thread const float3& Q, thread float3& trace_from, thread bool& hit_foliage, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr)
{
    bool _726 = Q.z < 0.0;
    bool _743;
    if (!_726)
    {
        _743 = dot(Q.xy - trace_from.xy, Q.xy - trace_from.xy) < 144.0;
    }
    else
    {
        _743 = _726;
    }
    if (_743)
    {
        return false;
    }
    float2 t = floor((Q.xy + _249.env2.zw) / float2(8.0)) - _249.roofs.xy;
    int2 size = roof_size(u_roof, u_roofSmplr);
    bool _765 = any(t < float2(0.0));
    bool _775;
    if (!_765)
    {
        _775 = t.x >= float(size.x);
    }
    else
    {
        _775 = _765;
    }
    bool _785;
    if (!_775)
    {
        _785 = t.y >= float(size.y);
    }
    else
    {
        _785 = _775;
    }
    if (_785)
    {
        return false;
    }
    float _791;
    if (terrain_raised(u_roof, u_roofSmplr))
    {
        float2 param = Q.xy;
        _791 = terrain_under(param, _249, u_roof, u_roofSmplr);
    }
    else
    {
        _791 = 0.0;
    }
    float land = _791;
    float4 v = u_roof.read(uint2(int2(t)), 0) * 255.0;
    int lift = int(fast::max(Q.z - land, 0.0) / 4.0);
    int bits = int(v.z + 0.5) | (int(v.w + 0.5) << 8);
    bool _827 = lift >= 16;
    bool _836;
    if (!_827)
    {
        _836 = ((bits >> lift) & 1) == 0;
    }
    else
    {
        _836 = _827;
    }
    if (_836)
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
    bool _1111 = (fl & 3) == 0;
    bool _1117;
    if (_1111)
    {
        _1117 = (fl & 16) == 0;
    }
    else
    {
        _1117 = _1111;
    }
    if (_1117)
    {
        float4 param_1 = g;
        bool _1123 = !raised_of(param_1);
        bool _1132;
        if (!_1123)
        {
            _1132 = Q.z > (zfront - 2.0);
        }
        else
        {
            _1132 = _1123;
        }
        return _1132;
    }
    return Q.z > ((g.y * 255.0) - 2.0);
}

static inline __attribute__((always_inline))
int material_of(thread const float4& g)
{
    return int((g.w * 255.0) + 0.5) & 15;
}

static inline __attribute__((always_inline))
bool solid_at(thread const float3& Q, thread bool& from_under_roof, thread bool& trace_off_view, thread float3& trace_from, thread bool& trace_from_person, thread bool& trace_skip_ceiling, thread bool& hit_foliage, thread bool& hit_person, thread float3& hit_surface, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr, texture2d<float> u_ceil, sampler u_ceilSmplr, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_nbuf, sampler u_nbufSmplr)
{
    hit_foliage = false;
    hit_person = false;
    hit_surface = float3(-10000.0);
    float2 sp = Q.xy - float2(Q.z);
    bool _881 = sp.x < 0.0;
    bool _888;
    if (!_881)
    {
        _888 = sp.y < 0.0;
    }
    else
    {
        _888 = _881;
    }
    bool _897;
    if (!_888)
    {
        _897 = sp.x >= _249.tex_size.x;
    }
    else
    {
        _897 = _888;
    }
    bool _906;
    if (!_897)
    {
        _906 = sp.y >= _249.tex_size.y;
    }
    else
    {
        _906 = _897;
    }
    bool offview = _906;
    bool raised_land = terrain_raised(u_roof, u_roofSmplr);
    bool _920;
    if (raised_land)
    {
        float2 param = Q.xy;
        _920 = Q.z < (terrain_under(param, _249, u_roof, u_roofSmplr) - 1.0);
    }
    else
    {
        _920 = raised_land;
    }
    if (_920)
    {
        return true;
    }
    if (from_under_roof)
    {
        float3 param_1 = Q;
        float r = roof_above(param_1, _249, u_roof, u_roofSmplr);
        bool _932 = r < 1000.0;
        bool _940;
        if (_932)
        {
            _940 = Q.z >= (r - 0.5);
        }
        else
        {
            _940 = _932;
        }
        bool _949;
        if (_940)
        {
            _949 = Q.z <= (r + 40.0);
        }
        else
        {
            _949 = _940;
        }
        if (_949)
        {
            return true;
        }
    }
    if (offview)
    {
        bool _962;
        if (trace_off_view)
        {
            float3 param_2 = Q;
            bool _961 = solid_off_view(param_2, trace_from, hit_foliage, _249, u_roof, u_roofSmplr);
            _962 = _961;
        }
        else
        {
            _962 = trace_off_view;
        }
        return _962;
    }
    float4 c = u_ceil.read(uint2(int2(sp)), 0);
    bool _972 = !trace_skip_ceiling;
    bool _980;
    if (_972)
    {
        float4 param_3 = c;
        _980 = (flags_of(param_3) & 4) == 0;
    }
    else
    {
        _980 = _972;
    }
    bool _990;
    if (_980)
    {
        _990 = Q.z < ((c.x * 255.0) + 0.5);
    }
    else
    {
        _990 = _980;
    }
    bool _1000;
    if (_990)
    {
        _1000 = Q.z > ((c.y * 255.0) - 3.0);
    }
    else
    {
        _1000 = _990;
    }
    bool _1016;
    if (_1000)
    {
        bool _1014;
        if (trace_from_person)
        {
            _1014 = trace_from.z > ((c.y * 255.0) - 3.0);
        }
        else
        {
            _1014 = trace_from_person;
        }
        _1016 = !_1014;
    }
    else
    {
        _1016 = _1000;
    }
    if (_1016)
    {
        return true;
    }
    float4 g = u_gbuf.read(uint2(int2(sp)), 0);
    bool _1035;
    if (raised_land)
    {
        float4 param_4 = g;
        _1035 = (flags_of(param_4) & 8) != 0;
    }
    else
    {
        _1035 = raised_land;
    }
    if (_1035)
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
    bool _1071;
    if (hit_foliage)
    {
        _1071 = int((u_nbuf.read(uint2(int2(sp)), 0).w * 255.0) + 0.5) == 12;
    }
    else
    {
        _1071 = hit_foliage;
    }
    if (_1071)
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
bool on_carpet(thread const float3& Q, thread float3& trace_from, constant Scene& _1172)
{
    for (int i = 0; i < 2; i++)
    {
        float4 A = _1172.carpets[2 * i];
        float4 B = _1172.carpets[(2 * i) + 1];
        bool _1647 = B.z > 0.0;
        bool _1656;
        if (_1647)
        {
            _1656 = trace_from.z < (A.z - 0.5);
        }
        else
        {
            _1656 = _1647;
        }
        bool _1671;
        if (_1656)
        {
            _1671 = all(abs(Q.xy - A.xy) < (B.xy + float2(3.0)));
        }
        else
        {
            _1671 = _1656;
        }
        bool _1680;
        if (_1671)
        {
            _1680 = Q.z > (A.z - 2.0);
        }
        else
        {
            _1680 = _1671;
        }
        bool _1690;
        if (_1680)
        {
            _1690 = Q.z < (A.z + 32.0);
        }
        else
        {
            _1690 = _1680;
        }
        if (_1690)
        {
            return true;
        }
    }
    return false;
}

static inline __attribute__((always_inline))
float2 wind_travel(constant Frame& _249)
{
    float t = _249.tex_size.z;
    return float2(0.949999988079071044921875, -0.300000011920928955078125) * ((((2.0 * t) - (17.142856597900390625 * cos(t * 0.070000000298023223876953125))) - (2.6086957454681396484375 * cos((t * 0.23000000417232513427734375) + 1.2999999523162841796875))) + (4.0 * _249.winter.y));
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
float leaf_gaps(thread const float3& Q, constant Frame& _249)
{
    float2 w = Q.xy + _249.env2.zw;
    float2 d = wind_travel(_249) * 0.3499999940395355224609375;
    float2 param = (w * 0.300000011920928955078125) + d;
    float2 param_1 = ((w * 0.800000011920928955078125) - (d * 1.2999999523162841796875)) + float2(7.0);
    float n = (0.64999997615814208984375 * _noise(param)) + (0.3499999940395355224609375 * _noise(param_1));
    return smoothstep(0.60000002384185791015625, 0.7200000286102294921875, n) * 0.85000002384185791015625;
}

static inline __attribute__((always_inline))
float figures_visibility(thread const float3& P, thread const float3& dir, thread const float& dist, thread bool& trace_from_person, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr, constant Scene& _1172)
{
    float vis = 1.0;
    float3 E = P + (dir * dist);
    float t0;
    float t1;
    for (int i = 0; i < int(_249.counts.z + 0.5); i++)
    {
        float4 A = _1172.walkers[2 * i];
        float4 B = _1172.walkers[(2 * i) + 1];
        float h = B.w;
        if ((int(B.z + 0.5) >= 4) || (h <= 0.0))
        {
            continue;
        }
        float r = fast::max(4.5, A.w * 1.7999999523162841796875);
        float2 rel = P.xy - A.xy;
        if (trace_from_person)
        {
            float2 s = (P.xy - float2(P.z)) - (A.xy - float2(A.z));
            bool _1235 = abs(s.x) < ((A.w * 1.7000000476837158203125) + 16.0);
            bool _1244;
            if (_1235)
            {
                _1244 = s.y > ((-h) - 2.0);
            }
            else
            {
                _1244 = _1235;
            }
            bool _1250;
            if (_1244)
            {
                _1250 = s.y < 4.0;
            }
            else
            {
                _1250 = _1244;
            }
            if (_1250)
            {
                continue;
            }
        }
        if (P.z >= (A.z + 4.0))
        {
            float3 param = float3(A.xy, A.z + 1.0);
            float ceiling = roof_above(param, _249, u_roof, u_roofSmplr);
            bool _1274 = ceiling < 1000.0;
            bool _1282;
            if (_1274)
            {
                _1282 = P.z >= (ceiling - 0.5);
            }
            else
            {
                _1282 = _1274;
            }
            if (_1282)
            {
                continue;
            }
        }
        float2 rele = E.xy - A.xy;
        bool _1300 = dot(rele, rele) < ((r + 1.0) * (r + 1.0));
        bool _1309;
        if (_1300)
        {
            _1309 = E.z > (A.z - 1.0);
        }
        else
        {
            _1309 = _1300;
        }
        bool _1320;
        if (_1309)
        {
            _1320 = E.z < ((A.z + h) + 1.0);
        }
        else
        {
            _1320 = _1309;
        }
        if (_1320)
        {
            continue;
        }
        float2 d2 = dir.xy;
        float aa = dot(d2, d2);
        if (aa < 9.9999997473787516355514526367188e-05)
        {
            if (dot(rel, rel) > (r * r))
            {
                continue;
            }
            t0 = 0.0;
            t1 = dist;
        }
        else
        {
            float b = dot(rel, d2);
            float c = dot(rel, rel) - (r * r);
            float disc = (b * b) - (aa * c);
            if (disc <= 0.0)
            {
                continue;
            }
            float s_1 = sqrt(disc);
            t0 = ((-b) - s_1) / aa;
            t1 = ((-b) + s_1) / aa;
        }
        if (abs(dir.z) > 9.9999997473787516355514526367188e-05)
        {
            float za = (A.z - P.z) / dir.z;
            float zb = ((A.z + h) - P.z) / dir.z;
            t0 = fast::max(t0, fast::min(za, zb));
            t1 = fast::min(t1, fast::max(za, zb));
        }
        else
        {
            bool _1431 = P.z < A.z;
            bool _1442;
            if (!_1431)
            {
                _1442 = P.z > (A.z + h);
            }
            else
            {
                _1442 = _1431;
            }
            if (_1442)
            {
                continue;
            }
        }
        t0 = fast::max(t0, 0.0);
        t1 = fast::min(t1, dist);
        if (t0 >= t1)
        {
            continue;
        }
        float tc = fast::clamp((-dot(rel, d2)) / fast::max(aa, 9.9999997473787516355514526367188e-05), t0, t1);
        float2 q = rel + (d2 * tc);
        float zc = P.z + (dir.z * tc);
        float cap = fast::clamp(((A.z + h) - zc) / r, 0.0, 1.0);
        float re = fast::max(r * sqrt(cap * (2.0 - cap)), 0.00999999977648258209228515625);
        vis *= smoothstep(re * 0.699999988079071044921875, re, length(q));
    }
    return vis;
}

static inline __attribute__((always_inline))
float carpets_visibility(thread const float3& P, thread const float3& dir, thread const float& dist, constant Scene& _1172)
{
    float vis = 1.0;
    for (int i = 0; i < 2; i++)
    {
        float4 A = _1172.carpets[2 * i];
        float4 B = _1172.carpets[(2 * i) + 1];
        bool _1538 = B.z <= 0.0;
        bool _1548;
        if (!_1538)
        {
            _1548 = P.z > (A.z - 0.5);
        }
        else
        {
            _1548 = _1538;
        }
        bool _1556;
        if (!_1548)
        {
            _1556 = dir.z < 0.001000000047497451305389404296875;
        }
        else
        {
            _1556 = _1548;
        }
        if (_1556)
        {
            continue;
        }
        float t = (A.z - P.z) / dir.z;
        if (t > dist)
        {
            continue;
        }
        float2 q = abs((P.xy + (dir.xy * t)) - A.xy) - B.xy;
        float edge = length(fast::max(q, float2(0.0))) + fast::min(fast::max(q.x, q.y), 0.0);
        float soft = fast::clamp(1.0 + (0.119999997317790985107421875 * (A.z - P.z)), 1.5, 9.0);
        vis *= smoothstep(-soft, soft, edge);
    }
    return vis;
}

static inline __attribute__((always_inline))
float trace(thread const float3& P, thread const float3& dir, thread const float& dist, thread const float4& skip_xy, thread const float2& skip_z, thread bool& from_under_roof, thread bool& trace_off_view, thread float3& trace_from, thread bool& trace_from_person, thread bool& trace_skip_ceiling, thread bool& hit_foliage, thread bool& hit_person, thread float3& hit_surface, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr, texture2d<float> u_ceil, sampler u_ceilSmplr, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_nbuf, sampler u_nbufSmplr, constant Scene& _1172)
{
    float2 screen_step = dir.xy - float2(dir.z);
    float per_unit = fast::max(abs(screen_step.x), abs(screen_step.y));
    float _1717;
    if (per_unit > 0.25)
    {
        _1717 = 1.0 / per_unit;
    }
    else
    {
        _1717 = 4.0;
    }
    float stepd = _1717;
    int steps = int(fast::min(dist / stepd, 400.0));
    bool _1733 = _249.roofs.z > 0.5;
    bool _1739;
    if (_1733)
    {
        float3 param = P;
        _1739 = roof_over(param, _249, u_roof, u_roofSmplr);
    }
    else
    {
        _1739 = _1733;
    }
    bool _1749;
    if (_1739)
    {
        float3 param_1 = P;
        _1749 = roof_above(param_1, _249, u_roof, u_roofSmplr) > (P.z + 1.0);
    }
    else
    {
        _1749 = _1739;
    }
    from_under_roof = _1749;
    trace_off_view = true;
    trace_from = P;
    float through = 1.0;
    bool leaves = false;
    for (int i = 1; i <= steps; i++)
    {
        float3 Q = P + (dir * (stepd * float(i)));
        bool _1781 = all(abs(Q.xy - skip_xy.xy) < skip_xy.zw);
        bool _1789;
        if (_1781)
        {
            _1789 = Q.z > skip_z.x;
        }
        else
        {
            _1789 = _1781;
        }
        bool _1797;
        if (_1789)
        {
            _1797 = Q.z < skip_z.y;
        }
        else
        {
            _1797 = _1789;
        }
        bool skip = _1797;
        bool _1799 = !skip;
        bool _1805;
        if (_1799)
        {
            float3 param_2 = Q;
            bool _1804 = solid_at(param_2, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr);
            _1805 = _1804;
        }
        else
        {
            _1805 = _1799;
        }
        if (_1805)
        {
            bool _1810 = skip_xy.z > 0.0;
            bool _1825;
            if (_1810)
            {
                _1825 = all(abs(hit_surface.xy - skip_xy.xy) < (skip_xy.zw + float2(3.0)));
            }
            else
            {
                _1825 = _1810;
            }
            bool _1834;
            if (_1825)
            {
                _1834 = hit_surface.z > (skip_z.x + 1.5);
            }
            else
            {
                _1834 = _1825;
            }
            bool _1843;
            if (_1834)
            {
                _1843 = hit_surface.z < (skip_z.y + 1.0);
            }
            else
            {
                _1843 = _1834;
            }
            if (_1843)
            {
                continue;
            }
            bool _1854;
            if (!hit_person)
            {
                float3 param_3 = hit_surface;
                _1854 = on_carpet(param_3, trace_from, _1172);
            }
            else
            {
                _1854 = hit_person;
            }
            if (_1854)
            {
                continue;
            }
            if (hit_foliage)
            {
                if (!leaves)
                {
                    leaves = true;
                    float3 param_4 = Q;
                    through = leaf_gaps(param_4, _249);
                }
                if (through > 0.0)
                {
                    continue;
                }
            }
            trace_off_view = false;
            return 0.0;
        }
    }
    trace_off_view = false;
    float3 param_5 = P;
    float3 param_6 = dir;
    float param_7 = dist;
    float3 param_8 = P;
    float3 param_9 = dir;
    float param_10 = dist;
    return (through * figures_visibility(param_5, param_6, param_7, trace_from_person, _249, u_roof, u_roofSmplr, _1172)) * carpets_visibility(param_8, param_9, param_10, _1172);
}

static inline __attribute__((always_inline))
float trace(thread const float3& P, thread const float3& dir, thread const float& dist, thread bool& from_under_roof, thread bool& trace_off_view, thread float3& trace_from, thread bool& trace_from_person, thread bool& trace_skip_ceiling, thread bool& hit_foliage, thread bool& hit_person, thread float3& hit_surface, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr, texture2d<float> u_ceil, sampler u_ceilSmplr, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_nbuf, sampler u_nbufSmplr, constant Scene& _1172)
{
    float3 param = P;
    float3 param_1 = dir;
    float param_2 = dist;
    float4 param_3 = float4(0.0, 0.0, -1.0, -1.0);
    float2 param_4 = float2(0.0);
    float _1904 = trace(param, param_1, param_2, param_3, param_4, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, _1172);
    return _1904;
}

static inline __attribute__((always_inline))
float contact_shadow(thread const float3& P, thread const float3& N, thread bool& from_under_roof, thread bool& trace_off_view, thread float3& trace_from, thread bool& trace_from_person, thread bool& trace_skip_ceiling, thread bool& hit_foliage, thread bool& hit_person, thread float3& hit_surface, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr, texture2d<float> u_ceil, sampler u_ceilSmplr, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_nbuf, sampler u_nbufSmplr)
{
    bool _1996 = _249.roofs.z > 0.5;
    bool _2002;
    if (_1996)
    {
        float3 param = P;
        _2002 = roof_over(param, _249, u_roof, u_roofSmplr);
    }
    else
    {
        _2002 = _1996;
    }
    bool _2012;
    if (_2002)
    {
        float3 param_1 = P;
        _2012 = roof_above(param_1, _249, u_roof, u_roofSmplr) > (P.z + 1.0);
    }
    else
    {
        _2012 = _2002;
    }
    from_under_roof = _2012;
    if (trace_from_person)
    {
        from_under_roof = false;
    }
    trace_skip_ceiling = trace_from_person;
    float3 _2023;
    if (abs(N.z) < 0.89999997615814208984375)
    {
        _2023 = cross(N, float3(0.0, 0.0, 1.0));
    }
    else
    {
        _2023 = cross(N, float3(1.0, 0.0, 0.0));
    }
    float3 T = fast::normalize(_2023);
    float3 B = cross(N, T);
    float occ = 0.0;
    for (int k = 0; k < 8; k++)
    {
        float a = (float(k) + 0.5) * 0.785398185253143310546875;
        float3 d = fast::normalize(((T * cos(a)) + (B * sin(a))) + (N * 0.5));
        for (int s = 0; s < 4; s++)
        {
            float r = 2.0 + (2.0 * float(s * s));
            float3 param_2 = P + (d * r);
            bool _2089 = solid_at(param_2, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr);
            bool _2096;
            if (_2089)
            {
                _2096 = !(trace_from_person && hit_person);
            }
            else
            {
                _2096 = _2089;
            }
            if (_2096)
            {
                occ += (1.0 - (0.2199999988079071044921875 * float(s)));
                break;
            }
        }
    }
    trace_skip_ceiling = false;
    return fast::clamp(1.0 - ((occ / 8.0) * _249.pass.y), 0.0, 1.0);
}

static inline __attribute__((always_inline))
int light_count(constant Frame& _249)
{
    return int(_249.bounce.w + 0.5);
}

static inline __attribute__((always_inline))
bool light_shadows(thread const float4& lc)
{
    return lc.w >= 0.0;
}

static inline __attribute__((always_inline))
float light_visibility(thread const int& i, thread const float3& P, thread const float2& disc, thread bool& from_under_roof, thread bool& trace_off_view, thread float3& trace_from, thread bool& trace_from_person, thread bool& trace_skip_ceiling, thread bool& hit_foliage, thread bool& hit_person, thread float3& hit_surface, constant Frame& _249, texture2d<float> u_roof, sampler u_roofSmplr, texture2d<float> u_ceil, sampler u_ceilSmplr, texture2d<float> u_gbuf, sampler u_gbufSmplr, texture2d<float> u_nbuf, sampler u_nbufSmplr, constant Scene& _1172, constant Lights& _1918)
{
    if (i >= light_count(_249))
    {
        return 1.0;
    }
    float4 lp = _1918.lights[3 * i];
    float4 own = _1918.lights[(3 * i) + 2];
    float4 param = _1918.lights[(3 * i) + 1];
    if (!light_shadows(param))
    {
        return 1.0;
    }
    float3 d = (lp.xyz + float3(disc * fast::clamp(lp.w * 0.0599999986588954925537109375, 1.5, 4.0), 0.0)) - P;
    float dist = length(d);
    if ((dist >= lp.w) || (dist < 0.001000000047497451305389404296875))
    {
        return 1.0;
    }
    float3 param_1 = P;
    float3 param_2 = d / float3(dist);
    float param_3 = dist;
    float4 param_4 = float4(lp.xy, own.xy);
    float2 param_5 = own.zw;
    float _1991 = trace(param_1, param_2, param_3, param_4, param_5, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, _1172);
    return _1991;
}

fragment main0_out main0(main0_in in [[stage_in]], constant Frame& _249 [[buffer(0)]], constant Lights& _1918 [[buffer(1)]], constant Scene& _1172 [[buffer(2)]], texture2d<float> u_gbuf [[texture(1)]], texture2d<float> u_nbuf [[texture(2)]], texture2d<float> u_ceil [[texture(3)]], texture2d<float> u_roof [[texture(4)]], sampler u_gbufSmplr [[sampler(1)]], sampler u_nbufSmplr [[sampler(2)]], sampler u_ceilSmplr [[sampler(3)]], sampler u_roofSmplr [[sampler(4)]])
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
    int2 texel = int2(floor(in.v_uv * _249.tex_size.xy));
    float4 g = u_gbuf.read(uint2(texel), 0);
    float4 param = g;
    if ((flags_of(param) & 4) != 0)
    {
        out.o_color = float4(1.0);
        return out;
    }
    float4 param_1 = u_nbuf.read(uint2(texel), 0);
    float3 N = normal_of(param_1);
    int2 param_2 = texel;
    float4 param_3 = g;
    float3 P = world_at(param_2, param_3) + (N * 1.0);
    float4 param_4 = g;
    bool _2166 = (flags_of(param_4) & 8) != 0;
    bool _2170;
    if (_2166)
    {
        _2170 = terrain_raised(u_roof, u_roofSmplr);
    }
    else
    {
        _2170 = _2166;
    }
    if (_2170)
    {
        float4 param_5 = g;
        int2 param_6 = texel;
        P.z += (land_under(param_5, param_6, _249, u_roof, u_roofSmplr) - (g.x * 255.0));
    }
    int first = int(_249.pass.x + 0.5);
    float3 param_7 = P;
    float2 disc = disc_point(param_7, _249);
    float4 param_8 = g;
    trace_from_person = (flags_of(param_8) & 16) != 0;
    trace_from = P;
    if (first == 0)
    {
        float3 L = fast::normalize(_249.sun_dir.xyz);
        float3 Lj = fast::normalize(L + float3(disc * 0.02500000037252902984619140625, 0.0));
        bool _2223 = _249.sun_color.w > 0.0;
        bool _2231;
        if (_2223)
        {
            _2231 = dot(N, L) > (-0.20000000298023223876953125);
        }
        else
        {
            _2231 = _2223;
        }
        float _2232;
        if (_2231)
        {
            float3 param_9 = P;
            float3 param_10 = Lj;
            float param_11 = _249.sun_dir.w;
            float _2242 = trace(param_9, param_10, param_11, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, _1172);
            _2232 = _2242;
        }
        else
        {
            _2232 = 1.0;
        }
        float sun = _2232;
        float3 param_12 = P;
        float3 param_13 = N;
        float _2250 = contact_shadow(param_12, param_13, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr);
        float ambient = _2250;
        int param_14 = 0;
        float3 param_15 = P;
        float2 param_16 = disc;
        float _2258 = light_visibility(param_14, param_15, param_16, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, _1172, _1918);
        int param_17 = 1;
        float3 param_18 = P;
        float2 param_19 = disc;
        float _2264 = light_visibility(param_17, param_18, param_19, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, _1172, _1918);
        out.o_color = float4(sun, ambient, _2258, _2264);
    }
    else
    {
        int param_20 = first;
        float3 param_21 = P;
        float2 param_22 = disc;
        float _2273 = light_visibility(param_20, param_21, param_22, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, _1172, _1918);
        int param_23 = first + 1;
        float3 param_24 = P;
        float2 param_25 = disc;
        float _2281 = light_visibility(param_23, param_24, param_25, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, _1172, _1918);
        int param_26 = first + 2;
        float3 param_27 = P;
        float2 param_28 = disc;
        float _2289 = light_visibility(param_26, param_27, param_28, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, _1172, _1918);
        int param_29 = first + 3;
        float3 param_30 = P;
        float2 param_31 = disc;
        float _2297 = light_visibility(param_29, param_30, param_31, from_under_roof, trace_off_view, trace_from, trace_from_person, trace_skip_ceiling, hit_foliage, hit_person, hit_surface, _249, u_roof, u_roofSmplr, u_ceil, u_ceilSmplr, u_gbuf, u_gbufSmplr, u_nbuf, u_nbufSmplr, _1172, _1918);
        out.o_color = float4(_2273, _2281, _2289, _2297);
    }
    return out;
}

)msl";
