// Bradley Christensen - 2022-2026
#include "SExperience.h"
#include "CDeath.h"
#include "CommonNames.h"
#include "SCRunData.h"
#include "SCWaves.h"
#include "SInput.h"
#include "UserSettings.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsoleUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void SExperience::Startup()
{
	AddReadDependencies<CDeath, SCWaves>();
	AddWriteDependencies<SCRunData>();

	DevConsoleUtils::AddDevConsoleCommand("GrantExp", &SExperience::GrantExp, "exp", DevConsoleArgType::Float);
}



//----------------------------------------------------------------------------------------------------------------------
void SExperience::Shutdown() const
{
	DevConsoleUtils::RemoveDevConsoleCommand("GrantExp", &SExperience::GrantExp);
}



//----------------------------------------------------------------------------------------------------------------------
// The last enemy dying doesn't finish the waves until SWaveSpawner counts them next frame, so that's checked here too
//
static bool IsMissionOver(SCWaves const& waves, RunData const& runData, int numEnemiesLeft)
{
	if (SInput::IsGameOver(waves, runData))
	{
		return true;
	}

	bool const areAllWavesSpawned = waves.m_activeStreams.empty() && waves.m_currentWaveIndex == static_cast<int>(waves.m_waves.size());
	return areAllWavesSpawned && numEnemiesLeft == 0;
}



//----------------------------------------------------------------------------------------------------------------------
// The modifier choices aren't opened when the mission is over, so they don't cover the result
//
static void GrantExpInternal(RunData& runData, double exp, bool isMissionOver)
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

	if (levelsGained > 0 && g_userSettings.m_isAutoOpenModifiersOn && !isMissionOver)
	{
		runData.m_wantsModifierChoice = true; // SRunModifier pauses the game and shows them
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SExperience::Run(SystemContext const& context) const
{
	// Read Dependencies
	auto const& deathComponents = context.GetArrayStorageConst<CDeath>();
	SCWaves const& waves = context.GetSingletonConst<SCWaves>();

	// Write Dependencies
	auto& scRunData = context.GetSingleton<SCRunData>();
	RunData& runData = *scRunData.m_data;

	// Death components are unique to enemies
	int numEnemiesLeft = 0;
	for (GroupIter it = context.Iterate<CDeath>(); it.IsValid(); ++it)
	{
		CDeath const& death = deathComponents[it];
		if (!death.GetDiedThisFrame())
		{
			++numEnemiesLeft;
		}
	}
	bool const isMissionOver = IsMissionOver(waves, runData, numEnemiesLeft);

	// Go through all entities who died this frame and grant their exp to the player
	for (GroupIter it = context.Iterate<CDeath>(); it.IsValid(); ++it)
	{
		CDeath const& death = deathComponents[it];
		if (death.GetDiedThisFrame())
		{
			GrantExpInternal(runData, static_cast<double>(death.m_expReward), isMissionOver);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool SExperience::GrantExp(NamedProperties& params)
{
	SCRunData& scRunData = g_ecs->GetSingleton<SCRunData>();
	RunData& runData = *scRunData.m_data;
	SCWaves const& waves = g_ecs->GetSingleton<SCWaves>();
	float exp = params.Get<float>("exp", 0.0f);

	GrantExpInternal(runData, static_cast<double>(exp), SInput::IsGameOver(waves, runData));

	return false;
}
