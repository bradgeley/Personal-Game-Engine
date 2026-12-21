// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "Engine/Renderer/Renderer.h"
#include "VulkanGPUBuffer.h"
#include "VulkanInternal.h"
#include "VulkanTexture.h"
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>



class VulkanShader;
class VulkanSwapchain;



//----------------------------------------------------------------------------------------------------------------------
// Part of one frame's upload ring: buffer writes land here and are reused once the GPU finishes that frame
struct VulkanRingChunk
{
	VulkanBufferAllocation	m_allocation;
	VkDeviceSize			m_used = 0;
};



//----------------------------------------------------------------------------------------------------------------------
// Everything one frame in flight owns
struct VulkanFrame
{
	VkCommandPool					m_commandPool		= VK_NULL_HANDLE;
	VkCommandBuffer					m_commandBuffer		= VK_NULL_HANDLE;
	VkFence							m_fence				= VK_NULL_HANDLE;	// Signaled when the GPU finishes this frame
	VkSemaphore						m_acquireSemaphore	= VK_NULL_HANDLE;
	std::vector<VulkanRingChunk>	m_ringChunks;

	// GPU draw timing: two timestamps per draw, read back the next time this frame comes around
	VkQueryPool						m_timestampPool		= VK_NULL_HANDLE;
	std::vector<Name>				m_timedDrawLabels;
	bool							m_isTimingPending	= false;
};



//----------------------------------------------------------------------------------------------------------------------
// A GPU object to destroy once the frame that might still use it is done
struct VulkanDeferredRelease
{
	uint64_t		m_frameSerial	= 0;
	VkBuffer		m_buffer		= VK_NULL_HANDLE;
	VkImage			m_image			= VK_NULL_HANDLE;
	VkImageView		m_imageView		= VK_NULL_HANDLE;
	VkDeviceMemory	m_memory		= VK_NULL_HANDLE;
	VkPipeline		m_pipeline		= VK_NULL_HANDLE;
	VkShaderModule	m_shaderModule	= VK_NULL_HANDLE;
};



//----------------------------------------------------------------------------------------------------------------------
struct VulkanBoundVertexBuffer
{
	VulkanBufferSlice	m_slice;
	VkDeviceSize		m_stride = 0;
};



//----------------------------------------------------------------------------------------------------------------------
// A validation layer message waiting to go to the dev console (the callback can run on any thread)
struct VulkanDebugMessage
{
	bool		m_isError = false;
	std::string	m_text;
};



//----------------------------------------------------------------------------------------------------------------------
// Vulkan Renderer
//
// Same engine-facing behaviour as D3D11Renderer. Frames are recorded into one command buffer each, two in flight.
// State set through the Renderer API only marks things dirty; the pipeline, dynamic state, vertex buffers and push
// descriptors are worked out at draw time. Drawing happens into the render target's own color and depth images, which
// are blitted to the swapchain when presenting.
//
class VulkanRenderer : public Renderer
{
public:

	explicit VulkanRenderer(RendererConfig const& config);
	static VulkanRenderer* Get();

	// True if vulkan-1.dll, a Vulkan 1.3 GPU that can present to a window, and dxcompiler.dll are all there
	static bool IsSupported();
	static char const* GetUnsupportedReason(); // nullptr when IsSupported
	static void* GetDxcCreateInstanceFunction();

	virtual void Shutdown() override;
	virtual void BeginFrame() override;
	virtual void EndFrame() override;
	virtual void Present() const override;
	virtual RendererBackend GetBackend() const override { return RendererBackend::Vulkan; }

	virtual void SetGpuDrawTimingEnabled(bool enabled) override;
	virtual std::vector<GpuDrawTiming> const& GetGpuDrawTimings() const override;
	virtual int GetGpuDrawTimingsVersion() const override;

	virtual void ClearScreen(Rgba8 const& tint) override;
	virtual void ClearDepth(float depth) override;
	virtual void BindVertexBuffer(VertexBufferID vbo, int slot = 0) const override;
	virtual void BindVertexBuffer(VertexBuffer& vbo, int slot = 0) const override;
	virtual void BindInstanceBuffer(InstanceBufferID ibo, int slot = 1) const override;
	virtual void BindInstanceBuffer(InstanceBuffer& ibo, int slot = 1) const override;
	virtual void BindConstantBuffer(ConstantBufferID cbo, int slot) const override;

