// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "Engine/Renderer/InstanceBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
// WebGLInstanceBuffer
//
class WebGLInstanceBuffer : public InstanceBuffer
{
	friend class WebGLRenderer;

public:

	virtual void InitializeInternal(size_t instanceSize, size_t initialInstanceCount) override;
};

#endif // RENDERER_WEBGL
