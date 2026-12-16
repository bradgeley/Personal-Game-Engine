// Bradley Christensen - 2022-2026
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/CrashLog.h"
#include "Engine/Core/StringUtils.h"
#include <cstdlib>
#include <mutex>

#if defined(_WIN32) && !defined(EMSCRIPTEN)
#define PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif

#if !defined(PLATFORM_WINDOWS)
#include <iostream>
#endif // PLATFORM_WINDOWS



//-----------------------------------------------------------------------------------------------
// Converts a SeverityLevel to a Windows MessageBox icon type (MB_etc)
//
#if defined(PLATFORM_WINDOWS)
UINT GetWindowsMessageBoxIconFlagForSeverityLevel(MsgSeverityLevel severity)
{
	switch(severity)
	{
		case MsgSeverityLevel::INFORMATION:		return MB_ICONASTERISK;		// blue circle with 'i' in Windows 7
		case MsgSeverityLevel::QUESTION:		return MB_ICONQUESTION;		// blue circle with '?' in Windows 7
		case MsgSeverityLevel::WARNING:			return MB_ICONEXCLAMATION;	// yellow triangle with '!' in Windows 7
		case MsgSeverityLevel::FATAL:			return MB_ICONHAND;			// red circle with 'x' in Windows 7
		default:								return MB_ICONEXCLAMATION;
	}
}
#endif



//----------------------------------------------------------------------------------------------------------------------
[[noreturn]] void FatalError(char const* filePath, char const* functionName, int lineNum, std::string const& reasonForError, char const* conditionText)
{
	static std::mutex errorMutex;
	std::unique_lock scopeLock(errorMutex);

	// Into the log file first, so the reason survives even if the dialog below is never closed
	CrashLog::WriteFatalError(reasonForError.c_str(), conditionText, filePath, functionName, lineNum);
	

	#if defined(PLATFORM_WINDOWS)
	{
		std::string errorMessage = reasonForError;
		if(reasonForError.empty())
		{
			if(conditionText)
				errorMessage = StringUtils::StringF("ERROR: \"%s\" is false!", conditionText);
			else
				errorMessage = "Unspecified fatal error";
		}

		std::string appName = "Game"; // todo: get the correct app name
		std::string fullMessageTitle = appName + " :: Error";
		std::string fullMessageText = errorMessage;
		fullMessageText += "\n\nThe application will now close.\n";
		bool isDebuggerPresent = (IsDebuggerPresent() == TRUE);
		if(isDebuggerPresent)
		{
			fullMessageText += "\nDEBUGGER DETECTED!\nWould you like to break and debug?\n  (Yes=debug, No=quit)\n";
		}

		fullMessageText += "\n---------- Debugging Details Follow ----------\n";
		if (conditionText)
		{
			fullMessageText += StringUtils::StringF("\nThis error was triggered by a run-time condition check:\n  %s\n  from %s(), line %i in %s\n",
				conditionText, functionName, lineNum, filePath);
		}
		else
		{
			fullMessageText += StringUtils::StringF("\nThis was an unconditional error triggered by reaching\n line %i of %s, in %s()\n",
				lineNum, filePath, functionName);
		}

		if (isDebuggerPresent)
		{
			bool isAnswerYes = SystemDialogue_YesNo(fullMessageTitle, fullMessageText, MsgSeverityLevel::FATAL);

			ShowCursor(TRUE);
			if (isAnswerYes)
			{
				__debugbreak();
			}
		}
		else
		{
			SystemDialogue_Okay(fullMessageTitle, fullMessageText, MsgSeverityLevel::FATAL);
			ShowCursor(TRUE);
		}
	}
	#else
		std::cerr << "Fatal error: " << reasonForError << "\n";
		if (conditionText) std::cerr << "Condition: " << conditionText << "\n";
		std::cerr << "At " << filePath << ":" << lineNum << " in " << functionName << "\n";
	#endif

	#if defined(__EMSCRIPTEN__)
		// std::exit hangs the page while worker threads are alive; abort stops the runtime and tells the shell page
		abort();
	#else
		std::exit(EXIT_FAILURE);
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
void SystemDialogue_Okay(std::string const& messageTitle, std::string const& messageText, MsgSeverityLevel severity)
{
	#if defined(PLATFORM_WINDOWS)
	{
		ShowCursor(TRUE);
		UINT dialogueIconTypeFlag = GetWindowsMessageBoxIconFlagForSeverityLevel(severity);
		MessageBoxA(NULL, messageText.c_str(), messageTitle.c_str(), MB_OK | dialogueIconTypeFlag | MB_TOPMOST);
		ShowCursor(FALSE);
	}
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
bool SystemDialogue_YesNo(std::string const& messageTitle, std::string const& messageText, MsgSeverityLevel severity)
{
	bool isAnswerYes = true;

	#if defined(PLATFORM_WINDOWS)
	{
		ShowCursor(TRUE);
		UINT dialogueIconTypeFlag = GetWindowsMessageBoxIconFlagForSeverityLevel(severity);
		int buttonClicked = MessageBoxA(NULL, messageText.c_str(), messageTitle.c_str(), MB_YESNO | dialogueIconTypeFlag | MB_TOPMOST);
		isAnswerYes = (buttonClicked == IDYES);
		ShowCursor(FALSE);
	}
	#endif

	return isAnswerYes;
}



//----------------------------------------------------------------------------------------------------------------------
bool SystemDialogue_OkayCancel(std::string const& messageTitle, std::string const& messageText,
	MsgSeverityLevel severity)
{
	bool isAnswerOkay = true;

	#if defined(PLATFORM_WINDOWS)
	{
		ShowCursor(TRUE);
		UINT dialogueIconTypeFlag = GetWindowsMessageBoxIconFlagForSeverityLevel(severity);
		int buttonClicked = MessageBoxA(NULL, messageText.c_str(), messageTitle.c_str(), MB_OKCANCEL | dialogueIconTypeFlag | MB_TOPMOST);
		isAnswerOkay = (buttonClicked == IDOK);
		ShowCursor(FALSE);
	}
	#endif

	return isAnswerOkay;
}



//----------------------------------------------------------------------------------------------------------------------
int SystemDialogue_YesNoCancel(std::string const& messageTitle, std::string const& messageText,
	MsgSeverityLevel severity)
{
	int answer = 1; // Yes

	#if defined(PLATFORM_WINDOWS)
	{
		ShowCursor(TRUE);
		UINT dialogueIconTypeFlag = GetWindowsMessageBoxIconFlagForSeverityLevel(severity);
		int buttonClicked = MessageBoxA(NULL, messageText.c_str(), messageTitle.c_str(), MB_YESNOCANCEL | dialogueIconTypeFlag | MB_TOPMOST);
		if (buttonClicked == IDYES)		answer = 1;
		else if (buttonClicked == IDNO)	answer = 0;
		else							answer = -1; // Cancel (or the dialog was closed)
		ShowCursor(FALSE);
	}
	#else
		(void) messageTitle; (void) messageText; (void) severity;
	#endif

	return answer;
}