	// Factory Functions
	virtual TextureID MakeTexture() override;
	virtual ShaderID MakeShader(ShaderConfig const& config) override;
	virtual ConstantBufferID MakeConstantBuffer(size_t initialSize) override;
	virtual VertexBufferID MakeVertexBuffer() override;
	virtual InstanceBufferID MakeInstanceBuffer() override;
	virtual SwapchainID MakeSwapchain() override;
	virtual RenderTargetID MakeSwapchainRenderTarget(void* hwnd, IntVec2 const& resolution) override;
	virtual GPUBuffer* MakeGPUBuffer(GpuBufferConfig const& config) override;

	virtual void MSAAChanged() override;
	virtual void BindRenderTarget(RenderTargetID renderTargetID, float letterboxedAspect = -1.f) override;
	virtual void ResizeSwapChainRenderTarget(RenderTargetID renderTargetID, IntVec2 const& newSize) override;
	virtual bool SetFullscreenState(RenderTargetID renderTargetID, bool fullscreen) override;

	// For the other Vulkan classes
	VkInstance GetInstance() const;
	VkDevice GetDevice() const;
	VkPhysicalDevice GetPhysicalDevice() const;
	uint64_t GetFrameSerial() const;
	bool IsUploadMemoryFromThisFrame(uint64_t frameSerial) const;
	VulkanBufferSlice AllocateUploadMemory(size_t numBytes, uint8_t*& out_mapped);
	VulkanBufferAllocation CreateHostVisibleBuffer(size_t numBytes, VkBufferUsageFlags usage = 0);
	VulkanImage CreateImage(IntVec2 const& dims, VkFormat format, VkImageUsageFlags usage, VkSampleCountFlagBits samples, uint32_t mipLevels, VkImageAspectFlags aspect);
	void UploadTexturePixels(VulkanImage& image, void const* pixels, size_t numBytes, IntVec2 const& dims);
	void DeferReleaseBuffer(VulkanBufferAllocation const& allocation);
	void DeferReleaseImage(VulkanImage const& image);
	void DeferReleaseShaderModule(VkShaderModule module);
	void OnShaderReleased(uint32_t shaderUniqueID);
	void SetObjectName(VkObjectType type, uint64_t handle, char const* name) const;

private:

	virtual void Draw(int vertexCount, int vertexOffset) override;
	virtual void DrawInstanced(int vertexCount, int instanceCount, int vertexOffset, int instanceOffset) override;

	// Deferred pipeline updates: these only mark state dirty, it's applied at draw time
	virtual void RasterizerStateUpdated() override;
	virtual void DepthStencilStateUpdated() override;
	virtual void BlendModeUpdated() override;
	virtual void SamplerStateUpdated() override;
	virtual void BoundTextureUpdated(int slot = 0) override;
	virtual void BoundShaderUpdated() override;

	// State creation
	virtual void CreateDebugLayer() override;	// The instance, with the validation layer in debug builds
	virtual void CreateDevice() override;
	virtual void CreateBlendStates() override;
	virtual void CreateRasterizerState() override;

	// State cleanup
	virtual void DestroyDebugLayer() override;
	virtual void DestroyDevice() override;
	virtual void DestroyBlendStates() override;
	virtual void DestroyDepthStencilState() override;
	virtual void DestroySamplerStates() override;
	virtual void DestroyRasterizerState() override;

	// Device (VulkanRendererDevice.cpp)
	void PickPhysicalDeviceAndCreateLogicalDevice();

	// Frames
	void EnsureFrameStarted();
	void PresentInternal();
	VulkanFrame& GetCurrentFrame();
	VkCommandBuffer GetCommandBuffer();
	bool BeginRenderingIfNeeded(); // False if no render target is bound
	void EndRenderingIfActive();
	void ApplyViewport();

	// Draws
	bool PrepareDraw(); // False if the draw has to be skipped (no render target, shader or vertex buffer)
	VkPipeline GetOrCreatePipeline(VulkanShader const& shader);
	void PushDescriptors();
	int BeginTimedDraw();					// Index of the start timestamp, or -1 if this draw isn't timed
	void EndTimedDraw(int startQueryIndex);

