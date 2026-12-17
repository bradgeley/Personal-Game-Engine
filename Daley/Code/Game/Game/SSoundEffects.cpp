// Bradley Christensen - 2022-2026
#include "SSoundEffects.h"
#include "CMovement.h"
#include "CTransform.h"
#include "GameCommon.h"
#include "SCAudioSystem.h"
#include "SCCamera.h"
#include "WorldSettings.h"
#include "Engine/Audio/AudioSystem.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/MathUtils.h"
#include <algorithm>
#include <cmath>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// So hundreds of projectiles hitting at once don't stack the same sound into one loud buzz
//
static constexpr float MIN_SECONDS_BETWEEN_SAME_SOUND = 0.05f;
static constexpr size_t MAX_PLAYING_AT_ONCE_PER_SOUND = 4;

// So adding more kinds of sounds doesn't make busy fights louder and muddier. When there are more, the loudest play.
static constexpr size_t MAX_SOUND_EFFECTS_PLAYING = 16; // Sounds that play once, all files together
static constexpr size_t MAX_LOOPS_PLAYING = 6;

static constexpr float RANDOM_PITCH_RANGE = 0.08f; // Sounds that play once are up to this much higher or lower, so repeats don't sound the same

// Where sounds are compared to the camera. Distance is in tiles, not screens, so zooming out doesn't bring more sounds
// into the loud middle: they just get further away.
static constexpr float FULL_VOLUME_CAMERA_HEIGHT = 30.f; // In tiles. Zoomed in this far or more, sounds are at full volume
static constexpr float ZOOM_VOLUME_EXPONENT = 0.75f; // Height 100 is about 40%, 250 about 20%
static constexpr float MIN_ZOOM_VOLUME = 0.15f; // Zoomed all the way out
static constexpr float ZOOMED_OUT_REDUCTION = 0.25f; // On top of the above: every sound effect is this much quieter zoomed all the way out than all the way in, linearly in between
static constexpr float HEARING_RADIUS = 15.f; // In tiles from the middle of the screen, where a sound is half as loud
static constexpr float OFFSCREEN_FALLOFF = 12.f; // A tenth of a screen past the edge is about a third as loud as on screen, a quarter is nearly silent
static constexpr float MAX_PAN = 0.6f; // At the left or right edge of the screen
static constexpr float MIN_AUDIBLE_VOLUME = 0.01f;

// Looping sounds
static constexpr float LOOP_GAIN_TO_VOLUME = 0.3f; // One source in the middle of the screen is about a quarter volume, five is most of the way
static constexpr float LOOP_EASE_PER_SECOND = 10.f;



//----------------------------------------------------------------------------------------------------------------------
// The camera, as far as sounds are concerned
//
struct SoundListener
{
	Vec2	m_center;
	Vec2	m_halfDims;
	float	m_zoomVolume = 1.f;
};



