#include "logger.h"
#include "util.h"

#include <cstdarg>
#include <cstdio>
#include <string>

namespace bypass {
namespace {

// Logging is disabled for normal use: no bypass-log.txt is created.
// Set to true only when local diagnostics are explicitly needed.
constexpr bool kLoggingEnabled = false;

SRWLOCK g_logLock = SRWLOCK_INIT;
HANDLE g_logFile = INVALID_HANDLE_VALUE;

bool WriteAll(HANDLE file, const char* data, DWORD size) {
    DWORD offset = 0;
    while (offset < size) {
        DWORD written = 0;
        if (!WriteFile(file, data + offset, size - offset, &written, nullptr) || written == 0) {
            return false;
        }
        offset += written;
    }
    return true;
}

}  // namespace

bool LoggerInit() {
    if constexpr (!kLoggingEnabled) {
        return true;
    }

    AcquireSRWLockExclusive(&g_logLock);
    if (g_logFile != INVALID_HANDLE_VALUE) {
        ReleaseSRWLockExclusive(&g_logLock);
        return true;
    }

    const std::wstring directory = GetProcessDirectory();
    if (directory.empty()) {
        ReleaseSRWLockExclusive(&g_logLock);
        return false;
    }
    const std::wstring path = directory + L"\\bypass-log.txt";
    g_logFile = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    const bool ok = g_logFile != INVALID_HANDLE_VALUE;
    ReleaseSRWLockExclusive(&g_logLock);
    return ok;
}

void LoggerShutdown() {
    AcquireSRWLockExclusive(&g_logLock);
    if (g_logFile != INVALID_HANDLE_VALUE) {
        CloseHandle(g_logFile);
        g_logFile = INVALID_HANDLE_VALUE;
    }
    ReleaseSRWLockExclusive(&g_logLock);
}

void Log(const wchar_t* format, ...) {
    if constexpr (!kLoggingEnabled) {
        (void)format;
        return;
    }
    if (format == nullptr) {
        return;
    }

    wchar_t message[4096];
    va_list args;
    va_start(args, format);
    _vsnwprintf_s(message, _countof(message), _TRUNCATE, format, args);
    va_end(args);

    SYSTEMTIME time{};
    GetLocalTime(&time);

    wchar_t prefix[96];
    _snwprintf_s(prefix, _countof(prefix), _TRUNCATE, L"[%02u:%02u:%02u.%03u] [%5lu] ",
                 time.wHour, time.wMinute, time.wSecond, time.wMilliseconds, GetCurrentThreadId());

    const std::wstring wide = std::wstring(prefix) + message + L"\r\n";
    const std::string utf8 = WideToUtf8(wide);

    AcquireSRWLockExclusive(&g_logLock);
    if (g_logFile != INVALID_HANDLE_VALUE) {
        WriteAll(g_logFile, utf8.data(), static_cast<DWORD>(utf8.size()));
    }
    ReleaseSRWLockExclusive(&g_logLock);

    OutputDebugStringW(wide.c_str());
}

}  // namespace bypass
