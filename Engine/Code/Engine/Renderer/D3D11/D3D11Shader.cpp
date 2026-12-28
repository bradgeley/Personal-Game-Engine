// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_D3D11)

#include "D3D11Shader.h"
#include "D3D11Internal.h"
#include "D3D11Renderer.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Renderer/InputLayout.h"
#include "Engine/Renderer/ShaderCache.h"



//----------------------------------------------------------------------------------------------------------------------
DWORD GetCompileFlags()
{
	DWORD compileFlags = 0;
	#if defined (_DEBUG)
	{
		compileFlags |= D3DCOMPILE_DEBUG;
		compileFlags |= D3DCOMPILE_WARNINGS_ARE_ERRORS;
		compileFlags |= D3DCOMPILE_SKIP_OPTIMIZATION;
	}
	#else 
	{
		compileFlags |= D3DCOMPILE_OPTIMIZATION_LEVEL3;
	}
	#endif
	return compileFlags;
}



//----------------------------------------------------------------------------------------------------------------------
D3D11Shader::D3D11Shader(ShaderConfig const& config) : Shader(config)
{
}



//----------------------------------------------------------------------------------------------------------------------
bool D3D11Shader::IsValid()
{
	bool isVertexShaderValid = m_vertexShader != nullptr;
	bool isPixelShaderValid = m_pixelShader != nullptr;
	bool isInputLayoutValid = m_inputLayout != nullptr;
	return isVertexShaderValid && isPixelShaderValid && isInputLayoutValid;
}



//----------------------------------------------------------------------------------------------------------------------
void D3D11Shader::ReleaseResources()
{
	DX_SAFE_RELEASE(m_pixelShader);
	DX_SAFE_RELEASE(m_vertexShader);
	DX_SAFE_RELEASE(m_inputLayout);
}



//----------------------------------------------------------------------------------------------------------------------
DXGI_FORMAT GetD3D11Format(InputLayoutAttributeFormat format)
{
	switch (format)
	{
	case InputLayoutAttributeFormat::Float1:		return DXGI_FORMAT_R32_FLOAT;
	case InputLayoutAttributeFormat::Float2:		return DXGI_FORMAT_R32G32_FLOAT;
	case InputLayoutAttributeFormat::Float3:		return DXGI_FORMAT_R32G32B32_FLOAT;
	case InputLayoutAttributeFormat::Float4:		return DXGI_FORMAT_R32G32B32A32_FLOAT;
	case InputLayoutAttributeFormat::Rgba8:			return DXGI_FORMAT_R8G8B8A8_UNORM;
	case InputLayoutAttributeFormat::Uint1:			return DXGI_FORMAT_R32_UINT;
	case InputLayoutAttributeFormat::Uint2:			return DXGI_FORMAT_R32G32_UINT;
	case InputLayoutAttributeFormat::Uint3:			return DXGI_FORMAT_R32G32B32_UINT;
	case InputLayoutAttributeFormat::Uint4:			return DXGI_FORMAT_R32G32B32A32_UINT;
	case InputLayoutAttributeFormat::R8_UNORM:		return DXGI_FORMAT_R8_UNORM;
	case InputLayoutAttributeFormat::R8_UINT:		return DXGI_FORMAT_R8_UINT;
	case InputLayoutAttributeFormat::R8G8B8A8_UINT: return DXGI_FORMAT_R8G8B8A8_UINT;
	default:              
		ERROR_AND_DIE("Unsupported InputLayoutAttributeFormat");
		//return DXGI_FORMAT_UNKNOWN;
	}
}



//----------------------------------------------------------------------------------------------------------------------
ID3D11InputLayout* D3D11Shader::GetD3D11InputLayout()
{
	ASSERT_OR_DIE(m_inputLayout, StringUtils::StringF("Shader %s has no valid input layout, has it been compiled?", m_config.m_name.ToCStr()));
	return m_inputLayout;
}



