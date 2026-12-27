// Bradley Christensen - 2022-2026
#pragma once
#include <string>



//----------------------------------------------------------------------------------------------------------------------
// What was copied in this or any other program. Only on Windows for now
//
namespace Clipboard
{
	std::string GetText(); // Empty if it isn't text
	bool SetText(std::string const& text);
}
