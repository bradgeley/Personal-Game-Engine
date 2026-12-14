// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>



//----------------------------------------------------------------------------------------------------------------------
// UI ID
//
// How a UIContext recognizes the same widget from one frame to the next. Must be unique among the widgets on screen.
// Use the index for lists, e.g. UIID("Card", cardIndex).
//
struct UIID
{
public:

	UIID() = default;
	UIID(char const* name, int index = 0); // Not explicit, so a widget's ID can just be a string

	UIID GetChild(int index) const; // For the parts of a widget that has several

	bool IsValid() const;
	bool operator==(UIID const& other) const;
	bool operator!=(UIID const& other) const;

private:

	uint32_t m_hash = 0; // 0 is invalid
};
