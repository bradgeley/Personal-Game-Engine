// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>



//----------------------------------------------------------------------------------------------------------------------
// Which enemies in range a tower shoots first. Saved on CPlaceable, so keep the values in order and add new ones at the end.
//
enum class TargetPriority : uint8_t
{
	First,	// Closest to the goal
	Last,	// Furthest from the goal
	Rare,	// Bosses, then rares, then magic enemies, then the same as First

	Count,
};



//----------------------------------------------------------------------------------------------------------------------
namespace TargetPriorityUtils
{
	inline char const* GetName(TargetPriority priority)
	{
		switch (priority)
		{
			case TargetPriority::First:	return "First";
			case TargetPriority::Last:	return "Last";
			case TargetPriority::Rare:	return "Rare";
			default:					return "?";
		}
	}

	inline char const* GetDescription(TargetPriority priority)
	{
		switch (priority)
		{
			case TargetPriority::First:	return "Attacks the enemy in range that's closest to the goal";
			case TargetPriority::Last:	return "Attacks the enemy in range that's furthest from the goal";
			case TargetPriority::Rare:
				return "Attacks bosses in range first, then rare, then magic enemies. Without any, the same as First";
			default:					return "";
		}
	}

	inline TargetPriority GetNext(TargetPriority priority)
	{
		int next = (static_cast<int>(priority) + 1) % static_cast<int>(TargetPriority::Count);
		return static_cast<TargetPriority>(next);
	}
}
