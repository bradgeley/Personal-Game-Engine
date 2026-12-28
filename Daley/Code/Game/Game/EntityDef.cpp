// Bradley Christensen - 2022-2026
#include "EntityDef.h"
#include "CommonNames.h"
#include "Engine/Debug/DevConsoleUtils.h"



//----------------------------------------------------------------------------------------------------------------------
const char* s_entityDefsFilePath = "Data/Definitions/EntityDefs.xml";
std::vector<EntityDef> EntityDef::s_entityDefs;



//----------------------------------------------------------------------------------------------------------------------
void EntityDef::LoadFromXML()
{
    XmlDocument doc;
    doc.LoadFile(s_entityDefsFilePath);
    auto root = doc.RootElement();
    if (!root)
    {
		DevConsoleUtils::LogError("SEntityFactory::LoadFromXml - Failed to load xml file: %s", s_entityDefsFilePath);
        return; 
    }

    XmlElement* entityDefElem = root->FirstChildElement("EntityDef");
    while (entityDefElem)
    {
        Name name = XmlUtils::ParseXmlAttribute(*entityDefElem, "name", Name::Invalid);
        if (GetEntityDefID(name) != -1)
        {
			DevConsoleUtils::LogError("Duplicate Entity Def: %s", name.ToCStr());
        }

        // Emplace new definition using the constructor that takes an Xml Element
        s_entityDefs.emplace_back(entityDefElem);

        entityDefElem = entityDefElem->NextSiblingElement("EntityDef");
    }
}



//----------------------------------------------------------------------------------------------------------------------
void EntityDef::Shutdown()
{
    s_entityDefs.clear();
}



//----------------------------------------------------------------------------------------------------------------------
bool EntityDef::IsBoss() const
{
	return m_enemy.has_value() && m_tags.has_value() && m_tags->HasTag(CommonNames::Boss);
}



//----------------------------------------------------------------------------------------------------------------------
EntityDef const* EntityDef::GetEntityDef(uint8_t id)
{
    size_t index = static_cast<size_t>(id);
    return &s_entityDefs[index];
}



//----------------------------------------------------------------------------------------------------------------------
EntityDef const* EntityDef::GetEntityDef(Name name)
{
    for (size_t i = 0; i < s_entityDefs.size(); i++)
    {
        EntityDef const* def = &s_entityDefs[i];
        if (def->m_name == name)
        {
            return def;
        }
    }
    return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
int EntityDef::GetEntityDefID(Name name)
{
    for (size_t i = 0; i < s_entityDefs.size(); i++)
    {
        EntityDef const* def = &s_entityDefs[i];
        if (def->m_name == name)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}



//----------------------------------------------------------------------------------------------------------------------
bool EntityDef::GetAllEntityDefsWithTags(std::vector<Name> const& tags, std::vector<Name>& out_entityDefNames)
{
    for (EntityDef const& def : s_entityDefs)
    {
        if (!def.m_tags.has_value())
        {
            continue;
        }

        bool hasAllTags = true;
        for (Name tag : tags)
        {
            if (!def.m_tags->HasTag(tag))
            {
                hasAllTags = false;
                break;
            }
        }

        if (hasAllTags)
        {
            out_entityDefNames.push_back(def.m_name);
        }
	}

    return !out_entityDefNames.empty();
}



//----------------------------------------------------------------------------------------------------------------------
EntityDef::EntityDef(XmlElement const* xmlElement)
{
    m_name = XmlUtils::ParseXmlAttribute(*xmlElement, "name", m_name);
    m_displayName = XmlUtils::ParseXmlAttribute(*xmlElement, "displayName", m_name.ToString());
    DevConsoleUtils::Log(Rgba8::LightBlue, "Entity def loading: %s", m_name.ToCStr());

    // CAbility
    auto elem = xmlElement->FirstChildElement("Ability");
    if (elem)
    {
        m_ability.emplace(elem);
    }

    // CAIController
    elem = xmlElement->FirstChildElement("AIController");
    if (elem)
    {
        m_ai.emplace(elem);
    }

    // CAnimation
    elem = xmlElement->FirstChildElement("Animation");
    if (elem)
    {
        m_animation.emplace(elem);
    }

    // CCollision
    elem = xmlElement->FirstChildElement("Collision");
    if (elem)
    {
        m_collision.emplace(elem);
    }

    // CDeath
    elem = xmlElement->FirstChildElement("Death");
    if (elem)
    {
        m_death.emplace(elem);
    }

    // CEnemy
    elem = xmlElement->FirstChildElement("Enemy");
    if (elem)
    {
        m_enemy.emplace(elem);
    }

    // CTower
    elem = xmlElement->FirstChildElement("Tower");
    if (elem)
    {
        m_tower.emplace();
    }

    // CHealth
    elem = xmlElement->FirstChildElement("Health");
    if (elem)
    {
        m_health.emplace(elem);
    }

    // CLifetime
    elem = xmlElement->FirstChildElement("Lifetime");
    if (elem)
    {
        m_lifetime.emplace(elem);
    }

    // CMovement
    elem = xmlElement->FirstChildElement("Movement");
    if (elem)
    {
        m_movement.emplace(elem);
    }

    // CPlaceable
    elem = xmlElement->FirstChildElement("Placeable");
    if (elem)
    {
        m_placeable.emplace(elem);
    }

    // CProjectile
    elem = xmlElement->FirstChildElement("Projectile");
    if (elem)
    {
        m_proj.emplace(elem);
    }

    // CPuddle
    elem = xmlElement->FirstChildElement("Puddle");
    if (elem)
    {
        m_puddle.emplace();
    }

    // CRender
    elem = xmlElement->FirstChildElement("Render");
    if (elem)
    {
        m_render.emplace(elem);
    }

    // CTags
    elem = xmlElement->FirstChildElement("Tags");
    if (elem)
    {
        m_tags.emplace(elem);
    }

    // CTime
    elem = xmlElement->FirstChildElement("Time");
    if (elem)
    {
        m_time.emplace();
    }

    // CTransform
    elem = xmlElement->FirstChildElement("Transform");
    if (elem)
    {
        m_transform.emplace();
    }
}
