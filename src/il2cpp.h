#pragma once

#include <Windows.h>
#include <cstdint>

// Minimal IL2CPP ABI declarations. Only the members used by this module are
// declared; the full layouts come from Il2CppDumper's il2cpp.h output.
struct Il2CppDomain;
struct Il2CppAssembly;
struct Il2CppImage;
struct Il2CppClass;

struct MethodInfo {
    void* methodPointer;
};

struct Il2CppString {
    void* klass;
    void* monitor;
    int32_t length;
    char16_t chars[1];
};

namespace bypass {

struct Il2CppApi {
    using DomainGet = Il2CppDomain* (*)();
    using ThreadAttach = void* (*)(Il2CppDomain*);
    using DomainAssemblyOpen = const Il2CppAssembly* (*)(Il2CppDomain*, const char*);
    using AssemblyGetImage = const Il2CppImage* (*)(const Il2CppAssembly*);
    using DomainGetAssemblies = const Il2CppAssembly** (*)(const Il2CppDomain*, size_t*);
    using ClassFromName = Il2CppClass* (*)(const Il2CppImage*, const char*, const char*);
    using ClassGetMethodFromName = const MethodInfo* (*)(Il2CppClass*, const char*, int);

    HMODULE gameAssembly = nullptr;
    DomainGet domainGet = nullptr;
    ThreadAttach threadAttach = nullptr;
    DomainAssemblyOpen domainAssemblyOpen = nullptr;
    AssemblyGetImage assemblyGetImage = nullptr;
    DomainGetAssemblies domainGetAssemblies = nullptr;
    ClassFromName classFromName = nullptr;
    ClassGetMethodFromName classGetMethodFromName = nullptr;

    bool Resolve(HMODULE module);
    Il2CppDomain* Domain() const;
    const MethodInfo* FindMethod(const char* assemblyName, const char* namespaze, const char* className,
                                 const char* methodName, int argumentCount) const;
};

void* MethodPointer(const MethodInfo* method);

}  // namespace bypass
