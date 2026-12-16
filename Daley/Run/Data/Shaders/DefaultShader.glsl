// Bradley Christensen - 2022-2026
// GLSL ES 3.00 twin of DefaultShader.hlsl, for the web build. Naming rules are in WebGLShader.h.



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
    vec4 finalColor = v_tint * surfaceColor;

    if (finalColor.a <= 0.001)
    {
        discard;
    }

    outColor = finalColor;
}
#endif
