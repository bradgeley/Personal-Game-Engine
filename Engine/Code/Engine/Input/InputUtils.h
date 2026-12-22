// Bradley Christensen - 2022-2026
#pragma once
#include <string>



//-------------------------------------------------------------------------------------
constexpr int MAX_INPUT_KEYS = 256;
constexpr int MAX_INPUT_MOUSE_BUTTONS = 3; // Left, right, middle



//-------------------------------------------------------------------------------------
// SUPPORTED KEY CODES -- based on windows VKs
//
enum class KeyCode : int
{
    F1 = 112, F2 = 113, F3 = 114, F4 = 115, F5 = 116, F6 = 117, 
    F7 = 118, F8 = 119, F9 = 120, F10 = 121, F11 = 122,
    Escape = 27, Tilde = 192, Space = 32, Enter = 13, Shift = 16, 
    Up = 38, Down = 40, Left = 37, Right = 39,
    Home = 36, End = 35, Delete = 46, Backspace = 8,
	Period = 190, Comma = 188, Ctrl = 17, Tab = 9, 
    Minus = 189, Plus = 187, LBracket = 219, RBracket = 221,
};



//-------------------------------------------------------------------------------------
namespace InputUtils
{
    // What's printed on the key (US layout), e.g. "W", "Space" or "Num 4". Empty for modifiers and anything else without a name
    std::string GetKeyName(int keyCode);
    int GetKeyFromName(std::string const& keyName); // 0 if there isn't one

    bool IsModifierKey(int keyCode); // Shift, Ctrl, Alt, Caps Lock, and the Windows and menu keys
}