	// Resources
	uint32_t FindMemoryType(uint32_t typeBits, VkMemoryPropertyFlags properties) const;
	VulkanBufferAllocation CreateBuffer(size_t numBytes, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties);
	VkSampler CreateOrGetSampler(SamplerFilter filter, SamplerAddressMode addressMode);
	VkSampleCountFlagBits GetMsaaSampleCount() const;
	void ReleaseDeferred(uint64_t completedFrameSerial); // Pass UINT64_MAX to release everything
	void DestroyDeferredRelease(VulkanDeferredRelease const& release);
	void TransitionImage(VkCommandBuffer commandBuffer, VulkanImage& image, VkImageLayout newLayout);
	void TransitionImageMips(VkCommandBuffer commandBuffer, VkImage image, VkImageAspectFlags aspect, VkImageLayout oldLayout, VkImageLayout newLayout, uint32_t baseMip, uint32_t numMips);
	VkCommandBuffer BeginImmediateCommands();
	void EndImmediateCommands();

	// GPU draw timing
	void ReadGpuFrameTimestamps(VulkanFrame& frame);

	// Debug
	static VkBool32 VKAPI_CALL OnDebugMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT types, VkDebugUtilsMessengerCallbackDataEXT const* callbackData, void* userData);
	void LogDebugMessages();
	static void WriteDebugMessagesOnCrash(void* renderer);

private:

	static constexpr int NUM_FRAMES_IN_FLIGHT = 2;
	static constexpr VkDeviceSize RING_CHUNK_SIZE = 4 * 1024 * 1024;
	static constexpr uint32_t MAX_TIMED_DRAWS = 4096;
	static constexpr int MAX_VERTEX_BUFFER_SLOTS = 4;

	VkInstance m_instance = VK_NULL_HANDLE;
	VkDebugUtilsMessengerEXT m_debugMessenger = VK_NULL_HANDLE;
	VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
	VkPhysicalDeviceProperties m_physicalDeviceProperties = {};
	VkPhysicalDeviceMemoryProperties m_memoryProperties = {};
	VkDevice m_device = VK_NULL_HANDLE;
	VkQueue m_queue = VK_NULL_HANDLE;
	uint32_t m_queueFamily = 0;
	bool m_supportsWireframe = false;
	bool m_supportsAnisotropy = false;
	bool m_supportsTimestamps = false;
	VkDeviceSize m_uploadAlignment = 256;

	VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;
	VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;

	VulkanFrame m_frames[NUM_FRAMES_IN_FLIGHT];
	uint64_t m_frameSerial = 1;				// The frame being recorded (or the next one, between frames)
	bool m_isFrameStarted = false;

	VkCommandPool m_immediateCommandPool = VK_NULL_HANDLE;
	VkCommandBuffer m_immediateCommandBuffer = VK_NULL_HANDLE;
	VkFence m_immediateFence = VK_NULL_HANDLE;

	std::mutex m_deferredReleasesMutex;
	std::deque<VulkanDeferredRelease> m_deferredReleases;

	std::mutex m_pipelinesMutex;
	std::unordered_map<uint64_t, VkPipeline> m_pipelines;
	std::unordered_map<uint32_t, VkSampler> m_samplers;

	VulkanTexture* m_nullTexture = nullptr; // Transparent black, sampled where no texture is bound (D3D11 reads zeros there)
	VulkanBufferAllocation m_nullUniformBuffer;	// Zeros, bound to constant buffer slots nothing was bound to
	std::mutex m_queueMutex;					// Submits come from Present and texture uploads

	// Current recording state
	bool m_isRendering = false;
	RenderTargetID m_renderingTarget = RendererUtils::InvalidID;
	RenderTargetID m_lastBoundRenderTarget = RendererUtils::InvalidID;
	VkViewport m_viewport = {};
	uint64_t m_boundPipelineKey = UINT64_MAX;	// Shader, blend, fill and sample count of m_boundPipeline
	bool m_isDynamicStateDirty = true;
	VkPipeline m_boundPipeline = VK_NULL_HANDLE;
	VkSampler m_currentSampler = VK_NULL_HANDLE;
	mutable VulkanBoundVertexBuffer m_boundVertexBuffers[MAX_VERTEX_BUFFER_SLOTS];
	mutable ConstantBufferID m_boundConstantBuffers[VULKAN_MAX_CONSTANT_BUFFER_SLOTS];

	// GPU draw timing
	bool m_gpuDrawTimingEnabled = false;
	bool m_isTimingThisFrame = false;
	bool m_isInsideEngineFrame = false; // Between BeginFrame and EndFrame. Draws after it (the perf window's) aren't timed, same as D3D11
	std::vector<GpuDrawTiming> m_gpuDrawTimings;
	int m_gpuDrawTimingsVersion = 0;

	// Debug
	std::mutex m_debugMessagesMutex;
	std::vector<VulkanDebugMessage> m_debugMessages;
};

#endif // RENDERER_VULKAN
