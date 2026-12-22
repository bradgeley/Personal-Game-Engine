// Bradley Christensen - 2022-2026
#include "InputUtils.h"



//-------------------------------------------------------------------------------------
struct KeyNameEntry
{
    int m_keyCode = 0;
    char const* m_name = "";
};



//-------------------------------------------------------------------------------------
// Every named key other than letters and digits. Based on windows VKs, same as KeyCode
//
static constexpr KeyNameEntry s_keyNames[] = {
    { 8, "Backspace" }, { 9, "Tab" }, { 13, "Enter" }, { 27, "Esc" }, { 32, "Space" },
    { 33, "Page Up" }, { 34, "Page Down" }, { 35, "End" }, { 36, "Home" },
    { 37, "Left" }, { 38, "Up" }, { 39, "Right" }, { 40, "Down" }, { 45, "Insert" }, { 46, "Delete" },
    { 96, "Num 0" }, { 97, "Num 1" }, { 98, "Num 2" }, { 99, "Num 3" }, { 100, "Num 4" },
    { 101, "Num 5" }, { 102, "Num 6" }, { 103, "Num 7" }, { 104, "Num 8" }, { 105, "Num 9" },
    { 106, "Num *" }, { 107, "Num +" }, { 109, "Num -" }, { 110, "Num ." }, { 111, "Num /" },
    { 112, "F1" }, { 113, "F2" }, { 114, "F3" }, { 115, "F4" }, { 116, "F5" }, { 117, "F6" },
    { 118, "F7" }, { 119, "F8" }, { 120, "F9" }, { 121, "F10" }, { 122, "F11" }, { 123, "F12" },
    { 186, ";" }, { 187, "=" }, { 188, "," }, { 189, "-" }, { 190, "." }, { 191, "/" }, { 192, "`" },
    { 219, "[" }, { 220, "\\" }, { 221, "]" }, { 222, "'" },
};



//-------------------------------------------------------------------------------------
std::string InputUtils::GetKeyName(int keyCode)
{
    bool const isLetter = keyCode >= 'A' && keyCode <= 'Z';
    bool const isDigit = keyCode >= '0' && keyCode <= '9';
    if (isLetter || isDigit)
    {
        return std::string(1, static_cast<char>(keyCode));
    }

    for (KeyNameEntry const& entry : s_keyNames)
    {
        if (entry.m_keyCode == keyCode)
        {
            return entry.m_name;
        }
    }
    return "";
}



//-------------------------------------------------------------------------------------
int InputUtils::GetKeyFromName(std::string const& keyName)
{
    if (keyName.empty())
    {
        return 0;
    }

    for (int keyCode = 1; keyCode < MAX_INPUT_KEYS; ++keyCode)
    {
        if (GetKeyName(keyCode) == keyName)
        {
            return keyCode;
        }
    }
    return 0;
}



//-------------------------------------------------------------------------------------
bool InputUtils::IsModifierKey(int keyCode)
{
    bool const isShiftCtrlOrAlt = keyCode >= 16 && keyCode <= 18;
    bool const isSidedShiftCtrlOrAlt = keyCode >= 160 && keyCode <= 165; // Left and right ones
    bool const isCapsLock = keyCode == 20;
    bool const isWindowsOrMenu = keyCode >= 91 && keyCode <= 93;
    return isShiftCtrlOrAlt || isSidedShiftCtrlOrAlt || isCapsLock || isWindowsOrMenu;
}