//----------------------------------------------------------------------------------------------------------------------
// Compiles one entry point, or loads it if it's been compiled before
//
static std::vector<uint8_t> GetByteCode(ShaderConfig const& config, std::string const& sourceCode, std::string const& entryPoint, char const* profile)
{
	DWORD const compileFlags = GetCompileFlags();
	std::string const compiler = StringUtils::StringF("D3DCompile %d %s %u", D3D_COMPILER_VERSION, profile, compileFlags);
	uint64_t const key = ShaderCache::MakeKey(config, sourceCode, entryPoint, compiler);
	std::vector<uint8_t> result;
	if (ShaderCache::Load(config, entryPoint, key, result))
	{
		return result;
	}

	ID3DBlob* byteCode = nullptr;
	ID3DBlob* errorBuffer = nullptr;
	HRESULT const compileResult = D3DCompile(
		sourceCode.c_str(),
		sourceCode.size(),
		config.m_sourceFilePath.c_str(), // So includes are found next to the shader
		nullptr,
		D3D_COMPILE_STANDARD_FILE_INCLUDE,
		entryPoint.c_str(),
		profile,
		compileFlags,
		0,
		&byteCode,
		&errorBuffer);

	if (FAILED(compileResult) || !byteCode)
	{
		std::string const noError = StringUtils::StringF("Failed to compile %s (%s, no error message).", config.m_name.ToCStr(), entryPoint.c_str());
		ERROR_AND_DIE(errorBuffer ? std::string((char const*) errorBuffer->GetBufferPointer()) : noError);
	}

	uint8_t const* bytes = static_cast<uint8_t const*>(byteCode->GetBufferPointer());
	result.assign(bytes, bytes + byteCode->GetBufferSize());
	ShaderCache::Save(config, entryPoint, key, result.data(), result.size());

	DX_SAFE_RELEASE(byteCode);
	DX_SAFE_RELEASE(errorBuffer); // A successful compile can still have warnings
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
bool D3D11Shader::FullCompileFromSource(std::string const& sourceCode)
{
	ID3D11Device* device = D3D11Renderer::Get()->GetDevice();

	std::vector<uint8_t> const pixelByteCode = GetByteCode(m_config, sourceCode, m_config.m_pixelEntry, "ps_5_0");
	HRESULT const pixelShaderResult = device->CreatePixelShader(pixelByteCode.data(), pixelByteCode.size(), nullptr, &m_pixelShader);
	ASSERT_OR_DIE(SUCCEEDED(pixelShaderResult), "Failed to create pixel shader.");

	std::vector<uint8_t> const vertexByteCode = GetByteCode(m_config, sourceCode, m_config.m_vertexEntry, "vs_5_0");
	HRESULT const vertexShaderResult = device->CreateVertexShader(vertexByteCode.data(), vertexByteCode.size(), nullptr, &m_vertexShader);
	ASSERT_OR_DIE(SUCCEEDED(vertexShaderResult), "Failed to create vertex shader.");

	#if defined(_DEBUG)
		m_pixelShader->SetPrivateData(WKPDID_D3DDebugObjectName, (UINT) strlen("PixelShader"), "PixelShader");
		m_vertexShader->SetPrivateData(WKPDID_D3DDebugObjectName, (UINT) strlen("VertexShader"), "VertexShader");
	#endif

	CreateInputLayout(vertexByteCode.data(), vertexByteCode.size());
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool D3D11Shader::CreateInputLayout(void const* byteCode, size_t byteCodeSize)
{
	ID3D11Device* device = D3D11Renderer::Get()->GetDevice();
	ASSERT_OR_DIE(device, "No device found in D3D11Renderer");

	constexpr int maxElements = 20;
	D3D11_INPUT_ELEMENT_DESC vertexDesc[maxElements];

	int numElements = (int) m_config.m_inputLayout.m_attributes.size();
	ASSERT_OR_DIE(numElements <= maxElements, "Too many input layout elements, raise the max.");

	for (int i = 0; i < numElements; ++i)
	{
		InputLayoutAttribute const& attribute = m_config.m_inputLayout.m_attributes[i];
		vertexDesc[i].SemanticName = attribute.m_semantic.ToCStr();
		vertexDesc[i].SemanticIndex = attribute.m_semanticIndex;
		vertexDesc[i].Format = GetD3D11Format(attribute.m_format);
		vertexDesc[i].InputSlot = attribute.m_inputSlot;
		vertexDesc[i].AlignedByteOffset = attribute.m_alignedByteOffset;
		vertexDesc[i].InputSlotClass = attribute.m_isPerInstance ? D3D11_INPUT_PER_INSTANCE_DATA : D3D11_INPUT_PER_VERTEX_DATA;
		vertexDesc[i].InstanceDataStepRate = attribute.m_isPerInstance ? 1 : 0;
	}

	HRESULT result = device->CreateInputLayout(
		vertexDesc,
		numElements,
		byteCode,
		byteCodeSize,
		&m_inputLayout
	);

	ASSERT_OR_DIE(SUCCEEDED(result), StringUtils::StringF("Failed to create input layout for %s", m_config.m_name.ToCStr()));

	#if defined(_DEBUG)
		std::string inputLayoutString = StringUtils::StringF("Input Layout: %s", m_config.m_name.ToCStr());
		m_inputLayout->SetPrivateData(WKPDID_D3DDebugObjectName, (int) inputLayoutString.size(), inputLayoutString.data());
	#endif

	return true;
}

#endif // RENDERER_D3D11