// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Renderer/Rgba8.h"



//----------------------------------------------------------------------------------------------------------------------
// UI Style
//
// How everything in a UIContext looks. Sizes are in UI units, see UIContext.
//
struct UIStyle
{
	Rgba8 m_panelTint			= Rgba8(0, 0, 0, 160);
	Rgba8 m_textTint			= Rgba8(255, 255, 255, 255);
	Rgba8 m_disabledTextTint	= Rgba8(255, 255, 255, 90);

	Rgba8 m_buttonTint			= Rgba8(50, 55, 70, 230);
	Rgba8 m_buttonHoveredTint	= Rgba8(75, 85, 110, 240);
	Rgba8 m_buttonPressedTint	= Rgba8(35, 38, 50, 250);
	Rgba8 m_buttonDisabledTint	= Rgba8(40, 40, 45, 140);

	// For buttons with an image, see UIButtonParams::m_image. Hovered can't be brighter than the image, so normal is a bit darker.
	Rgba8 m_imageButtonTint			= Rgba8(215, 215, 215, 255);
	Rgba8 m_imageButtonHoveredTint	= Rgba8(255, 255, 255, 255);
	Rgba8 m_imageButtonPressedTint	= Rgba8(165, 165, 165, 255);
	Rgba8 m_imageButtonDisabledTint	= Rgba8(110, 110, 110, 160);

	Rgba8 m_toggleOnTint		= Rgba8(45, 110, 65, 230);
	Rgba8 m_toggleOnDisabledTint = Rgba8(45, 110, 65, 130);	// Selected, but can't be clicked right now
	Rgba8 m_sliderTrackTint		= Rgba8(30, 32, 42, 230);	// Progress bars use these too
	Rgba8 m_sliderFillTint		= Rgba8(45, 110, 65, 230);
	float m_sliderHandleWidth	= 20.f;

	Rgba8 m_tooltipTint			= Rgba8(20, 22, 30, 245);
	float m_tooltipWidth		= 450.f;	// Longer lines are wrapped

	Rgba8 m_borderTint			= Rgba8(255, 255, 255, 60);
	Rgba8 m_borderHoveredTint	= Rgba8(255, 255, 255, 200);
	float m_borderThickness		= 2.f;

	float m_textSize			= 30.f;
	float m_lineSpacing			= 0.25f;	// Percentage of the text size
	float m_textPadding			= 10.f;		// Between text and the sides of its button or tooltip
};
