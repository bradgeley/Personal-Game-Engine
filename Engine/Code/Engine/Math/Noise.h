// Bradley Christensen - 2022-2026
#pragma once
#include <cstddef>



//----------------------------------------------------------------------------------------------------------------------
// Noise Functions
//
// Credit: Adapted from SquirrelNoise4 (RawNoise) and Smooth Noise utilities v3 (SmoothNoise) by Squirrel Eiserloh,
// used under the Creative Commons Attribution 3.0 US license (CC-BY-3.0 US): https://creativecommons.org/licenses/by/3.0/us/
// Modified from the original: different bit-noise constants and shifts, restructured to use this engine's math types, and
// 64 bit, 0 to 1, and int range variants added.
//
namespace Noise
{
	//----------------------------------------------------------------------------------------------------------------------
	// Raw Noise
	// 
	// Returns uint between 0 and MAX_UINT
	//
	unsigned int GetRawNoise1D(int x, int seed);
	unsigned int GetRawNoise2D(int x, int y, int seed);
	size_t GetRawNoise1D_64(int x, size_t seed);

	//----------------------------------------------------------------------------------------------------------------------
	// Noise
	// 
	// Returns float between 0 and 1
	//
	float GetNoiseZeroToOne1D(int x, int seed);
	float GetNoiseZeroToOne2D(int x, int y, int seed);

	//----------------------------------------------------------------------------------------------------------------------
	// Fractal Noise
	// 
	// Returns float between -1 and 1
	//
	float GetFractalNoise1D(float position, float scale = 1.f, unsigned int numOctaves = 1, float octavePersistence = 0.5f, float octaveScale = 2.f, bool renormalize = true, unsigned int seed = 0);
	float GetFractalNoise2D(float x, float y, float scale = 1.f, unsigned int numOctaves = 1, float octavePersistence = 0.5f, float octaveScale = 2.f, bool renormalize = true, unsigned int seed = 0);

	//----------------------------------------------------------------------------------------------------------------------
	// Perlin Noise
	// 
	// Returns float between -1 and 1, smoother than fractal noise
	//
	float GetPerlinNoise1D(float position, float scale = 1.f, unsigned int numOctaves = 1, float octavePersistence = 0.5f, float octaveScale = 2.f, bool renormalize = true, unsigned int seed = 0);
	float GetPerlinNoise1D_01(float position, float scale = 1.f, unsigned int numOctaves = 1, float octavePersistence = 0.5f, float octaveScale = 2.f, bool renormalize = true, unsigned int seed = 0);
	float GetPerlinNoise2D(float x, float y, float scale = 1.f, unsigned int numOctaves = 1, float octavePersistence = 0.5f, float octaveScale = 2.f, bool renormalize = true, unsigned int seed = 0);
	float GetPerlinNoise2D_01(float x, float y, float scale = 1.f, unsigned int numOctaves = 1, float octavePersistence = 0.5f, float octaveScale = 2.f, bool renormalize = true, unsigned int seed = 0);

	//----------------------------------------------------------------------------------------------------------------------
	// Noise-based Random
	// 
	int GetRandomIntInRange(int minInclusive, int maxInclusive, int x, int seed);
}


