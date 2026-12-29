#pragma once

#include <Windows.h>

namespace bypass {

bool LoggerInit();
void LoggerShutdown();
void Log(const wchar_t* format, ...);

}  // namespace bypass
