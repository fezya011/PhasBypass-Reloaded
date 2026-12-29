#pragma once

#include <Windows.h>

namespace bypass {

void ModuleStart(HMODULE selfModule);
DWORD WINAPI ModuleThread(LPVOID parameter);

}  // namespace bypass
