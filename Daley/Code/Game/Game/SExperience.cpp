// Bradley Christensen - 2022-2026
#include "SExperience.h"
#include "CDeath.h"
#include "CommonNames.h"
#include "SCRunData.h"
#include "UserSettings.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsoleUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void SExperience::Startup()
{
	AddReadDependencies<CDeath>();
	AddWriteDependencies<SCRunData>();

	DevConsoleUtils::AddDevConsoleCommand("GrantExp", &SExperience::GrantExp, "exp", DevConsoleArgType::Float);
}



//----------------------------------------------------------------------------------------------------------------------
void SExperience::Shutdown() const
{
	DevConsoleUtils::RemoveDevConsoleCommand("GrantExp", &SExperience::GrantExp);
}



//----------------------------------------------------------------------------------------------------------------------
void GrantExpInternal(RunData& runData, double exp)
{
	int const& levelBefore = runData.GetCurrentLevel();

	if (levelBefore == StaticGameSettings::s_maxLevel)
	{
		return;
	}

	double expMulti = 1.0 + runData.GetAttribute(AttributeNames::ExpMulti, 0.0);
	double totalExp = exp * expMulti;

	double currentExp = runData.m_attributes.AddValue(AttributeNames::Experience, totalExp);

	if (currentExp > StaticGameSettings::s_maximumExperience)
	{
		runData.m_attributes.SetValue(AttributeNames::Experience, StaticGameSettings::s_maximumExperience);
	}

	int levelAfter = runData.GetCurrentLevel();

	int levelsGained = levelAfter - levelBefore;
	runData.m_attributes.AddValue(AttributeNames::ModifierChoices, levelsGained);

	if (levelsGained > 0 && g_userSettings.m_isAutoOpenModifiersOn)
	{
		runData.m_wantsModifierChoice = true; // SRunModifier pauses the game and shows them
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SExperience::Run(SystemContext const& context) const
{
	// Read Dependencies
	auto const& deathComponents = context.GetArrayStorageConst<CDeath>();

	// Write Dependencies
	auto& scRunData = context.GetSingleton<SCRunData>();
	RunData& runData = *scRunData.m_data;

	// Go through all entities who died this frame and grant their exp to the player
	for (GroupIter it = context.Iterate<CDeath>(); it.IsValid(); ++it)
	{
		CDeath const& death = deathComponents[it];
		if (death.GetDiedThisFrame())
		{
			GrantExpInternal(runData, static_cast<double>(death.m_expReward));
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool SExperience::GrantExp(NamedProperties& params)
{
	SCRunData const& scRunData = g_ecs->GetSingleton<SCRunData>();
	RunData& runData = *scRunData.m_data;
	float exp = params.Get<float>("exp", 0.0f);

	GrantExpInternal(runData, static_cast<double>(exp));

	return false;
}
