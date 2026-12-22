// Bradley Christensen - 2022-2026
#pragma once
#include "AttributeSet.h"
#include "AbilityFlags.h"
#include "Engine/ECS/EntityID.h"
#include <vector>



class Ability;
class BinaryArchive;
struct AbilityDef;
struct AbilityBuff;
struct CTower;
struct EntityDebugContext;
struct RunData;
struct SystemContext;



//----------------------------------------------------------------------------------------------------------------------
// Holds ability-related attributes, buffs, and abilities for one entity
//
struct CAbility
{
public:

    explicit CAbility() = default;
    explicit CAbility(void const* xmlElement);
    CAbility(CAbility const& copyFrom);
    CAbility(CAbility&& moveFrom) noexcept;
    ~CAbility();

	void RebuildAttributes(SystemContext const& context, EntityID entityID);
	void RebuildAttributes(CTower const& tower, RunData const& runData);

	// Abilities are saved as their def's name plus their runtime state. Attributes aren't saved, loading rebuilds them
	// from the tower's flavors and the run's active modifiers, so load both of those first. Tower is null for enemies.
	void Serialize(BinaryArchive& archive, CTower const* tower, RunData const& runData);

	void AppendDebugString(EntityDebugContext& debugContext) const;

	// Whether any ability picks targets by the tower's target priority (CPlaceable::m_targetPriority)
	bool UsesTargetPriority() const;

	// The most any ability has, see Ability::GetMultishotCount. Negative if none of them can multishot or chain.
	int GetMultishotCount() const;
	int GetChainCount() const;

    CAbility& operator=(CAbility const& copyFrom);
    CAbility& operator=(CAbility&& moveFrom) noexcept;
    
public:
    
	bool m_needsAttributeRebuild = false;
    AbilityFlags m_globalFlags; // Enable features of abilities globally

    AbilityAttributes m_attributes;
	std::vector<Ability*> m_abilities;
};
