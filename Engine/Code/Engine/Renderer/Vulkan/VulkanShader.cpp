// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanShader.h"
#include "VulkanRenderer.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Renderer/InputLayout.h"
#include "Engine/Renderer/ShaderCache.h"
#include <atomic>
#include <string>
#include <unordered_map>
#include <unknwn.h>	// COM types dxcapi.h needs, which WIN32_LEAN_AND_MEAN leaves out of windows.h
#include <objidl.h>
#include <oleauto.h>
#include <dxc/dxcapi.h>



//----------------------------------------------------------------------------------------------------------------------
static std::atomic<uint32_t> s_nextShaderUniqueID = 1;



//----------------------------------------------------------------------------------------------------------------------
// SPIR-V opcodes and decorations read when matching vertex inputs to the input layout
constexpr uint32_t SPIRV_MAGIC_NUMBER				= 0x07230203;
constexpr uint32_t SPIRV_HEADER_WORD_COUNT			= 5;
constexpr uint32_t SPIRV_OP_EXTENSION				= 10;
constexpr uint32_t SPIRV_OP_VARIABLE				= 59;
constexpr uint32_t SPIRV_OP_DECORATE				= 71;
constexpr uint32_t SPIRV_OP_DECORATE_ID				= 332;
constexpr uint32_t SPIRV_OP_DECORATE_STRING			= 5632;
constexpr uint32_t SPIRV_OP_MEMBER_DECORATE_STRING	= 5633;
constexpr uint32_t SPIRV_DECORATION_LOCATION		= 30;
constexpr uint32_t SPIRV_DECORATION_COUNTER_BUFFER	= 5634; // The first of the -fspv-reflect decorations
constexpr uint32_t SPIRV_DECORATION_USER_SEMANTIC	= 5635;
constexpr uint32_t SPIRV_DECORATION_USER_TYPE		= 5636; // The last of the -fspv-reflect decorations
constexpr uint32_t SPIRV_STORAGE_CLASS_INPUT		= 1;



//----------------------------------------------------------------------------------------------------------------------
static VkFormat GetVulkanFormat(InputLayoutAttributeFormat format)
{
	switch (format)
	{
		case InputLayoutAttributeFormat::Float1:		return VK_FORMAT_R32_SFLOAT;
		case InputLayoutAttributeFormat::Float2:		return VK_FORMAT_R32G32_SFLOAT;
		case InputLayoutAttributeFormat::Float3:		return VK_FORMAT_R32G32B32_SFLOAT;
		case InputLayoutAttributeFormat::Float4:		return VK_FORMAT_R32G32B32A32_SFLOAT;
		case InputLayoutAttributeFormat::Rgba8:			return VK_FORMAT_R8G8B8A8_UNORM;
		case InputLayoutAttributeFormat::Uint1:			return VK_FORMAT_R32_UINT;
		case InputLayoutAttributeFormat::Uint2:			return VK_FORMAT_R32G32_UINT;
		case InputLayoutAttributeFormat::Uint3:			return VK_FORMAT_R32G32B32_UINT;
		case InputLayoutAttributeFormat::Uint4:			return VK_FORMAT_R32G32B32A32_UINT;
		case InputLayoutAttributeFormat::R8_UNORM:		return VK_FORMAT_R8_UNORM;
		case InputLayoutAttributeFormat::R8_UINT:		return VK_FORMAT_R8_UINT;
		case InputLayoutAttributeFormat::R8G8B8A8_UINT:	return VK_FORMAT_R8G8B8A8_UINT;
		default:										break;
	}
	ERROR_AND_DIE("Unsupported InputLayoutAttributeFormat");
}



//----------------------------------------------------------------------------------------------------------------------
static std::wstring ToWide(std::string const& text)
{
	return std::wstring(text.begin(), text.end());
}



