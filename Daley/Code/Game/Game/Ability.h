// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/EntityID.h"
#include "Engine/Math/AABB2.h"



class BinaryArchive;
struct AbilityDef;
struct CAbility;
struct CPlaceable;
struct EntityDebugContext;
struct SystemContext;
struct Vec2;
class InstanceBuffer;
class VertexBuffer;



//----------------------------------------------------------------------------------------------------------------------
// What abilities render into, fetched once per frame by SRenderAbilities instead of by every ability
//
struct AbilityRenderContext
{
	InstanceBuffer* m_discIBO = nullptr;	// Drawn later by SRenderDiscs
	VertexBuffer* m_laserVBO = nullptr;		// Drawn once by SRenderAbilities after every ability has rendered
	AABB2 m_cameraBounds;					// Skip anything that doesn't overlap this
};



//----------------------------------------------------------------------------------------------------------------------
class Ability
{
public:

	Ability(AbilityDef const& def);
	virtual ~Ability() = default;

	virtual void Initialize(SystemContext const& context, EntityID ownerEntityID);

	virtual void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation = 1.f) = 0;
	virtual void Render(SystemContext const& context, CAbility const& ability, Vec2 const& location, AbilityRenderContext& renderContext) const;
	virtual Ability* DeepCopy() const = 0;
	virtual void CopyTransientDataTo(Ability& other) const;

	// Saves or loads what changes while the ability runs. Everything else comes from the def, and targets and cached
	// tiles are found again. Called on abilities of the same type when loading, so overrides just list their fields.
	virtual void SerializeRuntimeState(BinaryArchive& archive);
	virtual void AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const;
	virtual void AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability, Vec2 const& location) const;
	virtual void AppendDebugString(EntityDebugContext& debugContext) const;

	// Whether the tower card offers a target priority, see CPlaceable::m_targetPriority
	virtual bool UsesTargetPriority() const { return false; }

	// How many extra targets each attack has, and how many times it chains. Includes the ability's own on top of the tower's
	// attributes, and stops at the cap. Negative if the ability can't do it at all.
	virtual int GetMultishotCount(CAbility const&) const { return -1; }
	virtual int GetChainCount(CAbility const&) const { return -1; }

	// For abilities with nothing they could ever target from where they are (e.g. a tower with no path tiles in range):
	// SAbility stops updating them until their attributes are rebuilt, which may change their range.
	inline void SleepUntilRangeChanges()	{ m_isSleeping = true; }
	inline void Wake()						{ m_isSleeping = false; }
	inline bool IsSleeping() const			{ return m_isSleeping; }

public:

	EntityID m_owner = EntityID::Invalid;
	bool m_isSleeping = false;
	AbilityDef const* m_abilityDef = nullptr;
};