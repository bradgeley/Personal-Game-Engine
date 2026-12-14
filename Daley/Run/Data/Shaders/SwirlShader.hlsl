// Bradley Christensen - 2022-2026



//----------------------------------------------------------------------------------------------------------------------
struct VSInput
{
	//------------------------------------------------------
	// Instance Data (0)
	//------------------------------------------------------
	float3	instancePosition	: INSTANCEPOSITION;	// 12 bytes
    float   instanceRotation    : INSTANCEROTATION; // 4 bytes
	//------------------------------------------------------
    float4	instanceTint		: INSTANCETINT;		    // 16 bytes
    float4	instanceOutlineTint	: INSTANCEOUTLINETINT;	// 16 bytes
	//------------------------------------------------------
	float2	instanceDims		: INSTANCEDIMS;	    // 8 bytes
    uint    spriteIndex         : INDEX;            // 4 bytes
    float   indoorLight         : INDOORLIGHT;      // 4 bytes
	//------------------------------------------------------
    float   outdoorLight        : OUTDOORLIGHT;     // 4 bytes
    uint    numFlavors          : NUMFLAVORS;       // 4 bytes
    uint    numSwirls           : NUMSWIRLS;        // 4 bytes
    float   swirlRotation       : SWIRLROTATION;    // 4 bytes
	//------------------------------------------------------
    float2  swirlOffset         : SWIRLOFFSET;      // 8 bytes
    uint4   flavorIndices       : FLAVORINDICES;    // 16 bytes
    //------------------------------------------------------
};



//----------------------------------------------------------------------------------------------------------------------
struct VSOutput
{
    float4  position            : SV_Position;
    float4  tint                : TINT;
    float4  outlineTint         : OUTLINETINT;
    float2  uvs                 : UVS;
    float4  spriteUVs           : SPRITEUVS;
    float   indoorLight         : INDOORLIGHT;
    float   outdoorLight        : OUTDOORLIGHT;
    float   swirlRotation       : SWIRLROTATION;
    float2  swirlOffset         : SWIRLOFFSET;
    uint    numFlavors          : NUMFLAVORS;
    uint    numSwirls           : NUMSWIRLS;
    uint4   flavorIndices       : FLAVORINDICES;
};



//----------------------------------------------------------------------------------------------------------------------
static const float3 QuadVerts[6] =
{
    float3(-0.5f, -0.5f, 0.f),  // Bot Left
    float3(0.5f, -0.5f, 0.f),   // Bot Right
    float3(0.5f, 0.5f, 0.f),    // Top Right

    float3(-0.5f, -0.5f, 0.f),  // Bot Left
    float3(0.5f, 0.5f, 0.f),    // Top Right
    float3(-0.5f, 0.5f, 0.f)    // Top Left
};



//----------------------------------------------------------------------------------------------------------------------
Texture2D<float4> SurfaceColorTexture : register(t0);



//----------------------------------------------------------------------------------------------------------------------
SamplerState SurfaceSampler : register(s0);



//----------------------------------------------------------------------------------------------------------------------
cbuffer CameraConstants : register(b2)
{
	float4x4 gameToRender;
	float4x4 worldToCamera;
	float4x4 cameraToClip;
};



// Model constants are b3 (unused here)



// Font constants are b4 (unused here)



//----------------------------------------------------------------------------------------------------------------------
cbuffer SpriteSheetConstants : register(b5)
{
	//------------------------------------------------------
	uint2	layout			: LAYOUT;			// 8 bytes
	uint2	edgePadding		: EDGEPADDING;		// 8 bytes
	//------------------------------------------------------
	uint2	innerPadding	: INNERPADDING;		// 8 bytes
	uint2	textureDims		: TEXTUREDIMS;		// 8 bytes
	//------------------------------------------------------
};



//----------------------------------------------------------------------------------------------------------------------
cbuffer StaticWorldConstants : register(b6)
{
	//------------------------------------------------------
    float chunkWidth; // 4 bytes
    float tileWidth; // 4 bytes
    int numTilesInRow; // 4 bytes
	//------------------------------------------------------
};