//----------------------------------------------------------------------------------------------------------------------
// Compiles one entry point to SPIR-V. Dies with DXC's errors on failure, like D3D11Shader does with D3DCompile's.
static std::vector<uint32_t> CompileHlslToSpirv(std::string const& sourceCode, ShaderConfig const& config, std::string const& entryPoint, wchar_t const* profile)
{
	DxcCreateInstanceProc createInstance = (DxcCreateInstanceProc) VulkanRenderer::GetDxcCreateInstanceFunction();
	ASSERT_OR_DIE(createInstance, "dxcompiler.dll is not loaded, can't compile shaders for Vulkan");

	IDxcUtils* utils = nullptr;
	IDxcCompiler3* compiler = nullptr;
	IDxcIncludeHandler* includeHandler = nullptr;
	HRESULT hr = createInstance(CLSID_DxcUtils, __uuidof(IDxcUtils), (void**) &utils);
	ASSERT_OR_DIE(SUCCEEDED(hr) && utils, "Failed to create IDxcUtils");
	hr = createInstance(CLSID_DxcCompiler, __uuidof(IDxcCompiler3), (void**) &compiler);
	ASSERT_OR_DIE(SUCCEEDED(hr) && compiler, "Failed to create IDxcCompiler3");
	hr = utils->CreateDefaultIncludeHandler(&includeHandler);
	ASSERT_OR_DIE(SUCCEEDED(hr) && includeHandler, "Failed to create DXC include handler");

	std::wstring const sourceName = ToWide(config.m_sourceFilePath);
	std::wstring const entry = ToWide(entryPoint);
	std::string sourceDirectory = config.m_sourceFilePath;
	size_t const lastSlash = sourceDirectory.find_last_of("/\\");
	sourceDirectory = (lastSlash == std::string::npos) ? std::string(".") : sourceDirectory.substr(0, lastSlash);
	std::wstring const includeDirectory = ToWide(sourceDirectory);

	// The register shifts keep b#, t# and s# from colliding, all in descriptor set 0 (see VulkanInternal.h).
	// dx layout packs cbuffers like D3D11, so the C++ constant structs don't change.
	std::wstring const constantBufferShift	= std::to_wstring(VULKAN_CONSTANT_BUFFER_BINDING_SHIFT);
	std::wstring const textureShift			= std::to_wstring(VULKAN_TEXTURE_BINDING_SHIFT);
	std::wstring const samplerShift			= std::to_wstring(VULKAN_SAMPLER_BINDING_SHIFT);
	std::wstring const uavShift				= std::to_wstring(VULKAN_UAV_BINDING_SHIFT);
	std::vector<wchar_t const*> args =
	{
		sourceName.c_str(),
		L"-E", entry.c_str(),
		L"-T", profile,
		L"-I", includeDirectory.c_str(),
		L"-spirv",
		L"-fspv-target-env=vulkan1.3",
		L"-fvk-use-dx-layout",
		L"-fspv-reflect",
		L"-fvk-b-shift", constantBufferShift.c_str(), L"0",
		L"-fvk-t-shift", textureShift.c_str(), L"0",
		L"-fvk-s-shift", samplerShift.c_str(), L"0",
		L"-fvk-u-shift", uavShift.c_str(), L"0",
	};
	#if defined(_DEBUG)
		args.push_back(L"-Od");
		args.push_back(L"-Zi");
	#else
		args.push_back(L"-O3");
	#endif

	DxcBuffer sourceBuffer = {};
	sourceBuffer.Ptr = sourceCode.data();
	sourceBuffer.Size = sourceCode.size();
	sourceBuffer.Encoding = DXC_CP_UTF8;

	IDxcResult* result = nullptr;
	hr = compiler->Compile(&sourceBuffer, args.data(), (UINT32) args.size(), includeHandler, __uuidof(IDxcResult), (void**) &result);
	ASSERT_OR_DIE(SUCCEEDED(hr) && result, "DXC Compile call failed");

	HRESULT compileStatus = E_FAIL;
	result->GetStatus(&compileStatus);

	IDxcBlobUtf8* errors = nullptr;
	result->GetOutput(DXC_OUT_ERRORS, __uuidof(IDxcBlobUtf8), (void**) &errors, nullptr);
	if (FAILED(compileStatus))
	{
		std::string errorText = StringUtils::StringF("Failed to compile %s (%s) for Vulkan:\n", config.m_name.ToCStr(), entryPoint.c_str());
		if (errors && errors->GetStringLength() > 0)
		{
			errorText += errors->GetStringPointer();
		}
		ERROR_AND_DIE(errorText);
	}

	std::vector<uint32_t> spirv;
	IDxcBlob* object = nullptr;
	result->GetOutput(DXC_OUT_OBJECT, __uuidof(IDxcBlob), (void**) &object, nullptr);
	if (object && object->GetBufferSize() >= sizeof(uint32_t))
	{
		spirv.resize(object->GetBufferSize() / sizeof(uint32_t));
		memcpy(spirv.data(), object->GetBufferPointer(), spirv.size() * sizeof(uint32_t));
	}

	if (object)
	{
		object->Release();
	}
	if (errors)
	{
		errors->Release();
	}
	result->Release();
	includeHandler->Release();
	compiler->Release();
	utils->Release();

	ASSERT_OR_DIE(!spirv.empty(), StringUtils::StringF("DXC produced no SPIR-V for %s (%s)", config.m_name.ToCStr(), entryPoint.c_str()));
	return spirv;
}



