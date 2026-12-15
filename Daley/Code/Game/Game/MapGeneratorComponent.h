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

	virtual bool Generate(MapGenerator& generator, SCWorld& world) override final;

	TileGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class EntityGeneratorComponent : public MapGeneratorComponent
{
public:

	EntityGeneratorComponent(EntityGeneratorComponentDef const& def);

	virtual bool Generate(MapGenerator& generator, SCWorld& world) override final;

	EntityGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class DiscGoalGeneratorComponent : public MapGeneratorComponent
{
public:

	DiscGoalGeneratorComponent(DiscGoalGeneratorComponentDef const& def);

	virtual bool Generate(MapGenerator& generator, SCWorld& world) override final;

	DiscGoalGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class RectGoalGeneratorComponent : public MapGeneratorComponent
{
public:

	RectGoalGeneratorComponent(RectGoalGeneratorComponentDef const& def);

	virtual bool Generate(MapGenerator& generator, SCWorld& world) override final;

	RectGoalGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class CastleGeneratorComponent : public MapGeneratorComponent
{
public:

	CastleGeneratorComponent(CastleGeneratorComponentDef const& def);

	virtual bool Generate(MapGenerator& generator, SCWorld& world) override final;

	CastleGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class PathBastionsGeneratorComponent : public MapGeneratorComponent
{
public:

	PathBastionsGeneratorComponent(PathBastionsGeneratorComponentDef const& def);

	virtual bool Generate(MapGenerator& generator, SCWorld& world) override final;

	PathBastionsGeneratorComponentDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
class PerlinWormPathGeneratorComponent : public MapGeneratorComponent
{
public:

	PerlinWormPathGeneratorComponent(PerlinWormPathGeneratorComponentDef const& def);

	virtual bool Generate(MapGenerator& generator, SCWorld& world) override final;

	PerlinWormPathGeneratorComponentDef const& GetDef() const;
};