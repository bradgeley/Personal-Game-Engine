// Bradley Christensen - 2022-2025
#pragma once
#include "Engine/ECS/System.h"
#include "Engine/ECS/EntityID.h"



struct EntityDef;
struct SpawnInfo;



//----------------------------------------------------------------------------------------------------------------------
class SEntityFactory : public System
{
public:

    SEntityFactory(Name name = "EntityFactory", Rgba8 const& debugTint = Rgba8::Gold) : System(name, debugTint) {};
    void Startup() override;
    void Run(SystemContext const& context) const override;
    void Shutdown() const override;

    static EntityID CreateEntityFromDef(SystemContext const& context, EntityDef const* def);
	static EntityID SpawnEntity(SystemContext const& context, SpawnInfo const& spawnInfo); // Usage requires write all dependencies

private:

    void LoadFromXml(char const* filename) const;
};
