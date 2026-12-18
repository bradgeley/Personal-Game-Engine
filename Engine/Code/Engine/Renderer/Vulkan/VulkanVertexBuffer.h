// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "Engine/Renderer/VertexBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
// Vulkan Vertex Buffer
//
class VulkanVertexBuffer : public VertexBuffer
{
	friend class VulkanRenderer;

public:

	virtual void InitializeInternal(size_t vertSize, size_t initialVertCount) override;
};

#endif // RENDERER_VULKAN
