// Bradley Christensen - 2022-2026
#include "Clipboard.h"

#if defined(_WIN32)
	#define WIN32_LEAN_AND_MEAN
	#define NOMINMAX
	#include <Windows.h>
	#include <cstring>
#endif



//----------------------------------------------------------------------------------------------------------------------
std::string Clipboard::GetText()
{
	std::string text;
#if defined(_WIN32)
	if (!::OpenClipboard(nullptr))
	{
		return text;
	}
	HANDLE const memory = ::GetClipboardData(CF_TEXT);
	char const* characters = memory != nullptr ? static_cast<char const*>(::GlobalLock(memory)) : nullptr;
	if (characters != nullptr)
	{
		text = std::string(characters, strnlen(characters, ::GlobalSize(memory)));
		::GlobalUnlock(memory);
	}
	::CloseClipboard();
#endif
	return text;
}



//----------------------------------------------------------------------------------------------------------------------
bool Clipboard::SetText(std::string const& text)
{
#if defined(_WIN32)
	HGLOBAL const memory = ::GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
	if (memory == nullptr)
	{
		return false;
	}
	void* characters = ::GlobalLock(memory);
	if (characters != nullptr)
	{
		memcpy(characters, text.c_str(), text.size() + 1);
		::GlobalUnlock(memory);
	}

	bool isSet = false;
	if (characters != nullptr && ::OpenClipboard(nullptr))
	{
		::EmptyClipboard();
		isSet = ::SetClipboardData(CF_TEXT, memory) != nullptr;
		::CloseClipboard();
	}
	if (!isSet)
	{
		::GlobalFree(memory); // Otherwise Windows owns it now
	}
	return isSet;
#else
	(void) text;
	return false;
#endif
}
