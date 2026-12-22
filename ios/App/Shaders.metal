//
//  Shaders.metal
//  Colditz Escape for iOS
//
//  The 5xBR filter is a port of Hyllian's 5xBR v3.7c (squared) shader, from
//  "Colditz Escape/SHADERS/5XBR.GLSL":
//    Copyright (C) 2011, 2012 Hyllian/Jararaca - sergiogdb@gmail.com
//    Copyright (C) 2012 crazy46guy (GLSL conversion)
//    GNU General Public License, version 2 or later
//

#include <metal_stdlib>
using namespace metal;

struct Vertex {
    float4 position [[position]];
    float2 uv;
};

constant float2 pictureSize = float2(480.0, 272.0);

vertex Vertex pictureVertex(uint id [[vertex_id]])
{
    float2 corner = float2(float(id & 1), float(id >> 1));
    Vertex v;
    v.position = float4(corner.x*2.0 - 1.0, 1.0 - corner.y*2.0, 0.0, 1.0);
    v.uv = corner;
    return v;
}

// Plain bilinear
fragment float4 smoothFragment(Vertex in [[stage_in]], texture2d<float> picture [[texture(0)]])
{
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    return float4(picture.sample(linear, in.uv).rgb, 1.0);
}

// Square pixels, with only their edges blended, so that uneven scale factors don't shimmer
fragment float4 sharpFragment(Vertex in [[stage_in]], texture2d<float> picture [[texture(0)]],
                              constant float2& outputSize [[buffer(0)]])
{
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    float2 scale = max(floor(outputSize / pictureSize), float2(1.0));
    float2 texel = in.uv * pictureSize;
    float2 offset = fract(texel) - 0.5;
    float2 range = 0.5 - 0.5 / scale;
    float2 f = (offset - clamp(offset, -range, range)) * scale + 0.5;
    return float4(picture.sample(linear, (floor(texel) + f) / pictureSize).rgb, 1.0);
}

static float luma(float3 c)
{
    return dot(c, 48.0 * float3(0.299, 0.587, 0.114));
}

static float4 luma4(float3 a, float3 b, float3 c, float3 d)
{
    return float4(luma(a), luma(b), luma(c), luma(d));
}

static float4 diff(float4 a, float4 b)
{
    return abs(a - b);
}

static bool4 isClose(float4 a, float4 b)
{
    return diff(a, b) < float4(15.0);
}

static float4 weighted(float4 a, float4 b, float4 c, float4 d, float4 e, float4 f, float4 g, float4 h)
{
    return diff(a, b) + diff(a, c) + diff(d, e) + diff(d, f) + 4.0 * diff(g, h);
}

fragment float4 xbrFragment(Vertex in [[stage_in]], texture2d<float> picture [[texture(0)]])
{
    float2 texel = in.uv * pictureSize;
    float2 fp = fract(texel);
    int2 at = int2(floor(texel));
    int2 last = int2(pictureSize) - 1;

    #define PIXEL(x, y) picture.read(uint2(clamp(at + int2(x, y), int2(0), last))).rgb
    //     A1 B1 C1
    //  A0  A  B  C C4
    //  D0  D  E  F F4
    //  G0  G  H  I I4
    //     G5 H5 I5
    float3 A1 = PIXEL(-1, -2), B1 = PIXEL(0, -2), C1 = PIXEL(1, -2);
    float3 A  = PIXEL(-1, -1), B  = PIXEL(0, -1), C  = PIXEL(1, -1);
    float3 D  = PIXEL(-1,  0), E  = PIXEL(0,  0), F  = PIXEL(1,  0);
    float3 G  = PIXEL(-1,  1), H  = PIXEL(0,  1), I  = PIXEL(1,  1);
    float3 G5 = PIXEL(-1,  2), H5 = PIXEL(0,  2), I5 = PIXEL(1,  2);
    float3 A0 = PIXEL(-2, -1), D0 = PIXEL(-2, 0), G0 = PIXEL(-2, 1);
    float3 C4 = PIXEL( 2, -1), F4 = PIXEL( 2, 0), I4 = PIXEL( 2, 1);
    #undef PIXEL

    float4 b = luma4(B, D, H, F);
    float4 c = luma4(C, A, G, I);
    float4 e = luma4(E, E, E, E);
    float4 d = b.yzwx;
    float4 f = b.wxyz;
    float4 g = c.zwxy;
    float4 h = b.zwxy;
    float4 i = c.wxyz;

    float4 i4 = luma4(I4, C1, A0, G5);
    float4 i5 = luma4(I5, C4, A1, G0);
    float4 h5 = luma4(H5, F4, B1, D0);
    float4 f4 = h5.yzwx;

    // These inequations define the line below which interpolation occurs
    float4 A_ = float4(1.0, -1.0, -1.0, 1.0);
    bool4 fx     = (A_*fp.y + float4(1.0, 1.0, -1.0, -1.0)*fp.x) > float4(1.5, 0.5, -0.5, 0.5);
    bool4 fxLeft = (A_*fp.y + float4(0.5, 2.0, -0.5, -2.0)*fp.x) > float4(1.0, 1.0, -0.5, 0.0);
    bool4 fxUp   = (A_*fp.y + float4(2.0, 0.5, -2.0, -0.5)*fp.x) > float4(2.0, 0.0, -1.0, 0.5);

    bool4 level1 = (e != f) && (e != h) &&
        ((!isClose(f, b) && !isClose(f, c)) ||
         (!isClose(h, d) && !isClose(h, g)) ||
         (isClose(e, i) && ((!isClose(f, f4) && !isClose(f, i4)) || (!isClose(h, h5) && !isClose(h, i5)))) ||
         isClose(e, g) || isClose(e, c));
    bool4 level2Left = (e != g) && (d != g);
    bool4 level2Up   = (e != c) && (b != c);

    bool4 edge     = (weighted(e, c, g, i, h5, f4, h, f) < weighted(h, d, i5, f, i4, b, e, i)) && level1;
    bool4 edgeLeft = (2.0*diff(f, g) <= diff(h, c)) && level2Left;
    bool4 edgeUp   = (diff(f, g) >= 2.0*diff(h, c)) && level2Up;

    bool4 nc = edge && (fx || (edgeLeft && fxLeft) || (edgeUp && fxUp));
    bool4 px = diff(e, f) <= diff(e, h);

    float3 result = nc.x ? (px.x ? F : H) : nc.y ? (px.y ? B : F) : nc.z ? (px.z ? D : B) : nc.w ? (px.w ? H : D) : E;
    return float4(result, 1.0);
}
