// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanRenderer.h"
#include "VulkanConstantBuffer.h"
#include "VulkanInstanceBuffer.h"
#include "VulkanShader.h"
#include "VulkanSwapchain.h"
#include "VulkanTexture.h"
#include "VulkanVertexBuffer.h"
#include "Engine/Core/EngineCommon.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Renderer/RenderTarget.h"
#include "Engine/Renderer/Rgba8.h"
#include <cstring>



//----------------------------------------------------------------------------------------------------------------------
static VkCullModeFlags GetVkCullMode(CullMode cullMode)
{
	switch (cullMode)
	{
		case CullMode::Front:	return VK_CULL_MODE_FRONT_BIT;
		case CullMode::Back:	return VK_CULL_MODE_BACK_BIT;
		default:				return VK_CULL_MODE_NONE;
	}
}



//----------------------------------------------------------------------------------------------------------------------
static VkCompareOp GetVkCompareOp(DepthTest depthTest)
{
	switch (depthTest)
	{
		case DepthTest::Always:			return VK_COMPARE_OP_ALWAYS;
		case DepthTest::Never:			return VK_COMPARE_OP_NEVER;
		case DepthTest::Equal:			return VK_COMPARE_OP_EQUAL;
		case DepthTest::NotEqual:		return VK_COMPARE_OP_NOT_EQUAL;
		case DepthTest::Less:			return VK_COMPARE_OP_LESS;
		case DepthTest::LessOrEqual:	return VK_COMPARE_OP_LESS_OR_EQUAL;
		case DepthTest::Greater:		return VK_COMPARE_OP_GREATER;
		case DepthTest::GreaterOrEqual:	return VK_COMPARE_OP_GREATER_OR_EQUAL;
		default:						break;
	}
	ERROR_AND_DIE("DepthTest not supported.")
}



//----------------------------------------------------------------------------------------------------------------------
// Same factors as D3D11Renderer::CreateBlendState, for color and alpha alike
static void GetVkBlendFactors(BlendMode blendMode, VkBlendFactor& out_src, VkBlendFactor& out_dst)
{
	switch (blendMode)
	{
		case BlendMode::Opaque:
			out_src = VK_BLEND_FACTOR_ONE;
			out_dst = VK_BLEND_FACTOR_ZERO;
			break;
		case BlendMode::Additive:
			out_src = VK_BLEND_FACTOR_ONE;
			out_dst = VK_BLEND_FACTOR_ONE;
			break;
		default:
			out_src = VK_BLEND_FACTOR_SRC_ALPHA;
			out_dst = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
			break;
	}
}



//----------------------------------------------------------------------------------------------------------------------
static uint32_t GetSampleCountBits(VkSampleCountFlagBits samples)
{
	uint32_t bits = 0;
	uint32_t value = (uint32_t) samples;
	while (value > 1)
	{
		value >>= 1;
		++bits;
	}
	return bits;
}



