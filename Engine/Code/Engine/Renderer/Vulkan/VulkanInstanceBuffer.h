// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "Engine/Renderer/InstanceBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
// Vulkan Instance Buffer
//
class VulkanInstanceBuffer : public InstanceBuffer
{
	friend class VulkanRenderer;

public:

	virtual void InitializeInternal(size_t instanceSize, size_t initialInstanceCount) override;
};

#endif // RENDERER_VULKAN
