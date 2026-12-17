// Bradley Christensen - 2022-2026
#pragma once
#include "SoundEffectDef.h"
#include "Engine/Core/Name.h"
#include "Engine/Math/RandomNumberGenerator.h"
#include "Engine/Math/Vec2.h"
#include <cstdint>
#include <unordered_map>
#include <vector>



typedef uint32_t SoundID;



class AudioSystem;



//----------------------------------------------------------------------------------------------------------------------
// A sound effect to play once, from somewhere in the world. SSoundEffects makes it quieter the further it is from the
// middle of the screen and the further out the camera is zoomed.
//
struct SoundEffectRequest
{
	Name	m_filepath;
	Vec2	m_worldPos;
	float	m_volume = 1.f;
};



//----------------------------------------------------------------------------------------------------------------------
// One source of a looping sound this frame, like a laser that's firing. Every source of the same file and pitch shares
// one looping sound, which gets louder the more sources there are near the middle of the screen.
//
struct LoopedSoundRequest
{
	Name	m_filepath;
	Vec2	m_worldPos;
	float	m_volume = 1.f;
	float	m_pitch = 1.f;
};



//----------------------------------------------------------------------------------------------------------------------
// What SSoundEffects needs to know about one sound effect file, to keep it from playing too often. Only the loudest
// request of each file plays in a frame.
//
struct SoundEffectPlayback
{
	float m_lastPlayedTime = -1000.f; // SCAudioSystem::m_soundEffectClock
	std::vector<SoundID> m_playingSoundIDs;

	// The loudest of this frame's requests, before the zoom
	bool	m_requestedThisFrame = false;
	float	m_loudestVolumeThisFrame = 0.f;
	float	m_loudestPanThisFrame = 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
// One shared looping sound, see LoopedSoundRequest
//
struct LoopedSound
{
	Name	m_filepath;
	float	m_pitch = 1.f;
	SoundID	m_soundID = UINT32_MAX; // AudioSystem::s_invalidSoundID, not started until it's first heard
	float	m_volume = 0.f; // Eases toward the target, so it doesn't pop when sources come and go
	float	m_pan = 0.f;

	// Added up from this frame's sources
	float	m_gainThisFrame = 0.f;
	float	m_panTimesGainThisFrame = 0.f;

	// What m_volume and m_pan ease toward this frame
	float	m_targetVolume = 0.f;
	float	m_targetPan = 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
class SCAudioSystem
{
public:

	AudioSystem const* GetAudioSystem() const		{ return m_audioSystem; }
	AudioSystem* GetAudioSystem()					{ return m_audioSystem; }
	void SetAudioSystem(AudioSystem* audioSystem)	{ m_audioSystem = audioSystem; }

	// Requests with an invalid filepath are ignored, so defs can leave a sound out
	void PlaySoundEffect(Name filepath, Vec2 const& worldPos, float volume = 1.f);
	void PlaySoundEffect(SoundEffectDef const& sound, Vec2 const& worldPos)		{ PlaySoundEffect(sound.m_filepath, worldPos, sound.m_volume); }
	void AddLoopedSoundSource(Name filepath, Vec2 const& worldPos, float volume = 1.f, float pitch = 1.f);
	void AddLoopedSoundSource(SoundEffectDef const& sound, Vec2 const& worldPos)	{ AddLoopedSoundSource(sound.m_filepath, worldPos, sound.m_volume); }

public:

	// Background Music
	SoundID m_bgmSoundID = UINT32_MAX; // AudioSystem::s_invalidSoundID. Uninitialized, SBackgroundMusic could "resume" a garbage (or 0) ID instead of playing

	// Sound Effects: any system can queue them, and SSoundEffects plays them on the main thread
	std::vector<SoundEffectRequest> m_soundEffectsToPlay;
	std::vector<LoopedSoundRequest> m_loopedSoundSources; // Cleared every frame
	std::unordered_map<Name, SoundEffectPlayback> m_soundEffectPlayback; // By filepath
	std::vector<LoopedSound> m_loopedSounds;
	float m_soundEffectClock = 0.f; // Seconds SSoundEffects has run
	RandomNumberGenerator m_pitchRNG; // Not the game's, so sounds don't change what happens in a seeded run

private:

	AudioSystem* m_audioSystem = nullptr;
};



//----------------------------------------------------------------------------------------------------------------------
inline void SCAudioSystem::PlaySoundEffect(Name filepath, Vec2 const& worldPos, float volume)
{
	if (filepath.IsValid())
	{
		m_soundEffectsToPlay.push_back({ filepath, worldPos, volume });
	}
}



//----------------------------------------------------------------------------------------------------------------------
inline void SCAudioSystem::AddLoopedSoundSource(Name filepath, Vec2 const& worldPos, float volume, float pitch)
{
	if (filepath.IsValid())
	{
		m_loopedSoundSources.push_back({ filepath, worldPos, volume, pitch });
	}
}
