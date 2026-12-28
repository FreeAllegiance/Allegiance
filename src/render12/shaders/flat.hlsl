// Shapes the CPU has already flattened to screen positions: decals, lines, panes, letters.
// Plain HLSL, so the same source could also be compiled for DirectX 11. Render12.vcxproj lists the variants to compile.

cbuffer PerDraw : register(b0)
{
    float2 targetSize;      // of the target being drawn to right now, in pixels
    float2 positionShift;   // in pixels
    float2 textureShift;    // in texture coordinates
};

struct VertexIn
{
    float4 position : POSITION;     // x and y in pixels, z from 0 to 1, then 1/w
    float4 color    : COLOR0;
    float2 uv       : TEXCOORD0;
};

struct VertexOut
{
    float4 position : SV_Position;
    float4 color    : COLOR0;
    float2 uv       : TEXCOORD0;
};

Texture2D    picture : register(t0);
SamplerState nearest : register(s0);
SamplerState smooth  : register(s1);

// Turns a screen position back into the one it was flattened from, so the card divides by w again and keeps the perspective.
VertexOut FlatVS(VertexIn v)
{
    const float  w     = 1.0f / v.position.w;
    const float2 pixel = v.position.xy + positionShift;

    VertexOut o;
    o.position = float4((pixel.x / targetSize.x * 2.0f - 1.0f) * w,
                        (1.0f - pixel.y / targetSize.y * 2.0f) * w,
                        v.position.z * w,
                        w);
    o.color = v.color;
    o.uv    = v.uv + textureShift;
    return o;
}

float4 ColorPS(VertexOut v) : SV_Target
{
    return v.color;
}

float4 NearestPS(VertexOut v) : SV_Target
{
    return picture.Sample(nearest, v.uv) * v.color;
}

float4 SmoothPS(VertexOut v) : SV_Target
{
    return picture.Sample(smooth, v.uv) * v.color;
}

// A letter sheet has one channel: how solid the letter is there.
float4 LettersPS(VertexOut v) : SV_Target
{
    return float4(v.color.rgb, v.color.a * picture.Sample(nearest, v.uv).r);
}
