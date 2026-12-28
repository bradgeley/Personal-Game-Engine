// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "WebGLRenderer.h"
#include "WebGLConstantBuffer.h"
#include "WebGLGPUBuffer.h"
#include "WebGLInstanceBuffer.h"
#include "WebGLInternal.h"
#include "WebGLShader.h"
#include "WebGLSwapchain.h"
#include "WebGLTexture.h"
#include "WebGLVertexBuffer.h"
#include "Engine/Core/EngineCommon.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Renderer/InputLayout.h"
#include "Engine/Renderer/RenderTarget.h"
#include "Engine/Renderer/Rgba8.h"
#include <emscripten/html5.h>



//----------------------------------------------------------------------------------------------------------------------
static constexpr GLenum GL_TEXTURE_MAX_ANISOTROPY = 0x84FE;		// EXT_texture_filter_anisotropic
static constexpr GLenum GL_MAX_TEXTURE_MAX_ANISOTROPY = 0x84FF;



//----------------------------------------------------------------------------------------------------------------------
static GLenum GetGLDepthFunc(DepthTest depthTest)
{
	switch (depthTest)
	{
		case DepthTest::Always:			return GL_ALWAYS;
		case DepthTest::Never:			return GL_NEVER;
		case DepthTest::Equal:			return GL_EQUAL;
		case DepthTest::NotEqual:		return GL_NOTEQUAL;
		case DepthTest::Less:			return GL_LESS;
		case DepthTest::LessOrEqual:	return GL_LEQUAL;
		case DepthTest::Greater:		return GL_GREATER;
		case DepthTest::GreaterOrEqual:	return GL_GEQUAL;
		default:						break;
	}
	ERROR_AND_DIE("DepthTest not supported.")
}



//----------------------------------------------------------------------------------------------------------------------
// Sets the attribute pointer for one input layout attribute. Uint formats go through glVertexAttribIPointer so the
// shader gets integers, same as the D3D11 *_UINT formats.
//
static void SetVertexAttributePointer(GLuint location, InputLayoutAttributeFormat format, GLsizei stride, uintptr_t offset)
{
	void const* offsetPointer = (void const*) offset;
	switch (format)
	{
		case InputLayoutAttributeFormat::Float1:		glVertexAttribPointer(location, 1, GL_FLOAT, GL_FALSE, stride, offsetPointer);			break;
		case InputLayoutAttributeFormat::Float2:		glVertexAttribPointer(location, 2, GL_FLOAT, GL_FALSE, stride, offsetPointer);			break;
		case InputLayoutAttributeFormat::Float3:		glVertexAttribPointer(location, 3, GL_FLOAT, GL_FALSE, stride, offsetPointer);			break;
		case InputLayoutAttributeFormat::Float4:		glVertexAttribPointer(location, 4, GL_FLOAT, GL_FALSE, stride, offsetPointer);			break;
		case InputLayoutAttributeFormat::Uint1:			glVertexAttribIPointer(location, 1, GL_UNSIGNED_INT, stride, offsetPointer);			break;
		case InputLayoutAttributeFormat::Uint2:			glVertexAttribIPointer(location, 2, GL_UNSIGNED_INT, stride, offsetPointer);			break;
		case InputLayoutAttributeFormat::Uint3:			glVertexAttribIPointer(location, 3, GL_UNSIGNED_INT, stride, offsetPointer);			break;
		case InputLayoutAttributeFormat::Uint4:			glVertexAttribIPointer(location, 4, GL_UNSIGNED_INT, stride, offsetPointer);			break;
		case InputLayoutAttributeFormat::Rgba8:			glVertexAttribPointer(location, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, offsetPointer);	break;
		case InputLayoutAttributeFormat::R8_UNORM:		glVertexAttribPointer(location, 1, GL_UNSIGNED_BYTE, GL_TRUE, stride, offsetPointer);	break;
		case InputLayoutAttributeFormat::R8_UINT:		glVertexAttribIPointer(location, 1, GL_UNSIGNED_BYTE, stride, offsetPointer);			break;
		case InputLayoutAttributeFormat::R8G8B8A8_UINT:	glVertexAttribIPointer(location, 4, GL_UNSIGNED_BYTE, stride, offsetPointer);			break;
		default:										ERROR_AND_DIE("Unsupported InputLayoutAttributeFormat");
	}
}



