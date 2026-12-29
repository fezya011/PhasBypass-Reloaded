#include "hooks.h"

#include "logger.h"
#include "util.h"

#include <MinHook.h>

#include <atomic>
#include <string>
#include <vector>

namespace bypass {
namespace {

using ForceCrashFn = void (*)(int, const MethodInfo*);
using QuitWithCodeFn = void (*)(int, const MethodInfo*);
using QuitFn = void (*)(const MethodInfo*);
using ExistsFn = bool (*)(Il2CppString*, const MethodInfo*);

ForceCrashFn g_forceCrashOriginal = nullptr;
QuitWithCodeFn g_quitWithCodeOriginal = nullptr;
QuitFn g_quitOriginal = nullptr;
ExistsFn g_fileExistsOriginal = nullptr;
ExistsFn g_directoryExistsOriginal = nullptr;

std::atomic<bool> g_installed{false};

struct ArtifactName {
    const wchar_t* name;
};

constexpr ArtifactName kArtifactFiles[] = {
    {L"version.dll"},
    {L"winhttp.dll"},
    {L"winmm.dll"},
    {L"PhasBypass.dll"},
    {L"PhasBypass-Reloaded.dll"},
    {L"Bypass.dll"},
    {L"OnlineFix64.dll"},
    {L"PhotonBridge.dll"},
    {L"doorstop_config.ini"},
    {L"dobby.dll"},
};

bool IsArtifactFile(const std::wstring& leafLower) {
    for (const ArtifactName& artifact : kArtifactFiles) {
        if (leafLower == artifact.name) {
            return true;
        }
    }
    return false;
}

// Directory components and leaf names are both checked. That catches probes of
// "...\MelonLoader" as well as probes of files inside a loader directory.
bool ShouldFilterPath(const std::wstring& path) {
    if (path.empty()) {
        return false;
    }
    std::wstring normalized = ToLower(path);
    for (wchar_t& ch : normalized) {
        if (ch == L'/') {
            ch = L'\\';
        }
    }

    size_t start = 0;
    while (start <= normalized.size()) {
        const size_t end = normalized.find(L'\\', start);
        const std::wstring component = normalized.substr(start, end == std::wstring::npos ? std::wstring::npos : end - start);
        if (component == L"melonloader" || component == L"bepinex" || IsArtifactFile(component)) {
            return true;
        }
        if (end == std::wstring::npos) {
            break;
        }
        start = end + 1;
    }
    return false;
}

bool TryGetPath(Il2CppString* value, std::wstring& path) {
    if (value == nullptr || value->length < 0 || value->length > 32768) {
        return false;
    }
    path.assign(reinterpret_cast<const wchar_t*>(value->chars), static_cast<size_t>(value->length));
    return true;
}

void ForceCrashDetour(int crashCategory, const MethodInfo* method) {
    (void)method;
    Log(L"ForceCrash suppressed (category=%d)", crashCategory);
}

void QuitWithCodeDetour(int exitCode, const MethodInfo* method) {
    (void)method;
    Log(L"Application.Quit suppressed (exitCode=%d)", exitCode);
}

void QuitDetour(const MethodInfo* method) {
    (void)method;
    Log(L"Application.Quit suppressed");
}

bool FileExistsDetour(Il2CppString* value, const MethodInfo* method) {
    std::wstring path;
    if (TryGetPath(value, path) && ShouldFilterPath(path)) {
        Log(L"File.Exists filtered: %ls", path.c_str());
        return false;
    }
    return g_fileExistsOriginal != nullptr && g_fileExistsOriginal(value, method);
}

bool DirectoryExistsDetour(Il2CppString* value, const MethodInfo* method) {
    std::wstring path;
    if (TryGetPath(value, path) && ShouldFilterPath(path)) {
        Log(L"Directory.Exists filtered: %ls", path.c_str());
        return false;
    }
    return g_directoryExistsOriginal != nullptr && g_directoryExistsOriginal(value, method);
}

void SetMissing(std::wstring& error, const wchar_t* name) {
    if (!error.empty()) {
        error += L", ";
    }
    error += name;
}

}  // namespace

bool ResolveHookTargets(const Il2CppApi& api, HookTargets& targets, std::wstring& error) {
    error.clear();

    // UnityEngine.Diagnostics.Utils.ForceCrash(ForcedCrashCategory)
    if (const MethodInfo* const method = api.FindMethod("UnityEngine.CoreModule", "UnityEngine.Diagnostics", "Utils", "ForceCrash", 1)) {
        targets.forceCrash = MethodPointer(method);
    } else {
        SetMissing(error, L"ForceCrash");
    }

    // UnityEngine.Application.Quit(int) and Quit()
    if (const MethodInfo* const method = api.FindMethod("UnityEngine.CoreModule", "UnityEngine", "Application", "Quit", 1)) {
        targets.quitWithCode = MethodPointer(method);
    } else {
        SetMissing(error, L"Application.Quit(int)");
    }
    if (const MethodInfo* const method = api.FindMethod("UnityEngine.CoreModule", "UnityEngine", "Application", "Quit", 0)) {
        targets.quit = MethodPointer(method);
    } else {
        SetMissing(error, L"Application.Quit()");
    }

    // System.IO.File.Exists(string) / System.IO.Directory.Exists(string)
    if (const MethodInfo* const method = api.FindMethod("mscorlib", "System.IO", "File", "Exists", 1)) {
        targets.fileExists = MethodPointer(method);
    } else {
        SetMissing(error, L"File.Exists");
    }
    if (const MethodInfo* const method = api.FindMethod("mscorlib", "System.IO", "Directory", "Exists", 1)) {
        targets.directoryExists = MethodPointer(method);
    } else {
        SetMissing(error, L"Directory.Exists");
    }

    return targets.forceCrash != nullptr && targets.quitWithCode != nullptr && targets.quit != nullptr &&
           targets.fileExists != nullptr && targets.directoryExists != nullptr;
}

bool InstallHooks(const Il2CppApi& api, const HookTargets& targets) {
    if (g_installed.load()) {
        return true;
    }

    const auto addressOf = [&](void* target) { return static_cast<uint64_t>(reinterpret_cast<uint8_t*>(target) - reinterpret_cast<uint8_t*>(api.gameAssembly)); };

    MH_STATUS status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED) {
        Log(L"Hook installation failed: MH_Initialize returned %d", static_cast<int>(status));
        return false;
    }

