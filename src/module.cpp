#include "module.h"

#include "hooks.h"
#include "il2cpp.h"
#include "logger.h"
#include "pattern.h"
#include "util.h"

#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace bypass {
namespace {

HMODULE g_selfModule = nullptr;

struct KnownBuild {
    const wchar_t* gameAssemblySha256;
    uint32_t splashBranchRva;
};

// Build ID binding is a fallback and a sanity check for pattern selection. New
// builds can work without being listed here when the byte signature is unique.
constexpr KnownBuild kKnownBuilds[] = {
    {L"47ffa8851033a8575cd4dec5831c3f6007bd66ecde111b6e7576d76e0f86a4fa", 0x00AF5833u},
};

// mov rcx, [rip+disp]; mov rax, [rcx+0xB8]; cmp byte ptr [rax], 0;
// jne <failure path>; xor ecx, ecx; call ...; test al, al; jne ...
// The wildcarded JNE at offset 17 is the branch into the failure/ban path.
constexpr char kSplashPattern[] =
    "48 8B 0D ? ? ? ? 48 8B 81 B8 00 00 00 80 38 00 0F 85 ? ? ? ? 33 C9 E8 ? ? ? ? 84 C0 75";

constexpr size_t kSplashJneOffset = 17;
constexpr size_t kJneSize = 6;

bool ValidateSplashBranch(HMODULE gameAssembly, const uint8_t* site, const uint8_t*& target) {
    if (site == nullptr || site[0] != 0x0F || site[1] != 0x85) {
        return false;
    }
    int32_t displacement = 0;
    std::memcpy(&displacement, site + 2, sizeof(displacement));
    if (displacement <= 0 || displacement > 0x1000) {
        return false;
    }
    target = site + kJneSize + displacement;
    if (!IsAddressInModule(gameAssembly, target)) {
        return false;
    }
    // Failure path in the tested build:
    // mov rcx, [rax+8]; test rcx, rcx; je ...
    static constexpr uint8_t kFailurePathPrefix[] = {0x48, 0x8B, 0x48, 0x08, 0x48, 0x85, 0xC9, 0x0F, 0x84};
    return std::memcmp(target, kFailurePathPrefix, sizeof(kFailurePathPrefix)) == 0;
}

const KnownBuild* FindKnownBuild(const std::wstring& sha256) {
    for (const KnownBuild& build : kKnownBuilds) {
        if (sha256 == build.gameAssemblySha256) {
            return &build;
        }
    }
    return nullptr;
}

bool PatchSplashScreenStartBranch(HMODULE gameAssembly, const std::wstring& sha256) {
    auto* const base = reinterpret_cast<uint8_t*>(gameAssembly);
    const KnownBuild* const knownBuild = FindKnownBuild(sha256);
    const uint32_t knownRva = knownBuild != nullptr ? knownBuild->splashBranchRva : 0;

    if (knownBuild != nullptr) {
        Log(L"Build ID matched known table entry: GameAssembly %ls", sha256.c_str());
    } else {
        Log(L"Unknown GameAssembly build: %ls (using pattern scan)", sha256.c_str());
    }

    std::vector<const uint8_t*> matches = FindPatternInModule(gameAssembly, kSplashPattern);
    std::vector<std::pair<const uint8_t*, const uint8_t*>> candidates;
    for (const uint8_t* const match : matches) {
        const uint8_t* const site = match + kSplashJneOffset;
        const uint8_t* target = nullptr;
        if (ValidateSplashBranch(gameAssembly, site, target)) {
            candidates.emplace_back(site, target);
        }
    }

    const uint8_t* selectedSite = nullptr;
    const uint8_t* selectedTarget = nullptr;

    if (knownRva != 0) {
        for (const auto& candidate : candidates) {
            if (static_cast<uint64_t>(candidate.first - base) == knownRva) {
                selectedSite = candidate.first;
                selectedTarget = candidate.second;
                break;
            }
        }
        if (selectedSite == nullptr) {
            const uint8_t* const site = base + knownRva;
            const uint8_t* target = nullptr;
            if (ValidateSplashBranch(gameAssembly, site, target)) {
                selectedSite = site;
                selectedTarget = target;
            }
        }
    }

    if (selectedSite == nullptr && candidates.size() == 1) {
        selectedSite = candidates.front().first;
        selectedTarget = candidates.front().second;
    }

    if (selectedSite == nullptr) {
        Log(L"SplashScreen.Start branch patch FAILED: pattern matches=%zu, validated candidates=%zu", matches.size(), candidates.size());
        return false;
    }

    int32_t displacement = 0;
    std::memcpy(&displacement, selectedSite + 2, sizeof(displacement));
    if (!WriteNops(const_cast<uint8_t*>(selectedSite), kJneSize)) {
        Log(L"SplashScreen.Start branch patch FAILED: WriteNops error=%lu", GetLastError());
        return false;
    }

    const uint64_t rva = static_cast<uint64_t>(selectedSite - base);
    const uint64_t targetRva = static_cast<uint64_t>(selectedTarget - base);
    Log(L"SplashScreen.Start branch NOPed: GameAssembly+0x%llX -> +0x%llX (jne rel32 0x%X, %zu bytes)",
        static_cast<unsigned long long>(rva), static_cast<unsigned long long>(targetRva), static_cast<unsigned>(displacement), kJneSize);
    return true;
}

bool WaitForGameAssembly(HMODULE& gameAssembly, DWORD timeoutMs) {
    const ULONGLONG deadline = GetTickCount64() + timeoutMs;
    for (;;) {
        gameAssembly = GetModuleHandleW(L"GameAssembly.dll");
        if (gameAssembly != nullptr) {
            return true;
        }
        if (GetTickCount64() >= deadline) {
            return false;
        }
        Sleep(10);
    }
}

}  // namespace