//----------------------------------------------------------------------------------------------------------------------
VulkanRenderer::VulkanRenderer(RendererConfig const& config) : Renderer(config)
{
	for (ConstantBufferID& id : m_boundConstantBuffers)
	{
		id = RendererUtils::InvalidID;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::Shutdown()
{
	if (m_device != VK_NULL_HANDLE)
	{
		vkDeviceWaitIdle(m_device);
	}
	Renderer::Shutdown();
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::BeginFrame()
{
	Renderer::BeginFrame();
	m_isInsideEngineFrame = true;

	if (!m_gpuDrawTimingEnabled)
	{
		m_gpuDrawTimings.clear();
	}
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::EndFrame()
{
	m_isInsideEngineFrame = false; // Before Renderer::EndFrame presents, which is after the last game draw
	Renderer::EndFrame();
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::Present() const
{
	// Present is const on the engine side, but here it ends the frame: submits, presents and moves to the next one
	const_cast<VulkanRenderer*>(this)->PresentInternal();
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::SetGpuDrawTimingEnabled(bool enabled)
{
	#if defined(PERF_WINDOW_TIME_GPU_DRAWS)
		m_gpuDrawTimingEnabled = enabled;
	#else
		UNUSED(enabled);
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
std::vector<GpuDrawTiming> const& VulkanRenderer::GetGpuDrawTimings() const
{
	return m_gpuDrawTimings;
}



//----------------------------------------------------------------------------------------------------------------------
int VulkanRenderer::GetGpuDrawTimingsVersion() const
{
	return m_gpuDrawTimingsVersion;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::ClearScreen(Rgba8 const& tint)
{
	EnsureFrameStarted();
	if (!BeginRenderingIfNeeded())
	{
		return;
	}

	RenderTarget* renderTarget = GetRenderTarget(m_renderingTarget);
	VulkanTexture* backbuffer = dynamic_cast<VulkanTexture*>(GetTexture(renderTarget->m_backbufferTexture));
	IntVec2 const dims = backbuffer->GetDimensions();

	VkClearAttachment attachment = {};
	attachment.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	attachment.colorAttachment = 0;
	tint.GetAsFloats(&attachment.clearValue.color.float32[0]);

	VkClearRect rect = {};
	rect.rect.extent = { (uint32_t) dims.x, (uint32_t) dims.y };
	rect.layerCount = 1;

	vkCmdClearAttachments(GetCommandBuffer(), 1, &attachment, 1, &rect);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::ClearDepth(float depth)
{
	EnsureFrameStarted();
	if (!BeginRenderingIfNeeded())
	{
		return;
	}

	RenderTarget* renderTarget = GetRenderTarget(m_renderingTarget);
	VulkanTexture* backbuffer = dynamic_cast<VulkanTexture*>(GetTexture(renderTarget->m_backbufferTexture));
	IntVec2 const dims = backbuffer->GetDimensions();

	VkClearAttachment attachment = {};
	attachment.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
	attachment.clearValue.depthStencil.depth = depth;

	VkClearRect rect = {};
	rect.rect.extent = { (uint32_t) dims.x, (uint32_t) dims.y };
	rect.layerCount = 1;

	vkCmdClearAttachments(GetCommandBuffer(), 1, &attachment, 1, &rect);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::BindVertexBuffer(VertexBufferID id, int slot) const
{
	VertexBuffer* vbo = GetVertexBuffer(id);
	ASSERT_OR_DIE(vbo, "Binding invalid vertex buffer");

	BindVertexBuffer(*vbo, slot);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::BindVertexBuffer(VertexBuffer& vbo, int slot) const
{
	ASSERT_OR_DIE(slot >= 0 && slot < MAX_VERTEX_BUFFER_SLOTS, "Vertex buffer slot out of range");

	VulkanVertexBuffer* vulkanVbo = dynamic_cast<VulkanVertexBuffer*>(&vbo);
	ASSERT_OR_DIE(vulkanVbo, "Trying to draw non-vulkan vbo.")

	VulkanGPUBuffer* gpuBuffer = dynamic_cast<VulkanGPUBuffer*>(vulkanVbo->m_gpuBuffer);
	ASSERT_OR_DIE(gpuBuffer, "Trying to draw non-vulkan gpu buffer.")

	// Resolved now: the ring memory it lands in is good for the rest of this frame
	VulkanBoundVertexBuffer& bound = m_boundVertexBuffers[slot];
	bound.m_slice = gpuBuffer->GetSliceForDraw();
	bound.m_stride = (VkDeviceSize) vbo.GetStride();
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::BindInstanceBuffer(InstanceBufferID ibo, int slot) const
{
	InstanceBuffer* instanceBuffer = GetInstanceBuffer(ibo);
	ASSERT_OR_DIE(instanceBuffer, "Binding invalid instance buffer");

	BindInstanceBuffer(*instanceBuffer, slot);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::BindInstanceBuffer(InstanceBuffer& ibo, int slot) const
{
	ASSERT_OR_DIE(slot >= 0 && slot < MAX_VERTEX_BUFFER_SLOTS, "Instance buffer slot out of range");

	VulkanInstanceBuffer* vulkanIbo = dynamic_cast<VulkanInstanceBuffer*>(&ibo);
	ASSERT_OR_DIE(vulkanIbo, "Trying to draw null or non-vulkan ibo.");

	VulkanGPUBuffer* gpuBuffer = dynamic_cast<VulkanGPUBuffer*>(vulkanIbo->m_gpuBuffer);
	ASSERT_OR_DIE(gpuBuffer, "Trying to draw non-vulkan gpu buffer.");

	VulkanBoundVertexBuffer& bound = m_boundVertexBuffers[slot];
	bound.m_slice = gpuBuffer->GetSliceForDraw();
	bound.m_stride = (VkDeviceSize) ibo.GetStride();
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::BindConstantBuffer(ConstantBufferID id, int slot) const
{
	ASSERT_OR_DIE(slot >= 0 && slot < VULKAN_MAX_CONSTANT_BUFFER_SLOTS, "Constant buffer slot out of range for Vulkan");
	ASSERT_OR_DIE(dynamic_cast<VulkanConstantBuffer*>(GetConstantBuffer(id)), "Binding invalid constant buffer");

	// Only the ID: the contents change between draws (model constants), so the data is looked up at each draw
	m_boundConstantBuffers[slot] = id;
}



//----------------------------------------------------------------------------------------------------------------------
RenderTargetID VulkanRenderer::MakeSwapchainRenderTarget(void* hwnd, IntVec2 const& resolution)
{
	RenderTarget* renderTarget = new RenderTarget();
	renderTarget->m_renderDimensions = resolution;
	renderTarget->m_backbufferTexture = MakeTexture();
	renderTarget->m_depthBuffer = MakeTexture();
	renderTarget->m_swapchain = MakeSwapchain();

	VulkanSwapchain* swapchain = dynamic_cast<VulkanSwapchain*>(GetSwapchain(renderTarget->m_swapchain));
	ASSERT_OR_DIE(swapchain, "Invalid swapchain");

	VkWin32SurfaceCreateInfoKHR surfaceInfo = { VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR };
	surfaceInfo.hinstance = ::GetModuleHandleA(nullptr);
	surfaceInfo.hwnd = (HWND) hwnd;
	VK_CHECK(vkCreateWin32SurfaceKHR(m_instance, &surfaceInfo, nullptr, &swapchain->m_surface), "Failed to create Vulkan window surface");

	VkBool32 canPresent = VK_FALSE;
	vkGetPhysicalDeviceSurfaceSupportKHR(m_physicalDevice, m_queueFamily, swapchain->m_surface, &canPresent);
	ASSERT_OR_DIE(canPresent, "The Vulkan graphics queue can't present to this window");

	swapchain->Recreate(resolution, m_userSettings.m_vsyncEnabled);

	VulkanTexture* backbuffer = dynamic_cast<VulkanTexture*>(GetTexture(renderTarget->m_backbufferTexture));
	VulkanTexture* depthBuffer = dynamic_cast<VulkanTexture*>(GetTexture(renderTarget->m_depthBuffer));
	ASSERT_OR_DIE(backbuffer, "Invalid backbuffer");
	ASSERT_OR_DIE(depthBuffer, "Invalid depth buffer");

	VkSampleCountFlagBits const samples = GetMsaaSampleCount();
	bool backbufferSuccess = backbuffer->InitAsColorTarget(resolution, samples);
	bool depthBufferSuccess = depthBuffer->InitAsDepthTarget(resolution, samples);
	ASSERT_OR_DIE(backbufferSuccess, "Backbuffer failed to init.");
	ASSERT_OR_DIE(depthBufferSuccess, "Depth buffer failed to init");

	std::unique_lock lock(m_renderTargetsMutex);
	RenderTargetID newID = RequestRenderTargetID();
	m_renderTargets[newID] = renderTarget;
	return newID;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::MSAAChanged()
{
	// Remakes the color and depth images with the new sample count (pipelines are keyed by it, so they follow)
	std::vector<RenderTargetID> renderTargetIDs;
	{
		std::unique_lock lock(m_renderTargetsMutex);
		for (auto& pair : m_renderTargets)
		{
			renderTargetIDs.push_back(pair.first);
		}
	}

	for (RenderTargetID id : renderTargetIDs)
	{
		RenderTarget* renderTarget = GetRenderTarget(id);
		ResizeSwapChainRenderTarget(id, renderTarget->m_renderDimensions);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::BindRenderTarget(RenderTargetID renderTargetID, float letterboxedAspect /*= -1.f*/)
{
	RenderTarget* renderTarget = GetRenderTarget(renderTargetID);
	ASSERT_OR_DIE(renderTarget && renderTarget->m_backbufferTexture != RendererUtils::InvalidID && renderTarget->m_depthBuffer != RendererUtils::InvalidID, "Null render target.");

	if (m_isRendering && m_renderingTarget != renderTargetID)
	{
		EndRenderingIfActive();
	}

	m_currentRenderTarget = renderTargetID;
	m_lastBoundRenderTarget = renderTargetID;

	// Same letterboxing as D3D11Renderer::BindRenderTarget
	IntVec2 renderResolution = renderTarget->m_renderDimensions;
	IntVec2 viewportDimensions = renderResolution;
	float renderTargetAspect = renderResolution.GetAspect();

	if (letterboxedAspect > 0.f)
	{
		if (renderTargetAspect > letterboxedAspect)
		{
			viewportDimensions.x = static_cast<int>(renderResolution.y * letterboxedAspect);
		}
		else
		{
			viewportDimensions.y = static_cast<int>(renderResolution.x / letterboxedAspect);
		}
	}

	float viewportLeft = (renderResolution.x - viewportDimensions.x) * 0.5f;
	float viewportTop = (renderResolution.y - viewportDimensions.y) * 0.5f;

	// Negative height flips Y so clip space matches D3D (Y up), and the shaders and cameras don't change
	m_viewport.x = viewportLeft;
	m_viewport.y = viewportTop + (float) viewportDimensions.y;
	m_viewport.width = (float) viewportDimensions.x;
	m_viewport.height = -(float) viewportDimensions.y;
	m_viewport.minDepth = 0.f;
	m_viewport.maxDepth = 1.f;

	if (m_isRendering)
	{
		ApplyViewport();
	}
	else
	{
		m_isDynamicStateDirty = true;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::ResizeSwapChainRenderTarget(RenderTargetID renderTargetID, IntVec2 const& newSize)
{
	RenderTarget* renderTarget = GetRenderTarget(renderTargetID);
	ASSERT_OR_DIE(renderTarget && renderTarget->m_backbufferTexture != RendererUtils::InvalidID && renderTarget->m_depthBuffer != RendererUtils::InvalidID, "Null render target.");

	VulkanTexture* backbuffer = dynamic_cast<VulkanTexture*>(GetTexture(renderTarget->m_backbufferTexture));
	VulkanTexture* depthBuffer = dynamic_cast<VulkanTexture*>(GetTexture(renderTarget->m_depthBuffer));
	VulkanSwapchain* swapchain = dynamic_cast<VulkanSwapchain*>(GetSwapchain(renderTarget->m_swapchain));
	ASSERT_OR_DIE(backbuffer, "Render target has an invalid backbuffer");
	ASSERT_OR_DIE(depthBuffer, "Render target has an invalid depth buffer");
	ASSERT_OR_DIE(swapchain, "Render target must have a swapchain to call ResizeSwapChainRenderTarget.");

	// The images are about to be replaced, so whatever is drawing into them has to finish first
	EndRenderingIfActive();

	if (newSize.x <= 0 || newSize.y <= 0)
	{
		// Minimized: keep the old images, there's nothing to show until the window comes back
		swapchain->m_needsRecreate = true;
		return;
	}

	renderTarget->m_renderDimensions = newSize;

	VkSampleCountFlagBits const samples = GetMsaaSampleCount();
	bool backbufferSuccess = backbuffer->InitAsColorTarget(newSize, samples);
	bool depthBufferSuccess = depthBuffer->InitAsDepthTarget(newSize, samples);
	ASSERT_OR_DIE(backbufferSuccess && depthBufferSuccess, "Failed to resize render target.");

	swapchain->Recreate(newSize, m_userSettings.m_vsyncEnabled);
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanRenderer::SetFullscreenState(RenderTargetID, bool)
{
	// No exclusive fullscreen: the window covers the monitor (borderless) and the swapchain follows its size
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::Draw(int vertexCount, int vertexOffset /*= 0*/)
{
	Renderer::Draw(vertexCount, vertexOffset);

	if (!PrepareDraw())
	{
		return;
	}

	int timestampIndex = BeginTimedDraw();
	vkCmdDraw(GetCommandBuffer(), (uint32_t) vertexCount, 1, (uint32_t) vertexOffset, 0);
	EndTimedDraw(timestampIndex);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DrawInstanced(int vertexCount, int instanceCount, int vertexOffset /*= 0*/, int instanceOffset /*= 0*/)
{
	Renderer::DrawInstanced(vertexCount, instanceCount, vertexOffset, instanceOffset);

	if (!PrepareDraw())
	{
		return;
	}

	int timestampIndex = BeginTimedDraw();
	vkCmdDraw(GetCommandBuffer(), (uint32_t) vertexCount, (uint32_t) instanceCount, (uint32_t) vertexOffset, (uint32_t) instanceOffset);
	EndTimedDraw(timestampIndex);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::RasterizerStateUpdated()
{
	// Cull and winding are dynamic state; fill mode is part of the pipeline key
	m_isDynamicStateDirty = true;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DepthStencilStateUpdated()
{
	m_isDynamicStateDirty = true;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::BlendModeUpdated()
{
	// Part of the pipeline key, picked up at the next draw
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::SamplerStateUpdated()
{
	m_currentSampler = CreateOrGetSampler(m_settings.m_samplerFilter, m_settings.m_samplerAddressMode);
	ASSERT_OR_DIE(m_currentSampler, "Failed to create or get sampler state");
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::BoundTextureUpdated(int)
{
	// Textures are pushed with the descriptors at each draw
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::BoundShaderUpdated()
{
	// Part of the pipeline key, picked up at the next draw
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::CreateDevice()
{
	PickPhysicalDeviceAndCreateLogicalDevice();

	// One fixed layout for every shader: b0-b11, t0-t7 and s0, at the bindings DXC's register shifts put them
	std::vector<VkDescriptorSetLayoutBinding> bindings;
	for (int slot = 0; slot < VULKAN_MAX_CONSTANT_BUFFER_SLOTS; ++slot)
	{
		VkDescriptorSetLayoutBinding binding = {};
		binding.binding = VULKAN_CONSTANT_BUFFER_BINDING_SHIFT + (uint32_t) slot;
		binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		binding.descriptorCount = 1;
		binding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
		bindings.push_back(binding);
	}
	for (int slot = 0; slot < VULKAN_MAX_TEXTURE_SLOTS; ++slot)
	{
		VkDescriptorSetLayoutBinding binding = {};
		binding.binding = VULKAN_TEXTURE_BINDING_SHIFT + (uint32_t) slot;
		binding.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
		binding.descriptorCount = 1;
		binding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
		bindings.push_back(binding);
	}
	VkDescriptorSetLayoutBinding samplerBinding = {};
	samplerBinding.binding = VULKAN_SAMPLER_BINDING_SHIFT;
	samplerBinding.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
	samplerBinding.descriptorCount = 1;
	samplerBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
	bindings.push_back(samplerBinding);

	VkDescriptorSetLayoutCreateInfo setLayoutInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
	setLayoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR;
	setLayoutInfo.bindingCount = (uint32_t) bindings.size();
	setLayoutInfo.pBindings = bindings.data();
	VK_CHECK(vkCreateDescriptorSetLayout(m_device, &setLayoutInfo, nullptr, &m_descriptorSetLayout), "Failed to create descriptor set layout");

	VkPipelineLayoutCreateInfo pipelineLayoutInfo = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
	pipelineLayoutInfo.setLayoutCount = 1;
	pipelineLayoutInfo.pSetLayouts = &m_descriptorSetLayout;
	VK_CHECK(vkCreatePipelineLayout(m_device, &pipelineLayoutInfo, nullptr, &m_pipelineLayout), "Failed to create pipeline layout");

	// Frames in flight
	for (VulkanFrame& frame : m_frames)
	{
		VkCommandPoolCreateInfo poolInfo = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
		poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
		poolInfo.queueFamilyIndex = m_queueFamily;
		VK_CHECK(vkCreateCommandPool(m_device, &poolInfo, nullptr, &frame.m_commandPool), "Failed to create command pool");

		VkCommandBufferAllocateInfo allocInfo = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
		allocInfo.commandPool = frame.m_commandPool;
		allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
		allocInfo.commandBufferCount = 1;
		VK_CHECK(vkAllocateCommandBuffers(m_device, &allocInfo, &frame.m_commandBuffer), "Failed to allocate command buffer");

		VkFenceCreateInfo fenceInfo = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
		fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT; // So the first wait on it returns
		VK_CHECK(vkCreateFence(m_device, &fenceInfo, nullptr, &frame.m_fence), "Failed to create frame fence");

		VkSemaphoreCreateInfo semaphoreInfo = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
		VK_CHECK(vkCreateSemaphore(m_device, &semaphoreInfo, nullptr, &frame.m_acquireSemaphore), "Failed to create acquire semaphore");

		if (m_supportsTimestamps)
		{
			VkQueryPoolCreateInfo queryInfo = { VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO };
			queryInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
			queryInfo.queryCount = MAX_TIMED_DRAWS * 2;
			VK_CHECK(vkCreateQueryPool(m_device, &queryInfo, nullptr, &frame.m_timestampPool), "Failed to create timestamp query pool");
		}
	}

	// Texture uploads
	VkCommandPoolCreateInfo immediatePoolInfo = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
	immediatePoolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
	immediatePoolInfo.queueFamilyIndex = m_queueFamily;
	VK_CHECK(vkCreateCommandPool(m_device, &immediatePoolInfo, nullptr, &m_immediateCommandPool), "Failed to create upload command pool");

	VkCommandBufferAllocateInfo immediateAllocInfo = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
	immediateAllocInfo.commandPool = m_immediateCommandPool;
	immediateAllocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	immediateAllocInfo.commandBufferCount = 1;
	VK_CHECK(vkAllocateCommandBuffers(m_device, &immediateAllocInfo, &m_immediateCommandBuffer), "Failed to allocate upload command buffer");

	VkFenceCreateInfo immediateFenceInfo = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
	VK_CHECK(vkCreateFence(m_device, &immediateFenceInfo, nullptr, &m_immediateFence), "Failed to create upload fence");

	// What unbound slots read: zeros, like D3D11's null constant buffers and shader resource views
	m_nullUniformBuffer = CreateHostVisibleBuffer(4096, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
	memset(m_nullUniformBuffer.m_mapped, 0, 4096);
	SetObjectName(VK_OBJECT_TYPE_BUFFER, (uint64_t) m_nullUniformBuffer.m_buffer, "Null constant buffer");

	uint8_t const transparentBlack[4] = { 0, 0, 0, 0 };
	m_nullTexture = new VulkanTexture();
	m_nullTexture->m_image = CreateImage(IntVec2(1, 1), VULKAN_COLOR_TARGET_FORMAT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_SAMPLE_COUNT_1_BIT, 1, VK_IMAGE_ASPECT_COLOR_BIT);
	UploadTexturePixels(m_nullTexture->m_image, transparentBlack, sizeof(transparentBlack), IntVec2(1, 1));
	m_nullTexture->m_isSampled = true;
	SetObjectName(VK_OBJECT_TYPE_IMAGE, (uint64_t) m_nullTexture->m_image.m_image, "Null texture");
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::CreateBlendStates()
{
	// Blend state lives in the pipelines; same default as D3D11
	SetBlendMode(BlendMode::Alpha);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::CreateRasterizerState()
{
	// Cull and winding are dynamic state, fill mode is in the pipelines
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DestroyDevice()
{
	if (m_device == VK_NULL_HANDLE)
	{
		return;
	}

	vkDeviceWaitIdle(m_device);

	{
		std::unique_lock lock(m_pipelinesMutex);
		for (auto& pair : m_pipelines)
		{
			vkDestroyPipeline(m_device, pair.second, nullptr);
		}
		m_pipelines.clear();
	}
	m_boundPipeline = VK_NULL_HANDLE;

	delete m_nullTexture; // Queues its image for release below
	m_nullTexture = nullptr;
	DeferReleaseBuffer(m_nullUniformBuffer);
	m_nullUniformBuffer = VulkanBufferAllocation();

	for (VulkanFrame& frame : m_frames)
	{
		for (VulkanRingChunk& chunk : frame.m_ringChunks)
		{
			DeferReleaseBuffer(chunk.m_allocation);
		}
		frame.m_ringChunks.clear();

		vkDestroyQueryPool(m_device, frame.m_timestampPool, nullptr);
		vkDestroySemaphore(m_device, frame.m_acquireSemaphore, nullptr);
		vkDestroyFence(m_device, frame.m_fence, nullptr);
		vkDestroyCommandPool(m_device, frame.m_commandPool, nullptr);
		frame = VulkanFrame();
	}
	m_isFrameStarted = false;
	m_isRendering = false;

	vkDestroyFence(m_device, m_immediateFence, nullptr);
	vkDestroyCommandPool(m_device, m_immediateCommandPool, nullptr);
	m_immediateFence = VK_NULL_HANDLE;
	m_immediateCommandPool = VK_NULL_HANDLE;
	m_immediateCommandBuffer = VK_NULL_HANDLE;

	vkDestroyPipelineLayout(m_device, m_pipelineLayout, nullptr);
	vkDestroyDescriptorSetLayout(m_device, m_descriptorSetLayout, nullptr);
	m_pipelineLayout = VK_NULL_HANDLE;
	m_descriptorSetLayout = VK_NULL_HANDLE;

	ReleaseDeferred(UINT64_MAX);

	vkDestroyDevice(m_device, nullptr);
	m_device = VK_NULL_HANDLE;
	m_queue = VK_NULL_HANDLE;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::EnsureFrameStarted()
{
	if (m_isFrameStarted)
	{
		return;
	}

	VulkanFrame& frame = GetCurrentFrame();
	VK_CHECK(vkWaitForFences(m_device, 1, &frame.m_fence, VK_TRUE, UINT64_MAX), "Failed waiting for a frame in flight");

	// This slot's last frame is done, and every frame before it
	if (frame.m_isTimingPending)
	{
		ReadGpuFrameTimestamps(frame);
	}
	uint64_t const completedFrameSerial = m_frameSerial >= (uint64_t) NUM_FRAMES_IN_FLIGHT ? m_frameSerial - NUM_FRAMES_IN_FLIGHT : 0;
	ReleaseDeferred(completedFrameSerial);

	for (VulkanRingChunk& chunk : frame.m_ringChunks)
	{
		chunk.m_used = 0;
	}

	VK_CHECK(vkResetCommandPool(m_device, frame.m_commandPool, 0), "Failed to reset command pool");

	VkCommandBufferBeginInfo beginInfo = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
	beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	VK_CHECK(vkBeginCommandBuffer(frame.m_commandBuffer, &beginInfo), "Failed to begin command buffer");

	frame.m_timedDrawLabels.clear();
	m_isTimingThisFrame = m_gpuDrawTimingEnabled && frame.m_timestampPool != VK_NULL_HANDLE;
	if (m_isTimingThisFrame)
	{
		// Has to happen outside rendering
		vkCmdResetQueryPool(frame.m_commandBuffer, frame.m_timestampPool, 0, MAX_TIMED_DRAWS * 2);
	}

	// A new command buffer starts with nothing bound
	m_boundPipeline = VK_NULL_HANDLE;
	m_boundPipelineKey = UINT64_MAX;
	m_isDynamicStateDirty = true;
	m_isRendering = false;
	m_isFrameStarted = true;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::PresentInternal()
{
	EnsureFrameStarted();
	EndRenderingIfActive();

	VulkanFrame& frame = GetCurrentFrame();
	VkCommandBuffer commandBuffer = frame.m_commandBuffer;

	// EndFrame presents before unbinding, but present the last target anyway if something unbound it early
	RenderTargetID renderTargetID = m_currentRenderTarget != RendererUtils::InvalidID ? m_currentRenderTarget : m_lastBoundRenderTarget;
	RenderTarget* renderTarget = renderTargetID != RendererUtils::InvalidID ? GetRenderTarget(renderTargetID) : nullptr;
	VulkanTexture* backbuffer = nullptr;
	VulkanSwapchain* swapchain = nullptr;
	if (renderTarget)
	{
		backbuffer = dynamic_cast<VulkanTexture*>(GetTexture(renderTarget->m_backbufferTexture));
		swapchain = dynamic_cast<VulkanSwapchain*>(GetSwapchain(renderTarget->m_swapchain));
	}

	bool const vsync = m_userSettings.m_vsyncEnabled;
	if (swapchain)
	{
		bool shouldRecreate = swapchain->m_needsRecreate || swapchain->m_vsync != vsync;
		if (!swapchain->IsUsable())
		{
			// Minimized: only remake it once the window has a size again
			VkSurfaceCapabilitiesKHR capabilities = {};
			vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_physicalDevice, swapchain->m_surface, &capabilities);
			shouldRecreate = capabilities.currentExtent.width > 0 && capabilities.currentExtent.height > 0;
		}
		if (shouldRecreate)
		{
			swapchain->Recreate(renderTarget->m_renderDimensions, vsync);
		}
	}

	uint32_t imageIndex = 0;
	bool isImageAcquired = false;
	if (swapchain && backbuffer && backbuffer->IsValid() && swapchain->IsUsable())
	{
		VkResult acquireResult = vkAcquireNextImageKHR(m_device, swapchain->m_swapchain, UINT64_MAX, frame.m_acquireSemaphore, VK_NULL_HANDLE, &imageIndex);
		if (acquireResult == VK_SUCCESS || acquireResult == VK_SUBOPTIMAL_KHR)
		{
			isImageAcquired = true;
			swapchain->m_needsRecreate = (acquireResult == VK_SUBOPTIMAL_KHR);
		}
		else if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
		{
			swapchain->m_needsRecreate = true;
		}
		else
		{
			ERROR_AND_DIE(StringUtils::StringF("vkAcquireNextImageKHR failed (VkResult %i)", (int) acquireResult));
		}
	}

	if (isImageAcquired)
	{
		// Copy the frame into the swapchain image, scaling if the window has changed size since the last resize
		VulkanImage& source = backbuffer->GetPresentSource();
		TransitionImage(commandBuffer, source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);

		VkImage target = swapchain->m_images[imageIndex];
		TransitionImageMips(commandBuffer, target, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, 1);

		IntVec2 const sourceDims = backbuffer->GetDimensions();
		VkExtent2D const targetExtent = swapchain->m_extent;

		VkImageBlit region = {};
		region.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		region.srcSubresource.layerCount = 1;
		region.srcOffsets[1] = { sourceDims.x, sourceDims.y, 1 };
		region.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		region.dstSubresource.layerCount = 1;
		region.dstOffsets[1] = { (int32_t) targetExtent.width, (int32_t) targetExtent.height, 1 };

		bool const isSameSize = sourceDims.x == (int) targetExtent.width && sourceDims.y == (int) targetExtent.height;
		VkFilter const filter = isSameSize ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
		vkCmdBlitImage(commandBuffer, source.m_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, filter);

		TransitionImageMips(commandBuffer, target, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, 0, 1);
	}

	VK_CHECK(vkEndCommandBuffer(commandBuffer), "Failed to end command buffer");
	frame.m_isTimingPending = m_isTimingThisFrame && !frame.m_timedDrawLabels.empty();

	VkCommandBufferSubmitInfo commandBufferInfo = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO };
	commandBufferInfo.commandBuffer = commandBuffer;

	VkSemaphoreSubmitInfo waitInfo = { VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO };
	waitInfo.semaphore = frame.m_acquireSemaphore;
	waitInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;

	VkSemaphoreSubmitInfo signalInfo = { VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO };
	signalInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
	if (isImageAcquired)
	{
		signalInfo.semaphore = swapchain->m_renderFinished[imageIndex];
	}

	VkSubmitInfo2 submitInfo = { VK_STRUCTURE_TYPE_SUBMIT_INFO_2 };
	submitInfo.commandBufferInfoCount = 1;
	submitInfo.pCommandBufferInfos = &commandBufferInfo;
	submitInfo.waitSemaphoreInfoCount = isImageAcquired ? 1 : 0;
	submitInfo.pWaitSemaphoreInfos = &waitInfo;
	submitInfo.signalSemaphoreInfoCount = isImageAcquired ? 1 : 0;
	submitInfo.pSignalSemaphoreInfos = &signalInfo;

	{
		std::unique_lock lock(m_queueMutex);
		VK_CHECK(vkResetFences(m_device, 1, &frame.m_fence), "Failed to reset frame fence");
		VK_CHECK(vkQueueSubmit2(m_queue, 1, &submitInfo, frame.m_fence), "Failed to submit frame");

		if (isImageAcquired)
		{
			VkPresentInfoKHR presentInfo = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
			presentInfo.waitSemaphoreCount = 1;
			presentInfo.pWaitSemaphores = &signalInfo.semaphore;
			presentInfo.swapchainCount = 1;
			presentInfo.pSwapchains = &swapchain->m_swapchain;
			presentInfo.pImageIndices = &imageIndex;

			VkResult presentResult = vkQueuePresentKHR(m_queue, &presentInfo);
			if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR)
			{
				swapchain->m_needsRecreate = true;
			}
			else
			{
				ASSERT_OR_DIE(presentResult == VK_SUCCESS, StringUtils::StringF("vkQueuePresentKHR failed (VkResult %i)", (int) presentResult));
			}
		}
	}

	m_isFrameStarted = false;
	++m_frameSerial;

	LogDebugMessages();
}



//----------------------------------------------------------------------------------------------------------------------
VulkanFrame& VulkanRenderer::GetCurrentFrame()
{
	return m_frames[m_frameSerial % NUM_FRAMES_IN_FLIGHT];
}



//----------------------------------------------------------------------------------------------------------------------
VkCommandBuffer VulkanRenderer::GetCommandBuffer()
{
	return GetCurrentFrame().m_commandBuffer;
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanRenderer::BeginRenderingIfNeeded()
{
	if (m_isRendering)
	{
		return true;
	}

	if (m_currentRenderTarget == RendererUtils::InvalidID)
	{
		return false;
	}

	RenderTarget* renderTarget = GetRenderTarget(m_currentRenderTarget);
	if (!renderTarget)
	{
		return false;
	}

	VulkanTexture* backbuffer = dynamic_cast<VulkanTexture*>(GetTexture(renderTarget->m_backbufferTexture));
	VulkanTexture* depthBuffer = dynamic_cast<VulkanTexture*>(GetTexture(renderTarget->m_depthBuffer));
	if (!backbuffer || !depthBuffer || !backbuffer->IsValid() || !depthBuffer->IsValid())
	{
		return false;
	}

	VkCommandBuffer commandBuffer = GetCommandBuffer();
	TransitionImage(commandBuffer, backbuffer->m_image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
	TransitionImage(commandBuffer, backbuffer->m_resolveImage, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
	TransitionImage(commandBuffer, depthBuffer->m_image, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);

	// Load and store: like D3D11, a render target keeps its contents until something clears it
	VkRenderingAttachmentInfo colorAttachment = { VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
	colorAttachment.imageView = backbuffer->m_image.m_view;
	colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
	colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	if (backbuffer->m_resolveImage.m_image != VK_NULL_HANDLE)
	{
		colorAttachment.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
		colorAttachment.resolveImageView = backbuffer->m_resolveImage.m_view;
		colorAttachment.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	}

	VkRenderingAttachmentInfo depthAttachment = { VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
	depthAttachment.imageView = depthBuffer->m_image.m_view;
	depthAttachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
	depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
	depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

	IntVec2 const dims = backbuffer->GetDimensions();
	VkRenderingInfo renderingInfo = { VK_STRUCTURE_TYPE_RENDERING_INFO };
	renderingInfo.renderArea.extent = { (uint32_t) dims.x, (uint32_t) dims.y };
	renderingInfo.layerCount = 1;
	renderingInfo.colorAttachmentCount = 1;
	renderingInfo.pColorAttachments = &colorAttachment;
	renderingInfo.pDepthAttachment = &depthAttachment;

	vkCmdBeginRendering(commandBuffer, &renderingInfo);
	m_isRendering = true;
	m_renderingTarget = m_currentRenderTarget;
	ApplyViewport();
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::EndRenderingIfActive()
{
	if (!m_isRendering)
	{
		return;
	}

	vkCmdEndRendering(GetCommandBuffer());
	m_isRendering = false;
	m_renderingTarget = RendererUtils::InvalidID;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::ApplyViewport()
{
	RenderTarget* renderTarget = GetRenderTarget(m_renderingTarget);
	if (!renderTarget)
	{
		return;
	}

	VulkanTexture* backbuffer = dynamic_cast<VulkanTexture*>(GetTexture(renderTarget->m_backbufferTexture));
	IntVec2 const dims = backbuffer->GetDimensions();

	// No scissor test, like D3D11 here: the scissor is the whole target
	VkRect2D scissor = {};
	scissor.extent = { (uint32_t) dims.x, (uint32_t) dims.y };

	VkCommandBuffer commandBuffer = GetCommandBuffer();
	vkCmdSetViewport(commandBuffer, 0, 1, &m_viewport);
	vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanRenderer::PrepareDraw()
{
	EnsureFrameStarted();
	if (!BeginRenderingIfNeeded())
	{
		return false;
	}

	VulkanShader* shader = dynamic_cast<VulkanShader*>(GetBoundShader());
	if (!shader || !shader->IsValid())
	{
		return false;
	}

	VkCommandBuffer commandBuffer = GetCommandBuffer();

	VkPipeline pipeline = GetOrCreatePipeline(*shader);
	if (pipeline != m_boundPipeline)
	{
		vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
		m_boundPipeline = pipeline;
	}

	if (m_isDynamicStateDirty)
	{
		// Depth stays enabled like D3D11 (it doesn't write depth when disabled); DepthTest::Always turns the test off
		VkFrontFace const frontFace = m_settings.m_winding == Winding::CounterClockwise ? VK_FRONT_FACE_COUNTER_CLOCKWISE : VK_FRONT_FACE_CLOCKWISE;
		vkCmdSetCullMode(commandBuffer, GetVkCullMode(m_settings.m_cullMode));
		vkCmdSetFrontFace(commandBuffer, frontFace);
		vkCmdSetDepthTestEnable(commandBuffer, VK_TRUE);
		vkCmdSetDepthWriteEnable(commandBuffer, m_settings.m_writeDepth ? VK_TRUE : VK_FALSE);
		vkCmdSetDepthCompareOp(commandBuffer, GetVkCompareOp(m_settings.m_depthTest));
		ApplyViewport();
		m_isDynamicStateDirty = false;
	}

	for (VkVertexInputBindingDescription const& binding : shader->m_vertexBindings)
	{
		if (binding.binding >= (uint32_t) MAX_VERTEX_BUFFER_SLOTS)
		{
			return false;
		}

		VulkanBoundVertexBuffer const& bound = m_boundVertexBuffers[binding.binding];
		if (bound.m_slice.m_buffer == VK_NULL_HANDLE)
		{
			return false;
		}

		VkDeviceSize const offset = bound.m_slice.m_offset;
		VkDeviceSize const size = bound.m_slice.m_size;
		VkDeviceSize const stride = bound.m_stride;
		vkCmdBindVertexBuffers2(commandBuffer, binding.binding, 1, &bound.m_slice.m_buffer, &offset, &size, &stride);
	}

	PushDescriptors();
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
VkPipeline VulkanRenderer::GetOrCreatePipeline(VulkanShader const& shader)
{
	VkSampleCountFlagBits const samples = GetMsaaSampleCount();
	bool const isWireframe = m_settings.m_fillMode == FillMode::Wireframe && m_supportsWireframe;

	uint64_t key = (uint64_t) shader.m_uniqueID << 16;
	key |= (uint64_t) m_settings.m_blendMode << 8;
	key |= (uint64_t) (isWireframe ? 1 : 0) << 7;
	key |= (uint64_t) GetSampleCountBits(samples);

	if (key == m_boundPipelineKey && m_boundPipeline != VK_NULL_HANDLE)
	{
		return m_boundPipeline;
	}

	std::unique_lock lock(m_pipelinesMutex);
	auto it = m_pipelines.find(key);
	if (it != m_pipelines.end())
	{
		m_boundPipelineKey = key;
		return it->second;
	}

	VkPipelineShaderStageCreateInfo stages[2] = {};
	stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
	stages[0].module = shader.m_vertexModule;
	stages[0].pName = shader.m_config.m_vertexEntry.c_str();
	stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
	stages[1].module = shader.m_pixelModule;
	stages[1].pName = shader.m_config.m_pixelEntry.c_str();

	VkPipelineVertexInputStateCreateInfo vertexInput = { VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
	vertexInput.vertexBindingDescriptionCount = (uint32_t) shader.m_vertexBindings.size();
	vertexInput.pVertexBindingDescriptions = shader.m_vertexBindings.data();
	vertexInput.vertexAttributeDescriptionCount = (uint32_t) shader.m_vertexAttributes.size();
	vertexInput.pVertexAttributeDescriptions = shader.m_vertexAttributes.data();

	VkPipelineInputAssemblyStateCreateInfo inputAssembly = { VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
	inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

	VkPipelineViewportStateCreateInfo viewportState = { VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
	viewportState.viewportCount = 1;
	viewportState.scissorCount = 1;

	VkPipelineRasterizationStateCreateInfo rasterization = { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
	rasterization.polygonMode = isWireframe ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
	rasterization.lineWidth = 1.f;

	VkPipelineMultisampleStateCreateInfo multisample = { VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
	multisample.rasterizationSamples = samples;

	VkPipelineDepthStencilStateCreateInfo depthStencil = { VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
	depthStencil.depthTestEnable = VK_TRUE;
	depthStencil.depthWriteEnable = VK_TRUE;
	depthStencil.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

	VkBlendFactor srcFactor = VK_BLEND_FACTOR_ONE;
	VkBlendFactor dstFactor = VK_BLEND_FACTOR_ZERO;
	GetVkBlendFactors(m_settings.m_blendMode, srcFactor, dstFactor);

	VkPipelineColorBlendAttachmentState blendAttachment = {};
	blendAttachment.blendEnable = VK_TRUE;
	blendAttachment.srcColorBlendFactor = srcFactor;
	blendAttachment.dstColorBlendFactor = dstFactor;
	blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
	blendAttachment.srcAlphaBlendFactor = srcFactor;
	blendAttachment.dstAlphaBlendFactor = dstFactor;
	blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
	blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

	VkPipelineColorBlendStateCreateInfo colorBlend = { VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
	colorBlend.attachmentCount = 1;
	colorBlend.pAttachments = &blendAttachment;

	VkDynamicState const dynamicStates[] =
	{
		VK_DYNAMIC_STATE_VIEWPORT,
		VK_DYNAMIC_STATE_SCISSOR,
		VK_DYNAMIC_STATE_CULL_MODE,
		VK_DYNAMIC_STATE_FRONT_FACE,
		VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE,
		VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE,
		VK_DYNAMIC_STATE_DEPTH_COMPARE_OP,
		VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE,
	};
	VkPipelineDynamicStateCreateInfo dynamicState = { VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
	dynamicState.dynamicStateCount = (uint32_t) (sizeof(dynamicStates) / sizeof(dynamicStates[0]));
	dynamicState.pDynamicStates = dynamicStates;

	VkFormat const colorFormat = VULKAN_COLOR_TARGET_FORMAT;
	VkPipelineRenderingCreateInfo renderingInfo = { VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO };
	renderingInfo.colorAttachmentCount = 1;
	renderingInfo.pColorAttachmentFormats = &colorFormat;
	renderingInfo.depthAttachmentFormat = VULKAN_DEPTH_TARGET_FORMAT;

	VkGraphicsPipelineCreateInfo pipelineInfo = { VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
	pipelineInfo.pNext = &renderingInfo;
	pipelineInfo.stageCount = 2;
	pipelineInfo.pStages = stages;
	pipelineInfo.pVertexInputState = &vertexInput;
	pipelineInfo.pInputAssemblyState = &inputAssembly;
	pipelineInfo.pViewportState = &viewportState;
	pipelineInfo.pRasterizationState = &rasterization;
	pipelineInfo.pMultisampleState = &multisample;
	pipelineInfo.pDepthStencilState = &depthStencil;
	pipelineInfo.pColorBlendState = &colorBlend;
	pipelineInfo.pDynamicState = &dynamicState;
	pipelineInfo.layout = m_pipelineLayout;

	VkPipeline pipeline = VK_NULL_HANDLE;
	VK_CHECK(vkCreateGraphicsPipelines(m_device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline), StringUtils::StringF("Failed to create pipeline for shader %s", shader.m_config.m_name.ToCStr()).c_str());
	SetObjectName(VK_OBJECT_TYPE_PIPELINE, (uint64_t) pipeline, shader.m_config.m_name.ToCStr());

	m_pipelines[key] = pipeline;
	m_boundPipelineKey = key;
	return pipeline;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::PushDescriptors()
{
	VkDescriptorBufferInfo bufferInfos[VULKAN_MAX_CONSTANT_BUFFER_SLOTS] = {};
	VkDescriptorImageInfo imageInfos[VULKAN_MAX_TEXTURE_SLOTS] = {};
	VkDescriptorImageInfo samplerInfo = {};
	VkWriteDescriptorSet writes[VULKAN_MAX_CONSTANT_BUFFER_SLOTS + VULKAN_MAX_TEXTURE_SLOTS + 1] = {};
	uint32_t numWrites = 0;

	for (int slot = 0; slot < VULKAN_MAX_CONSTANT_BUFFER_SLOTS; ++slot)
	{
		VkDescriptorBufferInfo& bufferInfo = bufferInfos[slot];
		bufferInfo.buffer = m_nullUniformBuffer.m_buffer;
		bufferInfo.offset = 0;
		bufferInfo.range = m_nullUniformBuffer.m_size;

		ConstantBufferID const id = m_boundConstantBuffers[slot];
		if (id != RendererUtils::InvalidID)
		{
			VulkanConstantBuffer* constantBuffer = dynamic_cast<VulkanConstantBuffer*>(GetConstantBuffer(id));
			VulkanGPUBuffer* gpuBuffer = constantBuffer ? dynamic_cast<VulkanGPUBuffer*>(constantBuffer->m_gpuBuffer) : nullptr;
			if (gpuBuffer)
			{
				VulkanBufferSlice const slice = gpuBuffer->GetSliceForDraw();
				if (slice.m_buffer != VK_NULL_HANDLE)
				{
					bufferInfo.buffer = slice.m_buffer;
					bufferInfo.offset = slice.m_offset;
					bufferInfo.range = slice.m_size;
				}
			}
		}

		VkWriteDescriptorSet& write = writes[numWrites++];
		write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		write.dstBinding = VULKAN_CONSTANT_BUFFER_BINDING_SHIFT + (uint32_t) slot;
		write.descriptorCount = 1;
		write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		write.pBufferInfo = &bufferInfo;
	}

	for (int slot = 0; slot < VULKAN_MAX_TEXTURE_SLOTS; ++slot)
	{
		VulkanTexture* texture = m_nullTexture;
		TextureID const id = m_settings.m_boundTextures[slot];
		if (id != RendererUtils::InvalidID)
		{
			VulkanTexture* boundTexture = dynamic_cast<VulkanTexture*>(GetTexture(id));
			if (boundTexture && boundTexture->m_isSampled && boundTexture->IsValid())
			{
				texture = boundTexture;
			}
		}

		VkDescriptorImageInfo& imageInfo = imageInfos[slot];
		imageInfo.imageView = texture->m_image.m_view;
		imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		VkWriteDescriptorSet& write = writes[numWrites++];
		write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		write.dstBinding = VULKAN_TEXTURE_BINDING_SHIFT + (uint32_t) slot;
		write.descriptorCount = 1;
		write.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
		write.pImageInfo = &imageInfo;
	}

	samplerInfo.sampler = m_currentSampler;
	VkWriteDescriptorSet& samplerWrite = writes[numWrites++];
	samplerWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	samplerWrite.dstBinding = VULKAN_SAMPLER_BINDING_SHIFT;
	samplerWrite.descriptorCount = 1;
	samplerWrite.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
	samplerWrite.pImageInfo = &samplerInfo;

	vkCmdPushDescriptorSetKHR(GetCommandBuffer(), VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 0, numWrites, writes);
}



//----------------------------------------------------------------------------------------------------------------------
int VulkanRenderer::BeginTimedDraw()
{
	#if defined(PERF_WINDOW_TIME_GPU_DRAWS)
		if (!m_isTimingThisFrame || !m_isInsideEngineFrame)
		{
			return -1;
		}

		VulkanFrame& frame = GetCurrentFrame();
		if (frame.m_timedDrawLabels.size() >= MAX_TIMED_DRAWS)
		{
			return -1;
		}

		int const startQueryIndex = (int) frame.m_timedDrawLabels.size() * 2;
		frame.m_timedDrawLabels.push_back(GetGpuDrawLabel());
		vkCmdWriteTimestamp2(frame.m_commandBuffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, frame.m_timestampPool, (uint32_t) startQueryIndex);
		return startQueryIndex;
	#else
		return -1;
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::EndTimedDraw(int startQueryIndex)
{
	if (startQueryIndex < 0)
	{
		return;
	}

	VulkanFrame& frame = GetCurrentFrame();
	vkCmdWriteTimestamp2(frame.m_commandBuffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, frame.m_timestampPool, (uint32_t) startQueryIndex + 1);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::ReadGpuFrameTimestamps(VulkanFrame& frame)
{
	frame.m_isTimingPending = false;
	uint32_t const numQueries = (uint32_t) frame.m_timedDrawLabels.size() * 2;
	if (numQueries == 0)
	{
		return;
	}

	// The frame's fence has been waited on, so every result is in
	std::vector<uint64_t> ticks(numQueries);
	VkResult result = vkGetQueryPoolResults(m_device, frame.m_timestampPool, 0, numQueries, ticks.size() * sizeof(uint64_t), ticks.data(), sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
	if (result != VK_SUCCESS)
	{
		return;
	}

	double const secondsPerTick = (double) m_physicalDeviceProperties.limits.timestampPeriod * 1e-9;
	std::vector<GpuDrawTiming> drawTimings;
	drawTimings.reserve(frame.m_timedDrawLabels.size());
	for (size_t drawIndex = 0; drawIndex < frame.m_timedDrawLabels.size(); ++drawIndex)
	{
		uint64_t const startTicks = ticks[drawIndex * 2];
		uint64_t const endTicks = ticks[drawIndex * 2 + 1];
		double const seconds = endTicks >= startTicks ? (double) (endTicks - startTicks) * secondsPerTick : 0.0;
		drawTimings.push_back({ frame.m_timedDrawLabels[drawIndex], seconds });
	}

	m_gpuDrawTimings.swap(drawTimings);
	++m_gpuDrawTimingsVersion;
}



//----------------------------------------------------------------------------------------------------------------------
VkSampleCountFlagBits VulkanRenderer::GetMsaaSampleCount() const
{
	if (!m_userSettings.m_msaaEnabled)
	{
		return VK_SAMPLE_COUNT_1_BIT;
	}

	// The most the GPU does for both color and depth, like D3D11Renderer::GetMaxSupportedMSAASettings
	VkSampleCountFlags const supported = m_physicalDeviceProperties.limits.framebufferColorSampleCounts & m_physicalDeviceProperties.limits.framebufferDepthSampleCounts;
	for (uint32_t samples = VK_SAMPLE_COUNT_64_BIT; samples > VK_SAMPLE_COUNT_1_BIT; samples >>= 1)
	{
		if (supported & samples)
		{
			return (VkSampleCountFlagBits) samples;
		}
	}
	return VK_SAMPLE_COUNT_1_BIT;
}

#endif // RENDERER_VULKAN
