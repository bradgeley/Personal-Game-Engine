// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/Name.h"
#include <string>



//----------------------------------------------------------------------------------------------------------------------
// A sound effect named in a def, like a tower's shootSound="Data/Sounds/SFX/ProjectileShoot.wav" shootSoundVolume="0.5".
// No attribute means no sound: SCAudioSystem ignores requests with an invalid filepath.
//
struct SoundEffectDef
{
public:

	SoundEffectDef() = default;
	SoundEffectDef(void const* xmlElement, std::string const& attributeName); // Reads attributeName and attributeName + "Volume"

	bool IsValid() const { return m_filepath.IsValid(); }

public:

	Name	m_filepath = Name::Invalid;
	float	m_volume = 1.f;
};
