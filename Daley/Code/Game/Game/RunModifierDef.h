// Bradley Christensen - 2022-2026
#pragma once
#include "AttributeSet.h"
#include "DamageRules.h"
#include "GameCommon.h"
#include "Engine/Core/Name.h"
#include "Engine/Core/XmlUtils.h"
#include <array>
#include <string>



struct CAbility;
struct CTower;
struct RunData;
struct RunModifier;
struct SCRunData;
struct SystemContext;
struct ToppingDef;



//----------------------------------------------------------------------------------------------------------------------
struct RunModifierDisplayData
{
	RunModifierDisplayData() = default;
	RunModifierDisplayData(XmlElement const& element);

	std::string m_displayName = "Invalid RunModifier"; // Not a Name, those keep whichever capitalization was used first
	Name m_spriteSheet = Name::Invalid;
	Name m_anim = Name::Invalid;
	Rgba8 m_tint = Rgba8::White;
};



//----------------------------------------------------------------------------------------------------------------------
struct RunModifierDef
{
public:

	RunModifierDef(XmlElement const& modElement);
	virtual ~RunModifierDef() = default;
	static RunModifierDef const* MakeFromXml(XmlElement const& modElement);
	virtual RunModifier* MakeModifierInstance() const = 0;
	virtual void GetDescription(std::string& outStr) const = 0;
	virtual bool AreRequirementsMet(RunData const& runData) const;
	virtual ToppingDef const* GetUnlockedTopping() const; // Null if it doesn't unlock one

public:

	static constexpr int s_maxRequirements = 3;

	Name m_name = Name::Invalid;
	int m_levelRequirement = 0;
	int m_maxLevel = 1;
	float m_weight = 1.f;
	std::array<Name, s_maxRequirements> m_requirements;
	RunModifierDisplayData m_displayData;
	RunModifierDisplayData m_secondaryDisplayData;
};



//----------------------------------------------------------------------------------------------------------------------
struct RunModifier
{
public:

	RunModifier(RunModifierDef const& def);
	virtual ~RunModifier() = default;

	virtual void Apply(SystemContext const& context) const = 0;
	virtual void ApplyToAbility(CAbility& ability, CTower const& tower) const;
	virtual void ApplyToRunData(RunData& runData) const;
	virtual void ApplyOverridesToRunData(RunData& runData) const; // After every modifier's ApplyToRunData, so a set value wins over additions

	virtual void GetDescription(std::string& outStr) const = 0; // What the next level would change, for choosing it
	virtual void GetCurrentDescription(std::string& outStr) const; // What it does at its current level

public:

	RunModifierDef const& m_def;
	int m_level = 1;
};



//----------------------------------------------------------------------------------------------------------------------
struct FlavorUnlockRunModifierDef : public RunModifierDef
{
public:

	FlavorUnlockRunModifierDef(XmlElement const& modElement);

	virtual RunModifier* MakeModifierInstance() const override;

	virtual void GetDescription(std::string& outStr) const override;

	virtual bool AreRequirementsMet(RunData const& runData) const override;

public:

	// Allows placement of this tower
	Name m_flavorName = Name::Invalid;
	float m_baseCost = 1.f;
};



//----------------------------------------------------------------------------------------------------------------------
struct FlavorUnlockRunModifier : public RunModifier
{
public:

	FlavorUnlockRunModifier(FlavorUnlockRunModifierDef const& def);

	virtual void Apply(SystemContext const& context) const override;
	virtual void ApplyToRunData(RunData& runData) const override;

	virtual void GetDescription(std::string& outStr) const override;

	FlavorUnlockRunModifierDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
// Lets the player put this topping on max level towers. Its name is the topping's name. Not offered once every topping slot
// is taken (StaticGameSettings::s_toppingUnlockLimit).
//
struct ToppingUnlockRunModifierDef : public RunModifierDef
{
public:

	ToppingUnlockRunModifierDef(XmlElement const& modElement);

	virtual RunModifier* MakeModifierInstance() const override;

	virtual void GetDescription(std::string& outStr) const override;

