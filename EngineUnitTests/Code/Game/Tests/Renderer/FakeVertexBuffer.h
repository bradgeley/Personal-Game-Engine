// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Renderer/GPUBuffer.h"
#include "Engine/Renderer/VertexBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
// CPU-only stand-ins for the GPU buffer classes, so vertex code can be tested without a renderer or device.
// GPUBuffer already keeps all its data CPU-side; only the GPU upload functions are stubbed out.
//
namespace TestRenderer
{
    //------------------------------------------------------------------------------------------------------------------
    class FakeGPUBuffer : public GPUBuffer
    {
    public:

        explicit FakeGPUBuffer(GpuBufferConfig const& config) : GPUBuffer(config) {}

        void Initialize(size_t byteWidth) override { m_cpuBuffer.reserve(byteWidth); }
        void ReleaseResources() override {}
        void UpdateGPUBuffer() override { m_isDirty = false; }
    };



    //------------------------------------------------------------------------------------------------------------------
    class FakeVertexBuffer : public VertexBuffer
    {
    public:

        ~FakeVertexBuffer() override { ReleaseResources(); }

    protected:

        void InitializeInternal(size_t vertSize, size_t initialVertCount = 0) override
        {
            ReleaseResources();

            m_vertSize = vertSize;

            GpuBufferConfig config;
            config.m_bufferType = BufferType::VertexBuffer;
            m_gpuBuffer = new FakeGPUBuffer(config);
            m_gpuBuffer->Initialize(vertSize * initialVertCount);
        }
    };
}
