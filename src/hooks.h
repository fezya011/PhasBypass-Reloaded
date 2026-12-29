#pragma once

#include "il2cpp.h"

#include <string>

namespace bypass {

struct HookTargets {
    void* forceCrash = nullptr;
    void* quitWithCode = nullptr;
    void* quit = nullptr;
    void* fileExists = nullptr;
    void* directoryExists = nullptr;
};

bool ResolveHookTargets(const Il2CppApi& api, HookTargets& targets, std::wstring& error);
bool InstallHooks(const Il2CppApi& api, const HookTargets& targets);

}  // namespace bypass