//----------------------------------------------------------------------------------------------------------------------
// So shaders are compiled again after dxcompiler.dll is updated
//
static std::string GetCompilerVersion()
{
	DxcCreateInstanceProc createInstance = (DxcCreateInstanceProc) VulkanRenderer::GetDxcCreateInstanceFunction();
	ASSERT_OR_DIE(createInstance, "dxcompiler.dll is not loaded, can't compile shaders for Vulkan");

	UINT32 major = 0;
	UINT32 minor = 0;
	UINT32 numCommits = 0;
	IDxcVersionInfo* versionInfo = nullptr;
	if (SUCCEEDED(createInstance(CLSID_DxcCompiler, __uuidof(IDxcVersionInfo), (void**) &versionInfo)) && versionInfo)
	{
		versionInfo->GetVersion(&major, &minor);
		IDxcVersionInfo2* commitInfo = nullptr;
		if (SUCCEEDED(versionInfo->QueryInterface(__uuidof(IDxcVersionInfo2), (void**) &commitInfo)) && commitInfo)
		{
			char* commitHash = nullptr;
			commitInfo->GetCommitInfo(&numCommits, &commitHash);
			CoTaskMemFree(commitHash);
			commitInfo->Release();
		}
		versionInfo->Release();
	}
	return StringUtils::StringF("DXC %u.%u.%u", major, minor, numCommits);
}



//----------------------------------------------------------------------------------------------------------------------
// Compiles one entry point, or loads it if it's been compiled before
//
static std::vector<uint32_t> GetSpirv(std::string const& sourceCode, ShaderConfig const& config, std::string const& entryPoint, wchar_t const* profile)
{
	// The version goes up when the options in CompileHlslToSpirv change
	static constexpr int s_optionsVersion = 1;
	std::string compiler = StringUtils::StringF("%s options %d shifts %d %d %d %d", GetCompilerVersion().c_str(), s_optionsVersion,
		(int) VULKAN_CONSTANT_BUFFER_BINDING_SHIFT, (int) VULKAN_TEXTURE_BINDING_SHIFT, (int) VULKAN_SAMPLER_BINDING_SHIFT, (int) VULKAN_UAV_BINDING_SHIFT);
	#if defined(_DEBUG)
		compiler += " debug";
	#endif

	std::string const cacheName = "Vulkan_" + entryPoint; // D3D11 has its own
	uint64_t const key = ShaderCache::MakeKey(config, sourceCode, entryPoint, compiler);
	std::vector<uint8_t> bytes;
	if (ShaderCache::Load(config, cacheName, key, bytes) && bytes.size() % sizeof(uint32_t) == 0)
	{
		std::vector<uint32_t> spirv(bytes.size() / sizeof(uint32_t));
		memcpy(spirv.data(), bytes.data(), bytes.size());
		return spirv;
	}

	std::vector<uint32_t> const spirv = CompileHlslToSpirv(sourceCode, config, entryPoint, profile);
	ShaderCache::Save(config, cacheName, key, spirv.data(), spirv.size() * sizeof(uint32_t));
	return spirv;
}



//----------------------------------------------------------------------------------------------------------------------
static VkShaderModule CreateShaderModule(std::vector<uint32_t> const& spirv)
{
	VkShaderModuleCreateInfo createInfo = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
	createInfo.codeSize = spirv.size() * sizeof(uint32_t);
	createInfo.pCode = spirv.data();

	VkShaderModule module = VK_NULL_HANDLE;
	VK_CHECK(vkCreateShaderModule(VulkanRenderer::Get()->GetDevice(), &createInfo, nullptr, &module), "Failed to create shader module");
	return module;
}



