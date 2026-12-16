// Bradley Christensen - 2022-2026
// GLSL ES 3.00 twin of SpriteShader.hlsl, for the web build. Naming rules are in WebGLShader.h.



//----------------------------------------------------------------------------------------------------------------------
layout(std140) uniform CameraConstants_b2
{
    mat4 gameToRender;
    mat4 worldToCamera;
    mat4 cameraToClip;
};

// Model constants are b3 (unused here)
// Font constants are b4 (unused here)

layout(std140) uniform SpriteSheetConstants_b5
{
    uvec2 spriteLayout; // "layout" in the HLSL, a GLSL keyword
    uvec2 edgePadding;
    uvec2 innerPadding;
    uvec2 textureDims;
};

layout(std140) uniform StaticWorldConstants_b6
{
    float chunkWidth;
    float tileWidth;
    int numTilesInRow;
};

layout(std140) uniform LightingConstants_b7
{
    vec4 outdoorLightTint;
    vec4 indoorLightTint;
    vec4 ambientLightTint;
    float ambientLightIntensity;
    uint isLightingEnabled; // bool in the HLSL (4 bytes)
};



#ifdef VERTEX_SHADER
//----------------------------------------------------------------------------------------------------------------------
const vec3 QuadVerts[6] = vec3[6](
    vec3(-0.5, -0.5, 0.0),  // Bot Left
    vec3(0.5, -0.5, 0.0),   // Bot Right
    vec3(0.5, 0.5, 0.0),    // Top Right

    vec3(-0.5, -0.5, 0.0),  // Bot Left
    vec3(0.5, 0.5, 0.0),    // Top Right
    vec3(-0.5, 0.5, 0.0)    // Top Left
);



//----------------------------------------------------------------------------------------------------------------------
// Instance data
in vec3 INSTANCEPOSITION;
in float INSTANCEROTATION;
in vec4 INSTANCETINT;
in vec4 INSTANCEOUTLINETINT;
in vec2 INSTANCEDIMS;
in uint INDEX;
in float INDOORLIGHT;
in float OUTDOORLIGHT;

out vec4 v_tint;
out vec4 v_outlineTint;
out vec2 v_uvs;
out float v_indoorLight;
out float v_outdoorLight;



//----------------------------------------------------------------------------------------------------------------------
vec4 ComputeUVs(uint spriteIndex)
{
    uint spriteX = spriteIndex % spriteLayout.x;
    uint spriteY = spriteIndex / spriteLayout.x;

    uvec2 spriteDims = (textureDims - (edgePadding * 2u) - (innerPadding * (spriteLayout - uvec2(1u, 1u)))) / spriteLayout;

    vec4 result = vec4(0.0);
    result.r = float(edgePadding.x + (spriteX * spriteDims.x));
    result.g = float(edgePadding.y + (spriteY * spriteDims.y));
    result.ba = result.rg + vec2(spriteDims);

    result.rg /= vec2(textureDims);
    result.ba /= vec2(textureDims);

    vec2 center = (result.rg + result.ba) * 0.5;
    vec2 vecToBotLeft = (result.rg - center) * 0.99;
    vec2 vecToTopRight = (result.ba - center) * 0.99;
    result.rg = center + vecToBotLeft;
    result.ba = center + vecToTopRight;

    return result;
}



//----------------------------------------------------------------------------------------------------------------------
vec3 GetRotatedBy(vec3 vec, float degrees)
{
    float vectorLength = length(vec.xy);
    float angleRad = atan(vec.y, vec.x);
    angleRad += radians(degrees);
    return vec3(cos(angleRad) * vectorLength, sin(angleRad) * vectorLength, vec.z);
}



//----------------------------------------------------------------------------------------------------------------------
void main()
{
    int vertexID = gl_VertexID;

    vec3 pos = QuadVerts[vertexID];             // Local Position
    pos *= vec3(INSTANCEDIMS, 1.0);             // Scale
    pos = GetRotatedBy(pos, INSTANCEROTATION);  // Rotate around Z axis
    pos += INSTANCEPOSITION;                    // Translate

    vec4 position = vec4(pos, 1.0);
    position = worldToCamera * position;
    position = gameToRender * position; // after the view matrix: converts camera-space game axes to render axes
    position = cameraToClip * position;
    position.z = position.z * 2.0 - position.w; // D3D clip depth is 0..w, GL's is -w..w
    gl_Position = position;

    v_tint = INSTANCETINT;
    v_outlineTint = INSTANCEOUTLINETINT;
    v_indoorLight = INDOORLIGHT;
    v_outdoorLight = OUTDOORLIGHT;

    vec4 spriteUVs = ComputeUVs(INDEX);
    if (vertexID == 0 || vertexID == 3)
    {
        v_uvs = spriteUVs.rg;               // Bot left corner
    }
    else if (vertexID == 5)
    {
        v_uvs = vec2(spriteUVs.r, spriteUVs.a); // Top left corner
    }
    else if (vertexID == 2 || vertexID == 4)
    {
        v_uvs = spriteUVs.ba;               // Top right corner
    }
    else
    {
        v_uvs = vec2(spriteUVs.b, spriteUVs.g); // Bot right corner
    }
}
#endif



#ifdef FRAGMENT_SHADER
//----------------------------------------------------------------------------------------------------------------------
uniform sampler2D SurfaceColorTexture_t0;

in vec4 v_tint;
in vec4 v_outlineTint;
in vec2 v_uvs;
in float v_indoorLight;
in float v_outdoorLight;

out vec4 outColor;

void main()
{
    vec2 texCoord = v_uvs;
    vec4 surfaceColor = texture(SurfaceColorTexture_t0, texCoord);

    vec4 finalColor = v_tint * surfaceColor;

    if (isLightingEnabled != 0u)
    {
        vec3 indoorLightContribution = indoorLightTint.rgb * v_indoorLight;
        vec3 outdoorLightContribution = outdoorLightTint.rgb * v_outdoorLight;
        vec3 totalLightContribution = clamp(outdoorLightContribution + indoorLightContribution, 0.0, 1.0);
        finalColor *= vec4(totalLightContribution, 1.0);
    }

    if (finalColor.a <= 0.001)
    {
        if (v_outlineTint.a > 0.001)
        {
            float dx = 1.0 / float(textureDims.x);
            float dy = 1.0 / float(textureDims.y);

            // Check left/right/up/down pixels. If at least one is opaque, then this pixel is on the edge of the sprite and should be drawn as outline tint
            if (texture(SurfaceColorTexture_t0, texCoord + vec2(-dx, 0.0)).a > 0.001 ||
                texture(SurfaceColorTexture_t0, texCoord + vec2(dx, 0.0)).a > 0.001 ||
                texture(SurfaceColorTexture_t0, texCoord + vec2(0.0, -dy)).a > 0.001 ||
                texture(SurfaceColorTexture_t0, texCoord + vec2(0.0, dy)).a > 0.001)
            {
                outColor = v_outlineTint;
                return;
            }
        }

        discard;
    }

    outColor = finalColor;
}
#endif