void ModuleStart(HMODULE selfModule) {
    g_selfModule = selfModule;
    HANDLE thread = CreateThread(nullptr, 0, &ModuleThread, nullptr, 0, nullptr);
    if (thread != nullptr) {
        CloseHandle(thread);
    }
}

DWORD WINAPI ModuleThread(LPVOID parameter) {
    (void)parameter;

    if (!LoggerInit()) {
        return 1;
    }

    Log(L"PhasBypass-Reloaded loaded");
    Log(L"Module: %ls", GetModulePath(g_selfModule).c_str());
    Log(L"Process: %ls", GetProcessPath().c_str());

    HMODULE gameAssembly = nullptr;
    if (!WaitForGameAssembly(gameAssembly, 120000)) {
        Log(L"GameAssembly.dll was not loaded within 120 seconds");
        return 2;
    }
    Log(L"GameAssembly base: 0x%p", reinterpret_cast<void*>(gameAssembly));

    const std::wstring sha256 = Sha256FileHex(GetModulePath(gameAssembly));
    if (sha256.empty()) {
        Log(L"WARNING: could not hash GameAssembly.dll (error=%lu)", GetLastError());
    } else {
        Log(L"GameAssembly SHA256: %ls", sha256.c_str());
    }

    if (!PatchSplashScreenStartBranch(gameAssembly, sha256)) {
        Log(L"WARNING: continuing without the SplashScreen.Start patch");
    }

    Il2CppApi api;
    if (!api.Resolve(gameAssembly)) {
        Log(L"ERROR: required IL2CPP API exports were not found in GameAssembly.dll");
        return 3;
    }

    Il2CppDomain* domain = nullptr;
    const ULONGLONG domainDeadline = GetTickCount64() + 120000;
    while (GetTickCount64() < domainDeadline) {
        domain = api.Domain();
        if (domain != nullptr) {
            break;
        }
        Sleep(25);
    }
    if (domain == nullptr) {
        Log(L"ERROR: IL2CPP domain did not become ready within 120 seconds");
        return 4;
    }

    if (api.threadAttach != nullptr) {
        api.threadAttach(domain);
    }
    Log(L"IL2CPP domain ready: 0x%p", reinterpret_cast<void*>(domain));

    HookTargets targets;
    std::wstring error;
    const ULONGLONG hookDeadline = GetTickCount64() + 60000;
    for (;;) {
        if (ResolveHookTargets(api, targets, error)) {
            if (!InstallHooks(api, targets)) {
                Log(L"ERROR: hook installation failed");
            }
            return 0;
        }
        if (GetTickCount64() >= hookDeadline) {
            Log(L"ERROR: could not resolve hook targets: %ls", error.c_str());
            return 5;
        }
        Sleep(100);
    }
}

}  // namespace bypass