//----------------------------------------------------------------------------------------------------------------------
// Upper case, so semantics match regardless of case like they do in D3D11
static std::string GetUpperCase(char const* text)
{
	std::string result = text;
	for (char& c : result)
	{
		if (c >= 'a' && c <= 'z')
		{
			c = (char) (c - 'a' + 'A');
		}
	}
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
// Reads the location DXC gave each vertex shader input, keyed by its HLSL semantic in upper case
static std::unordered_map<std::string, uint32_t> GetVertexInputLocationsBySemantic(std::vector<uint32_t> const& spirv)
{
	std::unordered_map<uint32_t, uint32_t> locationByID;
	std::unordered_map<uint32_t, std::string> semanticByID;
	std::vector<uint32_t> inputVariableIDs;

	ASSERT_OR_DIE(spirv.size() > SPIRV_HEADER_WORD_COUNT && spirv[0] == SPIRV_MAGIC_NUMBER, "Invalid SPIR-V");

	size_t wordIndex = SPIRV_HEADER_WORD_COUNT;
	while (wordIndex < spirv.size())
	{
		uint32_t const firstWord = spirv[wordIndex];
		uint32_t const wordCount = firstWord >> 16;
		uint32_t const opcode = firstWord & 0xFFFF;
		if (wordCount == 0 || wordIndex + wordCount > spirv.size())
		{
			break;
		}

		uint32_t const* operands = spirv.data() + wordIndex + 1; // Not spirv[], which asserts on a 1-word instruction at the end
		if (opcode == SPIRV_OP_DECORATE && wordCount >= 4 && operands[1] == SPIRV_DECORATION_LOCATION)
		{
			locationByID[operands[0]] = operands[2];
		}
		else if (opcode == SPIRV_OP_DECORATE_STRING && wordCount >= 4 && operands[1] == SPIRV_DECORATION_USER_SEMANTIC)
		{
			char const* semantic = reinterpret_cast<char const*>(&operands[2]);
			semanticByID[operands[0]] = GetUpperCase(semantic);
		}
		else if (opcode == SPIRV_OP_VARIABLE && wordCount >= 4 && operands[2] == SPIRV_STORAGE_CLASS_INPUT)
		{
			inputVariableIDs.push_back(operands[1]);
		}

		wordIndex += wordCount;
	}

	std::unordered_map<std::string, uint32_t> result;
	for (uint32_t id : inputVariableIDs)
	{
		auto locationIt = locationByID.find(id);
		auto semanticIt = semanticByID.find(id);
		if (locationIt != locationByID.end() && semanticIt != semanticByID.end())
		{
			result[semanticIt->second] = locationIt->second;
		}
	}
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsReflectionDecoration(uint32_t decoration)
{
	return decoration >= SPIRV_DECORATION_COUNTER_BUFFER && decoration <= SPIRV_DECORATION_USER_TYPE;
}



//----------------------------------------------------------------------------------------------------------------------
// -fspv-reflect adds the HLSL semantics that GetVertexInputLocationsBySemantic reads, but they need two GOOGLE device
// extensions. They're only names, so they're taken back out before the driver sees the module.
//
static std::vector<uint32_t> StripReflectionInfo(std::vector<uint32_t> const& spirv)
{
	std::vector<uint32_t> result(spirv.begin(), spirv.begin() + SPIRV_HEADER_WORD_COUNT);
	result.reserve(spirv.size());

	size_t wordIndex = SPIRV_HEADER_WORD_COUNT;
	while (wordIndex < spirv.size())
	{
		uint32_t const wordCount = spirv[wordIndex] >> 16;
		uint32_t const opcode = spirv[wordIndex] & 0xFFFF;
		if (wordCount == 0 || wordIndex + wordCount > spirv.size())
		{
			break;
		}

		uint32_t const* operands = spirv.data() + wordIndex + 1;
		bool isReflection = false;
		if (opcode == SPIRV_OP_EXTENSION && wordCount >= 2)
		{
			char const* extensionName = reinterpret_cast<char const*>(operands);
			isReflection = strncmp(extensionName, "SPV_GOOGLE_", 11) == 0;
		}
		else if ((opcode == SPIRV_OP_DECORATE_STRING || opcode == SPIRV_OP_DECORATE_ID || opcode == SPIRV_OP_DECORATE) && wordCount >= 3)
		{
			isReflection = IsReflectionDecoration(operands[1]);
		}
		else if (opcode == SPIRV_OP_MEMBER_DECORATE_STRING && wordCount >= 4)
		{
			isReflection = IsReflectionDecoration(operands[2]);
		}

		if (!isReflection)
		{
			result.insert(result.end(), spirv.begin() + wordIndex, spirv.begin() + wordIndex + wordCount);
		}
		wordIndex += wordCount;
	}
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
VulkanShader::VulkanShader(ShaderConfig const& config) : Shader(config)
{
	m_uniqueID = s_nextShaderUniqueID++;
}



//----------------------------------------------------------------------------------------------------------------------
VulkanShader::~VulkanShader()
{
	ReleaseResources();
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanShader::IsValid()
{
	return m_vertexModule != VK_NULL_HANDLE && m_pixelModule != VK_NULL_HANDLE;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanShader::ReleaseResources()
{
	VulkanRenderer* renderer = VulkanRenderer::Get();
	if (renderer)
	{
		renderer->OnShaderReleased(m_uniqueID);
		renderer->DeferReleaseShaderModule(m_vertexModule);
		renderer->DeferReleaseShaderModule(m_pixelModule);
	}
	m_vertexModule = VK_NULL_HANDLE;
	m_pixelModule = VK_NULL_HANDLE;
	m_vertexBindings.clear();
	m_vertexAttributes.clear();
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanShader::FullCompileFromSource(std::string const& sourceCode)
{
	ReleaseResources();

	std::vector<uint32_t> const pixelSpirv = GetSpirv(sourceCode, m_config, m_config.m_pixelEntry, L"ps_6_0");
	std::vector<uint32_t> const vertexSpirv = GetSpirv(sourceCode, m_config, m_config.m_vertexEntry, L"vs_6_0");

	m_pixelModule = CreateShaderModule(StripReflectionInfo(pixelSpirv));
	m_vertexModule = CreateShaderModule(StripReflectionInfo(vertexSpirv));

	VulkanRenderer* renderer = VulkanRenderer::Get();
	renderer->SetObjectName(VK_OBJECT_TYPE_SHADER_MODULE, (uint64_t) m_pixelModule, StringUtils::StringF("%s (pixel)", m_config.m_name.ToCStr()).c_str());
	renderer->SetObjectName(VK_OBJECT_TYPE_SHADER_MODULE, (uint64_t) m_vertexModule, StringUtils::StringF("%s (vertex)", m_config.m_name.ToCStr()).c_str());

	return BuildVertexInputs(vertexSpirv);
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t VulkanShader::GetUniqueID() const
{
	return m_uniqueID;
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanShader::BuildVertexInputs(std::vector<uint32_t> const& vertexSpirv)
{
	std::unordered_map<std::string, uint32_t> const locationsBySemantic = GetVertexInputLocationsBySemantic(vertexSpirv);

	constexpr uint32_t maxInputSlots = 20;
	uint32_t strideBySlot[maxInputSlots] = {};
	bool isSlotPerInstance[maxInputSlots] = {};
	bool isSlotUsed[maxInputSlots] = {};

	for (InputLayoutAttribute const& attribute : m_config.m_inputLayout.m_attributes)
	{
		ASSERT_OR_DIE(attribute.m_inputSlot < maxInputSlots, "Input slot out of range");
		strideBySlot[attribute.m_inputSlot] += (uint32_t) InputLayout::GetNumBytesForFormat(attribute.m_format);

		// HLSL semantics may be written with or without their index ("TEXCOORD" is "TEXCOORD0")
		std::string const semantic = GetUpperCase(attribute.m_semantic.ToCStr());
		std::string const semanticWithIndex = semantic + std::to_string(attribute.m_semanticIndex);
		auto locationIt = locationsBySemantic.find(semanticWithIndex);
		if (locationIt == locationsBySemantic.end() && attribute.m_semanticIndex == 0)
		{
			locationIt = locationsBySemantic.find(semantic);
		}
		if (locationIt == locationsBySemantic.end())
		{
			// In the layout but not read by this shader, which D3D11 allows too
			continue;
		}

		VkVertexInputAttributeDescription description = {};
		description.location = locationIt->second;
		description.binding = attribute.m_inputSlot;
		description.format = GetVulkanFormat(attribute.m_format);
		description.offset = attribute.m_alignedByteOffset;
		m_vertexAttributes.push_back(description);

		isSlotUsed[attribute.m_inputSlot] = true;
		isSlotPerInstance[attribute.m_inputSlot] = isSlotPerInstance[attribute.m_inputSlot] || attribute.m_isPerInstance;
	}

	for (uint32_t slot = 0; slot < maxInputSlots; ++slot)
	{
		if (!isSlotUsed[slot])
		{
			continue;
		}

		// The stride is set at bind time (dynamic state), like IASetVertexBuffers, but keep the layout's as a default
		VkVertexInputBindingDescription binding = {};
		binding.binding = slot;
		binding.stride = strideBySlot[slot];
		binding.inputRate = isSlotPerInstance[slot] ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX;
		m_vertexBindings.push_back(binding);
	}

	return true;
}

#endif // RENDERER_VULKAN
