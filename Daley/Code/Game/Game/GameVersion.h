// Bradley Christensen - 2022-2026
#pragma once
#include <string>



//----------------------------------------------------------------------------------------------------------------------
// GameVersion
//
// release.phase.save.build, e.g. 0.0.5.753:
// - release: 0 until the game is released
// - phase: 0 pre-alpha, 1 alpha, 2 beta
// - save: SaveGame::s_currentVersion
// - build: how many commits the repo has, written by the build (BuildScripts/WriteBuildNumber.ps1, or CMake for the web)
//
namespace GameVersion
{
	constexpr int s_releaseVersion = 0;
	constexpr int s_phaseVersion = 0;

	int GetBuildNumber();
	std::string GetVersionString(); // "0.0.5.753"
}
