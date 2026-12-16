// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "Engine/Renderer/GPUBuffer.h"
#include <cstdint>



//----------------------------------------------------------------------------------------------------------------------
// WebGLGPUBuffer
//
// The GL buffer is made and filled lazily in UpdateGPUBuffer, and only on the GL thread.
//
class WebGLGPUBuffer : public GPUBuffer
{
	friend class WebGLRenderer;

public:

	explicit WebGLGPUBuffer(GpuBufferConfig const& config);

	virtual void Initialize(size_t byteWidth) override;
	virtual void ReleaseResources() override;
	virtual void UpdateGPUBuffer() override;

	uint32_t GetHandle() const;
	uint32_t GetTarget() const;

protected:

	uint32_t m_handle = 0;
};

#endif // RENDERER_WEBGL
