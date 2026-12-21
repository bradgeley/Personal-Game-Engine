// Bradley Christensen - 2022-2026
#pragma once
#include "AttributeDisplayInfo.h"
#include "Engine/Core/Name.h"
#include <cstdint>
#include <string>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
enum class AttributeTag : uint8_t
{
	None = 0,
	Persistent = 1 << 0, // This attribute's value persists across runs
	State = 1 << 1,      // This attribute value resets when a new mission starts
};



//----------------------------------------------------------------------------------------------------------------------
struct AttributeDef
{
public:

	virtual ~AttributeDef() = default;
	explicit AttributeDef(void const* xmlElement);

public:

	static void LoadFromXML(Name filepath);
	static void Shutdown();
	static AttributeDef const* GetAttributeDef(uint8_t id);
	static AttributeDef const* GetAttributeDef(Name name);
	static int GetAttributeDefID(Name name);
	static std::vector<AttributeDef const*> const& GetAllAttributeDefs();

	bool GetIsPersistent() const;
	bool GetIsState() const;
	void SetIsPersistent(bool isPersistent);
	void SetIsState(bool isState);

private:

	static std::vector<AttributeDef const*> s_attributeDefs;

public:

	Name m_name = Name::Invalid;
	uint8_t m_tags = 0; // AttributeTag
	AttributeDisplayInfo m_displayInfo;
	std::string m_desc; // What the attribute does, for tooltips. Empty if it has none
};