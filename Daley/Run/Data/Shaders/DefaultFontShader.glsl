// Bradley Christensen - 2022-2026
// GLSL ES 3.00 twin of DefaultFontShader.hlsl, for the web build. Naming rules are in WebGLShader.h.



//----------------------------------------------------------------------------------------------------------------------
layout(std140) uniform CameraConstants_b2
{
    mat4 gameToRender;
    mat4 worldToCamera;
    mat4 cameraToClip;
};

layout(std140) uniform ModelConstants_b3
{
    mat4 localToWorld;
    vec4 modelTint;
};

layout(std140) uniform FontConstants_b4
{
    vec4 outlineTint;
    float boldness;
    float antiAliasAmount;
    float outlineThickness;
    float pad;
};



#ifdef VERTEX_SHADER
//----------------------------------------------------------------------------------------------------------------------
in vec3 POSITION;
in vec4 TINT;
in vec2 UVS;

out vec4 v_tint;
out vec2 v_uvs;

void main()
{
    vec4 position = vec4(POSITION, 1.0);
    position = localToWorld * position;
    position = worldToCamera * position;
    position = gameToRender * position; // after the view matrix: converts camera-space game axes to render axes
    position = cameraToClip * position;

    position.z = position.z * 2.0 - position.w; // D3D clip depth is 0..w, GL's is -w..w
    gl_Position = position;
    v_tint = TINT * modelTint;
    v_uvs = UVS;
}
#endif



#ifdef FRAGMENT_SHADER
//----------------------------------------------------------------------------------------------------------------------
uniform sampler2D SurfaceColorTexture_t0;

in vec4 v_tint;
in vec2 v_uvs;

out vec4 outColor;

void main()
{
    vec4 surfaceColor = texture(SurfaceColorTexture_t0, v_uvs);
    // The texture's alpha is a soft distance, not coverage: fill below decides coverage, so it doesn't fade the color
    vec4 color = v_tint * vec4(surfaceColor.rgb, 1.0);

    float discardThreshold = 1.0 - (boldness + outlineThickness);
    float outlineThreshold = discardThreshold + outlineThickness;

    float dist = surfaceColor.a;
    float width = max(fwidth(dist), 0.001);
    float fill = smoothstep(discardThreshold - width, discardThreshold + width, dist);
    float outline = smoothstep(outlineThreshold - width, outlineThreshold + width, dist);

    vec4 outlineColor = outlineTint;
    outlineColor.a *= v_tint.a; // Fades with the text

    vec4 finalColor = mix(outlineColor, color, outline);
    finalColor.a *= fill;

    if (finalColor.a <= 0.001)
    {
        discard;
    }

    outColor = finalColor;
}
#endif
