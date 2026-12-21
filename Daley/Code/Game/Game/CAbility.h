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
struct CTags;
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
	void RebuildAttributes(CTags const& tags, RunData const& runData);

	// Abilities are saved as their def's name plus their runtime state. Attributes aren't saved, loading rebuilds them
	// from the flavors in the tags and the run's active modifiers, so load both of those first. Tags can be null.
	void Serialize(BinaryArchive& archive, CTags const* tags, RunData const& runData);

	void AppendDebugString(EntityDebugContext& debugContext) const;

	// Whether any ability picks targets by the tower's target priority (CPlaceable::m_targetPriority)
	bool UsesTargetPriority() const;

    CAbility& operator=(CAbility const& copyFrom);
    CAbility& operator=(CAbility&& moveFrom) noexcept;
    
public:
    
	bool m_needsAttributeRebuild = false;
    AbilityFlags m_globalFlags; // Enable features of abilities globally

    AttributeSet m_attributes;
	// Veterancy: earned by attacking, see TowerVeterancy.h. Kept through attribute rebuilds,
	// and reset when the tower is swirled
	float m_experience = 0.f;
	int m_veterancyLevel = 1;
	std::vector<Ability*> m_abilities;
};
