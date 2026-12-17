// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"



#if defined(AUDIO_SYSTEM_ENABLED)



#include "Engine/Core/EngineSubsystem.h"
#include <cstdint>



typedef uint32_t SoundID;



//----------------------------------------------------------------------------------------------------------------------
// Every sound plays on a channel, and each channel has its own volume on top of the sound's own volume
//
enum class AudioChannel : uint8_t
{
	Sfx,
	Music,
	Count
};



//----------------------------------------------------------------------------------------------------------------------
// THE Audio System
//
extern class AudioSystem* g_audioSystem;



//----------------------------------------------------------------------------------------------------------------------
struct AudioSystemConfig
{

};



//----------------------------------------------------------------------------------------------------------------------
class AudioSystem : public EngineSubsystem
{
public:

	AudioSystem(AudioSystemConfig const& config);
	virtual ~AudioSystem() override;

	// Sound queries
	virtual bool IsValidSoundID(SoundID id) const = 0;
	virtual bool IsSoundPlaying(SoundID id) const = 0;
	virtual bool IsSoundPaused(SoundID id) const = 0;

	// Play sound
	// Pitch 1 is the file's own pitch, 2 is an octave up (and twice as fast). Pan is -1 for left, 0 centered, 1 for right.
	virtual SoundID PlaySoundFromFile(const char* filepath, bool looping = false, float volume = 1.f, AudioChannel channel = AudioChannel::Sfx, float pitch = 1.f, float pan = 0.f) = 0;
	virtual bool ResumeSound(SoundID id) = 0; // return value = whether the sound is playing or not
	virtual bool TogglePaused(SoundID id) = 0; // return value = whether the sound is playing or not

	// Stop sound
	virtual void PauseSound(SoundID id) = 0;
	virtual void StopSound(SoundID id) = 0;

	// Configure playing sound
	virtual void SetSoundVolume(SoundID id, float volume) = 0;
	virtual void SetSoundLooping(SoundID id, bool looping) = 0;
	virtual void SetSoundPitch(SoundID id, float pitch) = 0;
	virtual void SetSoundPan(SoundID id, float pan) = 0;

	// Channels
	virtual void SetChannelVolume(AudioChannel channel, float volume) = 0;
	virtual float GetChannelVolume(AudioChannel channel) const = 0;

protected:

	SoundID RequestSoundID();

public:

	AudioSystemConfig const m_config;

public:

	SoundID m_nextSoundId = 0;
	static SoundID s_invalidSoundID;
};



#endif // AUDIO_SYSTEM_ENABLED