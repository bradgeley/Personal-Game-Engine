// Bradley Christensen - 2022-2026
#pragma once
#include "AllComponents.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Core/Name.h"
#include <optional>
#include <string>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
struct EntityDef
{
public:

    explicit EntityDef(XmlElement const* xmlElement);

    static void LoadFromXML();
    static void Shutdown();
    static EntityDef const* GetEntityDef(uint8_t id);
    static EntityDef const* GetEntityDef(Name name);
    static int GetEntityDefID(Name name);
	static bool GetAllEntityDefsWithTags(std::vector<Name> const& tags, std::vector<Name>& out_entityDefNames);

	bool IsBoss() const; // An enemy with the Boss tag. Bosses are never also magic or rare

private:

    static std::vector<EntityDef> s_entityDefs;

public:

    Name m_name = "Unnamed EntityDef";
    std::string m_displayName; // What the inspection card calls it, the def name if not set

    // Components
    std::optional<CAbility>             m_ability;
    std::optional<CAIController>        m_ai;
	std::optional<CAnimation>           m_animation;
	std::optional<CCollision>           m_collision;
	std::optional<CDeath>               m_death;
	std::optional<CEnemy>               m_enemy;
	std::optional<CTower>               m_tower;
    std::optional<CHealth>              m_health;
	std::optional<CLifetime>			m_lifetime;
    std::optional<CMovement>            m_movement;
	std::optional<CPlaceable>           m_placeable;
    std::optional<CProjectile>          m_proj;
    std::optional<CPuddle>              m_puddle;
	std::optional<CRender>              m_render;
    std::optional<CTime>                m_time;
    std::optional<CTransform>           m_transform;
    std::optional<CTags>                m_tags;
};
    