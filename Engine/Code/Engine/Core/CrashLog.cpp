// Bradley Christensen - 2022-2026
#include "Engine/Core/CrashLog.h"
#include <atomic>
#include <cstdint>
#include <cstdarg>
#include <cstring>

#if defined(_WIN32) && !defined(EMSCRIPTEN)
#define PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <DbgHelp.h>
#include <share.h>
#pragma comment(lib, "dbghelp.lib")
#endif



//----------------------------------------------------------------------------------------------------------------------
namespace
{
    struct CrashCallbackEntry
    {
        CrashLog::Callback m_callback = nullptr;
        void* m_userData = nullptr;
    };

    constexpr int s_maxCallbacks = 16;
    constexpr int s_maxStackFrames = 64;

    CrashCallbackEntry s_callbacks[s_maxCallbacks];
    FILE* s_file = nullptr;
    bool s_hasHadFile = false;          // Once the real log was open this run, the fallback appends to it instead of wiping it
    char s_fallbackFilePath[512] = {};  // Opened at crash time if no file is attached (crash before the log opened, or after it closed)
    std::atomic<bool> s_hasWrittenCrash = false; // Only the first crash gets written, a crash inside the handler must not recurse

    #if defined(PLATFORM_WINDOWS)
        LPTOP_LEVEL_EXCEPTION_FILTER s_previousFilter = nullptr;
        bool s_isInstalled = false;
        bool s_areSymbolsInitialized = false;
    #endif
}



#if defined(PLATFORM_WINDOWS)

//----------------------------------------------------------------------------------------------------------------------
static char const* GetExceptionName(DWORD code)
{
    switch (code)
    {
        case EXCEPTION_ACCESS_VIOLATION:            return "ACCESS_VIOLATION";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:       return "ARRAY_BOUNDS_EXCEEDED";
        case EXCEPTION_BREAKPOINT:                  return "BREAKPOINT";
        case EXCEPTION_DATATYPE_MISALIGNMENT:       return "DATATYPE_MISALIGNMENT";
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:          return "FLT_DIVIDE_BY_ZERO";
        case EXCEPTION_FLT_INVALID_OPERATION:       return "FLT_INVALID_OPERATION";
        case EXCEPTION_ILLEGAL_INSTRUCTION:         return "ILLEGAL_INSTRUCTION";
        case EXCEPTION_IN_PAGE_ERROR:               return "IN_PAGE_ERROR";
        case EXCEPTION_INT_DIVIDE_BY_ZERO:          return "INT_DIVIDE_BY_ZERO";
        case EXCEPTION_INT_OVERFLOW:                return "INT_OVERFLOW";
        case EXCEPTION_PRIV_INSTRUCTION:            return "PRIV_INSTRUCTION";
        case EXCEPTION_STACK_OVERFLOW:              return "STACK_OVERFLOW";
        case 0xC0000409:                            return "STACK_BUFFER_OVERRUN / fail fast";
        case 0xC0000374:                            return "HEAP_CORRUPTION";
        case 0xE06D7363:                            return "C++ exception";
        default:                                    return "unknown";
    }
}



//----------------------------------------------------------------------------------------------------------------------
// Writes "module.dll+0x1234" for an address into outBuffer
static void GetModuleAndOffset(void const* address, char* outBuffer, size_t bufferSize)
{
    HMODULE module = nullptr;
    if (!::GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR) address, &module) || !module)
    {
        snprintf(outBuffer, bufferSize, "<unknown module>");
        return;
    }

    char modulePath[MAX_PATH] = {};
    ::GetModuleFileNameA(module, modulePath, MAX_PATH);
    char const* moduleName = strrchr(modulePath, '\\');
    moduleName = moduleName ? moduleName + 1 : modulePath;

    snprintf(outBuffer, bufferSize, "%s+0x%llX", moduleName, (unsigned long long) ((uintptr_t) address - (uintptr_t) module));
}



