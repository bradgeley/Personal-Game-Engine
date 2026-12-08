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