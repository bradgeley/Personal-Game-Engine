// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "Engine/Renderer/ConstantBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
// WebGLConstantBuffer
//
// A uniform buffer. Bound to the uniform block binding point that matches its HLSL register (b2 -> binding 2).
//
class WebGLConstantBuffer : public ConstantBuffer
{
	friend class WebGLRenderer;

public:

	virtual void Initialize(size_t byteWidth) override;
};

#endif // RENDERER_WEBGL
