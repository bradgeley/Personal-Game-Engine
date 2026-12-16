// Bradley Christensen - 2022-2026
// GLSL ES 3.00 twin of HealthBarShader.hlsl, for the web build. Naming rules are in WebGLShader.h.



//----------------------------------------------------------------------------------------------------------------------
layout(std140) uniform CameraConstants_b2
{
    mat4 gameToRender;
    mat4 worldToCamera;
    mat4 cameraToClip;
};

layout(std140) uniform SpriteSheetConstants_b5
{
    uvec2 spriteLayout; // "layout" in the HLSL, a GLSL keyword
    uvec2 edgePadding;
    uvec2 innerPadding;
    uvec2 textureDims;
};

layout(std140) uniform HealthBarRenderConstants_b6
{
    vec4 backgroundTint;
    vec4 healthTint;
    vec4 fireTint;
    vec4 poisonTint;
    float minIconSize;
    float maxIconSize;
    vec2 padding;
};



#ifdef VERTEX_SHADER
//----------------------------------------------------------------------------------------------------------------------
const vec2 QuadVerts[6] = vec2[6](
    vec2(0.0, 0.0),
    vec2(1.0, 0.0),
    vec2(1.0, 1.0),

    vec2(0.0, 0.0),
    vec2(1.0, 1.0),
    vec2(0.0, 1.0)
);

// Top bit of iconMask: draw the icons but not the bar. Must match s_healthBarHideBarFlag in SRenderHealthBars.cpp.
const uint HIDE_BAR_FLAG = 0x80000000u;



//----------------------------------------------------------------------------------------------------------------------
// Instance data
in vec2 POSITION;
in vec2 DIMENSIONS;
in float HEALTHFRACTION;
in float FIREFRACTION;
in float POISONFRACTION;
in uint ICONMASK;

out vec2 v_uvs;
out float v_healthFraction;
out float v_fireFraction;
out float v_poisonFraction;
flat out int v_isIconVert; // bool varyings aren't allowed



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
void main()
{
    int vertexID = gl_VertexID;
    int localVertexID = vertexID % 6;
    vec4 healthBarCenter = vec4(POSITION, 0.0, 1.0);

    v_healthFraction = HEALTHFRACTION;
    v_fireFraction = FIREFRACTION;
    v_poisonFraction = POISONFRACTION;

    bool hideBar = (ICONMASK & HIDE_BAR_FLAG) != 0u;
    uint iconMask = ICONMASK & ~HIDE_BAR_FLAG;

    vec4 position;
    if (vertexID < 6)
    {
        // Health bar verts
        v_isIconVert = 0;

        if (hideBar)
        {
            // Degenerate, so nothing is drawn (same as unused icon slots below)
            gl_Position = vec4(0.0);
            v_uvs = vec2(0.0);
            return;
        }

        vec2 vertOffset = QuadVerts[localVertexID] - vec2(0.5, 0.5);
        vec2 scaledVertOffset = vertOffset * DIMENSIONS;
        position = healthBarCenter + vec4(scaledVertOffset, 0.0, 0.0);
        v_uvs = QuadVerts[localVertexID];
    }
    else
    {
        // Icon verts
        v_isIconVert = 1;

        int iconIndex = -1;
        int iconSlotIndex = (vertexID / 6) - 1;

        // Calculate Vertex position
        vec2 iconsOrigin = healthBarCenter.xy + vec2(-DIMENSIONS.x * 0.5, DIMENSIONS.y * 0.5);
        float iconSize = clamp(DIMENSIONS.x / 3.0, minIconSize, maxIconSize); // Scales with the bar, within limits
        vec2 iconDimensions = vec2(iconSize, iconSize);
        vec2 iconOffset = vec2(float(iconSlotIndex) * iconDimensions.x, 0.0);

        vec2 iconOrigin = iconsOrigin + iconOffset;
        vec2 iconTopLeft = iconOrigin + vec2(0.0, iconDimensions.y);
        vec2 iconTopRight = iconOrigin + vec2(iconDimensions.x, iconDimensions.y);
        vec2 iconBotRight = iconOrigin + vec2(iconDimensions.x, 0.0);

        int iconsCount = 0;
        for (int i = 0; i < 32; i++)
        {
            if ((iconMask & (1u << uint(i))) != 0u)
            {
                iconsCount++;
                if (iconsCount > iconSlotIndex)
                {
                    iconIndex = i;
                    break;
                }
            }
        }

        if (iconIndex == -1)
        {
            gl_Position = vec4(0.0);
            v_uvs = vec2(0.0);
            return;
        }

        vec4 spriteUVs = ComputeUVs(uint(iconIndex));
        if (localVertexID == 0 || localVertexID == 3)
        {
            v_uvs = spriteUVs.rg;                   // Bot left corner
            position = vec4(iconOrigin, 0.0, 1.0);
        }
        else if (localVertexID == 5)
        {
            v_uvs = vec2(spriteUVs.r, spriteUVs.a); // Top left corner
            position = vec4(iconTopLeft, 0.0, 1.0);
        }
        else if (localVertexID == 2 || localVertexID == 4)
        {
            v_uvs = spriteUVs.ba;                   // Top right corner
            position = vec4(iconTopRight, 0.0, 1.0);
        }
        else
        {
            v_uvs = vec2(spriteUVs.b, spriteUVs.g); // Bot right corner
            position = vec4(iconBotRight, 0.0, 1.0);
        }
    }

    position = worldToCamera * position;
    position = gameToRender * position; // after the view matrix: converts camera-space game axes to render axes
    position = cameraToClip * position;
    position.z = position.z * 2.0 - position.w; // D3D clip depth is 0..w, GL's is -w..w
    gl_Position = position;
}
#endif



#ifdef FRAGMENT_SHADER
//----------------------------------------------------------------------------------------------------------------------
uniform sampler2D IconTexture_t0;

in vec2 v_uvs;
in float v_healthFraction;
in float v_fireFraction;
in float v_poisonFraction;
flat in int v_isIconVert;

out vec4 outColor;

void main()
{
    vec4 finalColor = vec4(0.0);

    if (v_isIconVert != 0)
    {
        finalColor = texture(IconTexture_t0, v_uvs);
    }
    else
    {
        finalColor = backgroundTint;

        if (v_uvs.x < v_healthFraction)
        {
            finalColor = healthTint;

            float fireThreshold = v_fireFraction * v_healthFraction;
            if (v_uvs.x < fireThreshold)
            {
                finalColor = fireTint;
            }

            float poisonThreshold = v_healthFraction - v_poisonFraction * v_healthFraction;
            if (v_uvs.x > poisonThreshold)
            {
                finalColor = poisonTint;
            }
        }
    }

    if (finalColor.a <= 0.001)
    {
        discard;
    }

    outColor = finalColor;
}
#endif
