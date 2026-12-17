// Bradley Christensen - 2022-2026
#include "Engine/Audio/MiniAudioSystem.h"



#if defined(AUDIO_SYSTEM_ENABLED) && defined(AUDIO_SYSTEM_USE_MINI_AUDIO)



#include "Engine/Core/ErrorUtils.h"
#include <unordered_map>



//----------------------------------------------------------------------------------------------------------------------
#define MINIAUDIO_IMPLEMENTATION
#include "ThirdParty/miniaudio/miniaudio.h"



//----------------------------------------------------------------------------------------------------------------------
// This gets rid of warnings about miniaudio unscoped enums
#pragma warning(push)
#pragma warning(disable : 26812)



//----------------------------------------------------------------------------------------------------------------------
// Mini Audio Sound
//
struct MiniAudioSound
{
	ma_sound m_sound;
	ma_uint64 m_cursor = 0;
};



//----------------------------------------------------------------------------------------------------------------------
// Mini Audio Engine
//
struct MiniAudioImpl
{
	ma_engine m_engine;
	ma_sound_group m_channels[static_cast<int>(AudioChannel::Count)];
	std::unordered_map<SoundID, MiniAudioSound> m_sounds;
};



//----------------------------------------------------------------------------------------------------------------------
MiniAudioSystem::MiniAudioSystem(AudioSystemConfig const& config) : AudioSystem(config)
{

}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::Startup()
{
	m_miniAudioImpl = new MiniAudioImpl();
	ma_result result = ma_engine_init(nullptr, &m_miniAudioImpl->m_engine);
	ASSERT_OR_DIE(result == MA_SUCCESS, "Mini audio engine failed to init.");

	for (ma_sound_group& channel : m_miniAudioImpl->m_channels)
	{
		result = ma_sound_group_init(&m_miniAudioImpl->m_engine, 0, nullptr, &channel);
		ASSERT_OR_DIE(result == MA_SUCCESS, "Mini audio channel failed to init.");
	}
}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::BeginFrame()
{

}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::Update(float)
{

}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::EndFrame()
{
	// Clean up finished sounds
	for (auto it = m_miniAudioImpl->m_sounds.begin(); it != m_miniAudioImpl->m_sounds.end();)
	{
		bool isAtEnd = ma_sound_at_end(&it->second.m_sound);
		if (isAtEnd)
		{
			ma_sound_uninit(&it->second.m_sound);
			it = m_miniAudioImpl->m_sounds.erase(it);
		}
		else
		{
			it++;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::Shutdown()
{
	// Clean up all sounds
	for (auto& it : m_miniAudioImpl->m_sounds)
	{
		ma_sound_uninit(&it.second.m_sound);
	}
	m_miniAudioImpl->m_sounds.clear();

	// After the sounds, which play through them
	for (ma_sound_group& channel : m_miniAudioImpl->m_channels)
	{
		ma_sound_group_uninit(&channel);
	}

	ma_engine_uninit(&m_miniAudioImpl->m_engine);

	delete m_miniAudioImpl;
	m_miniAudioImpl = nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
bool MiniAudioSystem::IsValidSoundID(SoundID id) const
{
	return m_miniAudioImpl->m_sounds.find(id) != m_miniAudioImpl->m_sounds.end();
}



//----------------------------------------------------------------------------------------------------------------------
bool MiniAudioSystem::IsSoundPlaying(SoundID id) const
{
	auto it = m_miniAudioImpl->m_sounds.find(id);
	if (it == m_miniAudioImpl->m_sounds.end())
	{
		return false;
	}
	return ma_sound_is_playing(&it->second.m_sound);
}



//----------------------------------------------------------------------------------------------------------------------
bool MiniAudioSystem::IsSoundPaused(SoundID id) const
{
	auto it = m_miniAudioImpl->m_sounds.find(id);
	if (it == m_miniAudioImpl->m_sounds.end())
	{
		return false;
	}
	return !ma_sound_is_playing(&it->second.m_sound);
}



//----------------------------------------------------------------------------------------------------------------------
SoundID MiniAudioSystem::PlaySoundFromFile(const char* filepath, bool looping /*= false*/, float volume /*= 1.f*/, AudioChannel channel /*= AudioChannel::Sfx*/, float pitch /*= 1.f*/, float pan /*= 0.f*/)
{
	// Panning is done by hand, so miniaudio's 3D positioning is off. Sound effects are short and play over and over, so
	// they're decoded once and kept while any copy is playing, instead of read from the file every time. Music streams.
	ma_uint32 flags = MA_SOUND_FLAG_NO_SPATIALIZATION;
	if (channel == AudioChannel::Sfx)
	{
		flags |= MA_SOUND_FLAG_DECODE;
	}

	SoundID newID = RequestSoundID();
	MiniAudioSound& newSound = m_miniAudioImpl->m_sounds[newID];
	ma_sound_group* group = &m_miniAudioImpl->m_channels[static_cast<int>(channel)];
	ma_result result = ma_sound_init_from_file(&m_miniAudioImpl->m_engine, filepath, flags, group, nullptr, &newSound.m_sound);
	if (result == MA_SUCCESS)
	{
		ma_sound_set_volume(&newSound.m_sound, volume);
		ma_sound_set_looping(&newSound.m_sound, looping);
		ma_sound_set_pitch(&newSound.m_sound, pitch);
		ma_sound_set_pan(&newSound.m_sound, pan);
		ma_sound_start(&newSound.m_sound);
		return newID;
	}

	// Don't leave an uninitialized sound in the map, EndFrame and Shutdown would call into miniaudio with it
	m_miniAudioImpl->m_sounds.erase(newID);
	return s_invalidSoundID;
}



//----------------------------------------------------------------------------------------------------------------------
bool MiniAudioSystem::ResumeSound(SoundID id)
{
	auto it = m_miniAudioImpl->m_sounds.find(id);
	if (it == m_miniAudioImpl->m_sounds.end())
	{
		return false;
	}

	bool isPlaying = ma_sound_is_playing(&it->second.m_sound);
	if (!isPlaying)
	{
		ma_sound_get_cursor_in_pcm_frames(&it->second.m_sound, &it->second.m_cursor);
		ma_result result = ma_sound_start(&it->second.m_sound);
		isPlaying = result == MA_SUCCESS;
	}
	return isPlaying;
}



//----------------------------------------------------------------------------------------------------------------------
bool MiniAudioSystem::TogglePaused(SoundID id)
{
	auto it = m_miniAudioImpl->m_sounds.find(id);
	if (it == m_miniAudioImpl->m_sounds.end())
	{
		return false;
	}

	bool isPlaying = ma_sound_is_playing(&it->second.m_sound);
	if (isPlaying)
	{
		ma_sound_get_cursor_in_pcm_frames(&it->second.m_sound, &it->second.m_cursor);
		ma_result result = ma_sound_stop(&it->second.m_sound);
		isPlaying = result != MA_SUCCESS; // Still playing only if the stop failed
	}
	else
	{
		ma_sound_get_cursor_in_pcm_frames(&it->second.m_sound, &it->second.m_cursor);
		ma_result result = ma_sound_start(&it->second.m_sound);
		isPlaying = result == MA_SUCCESS;
	}
	return isPlaying;
}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::PauseSound(SoundID id)
{
	auto it = m_miniAudioImpl->m_sounds.find(id);
	if (it == m_miniAudioImpl->m_sounds.end())
	{
		return;
	}
	ma_sound_get_cursor_in_pcm_frames(&it->second.m_sound, &it->second.m_cursor);
	ma_sound_stop(&it->second.m_sound);
}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::StopSound(SoundID id)
{
	auto sound = m_miniAudioImpl->m_sounds.find(id);
	if (sound == m_miniAudioImpl->m_sounds.end())
	{
		return;
	}
	ma_sound_uninit(&sound->second.m_sound);
	m_miniAudioImpl->m_sounds.erase(sound);
}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::SetSoundVolume(SoundID id, float volume)
{
	auto sound = m_miniAudioImpl->m_sounds.find(id);
	if (sound == m_miniAudioImpl->m_sounds.end())
	{
		return;
	}
	ma_sound_set_volume(&sound->second.m_sound, volume);
}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::SetSoundLooping(SoundID id, bool looping)
{
	auto sound = m_miniAudioImpl->m_sounds.find(id);
	if (sound == m_miniAudioImpl->m_sounds.end())
	{
		return;
	}
	ma_sound_set_looping(&sound->second.m_sound, looping);
}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::SetSoundPitch(SoundID id, float pitch)
{
	auto sound = m_miniAudioImpl->m_sounds.find(id);
	if (sound == m_miniAudioImpl->m_sounds.end())
	{
		return;
	}
	ma_sound_set_pitch(&sound->second.m_sound, pitch);
}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::SetSoundPan(SoundID id, float pan)
{
	auto sound = m_miniAudioImpl->m_sounds.find(id);
	if (sound == m_miniAudioImpl->m_sounds.end())
	{
		return;
	}
	ma_sound_set_pan(&sound->second.m_sound, pan);
}



//----------------------------------------------------------------------------------------------------------------------
void MiniAudioSystem::SetChannelVolume(AudioChannel channel, float volume)
{
	ma_sound_group_set_volume(&m_miniAudioImpl->m_channels[static_cast<int>(channel)], volume);
}



//----------------------------------------------------------------------------------------------------------------------
float MiniAudioSystem::GetChannelVolume(AudioChannel channel) const
{
	return ma_sound_group_get_volume(&m_miniAudioImpl->m_channels[static_cast<int>(channel)]);
}



#pragma warning(pop)



#endif // AUDIO_SYSTEM_ENABLED && AUDIO_SYSTEM_USE_MINI_AUDIO