//----------------------------------------------------------------------------------------------------------------------
cbuffer LightingConstants : register(b7)
{
	//------------------------------------------------------
    float4 outdoorLightTint;
	//------------------------------------------------------
    float4 indoorLightTint;
	//------------------------------------------------------
    float4 ambientLightTint;
	//------------------------------------------------------
    float ambientLightIntensity;
	//------------------------------------------------------
    bool isLightingEnabled;
	//------------------------------------------------------
};



//----------------------------------------------------------------------------------------------------------------------
cbuffer FlavorConstants : register(b8)
{
	//------------------------------------------------------
    float4 m_flavorTints[32]; // FLAVORTINTS
	//------------------------------------------------------
};



//----------------------------------------------------------------------------------------------------------------------
float4 ComputeUVs(VSInput vin)
{
    int spriteX = (int) (vin.spriteIndex % layout.x);
    int spriteY = (int) (vin.spriteIndex / layout.x);

    uint2 spriteDims = (textureDims - (edgePadding * 2) - (innerPadding * (layout - int2(1, 1)))) / layout;

    float4 result = float4(0, 0, 0, 0);
    result.r = edgePadding.x + (spriteX * spriteDims.x);
    result.g = edgePadding.y + (spriteY * spriteDims.y);
    result.ba = result.rg + spriteDims;
    
    result.rg /= float2(textureDims);
    result.ba /= float2(textureDims);
    
    float2 center = (result.rg + result.ba) * 0.5f;
    float2 vecToBotLeft = result.rg - center;
    float2 vecToTopRight = result.ba - center;
    vecToBotLeft *= 0.99f;
    vecToTopRight *= 0.99f;
    result.rg = center + vecToBotLeft;
    result.ba = center + vecToTopRight;

    return result;
}