//----------------------------------------------------------------------------------------------------------------------
static void InitSymbols()
{
    if (s_areSymbolsInitialized)
    {
        return;
    }
    ::SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    s_areSymbolsInitialized = ::SymInitialize(::GetCurrentProcess(), nullptr, TRUE) == TRUE;
}



//----------------------------------------------------------------------------------------------------------------------
static void WriteStackFrame(int frameIndex, DWORD64 address)
{
    char moduleAndOffset[MAX_PATH + 32];
    GetModuleAndOffset((void const*) address, moduleAndOffset, sizeof(moduleAndOffset));

    char symbolBuffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME] = {};
    SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(symbolBuffer);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen = MAX_SYM_NAME;

    HANDLE process = ::GetCurrentProcess();
    DWORD64 symbolDisplacement = 0;
    bool hasSymbol = s_areSymbolsInitialized && ::SymFromAddr(process, address, &symbolDisplacement, symbol);

    IMAGEHLP_LINE64 line = {};
    line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);
    DWORD lineDisplacement = 0;
    bool hasLine = s_areSymbolsInitialized && ::SymGetLineFromAddr64(process, address, &lineDisplacement, &line);

    if (hasSymbol && hasLine)
    {
        CrashLog::WriteLineF("  [%2i] %s  %s  (%s:%lu)", frameIndex, symbol->Name, moduleAndOffset, line.FileName, line.LineNumber);
    }
    else if (hasSymbol)
    {
        CrashLog::WriteLineF("  [%2i] %s+0x%llX  %s", frameIndex, symbol->Name, (unsigned long long) symbolDisplacement, moduleAndOffset);
    }
    else
    {
        CrashLog::WriteLineF("  [%2i] %s", frameIndex, moduleAndOffset);
    }
}



//----------------------------------------------------------------------------------------------------------------------
// Walks the stack of the faulting thread from the exception context, so the first frame is the faulting instruction
static void WriteStackFromContext(CONTEXT const* context)
{
    InitSymbols();
    CrashLog::WriteLine("Call stack:");

    #if defined(_M_X64)
        CONTEXT contextCopy = *context; // StackWalk64 modifies the context
        STACKFRAME64 frame = {};
        frame.AddrPC.Offset = contextCopy.Rip;
        frame.AddrPC.Mode = AddrModeFlat;
        frame.AddrFrame.Offset = contextCopy.Rbp;
        frame.AddrFrame.Mode = AddrModeFlat;
        frame.AddrStack.Offset = contextCopy.Rsp;
        frame.AddrStack.Mode = AddrModeFlat;

        HANDLE process = ::GetCurrentProcess();
        HANDLE thread = ::GetCurrentThread();
        for (int frameIndex = 0; frameIndex < s_maxStackFrames; ++frameIndex)
        {
            if (!::StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &contextCopy, nullptr, ::SymFunctionTableAccess64, ::SymGetModuleBase64, nullptr))
            {
                break;
            }
            if (frame.AddrPC.Offset == 0)
            {
                break;
            }
            WriteStackFrame(frameIndex, frame.AddrPC.Offset);
        }
    #else
        (void) context;
        CrashLog::WriteLine("  <stack walk only supported on x64>");
    #endif
}



//----------------------------------------------------------------------------------------------------------------------
// Walks the current stack, skipping this function and framesToSkip callers
static void WriteCurrentStack(int framesToSkip)
{
    InitSymbols();
    CrashLog::WriteLine("Call stack:");

    void* frames[s_maxStackFrames] = {};
    USHORT numFrames = ::CaptureStackBackTrace((DWORD) framesToSkip + 1, s_maxStackFrames, frames, nullptr);
    for (USHORT frameIndex = 0; frameIndex < numFrames; ++frameIndex)
    {
        WriteStackFrame(frameIndex, (DWORD64) frames[frameIndex]);
    }
}

#endif // PLATFORM_WINDOWS



