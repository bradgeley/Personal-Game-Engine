// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "Engine/Renderer/Shader.h"
#include <cstdint>
#include <string>



//----------------------------------------------------------------------------------------------------------------------
// WebGLShader
//
// GLSL ES 3.00 twin of a .hlsl shader (same path, .glsl). One file holds both stages:
//
//   #ifdef VERTEX_SHADER ... #endif and #ifdef FRAGMENT_SHADER ... #endif
//
// The version line, the stage's define, and default precisions are added before compiling. ES 3.00 has no
// layout(binding=), so names carry the HLSL register instead:
//   - Vertex inputs are named after their input layout semantic (POSITION, TINT, UVS...), with the semantic index
//     appended when it isn't 0 (TEXCOORD1). Attribute i of the input layout is location i.
//   - Uniform blocks end in _b<register>, e.g. "uniform CameraConstants_b2 { ... };", and bind to that binding point.
//   - Samplers end in _t<register>, e.g. "uniform sampler2D SurfaceColorTexture_t0;", and read that texture unit.
//
class WebGLShader : public Shader
{
	friend class WebGLRenderer;

public:

	explicit WebGLShader(ShaderConfig const& config);

	virtual bool IsValid() override;
	virtual void ReleaseResources() override;
	virtual bool FullCompileFromSource(std::string const& sourceCode) override;

	uint32_t GetOrCompileProgram(); // Compiles on first use on the GL thread

private:

	void CompileAndLink();
	uint32_t CompileStage(uint32_t stageType, char const* stageDefine);
	void BindBlocksAndSamplers();

private:

	std::string m_sourceCode;
	uint32_t m_program = 0;
	bool m_needsCompile = false;
};

#endif // RENDERER_WEBGL