//----------------------------------------------------------------------------------------------------------------------
float3 GetRotatedBy(float3 vec, float degrees)
{
    float vectorLength = length(vec.xy);
    float angleRad = atan2(vec.y, vec.x);
    float angleDegrees = angleRad * (180.f / 3.14159265358979323846f);
    angleDegrees += degrees;
    angleRad = angleDegrees * (3.14159265358979323846f / 180.f);
    float3 result;
    result.x = cos(angleRad) * vectorLength;
    result.y = sin(angleRad) * vectorLength;
    result.z = vec.z;
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
VSOutput VertexMain(VSInput vin, uint vertexID : SV_VertexID, uint instanceID : SV_InstanceID)
{
    float3 pos = QuadVerts[vertexID];               // Local Position
    pos *= float3(vin.instanceDims, 1.f);           // Scale
    pos = GetRotatedBy(pos, vin.instanceRotation);  // Rotate around Z axis
    pos += float3(vin.instancePosition);            // Translate
	
	VSOutput output;
    output.position = float4(pos, 1.f);
    output.position = mul(worldToCamera, output.position);
    output.position = mul(gameToRender, output.position); // after the view matrix: converts camera-space game axes to render axes
    output.position = mul(cameraToClip, output.position);
	
    output.tint = vin.instanceTint;
    output.outlineTint = vin.instanceOutlineTint;
    output.indoorLight = vin.indoorLight;
    output.outdoorLight = vin.outdoorLight;
    output.swirlRotation = vin.swirlRotation;
    output.swirlOffset = vin.swirlOffset;
    output.numFlavors = vin.numFlavors;
    output.numSwirls = vin.numSwirls;
    output.flavorIndices = vin.flavorIndices;
	
    output.spriteUVs = ComputeUVs(vin);
    
    if (vertexID == 0 || vertexID == 3)
    {
		// Bot left corner
        output.uvs = output.spriteUVs.rg;
    }
    else if (vertexID == 5)
    {
		// Top left corner
        output.uvs = float2(output.spriteUVs.r, output.spriteUVs.a);
    }
    else if (vertexID == 2 || vertexID == 4)
    {
		// Top right corner
        output.uvs = output.spriteUVs.ba;
    }
    else // if (vertexID == 1)
    {
		// Bot right corner
        output.uvs = float2(output.spriteUVs.b, output.spriteUVs.g);
    }
	
    return output;
}



//----------------------------------------------------------------------------------------------------------------------
float4 PixelMain(VSOutput input) : SV_Target0
{
    float2 texCoord = input.uvs;
    float4 surfaceColor = SurfaceColorTexture.Sample(SurfaceSampler, texCoord);
    
    float4 finalColor = (input.tint * surfaceColor);
    if (finalColor.r == 0.f && finalColor.g == 0.f && finalColor.b == 0.f && surfaceColor.a == 1.f)
    {
        return finalColor; // Don't change black outlines
    }
    
    if (isLightingEnabled)
    {
        float3 indoorLightContribution = indoorLightTint.rgb * input.indoorLight;
        float3 outdoorLightContribution = outdoorLightTint.rgb * input.outdoorLight;
        //float3 ambientLightContribution = ambientLightTint.rgb * ambientLightIntensity;
	
        float3 totalLightContribution = outdoorLightContribution + indoorLightContribution;
        totalLightContribution = saturate(totalLightContribution);
        
        finalColor *= float4(totalLightContribution, 1);
    }
    
    if (finalColor.a <= 0.001f)
    {
        if (input.outlineTint.a > 0.001f)
        {
            float dx = 1.f / textureDims.x;
            float dy = 1.f / textureDims.y;
        
            // Check left/right/up/down pixels. If at least one is opaque, then this pixel is on the edge of the sprite and should be drawn as outline tint
            if (SurfaceColorTexture.Sample(SurfaceSampler, texCoord + float2(-dx, 0)).a > 0.001f ||
                SurfaceColorTexture.Sample(SurfaceSampler, texCoord + float2(dx, 0)).a > 0.001f ||
                SurfaceColorTexture.Sample(SurfaceSampler, texCoord + float2(0, -dy)).a > 0.001f ||
                SurfaceColorTexture.Sample(SurfaceSampler, texCoord + float2(0, dy)).a > 0.001f)
            {
                finalColor = input.outlineTint;
                return finalColor;
            }
        }
        
        discard;
    }
    
    // Swirl tint

    // No flavors (or swirls) means no regions to divide into, so leave the sprite untinted
    if (input.numFlavors == 0 || input.numSwirls == 0)
    {
        return finalColor;
    }

    // Constants
    uint numRegions = input.numFlavors * input.numSwirls;
    float internalAnglePerRegion = 360.f / float(numRegions);
    
    // Convert UVs to a range of -1 to 1, with (0,0) at the center of the swirl (the center of the sprite, plus the swirl offset)
    float2 uvDims = input.spriteUVs.ba - input.spriteUVs.rg;
    float2 uvCenter = input.spriteUVs.rg + (uvDims * 0.5f) + (uvDims * input.swirlOffset);
    float2 centeredUVs = (input.uvs - uvCenter);
    float2 normalizedUVs = centeredUVs / (uvDims * 0.5f); // Normalize to -1 to 1 range
    float distToCenter = length(normalizedUVs);
    
    float swirlRotationAtDistance = distToCenter * input.swirlRotation;
    float uvAngleDegrees = atan2(normalizedUVs.y, normalizedUVs.x) * (180.f / 3.14159265358979323846f);
    uvAngleDegrees -= swirlRotationAtDistance;
    
    // Wrap angle into [0, 360) so region index math is always non-negative
    uvAngleDegrees = fmod(uvAngleDegrees, 360.f);
    if (uvAngleDegrees < 0.f)
    {
        uvAngleDegrees += 360.f;
    }
    
    float regionIndex = floor(uvAngleDegrees / internalAnglePerRegion);
    uint flavorIndex = uint(regionIndex) % uint(input.numFlavors);
    
    if (flavorIndex == 0)
    {
        float4 flavorTint = m_flavorTints[input.flavorIndices.x];
        finalColor = surfaceColor * flavorTint;
    }
    else if (flavorIndex == 1)
    {
        float4 flavorTint = m_flavorTints[input.flavorIndices.y];
        finalColor = surfaceColor * flavorTint;
    }
    else if (flavorIndex == 2)
    {
        float4 flavorTint = m_flavorTints[input.flavorIndices.z];
        finalColor = surfaceColor * flavorTint;
    }
    else if (flavorIndex == 3)
    {
        float4 flavorTint = m_flavorTints[input.flavorIndices.w];
        finalColor = surfaceColor * flavorTint;
    }
    
	return finalColor;
}