	virtual bool AreRequirementsMet(RunData const& runData) const override;
	virtual ToppingDef const* GetUnlockedTopping() const override;
};



//----------------------------------------------------------------------------------------------------------------------
struct ToppingUnlockRunModifier : public RunModifier
{
public:

	ToppingUnlockRunModifier(ToppingUnlockRunModifierDef const& def);

	virtual void Apply(SystemContext const& context) const override;
	virtual void ApplyToRunData(RunData& runData) const override;

	virtual void GetDescription(std::string& outStr) const override;
};



//----------------------------------------------------------------------------------------------------------------------
struct FlavorAbilityRunModifierDef : public RunModifierDef
{
public:

	FlavorAbilityRunModifierDef(XmlElement const& modElement);

	virtual RunModifier* MakeModifierInstance() const override;

	virtual void GetDescription(std::string& outStr) const override;

	bool AppliesTo(CTower const& tower) const;
	void AppendCondition(std::string& outStr) const; // Eg. "Towers with 1 flavor:", nothing if it applies to every tower

public:

	// Linear increase per level of one attribute
	AbilityAttributes m_modifiers;
	AbilityAttributes m_modifiersPerLevel;
	std::array<Name, s_maxRequirements> m_flavorRequirements; // Applies to towers with all of these flavors (XML flavorRequirement)

	// Applies to towers with this many flavors, base flavor included (XML minFlavors/maxFlavors, or flavorCount for both)
	int m_minFlavors = 0;
	int m_maxFlavors = StaticGameSettings::s_absoluteSwirlLimit;
};



//----------------------------------------------------------------------------------------------------------------------
struct FlavorAbilityRunModifier : public RunModifier
{
public:

	FlavorAbilityRunModifier(FlavorAbilityRunModifierDef const& def);

	AbilityAttributes GetValue() const;

	virtual void Apply(SystemContext const& context) const override;
	virtual void ApplyToAbility(CAbility& ability, CTower const& tower) const override;

	virtual void GetDescription(std::string& outStr) const override;
	virtual void GetCurrentDescription(std::string& outStr) const override;

	FlavorAbilityRunModifierDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
// Turns on a run-wide damage rule (see DamageRules.h), eg. vulnerability affecting burn
//
struct CapabilityRunModifierDef : public RunModifierDef
{
public:

	CapabilityRunModifierDef(XmlElement const& modElement);

	virtual RunModifier* MakeModifierInstance() const override;

	virtual void GetDescription(std::string& outStr) const override;

public:

	DamageRuleFlags m_damageRule = DamageRule::None;
	std::string m_description;
};



//----------------------------------------------------------------------------------------------------------------------
struct CapabilityRunModifier : public RunModifier
{
public:

	CapabilityRunModifier(CapabilityRunModifierDef const& def);

	virtual void Apply(SystemContext const& context) const override;
	virtual void ApplyToRunData(RunData& runData) const override;

	virtual void GetDescription(std::string& outStr) const override;

	CapabilityRunModifierDef const& GetDef() const;
};



//----------------------------------------------------------------------------------------------------------------------
struct MetaRunModifierDef : public RunModifierDef
{
public:

	MetaRunModifierDef(XmlElement const& modElement);

	virtual RunModifier* MakeModifierInstance() const override;

	virtual void GetDescription(std::string& outStr) const override;

public:

	RunAttributes m_modifiers;
	RunAttributes m_modifiersPerLevel;
	RunAttributes m_overrides; // <AttributeOverrides>: sets these, after every modifier has added its values (eg. Bounty Hunter sets Income to 0)
	std::string m_description; // Optional, shown instead of the attributes
};



//----------------------------------------------------------------------------------------------------------------------
struct MetaRunModifier : public RunModifier
{
public:

	MetaRunModifier(MetaRunModifierDef const& def);

	RunAttributes GetValue() const;

	virtual void Apply(SystemContext const& context) const override;
	virtual void ApplyToRunData(RunData& runData) const override;
	virtual void ApplyOverridesToRunData(RunData& runData) const override;

	virtual void GetDescription(std::string& outStr) const override;
	virtual void GetCurrentDescription(std::string& outStr) const override;

	MetaRunModifierDef const& GetDef() const;
};