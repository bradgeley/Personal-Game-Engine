// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "Engine/Renderer/Shader.h"
#include "VulkanInternal.h"
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// Vulkan Shader
//
// Compiles the same HLSL as D3D11 into SPIR-V with DXC at load time. Vertex inputs are matched to the XML input layout
// by semantic name, read out of the SPIR-V. Pipelines are made by VulkanRenderer, since they also bake in render state.
//
class VulkanShader : public Shader
{
	friend class VulkanRenderer;

protected:

	explicit VulkanShader(ShaderConfig const& config);

public:

	virtual ~VulkanShader() override;

	virtual bool IsValid() override;
	virtual void ReleaseResources() override;
	virtual bool FullCompileFromSource(std::string const& sourceCode) override;

	uint32_t GetUniqueID() const;

protected:

	bool BuildVertexInputs(std::vector<uint32_t> const& vertexSpirv);

protected:

	uint32_t m_uniqueID = 0; // Never reused, so pipelines made for a released shader can't be mistaken for a new one's
	VkShaderModule m_vertexModule = VK_NULL_HANDLE;
	VkShaderModule m_pixelModule = VK_NULL_HANDLE;
	std::vector<VkVertexInputBindingDescription> m_vertexBindings;
	std::vector<VkVertexInputAttributeDescription> m_vertexAttributes;
};

#endif // RENDERER_VULKAN
