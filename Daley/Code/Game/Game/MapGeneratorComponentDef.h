// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/Name.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/Vec2.h"



class MapGeneratorComponent;



//----------------------------------------------------------------------------------------------------------------------
struct MapGeneratorComponentDef
{
	MapGeneratorComponentDef(XmlElement const* xmlElement);
	virtual ~MapGeneratorComponentDef() = default;

	virtual class MapGeneratorComponent* MakeComponentInstance() const = 0;

	// Factory function to turn a generic componnet xml Element into an allocated def
	static MapGeneratorComponentDef const* MakeFromXmlElement(XmlElement const* xmlElement);

	int m_runOrder = 0; // Lower numbers run first
};



//----------------------------------------------------------------------------------------------------------------------
struct TileGeneratorComponentDef : public MapGeneratorComponentDef
{
	TileGeneratorComponentDef(XmlElement const* xmlElement);
	virtual ~TileGeneratorComponentDef() = default;

	virtual MapGeneratorComponent* MakeComponentInstance() const override;

	Name m_tileSelectorName;
	Name m_tileName = "grass";
};



//----------------------------------------------------------------------------------------------------------------------
struct EntityGeneratorComponentDef : public MapGeneratorComponentDef
{
	EntityGeneratorComponentDef(XmlElement const* xmlElement);
	virtual ~EntityGeneratorComponentDef() = default;

	virtual MapGeneratorComponent* MakeComponentInstance() const override;
	
	Name m_tileSelectorName;
	Name m_entityName = "grass";
};



//----------------------------------------------------------------------------------------------------------------------
struct DiscGoalGeneratorComponentDef : public MapGeneratorComponentDef
{
	DiscGoalGeneratorComponentDef(XmlElement const* xmlElement);
	virtual ~DiscGoalGeneratorComponentDef() = default;

	virtual MapGeneratorComponent* MakeComponentInstance() const override;

	Vec2 m_alignment = Vec2(0.5f, 0.5f);
	float m_radius = 4.f;
};



//----------------------------------------------------------------------------------------------------------------------
struct RectGoalGeneratorComponentDef : public MapGeneratorComponentDef
{
	RectGoalGeneratorComponentDef(XmlElement const* xmlElement);
	virtual ~RectGoalGeneratorComponentDef() = default;

	virtual MapGeneratorComponent* MakeComponentInstance() const override;

	Vec2 m_alignment = Vec2(0.5f, 0.5f);
	IntVec2 m_dims = IntVec2(4, 4);
};



//----------------------------------------------------------------------------------------------------------------------
// Builds a castle around the goal: a big base rect, a few small offshoot rects on its sides, and 2x2 bastion pockets off
// its corners, all walled in. Paths cut through the walls, and every castle tile is tagged so trees don't grow inside.
struct CastleGeneratorComponentDef : public MapGeneratorComponentDef
{
	CastleGeneratorComponentDef(XmlElement const* xmlElement);
	virtual ~CastleGeneratorComponentDef() = default;

	virtual MapGeneratorComponent* MakeComponentInstance() const override;

	IntVec2	 m_baseMinDims			= IntVec2(14, 14);		// Base rect width and height are each picked between min and max.
	IntVec2	 m_baseMaxDims			= IntVec2(18, 18);		// Make height bigger than width for a tall castle.
	int		 m_goalPadding			= 2;					// The base always covers the goal, and any earlier castle, plus this many tiles
	IntVec2	 m_offshootCountRange	= IntVec2(2, 4);
	IntVec2	 m_offshootDepthRange	= IntVec2(3, 5);		// How far each offshoot sticks out from the base
	IntVec2	 m_offshootWidthRange	= IntVec2(4, 7);		// How wide each offshoot is along the side it sticks out of
	int		 m_edgeMargin			= 4;					// Courtyard stays this many tiles inside the visible world, so walls and bastions fit
	int		 m_numBastions			= 3;
	bool	 m_courtyardIsPath		= false;				// Turns the courtyard (not the bastion pockets) into path tiles
	Name	 m_wallEntity			= "Wall1x1";
	uint32_t m_seedOffset			= 0;
};



//----------------------------------------------------------------------------------------------------------------------
// Scatters small walled outposts along the path, each with a 2x2 pocket kept clear for a tower. Runs after the paths
// and castles, and stays clear of anything already reserved.
struct PathBastionsGeneratorComponentDef : public MapGeneratorComponentDef
{
	PathBastionsGeneratorComponentDef(XmlElement const* xmlElement);
	virtual ~PathBastionsGeneratorComponentDef() = default;

	virtual MapGeneratorComponent* MakeComponentInstance() const override;

	IntVec2	 m_countRange	= IntVec2(4, 8);	// How many to place, picked at random within this range
	int		 m_minSpacing	= 16;				// Minimum tiles between bastion centers
	Name	 m_wallEntity	= "Wall1x1";
	uint32_t m_seedOffset	= 0;
};



//----------------------------------------------------------------------------------------------------------------------
struct PerlinWormPathGeneratorComponentDef : public MapGeneratorComponentDef
{
	PerlinWormPathGeneratorComponentDef(XmlElement const* xmlElement);
	virtual ~PerlinWormPathGeneratorComponentDef() = default;

	virtual MapGeneratorComponent* MakeComponentInstance() const override;

	Vec2	 m_startPos				= Vec2(0.f, 0.f); // 0-1 alignment of the start pos on the map
	Vec2	 m_startDir				= Vec2(1.f, 0.f);
	Vec2	 m_thicknessRange		= Vec2(2.f, 5.f);
	float	 m_thicknessNoiseScale	= 0.5f;
	float	 m_thicknessGrowth		= 0.f; // Thickness added per tile travelled, so the worm widens as it goes
	float	 m_splitChance			= 0.0075f;
	float	 m_splitAngleDeg		= 35.f;
	int		 m_maxSplits			= 4;
	uint32_t m_seedOffset			= 0;
};