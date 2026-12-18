// Bradley Christensen - 2022-2026
#include "SettingsMenu.h"
#include "UserSettings.h"
#include "Engine/Assets/Font.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Input/InputUtils.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/UI/UIContext.h"
#include "Engine/UI/UILayout.h"
#include "Engine/Window/Window.h"
#include <algorithm>
#include <string>
#include <vector>



static constexpr float ROW_HEIGHT = 60.f;
static constexpr float ROW_GAP = 15.f;



//----------------------------------------------------------------------------------------------------------------------
// Adds the setting's name to the left side of the next row, and returns the right side for whatever changes it
//
static AABB2 AddRow(UIContext& ui, AABB2& column, std::string const& name)
{
	AABB2 row = UILayout::CutTop(column, ROW_HEIGHT, ROW_GAP);
	AABB2 const control = UILayout::CutRight(row, row.GetWidth() * 0.5f);
	ui.Label(row, name, Font::AlignLeftCenter);
	return control;
}



//----------------------------------------------------------------------------------------------------------------------
static bool AddWindowModeRow(UIContext& ui, AABB2& column, WindowMode& windowMode)
{
	std::vector<std::string> options;
	for (int modeIndex = 0; modeIndex < static_cast<int>(WindowMode::Count); ++modeIndex)
	{
		options.emplace_back(GetWindowModeName(static_cast<WindowMode>(modeIndex)));
	}

	int selectedIndex = static_cast<int>(windowMode);
	if (!ui.Selector("WindowMode", AddRow(ui, column, "Window Mode"), options, selectedIndex))
	{
		return false;
	}

	windowMode = static_cast<WindowMode>(selectedIndex);
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
static bool AddMaxFPSRow(UIContext& ui, AABB2& column, int& maxFPS)
{
	std::vector<int> choices = { 30, 60, 90, 120, 144, 165, 240, 0 }; // 0 means no cap
	if (std::find(choices.begin(), choices.end(), maxFPS) == choices.end())
	{
		choices.push_back(maxFPS); // Set from the console, or by editing the file
	}

	std::vector<std::string> options;
	for (int const choice : choices)
	{
		options.push_back(choice == 0 ? "No Cap" : StringUtils::StringF("%d", choice));
	}

	int selectedIndex = static_cast<int>(std::find(choices.begin(), choices.end(), maxFPS) - choices.begin());
	if (!ui.Selector("MaxFPS", AddRow(ui, column, "Max FPS"), options, selectedIndex))
	{
		return false;
	}

	maxFPS = choices[selectedIndex];
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// The backends built into this exe. Default shows as the one running, so picking from the list always saves a real one.
//
static bool AddRendererRow(UIContext& ui, AABB2& column, RendererBackend& backend)
{
	std::vector<RendererBackend> choices;
	RendererBackend const candidates[] = { RendererBackend::D3D11, RendererBackend::Vulkan };
	for (RendererBackend const candidate : candidates)
	{
		if (RendererUtils::IsBackendCompiledIn(candidate))
		{
			choices.push_back(candidate);
		}
	}
	if (choices.size() < 2)
	{
		return false; // Nothing to pick between, like on the web
	}

	RendererBackend const shownBackend = (backend == RendererBackend::Default) ? g_renderer->GetBackend() : backend;
	std::vector<std::string> options;
	for (RendererBackend const choice : choices)
	{
		options.emplace_back(RendererUtils::GetBackendName(choice));
	}

	int selectedIndex = static_cast<int>(std::find(choices.begin(), choices.end(), shownBackend) - choices.begin());
	selectedIndex = std::min(selectedIndex, static_cast<int>(choices.size()) - 1);
	std::string const rowName = (shownBackend == g_renderer->GetBackend()) ? "Renderer" : "Renderer (on restart)";
	if (!ui.Selector("Renderer", AddRow(ui, column, rowName), options, selectedIndex))
	{
		return false;
	}

	backend = choices[selectedIndex];
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
SettingsMenuResult SettingsMenu::Update(UIContext& ui, UserSettings& settings)
{
	SettingsMenuResult result;

	AABB2 column = UILayout::Anchor(ui.GetBounds(), Vec2(900.f, 1125.f), Font::AlignCentered);
	ui.Panel(column);
	column.Squeeze(50.f);

	ui.Label(UILayout::CutTop(column, 80.f, 40.f), "Settings", Font::AlignCentered, 60.f, Rgba8::AliceBlue);

	result.m_didChange |= AddWindowModeRow(ui, column, settings.m_windowMode);
	result.m_didChange |= ui.Toggle("VSync", AddRow(ui, column, "VSync"), settings.m_isVSyncOn);
	result.m_didChange |= ui.Toggle("MSAA", AddRow(ui, column, "Anti-Aliasing"), settings.m_isMSAAOn);
	result.m_didChange |= AddMaxFPSRow(ui, column, settings.m_maxFPS);
	result.m_didChange |= AddRendererRow(ui, column, settings.m_rendererBackend);
	result.m_didChange |= ui.Toggle("Music", AddRow(ui, column, "Music"), settings.m_isMusicOn);

	std::string const volumeName = StringUtils::StringF("Music Volume: %.0f%%", settings.m_musicVolume * 100.f);
	result.m_didChange |= ui.Slider("MusicVolume", AddRow(ui, column, volumeName), settings.m_musicVolume, 0.f, 1.f);

	std::string const sfxVolumeName = StringUtils::StringF("SFX Volume: %.0f%%", settings.m_sfxVolume * 100.f);
	result.m_didChange |= ui.Slider("SfxVolume", AddRow(ui, column, sfxVolumeName), settings.m_sfxVolume, 0.f, 1.f);

	result.m_didChange |= ui.Toggle("AutoSave", AddRow(ui, column, "Auto Save"), settings.m_isAutoSaveOn);
	result.m_didChange |= ui.Toggle("CombatText", AddRow(ui, column, "Combat Text"), settings.m_isCombatTextOn);
	result.m_didChange |= ui.Toggle("AutoOpenModifiers", AddRow(ui, column, "Auto Open Modifiers"), settings.m_isAutoOpenModifiersOn);

	UIButtonParams backParams;
	backParams.m_hotkey = static_cast<int>(KeyCode::Escape);
	result.m_didClose = ui.Button("Back", UILayout::CutBottom(column, 80.f), "Back (Esc)", backParams);

	return result;
}
