// Bradley Christensen - 2022-2026
#pragma once
#include "AbilityComponents.h"
#include "FlavorList.h"
#include "HitPayload.h"
#include "GameCommon.h"
#include "SoundEffectDef.h"
#include "ToppingList.h"
#include "Engine/ECS/EntityID.h"
#include "Engine/Math/Vec2.h"
#include <optional>



class BinaryArchive;
struct EntityDebugContext;



//----------------------------------------------------------------------------------------------------------------------
struct CProjectile
{
public:

    CProjectile() = default;
    explicit CProjectile(void const* xmlElement);

    EntityID GetTarget() const { return m_targets[m_currentTargetIndex]; }
    bool NextTarget();

	HitPayload GetMainTargetPayload() const;
    HitPayload GetSplashPayload() const;

    void Serialize(BinaryArchive& archive);

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

    int m_currentTargetIndex = 0;
    int m_numChains = 0;
    std::array<EntityID, 1 + StaticGameSettings::s_maxChainTargets> m_targets = { EntityID::Invalid }; // 1 original target + extra chains
	std::optional<Vec2> m_targetPos; // Used if TargetID is invalid. If TargetID is valid, then this is updated to the target's location each frame.
    float m_accumulatedTime = 0.f;
    float m_projSpeed = 1.f;

    RolledOnHitComponent m_onHitComp;

    // The flavors of the tower that shot it, for the swirl look
    FlavorList m_flavors;

    // And its toppings, drawn over it. Not saved, so projectiles in flight when a save is loaded lose them.
    ToppingList m_toppings;

    // From the ability that shot it. Not saved, so projectiles in flight when a save is loaded land without a sound.
    SoundEffectDef m_hitSound;
};