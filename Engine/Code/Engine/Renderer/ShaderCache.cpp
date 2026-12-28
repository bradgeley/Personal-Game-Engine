// Bradley Christensen - 2022-2026
#include "ShaderCache.h"
#include "Shader.h"
#include "Engine/Core/FileUtils.h"
#include <cstring>
#include <filesystem>
#include <set>
#include <sstream>



//----------------------------------------------------------------------------------------------------------------------
static constexpr char const* SHADER_CACHE_FOLDER = "Temp/ShaderCache/";
static constexpr uint32_t FILE_START = 0x43444853; // SHDC, and then the version of this file format
static constexpr uint32_t FILE_VERSION = 1;
static constexpr uint64_t HASH_START = 14695981039346656037ull; // FNV-1a
static constexpr uint64_t HASH_MULTIPLIER = 1099511628211ull;



//----------------------------------------------------------------------------------------------------------------------
// At the start of each file
//
struct ShaderCacheHeader
{
	uint32_t m_start			= FILE_START;
	uint32_t m_version			= FILE_VERSION;
	uint64_t m_key				= 0;
	uint64_t m_byteCodeHash		= 0;	// So a file that's cut off or damaged doesn't count
};



//----------------------------------------------------------------------------------------------------------------------
static uint64_t AddToHash(uint64_t hash, void const* data, size_t size)
{
	uint8_t const* bytes = static_cast<uint8_t const*>(data);
	for (size_t byteIndex = 0; byteIndex < size; ++byteIndex)
	{
		hash = (hash ^ bytes[byteIndex]) * HASH_MULTIPLIER;
	}
	return hash;
}



//----------------------------------------------------------------------------------------------------------------------
static uint64_t AddTextToHash(uint64_t hash, std::string const& text)
{
	uint64_t const length = text.size(); // So "ab" and "c" isn't the same as "a" and "bc"
	hash = AddToHash(hash, &length, sizeof(length));
	return AddToHash(hash, text.data(), text.size());
}



//----------------------------------------------------------------------------------------------------------------------
// The name of the file that this line includes, or an empty string
//
static std::string GetIncludedFile(std::string const& line)
{
	size_t const hashSign = line.find_first_not_of(" \t");
	if (hashSign == std::string::npos || line[hashSign] != '#')
	{
		return "";
	}
	size_t const word = line.find_first_not_of(" \t", hashSign + 1);
	if (word == std::string::npos || line.compare(word, strlen("include"), "include") != 0)
	{
		return "";
	}
	size_t const start = line.find_first_of("\"<", word);
	size_t const end = start != std::string::npos ? line.find_first_of("\">", start + 1) : std::string::npos;
	return end != std::string::npos ? line.substr(start + 1, end - start - 1) : "";
}



//----------------------------------------------------------------------------------------------------------------------
// Every include counts, even one that an #if leaves out. Files that aren't found don't, the compiler complains about them if it needs them
//
static uint64_t AddSourceToHash(uint64_t hash, std::string const& sourceCode, std::string const& folder, std::set<std::string>& includedFiles)
{
	hash = AddTextToHash(hash, sourceCode);

	std::istringstream lines(sourceCode);
	std::string line;
	while (std::getline(lines, line))
	{
		std::string const name = GetIncludedFile(line);
		std::string const path = folder + name;
		std::error_code error;
		if (name.empty() || !std::filesystem::exists(path, error) || !includedFiles.insert(path).second)
		{
			continue;
		}
		std::string includedCode;
		FileUtils::FileReadToString(path, includedCode);
		hash = AddSourceToHash(hash, includedCode, path.substr(0, path.find_last_of("/\\") + 1), includedFiles);
	}
	return hash;
}



//----------------------------------------------------------------------------------------------------------------------
// One for each entry point, so a changed shader replaces its old file
//
static std::string GetFilePath(ShaderConfig const& config, std::string const& entryPoint)
{
	std::string const name = std::filesystem::path(config.m_sourceFilePath).stem().string();
	#if defined(_DEBUG)
		return SHADER_CACHE_FOLDER + name + "_" + entryPoint + "_Debug.bin";
	#else
		return SHADER_CACHE_FOLDER + name + "_" + entryPoint + ".bin";
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
uint64_t ShaderCache::MakeKey(ShaderConfig const& config, std::string const& sourceCode, std::string const& entryPoint, std::string const& compiler)
{
	std::string const folder = config.m_sourceFilePath.substr(0, config.m_sourceFilePath.find_last_of("/\\") + 1);
	std::set<std::string> includedFiles;
	uint64_t hash = AddTextToHash(HASH_START, compiler);
	hash = AddTextToHash(hash, entryPoint);
	hash = AddTextToHash(hash, config.m_sourceFilePath);
	return AddSourceToHash(hash, sourceCode, folder, includedFiles);
}



//----------------------------------------------------------------------------------------------------------------------
bool ShaderCache::Load(ShaderConfig const& config, std::string const& entryPoint, uint64_t key, std::vector<uint8_t>& out_byteCode)
{
	std::string const path = GetFilePath(config, entryPoint);
	std::error_code error;
	std::vector<uint8_t> file;
	if (!std::filesystem::exists(path, error) || FileUtils::FileReadToBuffer(path, file) <= static_cast<int>(sizeof(ShaderCacheHeader)))
	{
		return false;
	}

	ShaderCacheHeader header;
	memcpy(&header, file.data(), sizeof(header));
	size_t const byteCodeSize = file.size() - sizeof(header);
	bool const isRightOne = header.m_start == FILE_START && header.m_version == FILE_VERSION && header.m_key == key;
	if (!isRightOne || header.m_byteCodeHash != AddToHash(HASH_START, file.data() + sizeof(header), byteCodeSize))
	{
		return false;
	}
	out_byteCode.assign(file.begin() + sizeof(header), file.end());
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void ShaderCache::Save(ShaderConfig const& config, std::string const& entryPoint, uint64_t key, void const* byteCode, size_t byteCodeSize)
{
	ShaderCacheHeader header;
	header.m_key = key;
	header.m_byteCodeHash = AddToHash(HASH_START, byteCode, byteCodeSize);

	std::vector<uint8_t> file(sizeof(header) + byteCodeSize);
	memcpy(file.data(), &header, sizeof(header));
	memcpy(file.data() + sizeof(header), byteCode, byteCodeSize);
	FileUtils::FileReplace(GetFilePath(config, entryPoint), file.data(), file.size());
}
