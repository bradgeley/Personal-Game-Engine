// Bradley Christensen - 2022-2026
#include "SBackgroundMusic.h"
#include "SCAudioSystem.h"
#include "UserSettings.h"
#include "Engine/Audio/AudioSystem.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/Events/EventSystem.h"



//----------------------------------------------------------------------------------------------------------------------
const char* BGM_FILEPATH = "Data/Sounds/Music/alex-productions-racing-sport-gaming-racing(chosic.com).mp3";



//----------------------------------------------------------------------------------------------------------------------
void SBackgroundMusic::Startup()
{
	// AddWriteDependencies<SCAudioSystem, SCAudio>(); todo: reenable if/when Run does more stuff

	ApplyUserSettings();

	g_eventSystem->SubscribeMethod("UserSettingsChanged", this, &SBackgroundMusic::HandleUserSettingsChanged);

	m_ignoreRun = true;
}



//----------------------------------------------------------------------------------------------------------------------
void SBackgroundMusic::Shutdown() const
{
	g_eventSystem->UnsubscribeMethod("UserSettingsChanged", this, &SBackgroundMusic::HandleUserSettingsChanged);

	SCAudioSystem& audio = g_ecs->GetSingleton<SCAudioSystem>();
	AudioSystem& audioSystem = *audio.GetAudioSystem();

	audioSystem.StopSound(audio.m_bgmSoundID);
}



//----------------------------------------------------------------------------------------------------------------------
bool SBackgroundMusic::HandleUserSettingsChanged(NamedProperties&)
{
	ApplyUserSettings();
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
// Plays or pauses the music to match the settings. It isn't loaded until the first time it's on.
//
void SBackgroundMusic::ApplyUserSettings()
{
	SCAudioSystem& audio = g_ecs->GetSingleton<SCAudioSystem>();
	AudioSystem& audioSystem = *audio.GetAudioSystem();

	if (!audioSystem.IsValidSoundID(audio.m_bgmSoundID))
	{
		if (g_userSettings.m_isMusicOn)
		{
			audio.m_bgmSoundID = audioSystem.PlaySoundFromFile(BGM_FILEPATH, true, g_userSettings.m_musicVolume);
		}
		return;
	}

	audioSystem.SetSoundVolume(audio.m_bgmSoundID, g_userSettings.m_musicVolume);
	if (!g_userSettings.m_isMusicOn)
	{
		audioSystem.PauseSound(audio.m_bgmSoundID);
	}
	else
	{
		audioSystem.ResumeSound(audio.m_bgmSoundID);
	}
}
