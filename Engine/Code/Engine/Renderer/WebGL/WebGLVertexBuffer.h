// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "Engine/Renderer/VertexBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
// WebGLVertexBuffer
//
class WebGLVertexBuffer : public VertexBuffer
{
	friend class WebGLRenderer;

public:

	virtual void InitializeInternal(size_t vertSize, size_t initialVertCount) override;
};

#endif // RENDERER_WEBGL
