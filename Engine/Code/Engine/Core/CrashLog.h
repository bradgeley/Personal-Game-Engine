// Bradley Christensen - 2022-2026
#pragma once
#include <cstdio>



//----------------------------------------------------------------------------------------------------------------------
// Crash Log
//
// Writes crash information (exception code, faulting module, call stack) into a log file when the process dies from an
// unhandled exception or a fatal error (ERROR_AND_DIE/ASSERT_OR_DIE). Callbacks run first, so systems can flush
// anything they were holding (queued log lines, D3D/DXGI debug messages) before the crash details are written.
//
// Callbacks run on the crashing thread, possibly while other code is mid-frame, so keep them simple: no locks that
// might already be held (use try_lock), no allocations if avoidable, and write through CrashLog::WriteLine.
//
namespace CrashLog
{
    typedef void (*Callback)(void* userData);

    // Main thread only. The file is not owned by the crash log, detach it (SetFile(nullptr)) before closing it.
    void SetFile(FILE* file);

    // Opened at crash time when no file is attached, i.e. a crash before the log opened or after it closed. Appends if
    // a file was attached earlier this run, so it should be the same path as the log file.
    void SetFallbackFilePath(char const* filePath);
    void Install();
    void Uninstall();
    void AddCallback(Callback callback, void* userData);
    void RemoveCallback(Callback callback, void* userData);

    // Writes straight into the file and flushes. Safe to call from crash callbacks.
    void WriteLine(char const* line);
    void WriteLineF(char const* format, ...);

    // Called by FatalError, before the error dialog, so the reason makes it into the file even if the dialog is never closed
    void WriteFatalError(char const* reasonForError, char const* conditionText, char const* filePath, char const* functionName, int lineNum);
}