//----------------------------------------------------------------------------------------------------------------------
// How a sound is heard from where it is on screen, before the zoom
//
struct SpatialSound
{
	float m_volume = 0.f;
	float m_pan = 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
// A sound that plays once and passed its own file's limits this frame, waiting on the overall limit
//
struct SoundEffectCandidate
{
	Name					m_filepath;
	SoundEffectPlayback*	m_playback = nullptr;
	float					m_volume = 0.f; // After the zoom
};



//----------------------------------------------------------------------------------------------------------------------
void SSoundEffects::Startup()
{
	AddReadDependencies<CMovement, CTransform, SCCamera>();
	AddWriteDependencies<SCAudioSystem>();

	m_runOnMainThread = true; // The audio system isn't thread safe
}



//----------------------------------------------------------------------------------------------------------------------
void SSoundEffects::Shutdown() const
{
	SCAudioSystem& audio = g_ecs->GetSingleton<SCAudioSystem>();
	AudioSystem* audioSystem = audio.GetAudioSystem();
	if (audioSystem == nullptr)
	{
		return;
	}

	for (LoopedSound const& loop : audio.m_loopedSounds)
	{
		audioSystem->StopSound(loop.m_soundID);
	}
	audio.m_loopedSounds.clear();
}



//----------------------------------------------------------------------------------------------------------------------
static SoundListener GetSoundListener(SCCamera const& camera)
{
	AABB2 const bounds = camera.m_worldCamera.GetTranslatedOrthoBounds2D(); // Panning moves the camera, not its ortho bounds
	float const cameraHeight = MathUtils::Max(bounds.GetDimensions().y, 1.f);

	SoundListener listener;
	listener.m_center = bounds.GetCenter();
	listener.m_halfDims = bounds.GetHalfDimensions();
	float const zoomFalloff = MathUtils::Clamp(std::pow(FULL_VOLUME_CAMERA_HEIGHT / cameraHeight, ZOOM_VOLUME_EXPONENT), MIN_ZOOM_VOLUME, 1.f);
	float const zoomedOutFraction = MathUtils::RangeMapClamped(cameraHeight, StaticGameSettings::s_minCameraHeight, StaticWorldSettings::s_numVisibleWorldTilesY, 0.f, 1.f);
	listener.m_zoomVolume = zoomFalloff * (1.f - ZOOMED_OUT_REDUCTION * zoomedOutFraction);
	return listener;
}



//----------------------------------------------------------------------------------------------------------------------
// Loudest near the middle of the screen, softer the further away in tiles, and fading out quickly past the screen edges
//
static SpatialSound GetSpatialSound(SoundListener const& listener, Vec2 const& worldPos, float volume)
{
	Vec2 const offset = worldPos - listener.m_center;
	float const x = offset.x / listener.m_halfDims.x; // -1 to 1 across the screen
	float const y = offset.y / listener.m_halfDims.y;
	float const edgeDistance = MathUtils::Max(MathUtils::Abs(x), MathUtils::Abs(y)); // 1 at the edge of the screen

	float const distanceSquared = offset.GetLengthSquared() / (HEARING_RADIUS * HEARING_RADIUS);
	float const distanceVolume = 1.f / (1.f + distanceSquared);

	float screenVolume = 1.f;
	if (edgeDistance > 1.f)
	{
		screenVolume = std::exp(-(edgeDistance - 1.f) * OFFSCREEN_FALLOFF);
	}

	SpatialSound sound;
	sound.m_volume = volume * distanceVolume * screenVolume;
	sound.m_pan = MathUtils::Clamp(x, -1.f, 1.f) * MAX_PAN;
	return sound;
}



//----------------------------------------------------------------------------------------------------------------------
// The audio system forgets a sound once it finishes, so those IDs aren't valid anymore
//
static void RemoveFinishedSounds(AudioSystem const& audioSystem, std::vector<SoundID>& soundIDs)
{
	for (int i = static_cast<int>(soundIDs.size()) - 1; i >= 0; --i)
	{
		if (!audioSystem.IsValidSoundID(soundIDs[i]))
		{
			soundIDs.erase(soundIDs.begin() + i);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsLouder(SoundEffectCandidate const& a, SoundEffectCandidate const& b)
{
	return a.m_volume > b.m_volume;
}



//----------------------------------------------------------------------------------------------------------------------
static void PlaySoundEffects(SCAudioSystem& audio, AudioSystem& audioSystem, SoundListener const& listener)
{
	for (SoundEffectRequest const& request : audio.m_soundEffectsToPlay)
	{
		SpatialSound const sound = GetSpatialSound(listener, request.m_worldPos, request.m_volume);
		SoundEffectPlayback& playback = audio.m_soundEffectPlayback[request.m_filepath];
		if (!playback.m_requestedThisFrame || sound.m_volume > playback.m_loudestVolumeThisFrame)
		{
			playback.m_requestedThisFrame = true;
			playback.m_loudestVolumeThisFrame = sound.m_volume;
			playback.m_loudestPanThisFrame = sound.m_pan;
		}
	}
	audio.m_soundEffectsToPlay.clear();

	// Each file's own limits
	std::vector<SoundEffectCandidate> candidates;
	size_t numPlaying = 0;
	for (auto& [filepath, playback] : audio.m_soundEffectPlayback)
	{
		RemoveFinishedSounds(audioSystem, playback.m_playingSoundIDs);
		numPlaying += playback.m_playingSoundIDs.size();

		if (!playback.m_requestedThisFrame)
		{
			continue;
		}
		playback.m_requestedThisFrame = false;

		float const volume = playback.m_loudestVolumeThisFrame * listener.m_zoomVolume;
		if (volume < MIN_AUDIBLE_VOLUME)
		{
			continue;
		}

		if (audio.m_soundEffectClock - playback.m_lastPlayedTime < MIN_SECONDS_BETWEEN_SAME_SOUND)
		{
			continue;
		}

		if (playback.m_playingSoundIDs.size() >= MAX_PLAYING_AT_ONCE_PER_SOUND)
		{
			continue;
		}

		candidates.push_back({ filepath, &playback, volume });
	}

	// The overall limit, loudest first
	std::sort(candidates.begin(), candidates.end(), IsLouder);
	for (SoundEffectCandidate const& candidate : candidates)
	{
		if (numPlaying >= MAX_SOUND_EFFECTS_PLAYING)
		{
			break;
		}

		SoundEffectPlayback& playback = *candidate.m_playback;
		float const pitch = 1.f + audio.m_pitchRNG.GetRandomFloatInRange(-RANDOM_PITCH_RANGE, RANDOM_PITCH_RANGE);
		SoundID const id = audioSystem.PlaySoundFromFile(candidate.m_filepath.ToCStr(), false, candidate.m_volume, AudioChannel::Sfx, pitch, playback.m_loudestPanThisFrame);
		if (id != AudioSystem::s_invalidSoundID)
		{
			playback.m_playingSoundIDs.push_back(id);
			++numPlaying;
		}
		playback.m_lastPlayedTime = audio.m_soundEffectClock;
	}
}



//----------------------------------------------------------------------------------------------------------------------
static LoopedSound& GetLoopedSound(std::vector<LoopedSound>& loopedSounds, Name filepath, float pitch)
{
	for (LoopedSound& loop : loopedSounds)
	{
		if (loop.m_filepath == filepath && loop.m_pitch == pitch)
		{
			return loop;
		}
	}

	LoopedSound& newLoop = loopedSounds.emplace_back();
	newLoop.m_filepath = filepath;
	newLoop.m_pitch = pitch;
	return newLoop;
}



//----------------------------------------------------------------------------------------------------------------------
static void AddLoopedSoundSource(std::vector<LoopedSound>& loopedSounds, SoundListener const& listener, Name filepath, Vec2 const& worldPos, float volume, float pitch)
{
	SpatialSound const sound = GetSpatialSound(listener, worldPos, volume);
	LoopedSound& loop = GetLoopedSound(loopedSounds, filepath, pitch);
	loop.m_gainThisFrame += sound.m_volume;
	loop.m_panTimesGainThisFrame += sound.m_pan * sound.m_volume;
}



//----------------------------------------------------------------------------------------------------------------------
// Moving enemies with a sound in their def's Movement element, like ants skittering
//
static void AddMovementSoundSources(SystemContext const& context, std::vector<LoopedSound>& loopedSounds, SoundListener const& listener)
{
	auto& movementStorage = context.GetArrayStorageConst<CMovement>();
	auto& transformStorage = context.GetArrayStorageConst<CTransform>();

	for (auto it = context.Iterate<CMovement, CTransform>(); it.IsValid(); ++it)
	{
		CMovement const& movement = movementStorage[it];
		if (!movement.m_moveSound.IsValid() || !movement.GetMovedThisFrame())
		{
			continue;
		}

		CTransform const& transform = transformStorage[it];
		AddLoopedSoundSource(loopedSounds, listener, movement.m_moveSound, transform.m_pos, movement.m_moveSoundVolume, movement.m_moveSoundPitch);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Each looping sound gets louder with more sources near the middle of the screen, without ever getting louder than full
//
static void SetLoopTargets(std::vector<LoopedSound>& loopedSounds, SoundListener const& listener)
{
	for (LoopedSound& loop : loopedSounds)
	{
		loop.m_targetVolume = 0.f;
		loop.m_targetPan = loop.m_pan;
		if (loop.m_gainThisFrame > 0.f)
		{
			loop.m_targetVolume = listener.m_zoomVolume * (1.f - std::exp(-loop.m_gainThisFrame * LOOP_GAIN_TO_VOLUME));
			loop.m_targetPan = loop.m_panTimesGainThisFrame / loop.m_gainThisFrame;
		}
		loop.m_gainThisFrame = 0.f;
		loop.m_panTimesGainThisFrame = 0.f;
	}
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsLouderLoop(LoopedSound const* a, LoopedSound const* b)
{
	return a->m_targetVolume > b->m_targetVolume;
}



//----------------------------------------------------------------------------------------------------------------------
// Only the loudest few loops play: the rest fade out as if nothing were making them
//
static void LimitPlayingLoops(std::vector<LoopedSound>& loopedSounds)
{
	std::vector<LoopedSound*> audibleLoops;
	for (LoopedSound& loop : loopedSounds)
	{
		if (loop.m_targetVolume >= MIN_AUDIBLE_VOLUME)
		{
			audibleLoops.push_back(&loop);
		}
	}

	if (audibleLoops.size() <= MAX_LOOPS_PLAYING)
	{
		return;
	}

	std::sort(audibleLoops.begin(), audibleLoops.end(), IsLouderLoop);
	for (size_t i = MAX_LOOPS_PLAYING; i < audibleLoops.size(); ++i)
	{
		LoopedSound& quieterLoop = *audibleLoops[i];
		quieterLoop.m_targetVolume = 0.f;
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void UpdateLoopedSounds(SCAudioSystem& audio, AudioSystem& audioSystem, SoundListener const& listener, float deltaSeconds)
{
	SetLoopTargets(audio.m_loopedSounds, listener);
	LimitPlayingLoops(audio.m_loopedSounds);

	float const ease = MathUtils::Min(deltaSeconds * LOOP_EASE_PER_SECOND, 1.f);
	for (LoopedSound& loop : audio.m_loopedSounds)
	{
		loop.m_volume += (loop.m_targetVolume - loop.m_volume) * ease;
		loop.m_pan += (loop.m_targetPan - loop.m_pan) * ease;

		bool const isAudible = loop.m_volume >= MIN_AUDIBLE_VOLUME;
		if (!audioSystem.IsValidSoundID(loop.m_soundID))
		{
			if (isAudible)
			{
				loop.m_soundID = audioSystem.PlaySoundFromFile(loop.m_filepath.ToCStr(), true, loop.m_volume, AudioChannel::Sfx, loop.m_pitch, loop.m_pan);
			}
			continue;
		}

		if (!isAudible)
		{
			audioSystem.PauseSound(loop.m_soundID);
			continue;
		}

		audioSystem.SetSoundVolume(loop.m_soundID, loop.m_volume);
		audioSystem.SetSoundPan(loop.m_soundID, loop.m_pan);
		audioSystem.ResumeSound(loop.m_soundID);
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void PauseLoopedSounds(SCAudioSystem const& audio, AudioSystem& audioSystem)
{
	for (LoopedSound const& loop : audio.m_loopedSounds)
	{
		audioSystem.PauseSound(loop.m_soundID);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Requests made while sounds can't play are dropped, not saved up to all play at once later
//
static void ClearSoundRequests(SCAudioSystem& audio)
{
	audio.m_soundEffectsToPlay.clear();
	audio.m_loopedSoundSources.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void SSoundEffects::Run(SystemContext const& context) const
{
	SCAudioSystem& audio = context.GetSingleton<SCAudioSystem>();
	SCCamera const& camera = context.GetSingletonConst<SCCamera>();
	audio.m_soundEffectClock += context.m_deltaSeconds;

	AudioSystem* audioSystem = audio.GetAudioSystem();
	if (audioSystem == nullptr)
	{
		ClearSoundRequests(audio);
		return;
	}

	// Paused: nothing is moving or attacking. Muted: none of it would be heard, and the audio system mixes sounds on a muted
	// channel anyway. Either way the loops go quiet until it changes, and nothing else needs working out.
	if (context.m_deltaSeconds <= 0.f || audioSystem->GetChannelVolume(AudioChannel::Sfx) <= 0.f)
	{
		PauseLoopedSounds(audio, *audioSystem);
		ClearSoundRequests(audio);
		return;
	}

	SoundListener const listener = GetSoundListener(camera);

	PlaySoundEffects(audio, *audioSystem, listener);

	for (LoopedSoundRequest const& source : audio.m_loopedSoundSources)
	{
		AddLoopedSoundSource(audio.m_loopedSounds, listener, source.m_filepath, source.m_worldPos, source.m_volume, source.m_pitch);
	}
	audio.m_loopedSoundSources.clear();
	AddMovementSoundSources(context, audio.m_loopedSounds, listener);

	UpdateLoopedSounds(audio, *audioSystem, listener, context.m_deltaSeconds);
}
