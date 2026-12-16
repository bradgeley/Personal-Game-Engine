// Bradley Christensen - 2022-2026
// GLSL ES 3.00 twin of WorldShader.hlsl, for the web build. Naming rules are in WebGLShader.h.



//----------------------------------------------------------------------------------------------------------------------
layout(std140) uniform CameraConstants_b2
{
    mat4 gameToRender;
    mat4 worldToCamera;
    mat4 cameraToClip;
};

// Model constants are b3 (unused here)
// Font constants are b4 (unused here)
// Sprite sheet constants are b5 (unused here)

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
in vec3 POSITION;
in vec4 TINT;
in vec2 UVS;
in vec2 LIGHTMAPUVS;

out vec4 v_tint;
centroid out vec2 v_uvs;
out vec2 v_lightmapUVs;

void main()
{
    vec4 position = vec4(POSITION, 1.0);
    position = worldToCamera * position;
    position = gameToRender * position; // after the view matrix: converts camera-space game axes to render axes
    position = cameraToClip * position;
    position.z = position.z * 2.0 - position.w; // D3D clip depth is 0..w, GL's is -w..w
    gl_Position = position;

    v_tint = TINT;
    v_uvs = UVS;
    v_lightmapUVs = LIGHTMAPUVS;
}
#endif



#ifdef FRAGMENT_SHADER
//----------------------------------------------------------------------------------------------------------------------
uniform sampler2D SurfaceColorTexture_t0;
uniform sampler2D WorldLightmapTexture_t1;

const float MAX_TERRAIN_MIP_LEVEL = 1.0;

in vec4 v_tint;
centroid in vec2 v_uvs;
in vec2 v_lightmapUVs;

out vec4 outColor;



//----------------------------------------------------------------------------------------------------------------------
// HLSL's CalculateLevelOfDetail, which GLSL ES 3.00 doesn't have
float CalculateLevelOfDetail(vec2 texCoord)
{
    vec2 texelCoord = texCoord * vec2(textureSize(SurfaceColorTexture_t0, 0));
    vec2 dx = dFdx(texelCoord);
    vec2 dy = dFdy(texelCoord);
    float maxDeltaSquared = max(dot(dx, dx), dot(dy, dy));
    return max(0.5 * log2(maxDeltaSquared), 0.0);
}



//----------------------------------------------------------------------------------------------------------------------
void main()
{
    vec2 texCoord = v_uvs;

    // Sprites in the terrain sheet are 18 texels wide, so mip 1 (9 texels) is the last one where they don't blend into their neighbors
    float mipLevel = min(CalculateLevelOfDetail(texCoord), MAX_TERRAIN_MIP_LEVEL);
    vec4 surfaceColor = textureLod(SurfaceColorTexture_t0, texCoord, mipLevel);
    vec4 lightmapValue = texture(WorldLightmapTexture_t1, v_lightmapUVs);

    vec4 finalColor = v_tint * surfaceColor;

    if (isLightingEnabled != 0u)
    {
        float indoorLightingBrightness = lightmapValue.x;
        vec3 indoorLightContribution = indoorLightTint.rgb * indoorLightingBrightness;

        float outdoorLightingBrightness = lightmapValue.g;
        vec3 outdoorLightContribution = outdoorLightTint.rgb * outdoorLightingBrightness;

        vec3 totalLightContribution = clamp(outdoorLightContribution + indoorLightContribution, 0.0, 1.0);
        finalColor *= vec4(totalLightContribution, 1.0);
    }

    if (finalColor.a <= 0.001)
    {
        discard;
    }

    outColor = finalColor;
}
#endif
