// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>
#include <string>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// FileUtils
//
// Common functions for reading and writing to files
// All functions return the number of bytes read/written
//

namespace FileUtils 
{
	//----------------------------------------------------------------------------------------------------------------------
	// Write files to disk
	//
	int FileWriteFromBuffer(const std::string& filepath, const uint8_t* bufferData, size_t bufferSize, bool makeDirs = true);
	int FileWriteFromBuffer(const std::string& filepath, const std::vector<uint8_t>& buffer, bool makeDirs = true);
	int FileWriteFromString(const std::string& filepath, const std::string& string, bool makeDirs = true);

	// Writes to filepath + ".tmp" then swaps it in, so a crash or failure partway through leaves the existing file alone.
	// Returns false if it failed.
	bool FileReplace(const std::string& filepath, const uint8_t* bufferData, size_t bufferSize);

	// Web build: copies the folders mounted on IndexedDB (see the game's pre.js) back to the browser's storage, so they survive a reload.
	// Safe from any thread; it runs later on the browser thread. Does nothing on other platforms.
	void FlushPersistentStorage();



	//----------------------------------------------------------------------------------------------------------------------
	// Read files from disk
	//
	int FileReadToBuffer(const std::string& filepath, uint8_t* bufferData, size_t bufferSize);
	int FileReadToBuffer(const std::string& filepath, std::vector<uint8_t>& buffer);
	int FileReadToString(const std::string& filepath, std::string& string);



	//----------------------------------------------------------------------------------------------------------------------
	// Utility functions
	//
	int GetFileSize(const std::string& filepath);
	bool FileMakeDirsInPath(const std::string& filepath);
}


