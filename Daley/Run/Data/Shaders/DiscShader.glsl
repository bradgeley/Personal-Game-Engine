// Bradley Christensen - 2022-2026
// GLSL ES 3.00 twin of DiscShader.hlsl, for the web build. Naming rules are in WebGLShader.h.



//----------------------------------------------------------------------------------------------------------------------
layout(std140) uniform CameraConstants_b2
{
    mat4 gameToRender;
    mat4 worldToCamera;
    mat4 cameraToClip;
};

layout(std140) uniform DiscRenderConstants_b5
{
    uint numSides; // must be power of 2 between 4 and 64
};



#ifdef VERTEX_SHADER
//----------------------------------------------------------------------------------------------------------------------
const vec2 UnitCircle64[64] = vec2[64](
    vec2(1.000000, 0.000000),
    vec2(0.995185, 0.098017),
    vec2(0.980785, 0.195090),
    vec2(0.956940, 0.290285),
    vec2(0.923880, 0.382683),
    vec2(0.881921, 0.471397),
    vec2(0.831470, 0.555570),
    vec2(0.773010, 0.634393),
    vec2(0.707107, 0.707107),
    vec2(0.634393, 0.773010),
    vec2(0.555570, 0.831470),
    vec2(0.471397, 0.881921),
    vec2(0.382683, 0.923880),
    vec2(0.290285, 0.956940),
    vec2(0.195090, 0.980785),
    vec2(0.098017, 0.995185),
    vec2(0.000000, 1.000000),
    vec2(-0.098017, 0.995185),
    vec2(-0.195090, 0.980785),
    vec2(-0.290285, 0.956940),
    vec2(-0.382683, 0.923880),
    vec2(-0.471397, 0.881921),
    vec2(-0.555570, 0.831470),
    vec2(-0.634393, 0.773010),
    vec2(-0.707107, 0.707107),
    vec2(-0.773010, 0.634393),
    vec2(-0.831470, 0.555570),
    vec2(-0.881921, 0.471397),
    vec2(-0.923880, 0.382683),
    vec2(-0.956940, 0.290285),
    vec2(-0.980785, 0.195090),
    vec2(-0.995185, 0.098017),
    vec2(-1.000000, 0.000000),
    vec2(-0.995185, -0.098017),
    vec2(-0.980785, -0.195090),
    vec2(-0.956940, -0.290285),
    vec2(-0.923880, -0.382683),
    vec2(-0.881921, -0.471397),
    vec2(-0.831470, -0.555570),
    vec2(-0.773010, -0.634393),
    vec2(-0.707107, -0.707107),
    vec2(-0.634393, -0.773010),
    vec2(-0.555570, -0.831470),
    vec2(-0.471397, -0.881921),
    vec2(-0.382683, -0.923880),
    vec2(-0.290285, -0.956940),
    vec2(-0.195090, -0.980785),
    vec2(-0.098017, -0.995185),
    vec2(0.000000, -1.000000),
    vec2(0.098017, -0.995185),
    vec2(0.195090, -0.980785),
    vec2(0.290285, -0.956940),
    vec2(0.382683, -0.923880),
    vec2(0.471397, -0.881921),
    vec2(0.555570, -0.831470),
    vec2(0.634393, -0.773010),
    vec2(0.707107, -0.707107),
    vec2(0.773010, -0.634393),
    vec2(0.831470, -0.555570),
    vec2(0.881921, -0.471397),
    vec2(0.923880, -0.382683),
    vec2(0.956940, -0.290285),
    vec2(0.980785, -0.195090),
    vec2(0.995185, -0.098017)
);



//----------------------------------------------------------------------------------------------------------------------
// Instance data
in vec3 POSITION;
in float RADIUS;
in vec4 TINT;

out vec4 v_tint;
out vec2 v_uvs;

void main()
{
    vec4 discCenter = vec4(POSITION, 1.0);
    float discRadius = RADIUS;
    uint vertexID = uint(gl_VertexID);

    // Supports power of 2 numSides up to 64
    uint firstVertIndex = (vertexID / 3u) * (64u / numSides);
    uint thirdVertIndex = firstVertIndex + (64u / numSides);
    if (thirdVertIndex >= 64u)
    {
        thirdVertIndex = 0u;
    }

    uint localVertexID = vertexID % 3u;

    vec2 unscaledVertexOffset;
    if (localVertexID == 0u)
    {
        unscaledVertexOffset = UnitCircle64[firstVertIndex];
    }
    else if (localVertexID == 1u)
    {
        unscaledVertexOffset = vec2(0.0, 0.0);
    }
    else // (localVertexID == 2)
    {
        unscaledVertexOffset = UnitCircle64[thirdVertIndex];
    }

    vec4 position = vec4(unscaledVertexOffset, 0.0, 0.0) * discRadius + discCenter;
    position = worldToCamera * position;
    position = gameToRender * position; // after the view matrix: converts camera-space game axes to render axes
    position = cameraToClip * position;

    position.z = position.z * 2.0 - position.w; // D3D clip depth is 0..w, GL's is -w..w
    gl_Position = position;
    v_uvs = unscaledVertexOffset + vec2(0.5, 0.5);
    v_tint = TINT;
}
#endif



#ifdef FRAGMENT_SHADER
//----------------------------------------------------------------------------------------------------------------------
in vec4 v_tint;
in vec2 v_uvs;

out vec4 outColor;

void main()
{
    vec4 finalColor = v_tint;

    if (finalColor.a <= 0.001)
    {
        discard;
    }

    outColor = finalColor;
}
#endif
