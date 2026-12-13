// Bradley Christensen - 2022-2026
#pragma once
#include "RunModifierDef.h"
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
struct RunModifierPool
{
public:

	void LoadFromXml(const char* filePath);
	void Shutdown();

	RunModifierDef const* GetRunModifierDef(Name name) const; // null if there isn't one

public:

	std::vector<RunModifierDef const*> m_runModifierDefs;
};