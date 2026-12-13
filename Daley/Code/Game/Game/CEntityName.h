// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/Name.h"

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
struct CEntityName
{
public:

	CEntityName() = default;

    void Serialize(BinaryArchive& archive);

public:

	Name m_defName = Name::Invalid;
};
