// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_D3D11)

#include "Engine/Renderer/Renderer.h"
#include "D3D11Utils.h"
#include <vector>



struct D3D11SwapchainRenderTarget;
struct NamedProperties;



//----------------------------------------------------------------------------------------------------------------------
// One draw's timestamps and the label it was made under
struct D3D11TimedDraw
{
    ID3D11Query* m_start = nullptr;
    ID3D11Query* m_end   = nullptr;
    Name         m_label;
};



//----------------------------------------------------------------------------------------------------------------------
// One frame's GPU timestamp queries. The disjoint query gives the frequency and whether the timestamps are valid.
struct D3D11GpuFrameQueries
{
    ID3D11Query*                m_disjoint          = nullptr;
    std::vector<D3D11TimedDraw> m_draws;                        // Grows as needed, reused
    int                         m_numDrawsTimed     = 0;
    bool                        m_pending           = false;    // Issued, results not read back yet
};



//----------------------------------------------------------------------------------------------------------------------
// D3D11 Renderer
//
class D3D11Renderer : public Renderer
{
public:

    D3D11Renderer(RendererConfig const& config);
    static D3D11Renderer* Get();

    virtual void BeginFrame() override;
    virtual void EndFrame() override;
    virtual void Present() const override;
    virtual RendererBackend GetBackend() const override { return RendererBackend::D3D11; }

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
    virtual GPUBuffer* MakeGPUBuffer(GpuBufferConfig const& config) override;    // Does not own lifetime of this buffer

    ID3D11Device* GetDevice() const;
    ID3D11DeviceContext* GetDeviceContext() const;

    virtual void MSAAChanged() override;

    virtual void BindRenderTarget(RenderTargetID renderTargetID, float letterboxedAspect = -1.f) override;
    virtual void ResizeSwapChainRenderTarget(RenderTargetID renderTargetID, IntVec2 const& newSize) override;
    virtual bool SetFullscreenState(RenderTargetID renderTargetID, bool fullscreen) override;

    MSAASettings GetMaxSupportedMSAASettings(DXGI_FORMAT format);

private:

    virtual void Draw(int vertexCount, int vertexOffset) override;
	virtual void DrawInstanced(int vertexCount, int instanceCount, int vertexOffset, int instanceOffset) override;

    // Deferred pipeline updates
    virtual void RasterizerStateUpdated() override;
    virtual void DepthStencilStateUpdated() override;
    virtual void BlendModeUpdated() override;
    virtual void SamplerStateUpdated() override;
    virtual void BoundTextureUpdated(int slot = 0) override;
    virtual void BoundShaderUpdated() override;

    // State creation
    virtual void CreateDebugLayer() override;
    virtual void CreateDevice() override;
    virtual void CreateBlendStates() override;
    virtual void CreateRasterizerState() override;

    // D3D11 Specific State Creation
    ID3D11BlendState* CreateBlendState(BlendMode blendMode);
    ID3D11SamplerState* CreateSamplerState(SamplerFilter filter, SamplerAddressMode addressMode);

    // State cleanup
    virtual void DestroyDebugLayer() override;
    virtual void DestroyDevice() override;
    virtual void DestroyBlendStates() override;
    virtual void DestroyDepthStencilState() override;
    virtual void DestroySamplerStates() override;
    virtual void DestroyRasterizerState() override;

    // GPU draw timing
    void CreateGpuFrameQueries();
    void DestroyGpuFrameQueries();
    void ReadGpuFrameQueries();
    bool GetNextGpuDrawTimestamps(ID3D11Query*& out_start, ID3D11Query*& out_end); // False if draws aren't being timed

    // Debug
    void ReportLiveObjects();

    // Moves D3D11/DXGI debug layer messages into the dev console (and so the log file). Debug builds only.
    void LogDebugLayerMessages() const;
    static void WriteDebugLayerMessagesOnCrash(void* renderer); // CrashLog callback, writes straight to the log file

protected:


    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_deviceContext = nullptr;

    ID3D11BlendState* m_blendStateByMode[(size_t) BlendMode::Count] = {};
    ID3D11SamplerState* m_samplerState = nullptr;
    ID3D11RasterizerState* m_rasterizerState = nullptr;
    ID3D11DepthStencilState* m_depthStencilState = nullptr;

    // One set per frame in flight, since results come back a few frames late
    static constexpr int NUM_GPU_FRAME_QUERIES = 4;
    D3D11GpuFrameQueries m_gpuFrameQueries[NUM_GPU_FRAME_QUERIES];
    int m_gpuFrameQueryIndex = 0;
    bool m_gpuDrawTimingEnabled = false;
    bool m_isGpuFrameTimerRunning = false;
    std::vector<GpuDrawTiming> m_gpuDrawTimings;
    int m_gpuDrawTimingsVersion = 0;

#if defined(_DEBUG)
    void* m_debugModule = nullptr;
    IDXGIDebug* m_debug = nullptr;
    IDXGIInfoQueue* m_infoQueue = nullptr;
#endif
};

#endif // RENDERER_D3D11