//----------------------------------------------------------------------------------------------------------------------
WebGLRenderer::WebGLRenderer(RendererConfig const& config) : Renderer(config)
{
	for (ConstantBufferID& boundConstantBuffer : m_boundConstantBuffers)
	{
		boundConstantBuffer = RendererUtils::InvalidID;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::Present() const
{
	// The browser presents the canvas when the frame callback returns
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::ClearScreen(Rgba8 const& tint)
{
	float colorAsFloats[4] = {};
	tint.GetAsFloats(&colorAsFloats[0]);

	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glClearColor(colorAsFloats[0], colorAsFloats[1], colorAsFloats[2], colorAsFloats[3]);
	glClear(GL_COLOR_BUFFER_BIT);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::ClearDepth(float depth)
{
	// Depth clears respect the depth write mask, D3D11's don't
	glDepthMask(GL_TRUE);
	glClearDepthf(depth);
	glClear(GL_DEPTH_BUFFER_BIT);
	glDepthMask(m_settings.m_writeDepth ? GL_TRUE : GL_FALSE);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::BindVertexBuffer(VertexBufferID id, int slot) const
{
	VertexBuffer* vbo = GetVertexBuffer(id);
	ASSERT_OR_DIE(vbo, "Binding invalid vertex buffer");

	BindVertexBuffer(*vbo, slot);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::BindVertexBuffer(VertexBuffer& vbo, int slot) const
{
	vbo.UpdateGPUBuffer();

	WebGLVertexBuffer* webglVbo = dynamic_cast<WebGLVertexBuffer*>(&vbo);
	ASSERT_OR_DIE(webglVbo, "Trying to draw non-webgl vbo.");

	WebGLGPUBuffer* gpuBuffer = dynamic_cast<WebGLGPUBuffer*>(webglVbo->m_gpuBuffer);
	ASSERT_OR_DIE(gpuBuffer, "Trying to draw non-webgl gpu buffer.");

	BindInputSlot(gpuBuffer, vbo.GetStride(), slot);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::BindInstanceBuffer(InstanceBufferID ibo, int slot) const
{
	InstanceBuffer* instanceBuffer = GetInstanceBuffer(ibo);
	ASSERT_OR_DIE(instanceBuffer, "Binding invalid instance buffer");

	BindInstanceBuffer(*instanceBuffer, slot);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::BindInstanceBuffer(InstanceBuffer& ibo, int slot) const
{
	ibo.UpdateGPUBuffer();

	WebGLInstanceBuffer* webglIbo = dynamic_cast<WebGLInstanceBuffer*>(&ibo);
	ASSERT_OR_DIE(webglIbo, "Trying to draw null or non-webgl ibo.");

	WebGLGPUBuffer* gpuBuffer = dynamic_cast<WebGLGPUBuffer*>(webglIbo->m_gpuBuffer);
	ASSERT_OR_DIE(gpuBuffer, "Trying to draw non-webgl gpu buffer.");

	BindInputSlot(gpuBuffer, ibo.GetStride(), slot);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::BindConstantBuffer(ConstantBufferID id, int slot) const
{
	ASSERT_OR_DIE(slot >= 0 && slot < MAX_WEBGL_CONSTANT_BUFFER_SLOTS, StringUtils::StringF("Constant buffer slot %i out of range", slot));
	ASSERT_OR_DIE(GetConstantBuffer(id) != nullptr, "Binding invalid constant buffer");

	// Uploaded and bound to its binding point before the next draw (FlushConstantBuffers)
	m_boundConstantBuffers[slot] = id;
}



//----------------------------------------------------------------------------------------------------------------------
TextureID WebGLRenderer::MakeTexture()
{
	WebGLTexture* texture = new WebGLTexture();
	std::unique_lock lock(m_texturesMutex);
	TextureID textureID = RequestTextureID();
	m_textures[textureID] = texture;
	return textureID;
}



//----------------------------------------------------------------------------------------------------------------------
ShaderID WebGLRenderer::MakeShader(ShaderConfig const& config)
{
	WebGLShader* shader = new WebGLShader(config);
	std::unique_lock lock(m_shadersMutex);
	ShaderID shaderID = RequestShaderID();
	m_shaders[shaderID] = shader;
	return shaderID;
}



//----------------------------------------------------------------------------------------------------------------------
ConstantBufferID WebGLRenderer::MakeConstantBuffer(size_t initialSize)
{
	WebGLConstantBuffer* constantBuffer = new WebGLConstantBuffer();
	constantBuffer->Initialize(initialSize);
	std::unique_lock lock(m_constantBuffersMutex);
	ConstantBufferID constantBufferID = RequestConstantBufferID();
	m_constantBuffers[constantBufferID] = constantBuffer;
	return constantBufferID;
}



//----------------------------------------------------------------------------------------------------------------------
VertexBufferID WebGLRenderer::MakeVertexBuffer()
{
	WebGLVertexBuffer* vertexBuffer = new WebGLVertexBuffer();
	std::unique_lock lock(m_vertexBuffersMutex);
	VertexBufferID vertexBufferID = RequestVertexBufferID();
	m_vertexBuffers[vertexBufferID] = vertexBuffer;
	return vertexBufferID;
}



//----------------------------------------------------------------------------------------------------------------------
InstanceBufferID WebGLRenderer::MakeInstanceBuffer()
{
	WebGLInstanceBuffer* instanceBuffer = new WebGLInstanceBuffer();
	std::unique_lock lock(m_instanceBuffersMutex);
	InstanceBufferID instanceBufferID = RequestInstanceBufferID();
	m_instanceBuffers[instanceBufferID] = instanceBuffer;
	return instanceBufferID;
}



//----------------------------------------------------------------------------------------------------------------------
SwapchainID WebGLRenderer::MakeSwapchain()
{
	WebGLSwapchain* swapchain = new WebGLSwapchain();
	std::unique_lock lock(m_swapchainsMutex);
	SwapchainID swapchainID = RequestSwapchainID();
	m_swapchains[swapchainID] = swapchain;
	return swapchainID;
}



//----------------------------------------------------------------------------------------------------------------------
RenderTargetID WebGLRenderer::MakeSwapchainRenderTarget(void* canvasSelector, IntVec2 const& resolution)
{
	if (canvasSelector != nullptr)
	{
		m_canvasSelector = static_cast<char const*>(canvasSelector);
	}

	RenderTarget* renderTarget = new RenderTarget();
	renderTarget->m_renderDimensions = resolution;
	renderTarget->m_backbufferTexture = MakeTexture();
	renderTarget->m_depthBuffer = MakeTexture();
	renderTarget->m_swapchain = MakeSwapchain();

	WebGLTexture* backbuffer = dynamic_cast<WebGLTexture*>(GetTexture(renderTarget->m_backbufferTexture));
	WebGLTexture* depthBuffer = dynamic_cast<WebGLTexture*>(GetTexture(renderTarget->m_depthBuffer));
	ASSERT_OR_DIE(backbuffer && depthBuffer, "Failed to make canvas render target textures.");
	backbuffer->InitAsDefaultFramebuffer(resolution);
	depthBuffer->InitAsDefaultFramebuffer(resolution);

	std::unique_lock lock(m_renderTargetsMutex);
	RenderTargetID newID = RequestRenderTargetID();
	m_renderTargets[newID] = renderTarget;
	return newID;
}



//----------------------------------------------------------------------------------------------------------------------
GPUBuffer* WebGLRenderer::MakeGPUBuffer(GpuBufferConfig const& config)
{
	return new WebGLGPUBuffer(config);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::MSAAChanged()
{
	// The canvas's antialiasing is chosen when the context is made and can't change after
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::BindRenderTarget(RenderTargetID renderTargetID, float letterboxedAspect /*= -1.f*/)
{
	m_currentRenderTarget = renderTargetID;
	RenderTarget* renderTarget = GetRenderTarget(renderTargetID);
	ASSERT_OR_DIE(renderTarget, "Null render target.");

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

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

	// GL's viewport origin is the bottom left; the letterbox is centered, so the offsets are the same as D3D11's
	int viewportLeft = (renderResolution.x - viewportDimensions.x) / 2;
	int viewportBottom = (renderResolution.y - viewportDimensions.y) / 2;
	glViewport(viewportLeft, viewportBottom, viewportDimensions.x, viewportDimensions.y);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::ResizeSwapChainRenderTarget(RenderTargetID renderTargetID, IntVec2 const& newSize)
{
	RenderTarget* renderTarget = GetRenderTarget(renderTargetID);
	ASSERT_OR_DIE(renderTarget, "Null render target.");

	renderTarget->m_renderDimensions = newSize;

	WebGLTexture* backbuffer = dynamic_cast<WebGLTexture*>(GetTexture(renderTarget->m_backbufferTexture));
	WebGLTexture* depthBuffer = dynamic_cast<WebGLTexture*>(GetTexture(renderTarget->m_depthBuffer));
	if (backbuffer)
	{
		backbuffer->InitAsDefaultFramebuffer(newSize);
	}
	if (depthBuffer)
	{
		depthBuffer->InitAsDefaultFramebuffer(newSize);
	}

	// The canvas's drawing buffer is the render target: a render resolution multiplier below 1 makes it smaller, and the
	// page stretches it over the canvas's displayed size
	if (newSize.x > 0 && newSize.y > 0)
	{
		emscripten_set_canvas_element_size(m_canvasSelector.c_str(), newSize.x, newSize.y);
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool WebGLRenderer::SetFullscreenState(RenderTargetID renderTargetID, bool fullscreen)
{
	// Browser fullscreen is the window's business (EmscriptenWindow), the framebuffer doesn't change mode
	UNUSED(renderTargetID);
	UNUSED(fullscreen);
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::Draw(int vertexCount, int vertexOffset)
{
	Renderer::Draw(vertexCount, vertexOffset);

	if (!PrepareDraw())
	{
		return;
	}

	glDrawArrays(GL_TRIANGLES, vertexOffset, vertexCount);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::DrawInstanced(int vertexCount, int instanceCount, int vertexOffset, int instanceOffset)
{
	Renderer::DrawInstanced(vertexCount, instanceCount, vertexOffset, instanceOffset);

	// WebGL2 has no base instance; nothing in the engine draws with an instance offset
	ASSERT_OR_DIE(instanceOffset == 0, "WebGLRenderer::DrawInstanced - instance offsets aren't supported.");

	if (!PrepareDraw())
	{
		return;
	}

	glDrawArraysInstanced(GL_TRIANGLES, vertexOffset, vertexCount, instanceCount);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::RasterizerStateUpdated()
{
	// Wireframe fill isn't available in WebGL, so fill mode is ignored
	if (m_settings.m_cullMode == CullMode::None)
	{
		glDisable(GL_CULL_FACE);
	}
	else
	{
		glEnable(GL_CULL_FACE);
		glCullFace(m_settings.m_cullMode == CullMode::Front ? GL_FRONT : GL_BACK);
	}

	// Both APIs judge winding as it looks on screen
	glFrontFace(m_settings.m_winding == Winding::CounterClockwise ? GL_CCW : GL_CW);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::DepthStencilStateUpdated()
{
	// Depth testing stays on (GL doesn't write depth when it's off); DepthTest::Always turns the test off, as in D3D11
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GetGLDepthFunc(m_settings.m_depthTest));
	glDepthMask(m_settings.m_writeDepth ? GL_TRUE : GL_FALSE);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::BlendModeUpdated()
{
	glEnable(GL_BLEND);
	glBlendEquation(GL_FUNC_ADD);
	switch (m_settings.m_blendMode)
	{
		case BlendMode::Opaque:		glBlendFunc(GL_ONE, GL_ZERO);						break;
		case BlendMode::Alpha:		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);	break;
		case BlendMode::Additive:	glBlendFunc(GL_ONE, GL_ONE);						break;
		default:					ERROR_AND_DIE("BlendMode not supported.");
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::SamplerStateUpdated()
{
	if (m_sampler == 0)
	{
		GLuint sampler = 0;
		glGenSamplers(1, &sampler);
		m_sampler = sampler;
	}
	GLuint sampler = (GLuint) m_sampler;

	GLint minFilter = GL_LINEAR_MIPMAP_LINEAR;
	GLint magFilter = GL_LINEAR;
	float anisotropy = 0.f;
	switch (m_settings.m_samplerFilter)
	{
		case SamplerFilter::Point:			minFilter = GL_NEAREST_MIPMAP_NEAREST;	magFilter = GL_NEAREST;	break;
		case SamplerFilter::Bilinear:		minFilter = GL_LINEAR_MIPMAP_NEAREST;	magFilter = GL_LINEAR;	break;
		case SamplerFilter::Trilinear:		break;
		case SamplerFilter::Anisotropic_2:	anisotropy = 2.f;						break;
		case SamplerFilter::Anisotropic_4:	anisotropy = 4.f;						break;
		case SamplerFilter::Anisotropic_8:	anisotropy = 8.f;						break;
		case SamplerFilter::Anisotropic_16:	anisotropy = 16.f;						break;
		default:							ERROR_AND_DIE("SamplerFilter not supported.");
	}

	GLint addressMode = (m_settings.m_samplerAddressMode == SamplerAddressMode::Wrap) ? GL_REPEAT : GL_CLAMP_TO_EDGE;
	glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, minFilter);
	glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, magFilter);
	glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, addressMode);
	glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, addressMode);
	if (m_maxSupportedAnisotropy > 0.f)
	{
		float clampedAnisotropy = (anisotropy < 1.f) ? 1.f : ((anisotropy > m_maxSupportedAnisotropy) ? m_maxSupportedAnisotropy : anisotropy);
		glSamplerParameterf(sampler, GL_TEXTURE_MAX_ANISOTROPY, clampedAnisotropy);
	}

	// D3D11 binds one sampler at s0 and every texture is read through it
	for (int textureUnit = 0; textureUnit < MAX_WEBGL_TEXTURE_SLOTS; ++textureUnit)
	{
		glBindSampler((GLuint) textureUnit, sampler);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::BoundTextureUpdated(int slot /*= 0*/)
{
	// Bound before the next draw (FlushTextures), once the texture's pixels have been uploaded
	UNUSED(slot);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::BoundShaderUpdated()
{
	// Used before the next draw (PrepareDraw), once it has been compiled on this thread
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::CreateDebugLayer()
{
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::CreateDevice()
{
	ASSERT_OR_DIE(IsOnWebGLThread(), "The WebGL renderer must start on the browser's main thread.");

	EmscriptenWebGLContextAttributes attributes;
	emscripten_webgl_init_context_attributes(&attributes);
	attributes.majorVersion = 2;
	attributes.minorVersion = 0;
	attributes.alpha = false;
	attributes.depth = true;
	attributes.stencil = false;
	attributes.antialias = m_userSettings.m_msaaEnabled;
	attributes.premultipliedAlpha = false;
	attributes.preserveDrawingBuffer = false;
	attributes.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
	attributes.failIfMajorPerformanceCaveat = false;

	EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context = emscripten_webgl_create_context(m_canvasSelector.c_str(), &attributes);
	ASSERT_OR_DIE(context > 0, StringUtils::StringF("Failed to create a WebGL2 context on %s (error %i). Does this browser support WebGL2?", m_canvasSelector.c_str(), (int) context));
	m_context = (intptr_t) context;

	EMSCRIPTEN_RESULT result = emscripten_webgl_make_context_current(context);
	ASSERT_OR_DIE(result == EMSCRIPTEN_RESULT_SUCCESS, "Failed to make the WebGL2 context current.");

	if (emscripten_webgl_enable_extension(context, "EXT_texture_filter_anisotropic"))
	{
		glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &m_maxSupportedAnisotropy);
	}

	// Attribute pointers are set per draw on this one vertex array
	GLuint vertexArray = 0;
	glGenVertexArrays(1, &vertexArray);
	glBindVertexArray(vertexArray);
	m_vertexArray = vertexArray;

	GLuint nullTexture = 0;
	glGenTextures(1, &nullTexture);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, nullTexture);
	static constexpr uint8_t s_nullTexel[4] = { 0, 0, 0, 0 };
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, s_nullTexel);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
	glBindTexture(GL_TEXTURE_2D, 0);
	m_nullTexture = nullTexture;

	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::CreateBlendStates()
{
	// GL blend state is set directly in BlendModeUpdated
	SetBlendMode(BlendMode::Alpha);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::CreateRasterizerState()
{
	// GL rasterizer state is set directly in RasterizerStateUpdated
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::DestroyDebugLayer()
{
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::DestroyDevice()
{
	if (m_vertexArray != 0)
	{
		GLuint vertexArray = (GLuint) m_vertexArray;
		glDeleteVertexArrays(1, &vertexArray);
		m_vertexArray = 0;
	}
	if (m_nullTexture != 0)
	{
		GLuint nullTexture = (GLuint) m_nullTexture;
		glDeleteTextures(1, &nullTexture);
		m_nullTexture = 0;
	}

	if (m_context != 0)
	{
		emscripten_webgl_destroy_context((EMSCRIPTEN_WEBGL_CONTEXT_HANDLE) m_context);
		m_context = 0;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::DestroyBlendStates()
{
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::DestroyDepthStencilState()
{
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::DestroySamplerStates()
{
	if (m_sampler != 0)
	{
		GLuint sampler = (GLuint) m_sampler;
		glDeleteSamplers(1, &sampler);
		m_sampler = 0;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::DestroyRasterizerState()
{
}



//----------------------------------------------------------------------------------------------------------------------
bool WebGLRenderer::PrepareDraw()
{
	WebGLShader* shader = dynamic_cast<WebGLShader*>(GetBoundShader());
	ASSERT_OR_DIE(shader, "Tried to draw with a null or non-webgl shader.");

	GLuint program = (GLuint) shader->GetOrCompileProgram();
	if (program == 0)
	{
		return false;
	}

	glUseProgram(program);
	FlushConstantBuffers();
	FlushTextures();
	SetUpVertexAttributes();
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::BindInputSlot(WebGLGPUBuffer* buffer, int stride, int slot) const
{
	ASSERT_OR_DIE(slot >= 0 && slot < MAX_WEBGL_INPUT_SLOTS, StringUtils::StringF("Input slot %i out of range", slot));
	m_inputSlots[slot].m_buffer = buffer;
	m_inputSlots[slot].m_stride = stride;
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::FlushConstantBuffers()
{
	for (int slot = 0; slot < MAX_WEBGL_CONSTANT_BUFFER_SLOTS; ++slot)
	{
		ConstantBufferID constantBufferID = m_boundConstantBuffers[slot];
		if (constantBufferID == RendererUtils::InvalidID)
		{
			continue;
		}

		WebGLConstantBuffer* constantBuffer = dynamic_cast<WebGLConstantBuffer*>(GetConstantBuffer(constantBufferID));
		if (!constantBuffer || !constantBuffer->m_gpuBuffer)
		{
			continue;
		}

		WebGLGPUBuffer* gpuBuffer = static_cast<WebGLGPUBuffer*>(constantBuffer->m_gpuBuffer);
		gpuBuffer->UpdateGPUBuffer(); // Catches up on updates made off the GL thread
		uint32_t handle = gpuBuffer->GetHandle();
		if (handle != m_boundConstantBufferHandles[slot])
		{
			glBindBufferBase(GL_UNIFORM_BUFFER, (GLuint) slot, (GLuint) handle);
			m_boundConstantBufferHandles[slot] = handle;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::FlushTextures()
{
	for (int slot = 0; slot < MAX_WEBGL_TEXTURE_SLOTS; ++slot)
	{
		WebGLTexture* texture = dynamic_cast<WebGLTexture*>(GetBoundTexture(slot));
		uint32_t handle = texture ? texture->GetOrUploadHandle() : m_nullTexture;
		if (handle != m_boundTextureHandles[slot])
		{
			glActiveTexture(GL_TEXTURE0 + (GLenum) slot);
			glBindTexture(GL_TEXTURE_2D, (GLuint) handle);
			m_boundTextureHandles[slot] = handle;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLRenderer::SetUpVertexAttributes()
{
	Shader* boundShader = GetBoundShader();
	WebGLShader* shader = static_cast<WebGLShader*>(boundShader);
	std::vector<InputLayoutAttribute> const& attributes = shader->m_config.m_inputLayout.m_attributes;

	int numAttributes = (int) attributes.size();
	for (int attributeIndex = 0; attributeIndex < numAttributes; ++attributeIndex)
	{
		InputLayoutAttribute const& attribute = attributes[attributeIndex];
		GLuint location = (GLuint) attributeIndex;
		WebGLInputSlot const& inputSlot = m_inputSlots[attribute.m_inputSlot < MAX_WEBGL_INPUT_SLOTS ? attribute.m_inputSlot : 0];
		if (!inputSlot.m_buffer || inputSlot.m_buffer->GetHandle() == 0)
		{
			glDisableVertexAttribArray(location);
			continue;
		}

		glBindBuffer(GL_ARRAY_BUFFER, (GLuint) inputSlot.m_buffer->GetHandle());
		glEnableVertexAttribArray(location);
		SetVertexAttributePointer(location, attribute.m_format, (GLsizei) inputSlot.m_stride, (uintptr_t) attribute.m_alignedByteOffset);
		glVertexAttribDivisor(location, attribute.m_isPerInstance ? 1 : 0);
	}

	for (int attributeIndex = numAttributes; attributeIndex < m_numEnabledAttributes; ++attributeIndex)
	{
		glDisableVertexAttribArray((GLuint) attributeIndex);
	}
	m_numEnabledAttributes = numAttributes;
}

#endif // RENDERER_WEBGL