    struct PendingHook {
        const wchar_t* name;
        void* target;
        void* detour;
        void** original;
    };
    PendingHook pending[] = {
        {L"ForceCrash", targets.forceCrash, reinterpret_cast<void*>(&ForceCrashDetour), reinterpret_cast<void**>(&g_forceCrashOriginal)},
        {L"Application.Quit(int)", targets.quitWithCode, reinterpret_cast<void*>(&QuitWithCodeDetour), reinterpret_cast<void**>(&g_quitWithCodeOriginal)},
        {L"Application.Quit()", targets.quit, reinterpret_cast<void*>(&QuitDetour), reinterpret_cast<void**>(&g_quitOriginal)},
        {L"File.Exists", targets.fileExists, reinterpret_cast<void*>(&FileExistsDetour), reinterpret_cast<void**>(&g_fileExistsOriginal)},
        {L"Directory.Exists", targets.directoryExists, reinterpret_cast<void*>(&DirectoryExistsDetour), reinterpret_cast<void**>(&g_directoryExistsOriginal)},
    };

    std::vector<PendingHook> created;
    for (const PendingHook& hook : pending) {
        const MH_STATUS createStatus = MH_CreateHook(hook.target, hook.detour, hook.original);
        if (createStatus != MH_OK) {
            Log(L"Hook creation failed: %ls at GameAssembly+0x%llX (status=%d)", hook.name, static_cast<unsigned long long>(addressOf(hook.target)), static_cast<int>(createStatus));
            return false;
        }
        created.push_back(hook);
        Log(L"Hook target: %ls at GameAssembly+0x%llX", hook.name, static_cast<unsigned long long>(addressOf(hook.target)));
    }

    for (const PendingHook& hook : created) {
        const MH_STATUS enableStatus = MH_EnableHook(hook.target);
        if (enableStatus != MH_OK) {
            Log(L"Hook enable failed: %ls (status=%d)", hook.name, static_cast<int>(enableStatus));
            return false;
        }
    }

    g_installed.store(true);
    Log(L"Hooks installed: 5/5 (ForceCrash, Application.Quit x2, File.Exists, Directory.Exists)");
    return true;
}

}  // namespace bypass
