// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "Engine/Renderer/ConstantBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
// Vulkan Constant Buffer
//
class VulkanConstantBuffer : public ConstantBuffer
{
	friend class VulkanRenderer;

public:

	virtual void Initialize(size_t byteWidth) override;
};

#endif // RENDERER_VULKAN
