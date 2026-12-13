// Bradley Christensen - 2022-2026
#pragma once
#include "SCRunData.h"
#include "Engine/Core/Name.h"
#include "Engine/Core/XmlUtils.h"
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// The missions that make up a run, loaded from RunDefs.xml
//
struct RunDef
{
public:

	explicit RunDef(XmlElement const& runDefElement);

	// Load after BiomeDef and MapGeneratorDef, since the names used here are checked against them
	static void LoadFromXML();
	static void Shutdown();
	static RunDef const* GetRunDef(Name name);

private:

	static std::vector<RunDef> s_runDefs;

public:

	Name m_name = Name::Invalid;
	GameMode m_mode = GameMode::Journey;
	std::vector<MissionGenData> m_missions; // In the order they are played
};
