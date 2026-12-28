// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "Engine/Renderer/Renderer.h"
#include <cstdint>
#include <string>



//----------------------------------------------------------------------------------------------------------------------
class WebGLGPUBuffer;



//----------------------------------------------------------------------------------------------------------------------
constexpr int MAX_WEBGL_INPUT_SLOTS = 8;
constexpr int MAX_WEBGL_CONSTANT_BUFFER_SLOTS = 16;
constexpr int MAX_WEBGL_TEXTURE_SLOTS = 8;
constexpr int WEBGL_UPLOAD_TEXTURE_UNIT = 15; // Texture uploads bind here, so they don't disturb the units shaders read



//----------------------------------------------------------------------------------------------------------------------
// A vertex or instance buffer bound to an input slot (D3D11's IASetVertexBuffers slot)
//
struct WebGLInputSlot
{
	WebGLGPUBuffer* m_buffer = nullptr;
	int m_stride = 0;
};



//----------------------------------------------------------------------------------------------------------------------
// WebGLRenderer
//
// WebGL2 (OpenGL ES 3.0) renderer for the web build, drawing to the page's canvas. All GL calls happen on the browser's
// main thread; see IsOnWebGLThread. Vertex attributes are pointed at the bound buffers just before each draw, since GL
// ties them to buffers there (D3D11 ties them to input slots when binding).
//
class WebGLRenderer : public Renderer
{
public:

	WebGLRenderer(RendererConfig const& config);

	virtual void Present() const override;
	virtual RendererBackend GetBackend() const override { return RendererBackend::WebGL; }

	virtual void ClearScreen(Rgba8 const& tint) override;
	virtual void ClearDepth(float depth) override;
	virtual void BindVertexBuffer(VertexBufferID vbo, int slot = 0) const override;
	virtual void BindVertexBuffer(VertexBuffer& vbo, int slot = 0) const override;
	virtual void BindInstanceBuffer(InstanceBufferID ibo, int slot = 1) const override;
	virtual void BindInstanceBuffer(InstanceBuffer& ibo, int slot = 1) const override;
	virtual void BindConstantBuffer(ConstantBufferID cbo, int slot) const override;

	// Factory
	virtual TextureID MakeTexture() override;
	virtual ShaderID MakeShader(ShaderConfig const& config) override;
	virtual ConstantBufferID MakeConstantBuffer(size_t initialSize) override;
	virtual VertexBufferID MakeVertexBuffer() override;
	virtual InstanceBufferID MakeInstanceBuffer() override;
	virtual SwapchainID MakeSwapchain() override;
	virtual RenderTargetID MakeSwapchainRenderTarget(void* canvasSelector, IntVec2 const& resolution) override;
	virtual GPUBuffer* MakeGPUBuffer(GpuBufferConfig const& config) override;

	virtual void MSAAChanged() override;

	virtual void BindRenderTarget(RenderTargetID renderTargetID, float letterboxedAspect = -1.f) override;
	virtual void ResizeSwapChainRenderTarget(RenderTargetID renderTargetID, IntVec2 const& newSize) override;
	virtual bool SetFullscreenState(RenderTargetID renderTargetID, bool fullscreen) override;

protected:

	virtual void Draw(int vertexCount, int vertexOffset) override;
	virtual void DrawInstanced(int vertexCount, int instanceCount, int vertexOffset, int instanceOffset) override;

	virtual void RasterizerStateUpdated() override;
	virtual void DepthStencilStateUpdated() override;
	virtual void BlendModeUpdated() override;
	virtual void SamplerStateUpdated() override;
	virtual void BoundTextureUpdated(int slot = 0) override;
	virtual void BoundShaderUpdated() override;

	virtual void CreateDebugLayer() override;
	virtual void CreateDevice() override;
	virtual void CreateBlendStates() override;
	virtual void CreateRasterizerState() override;

	virtual void DestroyDebugLayer() override;
	virtual void DestroyDevice() override;
	virtual void DestroyBlendStates() override;
	virtual void DestroyDepthStencilState() override;
	virtual void DestroySamplerStates() override;
	virtual void DestroyRasterizerState() override;

private:

	bool PrepareDraw(); // False if the bound shader isn't ready
	void BindInputSlot(WebGLGPUBuffer* buffer, int stride, int slot) const;
	void FlushConstantBuffers();
	void FlushTextures();
	void SetUpVertexAttributes();

private:

	intptr_t m_context = 0; // EMSCRIPTEN_WEBGL_CONTEXT_HANDLE
	std::string m_canvasSelector = "#canvas";
	uint32_t m_vertexArray = 0;
	uint32_t m_sampler = 0;
	uint32_t m_nullTexture = 0; // For slots without a texture. It reads as all 0 like in D3D and Vulkan, but unbound WebGL textures have an alpha of 1
	float m_maxSupportedAnisotropy = 0.f;
	int m_numEnabledAttributes = 0;

	mutable WebGLInputSlot m_inputSlots[MAX_WEBGL_INPUT_SLOTS];
	mutable ConstantBufferID m_boundConstantBuffers[MAX_WEBGL_CONSTANT_BUFFER_SLOTS];
	uint32_t m_boundConstantBufferHandles[MAX_WEBGL_CONSTANT_BUFFER_SLOTS] = {};
	uint32_t m_boundTextureHandles[MAX_WEBGL_TEXTURE_SLOTS] = {};
};

#endif // RENDERER_WEBGL
