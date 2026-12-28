// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct ShaderConfig;



//----------------------------------------------------------------------------------------------------------------------
// Compiled shaders are kept on the disk, because the optimizer can take seconds for a big one. A saved one is only used for exactly the same
// source code, includes and compiler, so there's never a need to delete them. Every function is safe to call from several threads
//
namespace ShaderCache
{
	// Changes with anything that the compiled code depends on. compiler is everything else that matters, like its version and options
	uint64_t MakeKey(ShaderConfig const& config, std::string const& sourceCode, std::string const& entryPoint, std::string const& compiler);

	bool Load(ShaderConfig const& config, std::string const& entryPoint, uint64_t key, std::vector<uint8_t>& out_byteCode); // False if there's none, or it's an old one
	void Save(ShaderConfig const& config, std::string const& entryPoint, uint64_t key, void const* byteCode, size_t byteCodeSize); // Does nothing if the folder is read-only
}