//----------------------------------------------------------------------------------------------------------------------
// Same format as the dev console line timestamps, so it lines up with the log. Doesn't allocate.
static void WriteCrashTime()
{
    #if defined(PLATFORM_WINDOWS)
        SYSTEMTIME localTime = {};
        ::GetLocalTime(&localTime);
        CrashLog::WriteLineF("Time: %02u:%02u:%02u.%03u", localTime.wHour, localTime.wMinute, localTime.wSecond, localTime.wMilliseconds);
    #endif
}



//----------------------------------------------------------------------------------------------------------------------
// Runs after the crash header is written: callbacks may allocate, which can fault again on a corrupted heap, and the
// header (which doesn't allocate) must already be in the file by then
static void RunCallbacks()
{
    CrashLog::WriteLine("Messages queued before the crash:");
    for (CrashCallbackEntry const& entry : s_callbacks)
    {
        if (entry.m_callback)
        {
            entry.m_callback(entry.m_userData);
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
// Makes sure there's a file to write the crash into, opening the fallback file if the log isn't open
static bool EnsureFile()
{
    if (s_file)
    {
        return true;
    }
    if (s_fallbackFilePath[0] == '\0')
    {
        return false;
    }

    #if defined(PLATFORM_WINDOWS)
        // Create the parent directories (no std::filesystem in here, keep it light)
        char directory[sizeof(s_fallbackFilePath)];
        strcpy_s(directory, s_fallbackFilePath);
        for (char* c = directory; *c; ++c)
        {
            if (*c == '/' || *c == '\\')
            {
                char separator = *c;
                *c = '\0';
                ::CreateDirectoryA(directory, nullptr); // fails harmlessly if it exists
                *c = separator;
            }
        }

        // Append if this run's log was already open (crash after it closed), otherwise this is the first write this run
        s_file = _fsopen(s_fallbackFilePath, s_hasHadFile ? "a" : "w", _SH_DENYWR);
    #endif
    return s_file != nullptr;
}



#if defined(PLATFORM_WINDOWS)

//----------------------------------------------------------------------------------------------------------------------
static LONG WINAPI CrashLogExceptionFilter(EXCEPTION_POINTERS* exceptionInfo)
{
    bool expected = false;
    if (exceptionInfo && s_hasWrittenCrash.compare_exchange_strong(expected, true) && EnsureFile())
    {
        // Header first: none of it allocates, so it makes it out even if the heap is what's broken
        EXCEPTION_RECORD const* record = exceptionInfo->ExceptionRecord;
        char moduleAndOffset[MAX_PATH + 32];
        GetModuleAndOffset(record->ExceptionAddress, moduleAndOffset, sizeof(moduleAndOffset));

        CrashLog::WriteLine("");
        CrashLog::WriteLine("==================== CRASH ====================");
        WriteCrashTime();
        CrashLog::WriteLineF("Unhandled exception 0x%08lX (%s)", record->ExceptionCode, GetExceptionName(record->ExceptionCode));
        CrashLog::WriteLineF("Address: %p (%s), thread %lu", record->ExceptionAddress, moduleAndOffset, ::GetCurrentThreadId());

        if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
        {
            ULONG_PTR accessType = record->ExceptionInformation[0];
            char const* accessName = accessType == 0 ? "read" : accessType == 1 ? "write" : accessType == 8 ? "execute" : "access";
            CrashLog::WriteLineF("Attempted to %s address 0x%llX", accessName, (unsigned long long) record->ExceptionInformation[1]);
        }
        else
        {
            for (DWORD paramIndex = 0; paramIndex < record->NumberParameters && paramIndex < EXCEPTION_MAXIMUM_PARAMETERS; ++paramIndex)
            {
                CrashLog::WriteLineF("Param[%lu]: 0x%llX", paramIndex, (unsigned long long) record->ExceptionInformation[paramIndex]);
            }
        }

        RunCallbacks();
        WriteStackFromContext(exceptionInfo->ContextRecord);
        CrashLog::WriteLine("===============================================");
    }

    if (s_previousFilter)
    {
        return s_previousFilter(exceptionInfo);
    }
    return EXCEPTION_CONTINUE_SEARCH; // Let Windows Error Reporting carry on as before
}

#endif // PLATFORM_WINDOWS



//----------------------------------------------------------------------------------------------------------------------
void CrashLog::SetFile(FILE* file)
{
    s_file = file;
    if (file)
    {
        s_hasHadFile = true;
    }
}



//----------------------------------------------------------------------------------------------------------------------
void CrashLog::SetFallbackFilePath(char const* filePath)
{
    if (!filePath)
    {
        s_fallbackFilePath[0] = '\0';
        return;
    }
    snprintf(s_fallbackFilePath, sizeof(s_fallbackFilePath), "%s", filePath);
}



//----------------------------------------------------------------------------------------------------------------------
void CrashLog::Install()
{
    #if defined(PLATFORM_WINDOWS)
        if (s_isInstalled)
        {
            return;
        }
        s_previousFilter = ::SetUnhandledExceptionFilter(CrashLogExceptionFilter);
        s_isInstalled = true;

        // Reserve stack so the filter can still run (and log) after a stack overflow on this thread
        ULONG stackGuarantee = 64 * 1024;
        ::SetThreadStackGuarantee(&stackGuarantee);
    #endif
}



//----------------------------------------------------------------------------------------------------------------------
void CrashLog::Uninstall()
{
    #if defined(PLATFORM_WINDOWS)
        if (!s_isInstalled)
        {
            return;
        }
        ::SetUnhandledExceptionFilter(s_previousFilter);
        s_previousFilter = nullptr;
        s_isInstalled = false;

        if (s_areSymbolsInitialized)
        {
            ::SymCleanup(::GetCurrentProcess());
            s_areSymbolsInitialized = false;
        }
    #endif
}



//----------------------------------------------------------------------------------------------------------------------
void CrashLog::AddCallback(Callback callback, void* userData)
{
    for (CrashCallbackEntry& entry : s_callbacks)
    {
        if (!entry.m_callback)
        {
            entry.m_callback = callback;
            entry.m_userData = userData;
            return;
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void CrashLog::RemoveCallback(Callback callback, void* userData)
{
    for (CrashCallbackEntry& entry : s_callbacks)
    {
        if (entry.m_callback == callback && entry.m_userData == userData)
        {
            entry = CrashCallbackEntry();
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void CrashLog::WriteLine(char const* line)
{
    FILE* file = s_file;
    if (!file || !line)
    {
        return;
    }
    fputs(line, file);
    fputc('\n', file);
    fflush(file);
}



//----------------------------------------------------------------------------------------------------------------------
void CrashLog::WriteLineF(char const* format, ...)
{
    char buffer[2048];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    WriteLine(buffer);
}



//----------------------------------------------------------------------------------------------------------------------
void CrashLog::WriteFatalError(char const* reasonForError, char const* conditionText, char const* filePath, char const* functionName, int lineNum)
{
    bool expected = false;
    if (!s_hasWrittenCrash.compare_exchange_strong(expected, true) || !EnsureFile())
    {
        return;
    }

    WriteLine("");
    WriteLine("==================== FATAL ERROR ====================");
    WriteCrashTime();
    WriteLine(reasonForError ? reasonForError : "");
    if (conditionText)
    {
        WriteLineF("Condition: %s", conditionText);
    }
    WriteLineF("At %s(%i) in %s()", filePath ? filePath : "?", lineNum, functionName ? functionName : "?");

    RunCallbacks();

    #if defined(PLATFORM_WINDOWS)
        WriteCurrentStack(1); // skip the crash log frames, so the stack starts at FatalError
    #endif
    WriteLine("=====================================================");
}
