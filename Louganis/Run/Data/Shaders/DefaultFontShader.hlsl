// Bradley Christensen - 2022-2026



struct vs_input_t
{
    float3 position : POSITION;
    float4 tint : TINT;
    float2 uvs : UVS;
};

struct v2p_t
{
    float4 position : SV_Position;
    float4 tint : TINT;
    float2 uvs : UVS;
};

cbuffer CameraConstants : register(b2)
{
    float4x4 gameToRender;
    float4x4 worldToCamera;
    float4x4 cameraToClip;
};

cbuffer ModelConstants : register(b3)
{
    float4x4 localToWorld;
    float4 modelTint;
};

cbuffer FontConstants : register(b4)
{
    float4 outlineTint;
    float boldness;
    float antiAliasAmount;
    float outlineThickness;
    float pad;
};

v2p_t VertexMain(vs_input_t input)
{
    v2p_t v2p;

    float4 position = float4(input.position, 1.0);
    position = mul(localToWorld, position);
    position = mul(worldToCamera, position);
    position = mul(gameToRender, position); // after the view matrix: converts camera-space game axes to render axes
    position = mul(cameraToClip, position);

    v2p.position = position;
    v2p.tint = input.tint * modelTint;
    v2p.uvs = input.uvs;

    return v2p;
}


Texture2D<float4> SurfaceColorTexture : register(t0);
SamplerState SurfaceSampler : register(s0);


float4 PixelMain(v2p_t input) : SV_Target0
{
    float2 texCoord = input.uvs;
    float4 surfaceColor = SurfaceColorTexture.Sample(SurfaceSampler, texCoord);
	
    float4 tint = input.tint;
    // The texture's alpha is a soft distance, not coverage: fill below decides coverage, so it doesn't fade the color
    float4 color = tint * float4(surfaceColor.rgb, 1.0);

    float discardThreshold = 1 - (boldness + outlineThickness);
    float outlineThreshold = discardThreshold + outlineThickness;

    float dist = surfaceColor.a;

    float width = max(fwidth(dist), 0.001f);

    float fill = smoothstep(discardThreshold - width, discardThreshold + width, dist);

    float outline = smoothstep(outlineThreshold - width, outlineThreshold + width, dist);

    float4 outlineColor = outlineTint;
    outlineColor.a *= tint.a; // Fades with the text

    float4 finalColor = lerp(outlineColor, color, outline);

    finalColor.a *= fill;
    
    if (finalColor.a <= 0.001f)
    {
        discard;
    }

    return finalColor;
}