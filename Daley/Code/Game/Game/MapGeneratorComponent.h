// Bradley Christensen - 2022-2026
#pragma once
#include "MapGeneratorComponentDef.h"



class MapGenerator;
class SCWorld;



//----------------------------------------------------------------------------------------------------------------------
// Components keep no copy of their settings: everything const lives in the def, read through GetDef()
class MapGeneratorComponent
{
public:

	MapGeneratorComponent(MapGeneratorComponentDef const& def);
	virtual ~MapGeneratorComponent() = default;

	virtual bool Generate(MapGenerator& generator, SCWorld& world) = 0;

	int GetRunOrder() const;

public:

	MapGeneratorComponentDef const* m_def = nullptr;
};



//----------------------------------------------------------------------------------------------------------------------
class TileGeneratorComponent : public MapGeneratorComponent
{
public:

	TileGeneratorComponent(TileGeneratorComponentDef const& def);

	bool Generate(MapGenerator& generator, SCWorld& world) final;

	TileGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class EntityGeneratorComponent : public MapGeneratorComponent
{
public:

	EntityGeneratorComponent(EntityGeneratorComponentDef const& def);

	bool Generate(MapGenerator& generator, SCWorld& world) final;

	EntityGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class DiscGoalGeneratorComponent : public MapGeneratorComponent
{
public:

	DiscGoalGeneratorComponent(DiscGoalGeneratorComponentDef const& def);

	bool Generate(MapGenerator& generator, SCWorld& world) final;

	DiscGoalGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class RectGoalGeneratorComponent : public MapGeneratorComponent
{
public:

	RectGoalGeneratorComponent(RectGoalGeneratorComponentDef const& def);

	bool Generate(MapGenerator& generator, SCWorld& world) final;

	RectGoalGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class CastleGeneratorComponent : public MapGeneratorComponent
{
public:

	CastleGeneratorComponent(CastleGeneratorComponentDef const& def);

	bool Generate(MapGenerator& generator, SCWorld& world) final;

	CastleGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class PathBastionsGeneratorComponent : public MapGeneratorComponent
{
public:

	PathBastionsGeneratorComponent(PathBastionsGeneratorComponentDef const& def);

	bool Generate(MapGenerator& generator, SCWorld& world) final;

	PathBastionsGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class PerlinWormPathGeneratorComponent : public MapGeneratorComponent
{
public:

	PerlinWormPathGeneratorComponent(PerlinWormPathGeneratorComponentDef const& def);

	bool Generate(MapGenerator& generator, SCWorld& world) final;

	PerlinWormPathGeneratorComponentDef const& GetDef() const;
};