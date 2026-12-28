// Bradley Christensen - 2022-2026
#include "SRunModifier.h"
#include "CommonNames.h"
#include "GameState.h"
#include "SCGameState.h"
#include "SCRunData.h"
#include "SCInputSystem.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
void SRunModifier::Startup()
{
	AddWriteAllDependencies();
}



//----------------------------------------------------------------------------------------------------------------------
void SRunModifier::Run(SystemContext const& context) const
{
	// Write Dependencies
	SCRunData const& scRunData = context.GetSingleton<SCRunData>();
	RunData& runData = *scRunData.m_data;
	SCGameState const& scGameState = context.GetSingleton<SCGameState>();
	GameState& gameState = *scGameState.m_gameState;

	// Read Dependencies
	SCInputSystem const& scInput = context.GetSingletonConst<SCInputSystem>();

	if (runData.m_needsModifierRecalculation)
	{
		runData.RecalculateModifiedAttributes();
	}

	if (runData.GetIntAttribute(AttributeNames::ModifierChoices) == 0)
	{
		runData.m_wantsModifierChoice = false;
	}

	if (!runData.m_wantsModifierChoice)
	{
		return;
	}

	if (runData.m_numActiveModifierChoices == 0)
	{
		runData.GenerateModifierChoices();
		if (runData.m_numActiveModifierChoices > 0 && !gameState.IsPaused())
		{
			gameState.TogglePaused();
		}
		return;
	}

	if (!gameState.IsPaused()) // Opened by levelling up, after these choices were rolled and then hidden with M
	{
		gameState.TogglePaused();
		return;
	}

	if (scInput.m_modifierReroll != -1)
	{
		runData.RerollModifierChoice(scInput.m_modifierReroll); // Does nothing if it can't
	}
	if (scInput.m_modifierBanish != -1)
	{
		runData.BanishModifierChoice(scInput.m_modifierBanish); // Same
	}

	int choice = scInput.m_modifierChoice;
	if (choice == -1)
	{
		return;
	}

	if (runData.m_modifierChoices[choice] != nullptr)
	{
		RunModifier* activeMod = nullptr;
		for (RunModifier* mod : runData.m_activeRunModifiers)
		{
			if (mod->m_def.m_name == runData.m_modifierChoices[choice]->m_name)
			{
				activeMod = mod;
				break;
			}
		}

		if (activeMod && activeMod->m_level >= activeMod->m_def.m_maxLevel)
		{
			// Rolled before the mod was maxed some other way (UnlockAllMods, Unlock), so reroll instead of going past max
			runData.m_numActiveModifierChoices = 0;
			runData.m_modifierChoices.fill(nullptr);
			return;
		}

		if (activeMod)
		{
			activeMod->m_level++;
		}
		else
		{
			RunModifier* newModifier = runData.m_modifierChoices[choice]->MakeModifierInstance();
			runData.m_activeRunModifiers.push_back(newModifier);
			activeMod = newModifier;
		}

		activeMod->Apply(context);
		runData.m_numModifierChoicesCompleted++;
		runData.m_attributes.AddValue(AttributeNames::ModifierChoices, -1);
		runData.m_numActiveModifierChoices = 0;
		gameState.TogglePaused();
	}
}
