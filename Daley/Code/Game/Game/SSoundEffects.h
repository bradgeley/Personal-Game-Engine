// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"



//----------------------------------------------------------------------------------------------------------------------
// Plays every sound effect, quieter the further it is from the middle of the screen and the further out the camera is
// zoomed, and panned by where it is on screen:
// - One-shots other systems queued this frame (SCAudioSystem::PlaySoundEffect), like projectile hits. Only the loudest
//   of each file plays in a frame, and each file has a cap on how often and how many at once.
// - Shared loops (SCAudioSystem::AddLoopedSoundSource), like firing lasers, plus moving enemies with a moveSound, which
//   it finds itself. All sources of one file and pitch add up to one looping sound.
// Other systems queue sounds instead of playing them where they happen because they can run on worker threads, and the
// audio system isn't thread safe.
//
class SSoundEffects : public System
{
public:

    SSoundEffects(Name name = "SoundEffects", Rgba8 const& debugTint = Rgba8::Violet) : System(name, debugTint) {};
    void Startup() override;
    void Shutdown() const override;
    void Run(SystemContext const& context) const override;
};
