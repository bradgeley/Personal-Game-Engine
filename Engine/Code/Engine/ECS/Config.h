// Bradley Christensen - 2022-2026
#pragma once
#include <cstddef>
#include <stdint.h>



//----------------------------------------------------------------------------------------------------------------------
// Max entities is required for array storage, as they are preallocated
// todo: move to EngineBuildPreferences.h
#if defined(_DEBUG) || defined(__EMSCRIPTEN__)
constexpr uint32_t MAX_ENTITIES = 102'400; // Lower cap for debug and web builds
#else
constexpr uint32_t MAX_ENTITIES = 262'000;
#endif



//----------------------------------------------------------------------------------------------------------------------
// Minimum time step. If you try to make system time step lower than this it'll likely cause infinite loops, etc.
constexpr float SYSTEM_MIN_TIME_STEP = 0.001f;



//----------------------------------------------------------------------------------------------------------------------
// Component bit mask, used to keep track of entity composition. Singletons aren't in it, because no entity ever has one
typedef uint64_t BitMask; // Not size_t: that's 32 bits in the web build, too few for the game's components