#include "il2cpp.h"

namespace bypass {
namespace {

template <typename T>
bool ResolveExport(HMODULE module, const char* name, T& destination) {
    destination = reinterpret_cast<T>(GetProcAddress(module, name));
    return destination != nullptr;
}

}  // namespace

bool Il2CppApi::Resolve(HMODULE module) {
    gameAssembly = module;
    return ResolveExport(module, "il2cpp_domain_get", domainGet) &&
           ResolveExport(module, "il2cpp_thread_attach", threadAttach) &&
           ResolveExport(module, "il2cpp_domain_assembly_open", domainAssemblyOpen) &&
           ResolveExport(module, "il2cpp_assembly_get_image", assemblyGetImage) &&
           ResolveExport(module, "il2cpp_domain_get_assemblies", domainGetAssemblies) &&
           ResolveExport(module, "il2cpp_class_from_name", classFromName) &&
           ResolveExport(module, "il2cpp_class_get_method_from_name", classGetMethodFromName);
}

Il2CppDomain* Il2CppApi::Domain() const {
    return domainGet != nullptr ? domainGet() : nullptr;
}

const MethodInfo* Il2CppApi::FindMethod(const char* assemblyName, const char* namespaze, const char* className,
                                        const char* methodName, int argumentCount) const {
    const Il2CppDomain* const domain = Domain();
    if (domain == nullptr || classFromName == nullptr || classGetMethodFromName == nullptr) {
        return nullptr;
    }

    if (assemblyName != nullptr && domainAssemblyOpen != nullptr && assemblyGetImage != nullptr) {
        const Il2CppAssembly* const assembly = domainAssemblyOpen(const_cast<Il2CppDomain*>(domain), assemblyName);
        if (assembly != nullptr) {
            const Il2CppImage* const image = assemblyGetImage(assembly);
            if (image != nullptr) {
                Il2CppClass* const klass = classFromName(image, namespaze, className);
                if (klass != nullptr) {
                    const MethodInfo* const method = classGetMethodFromName(klass, methodName, argumentCount);
                    if (method != nullptr) {
                        return method;
                    }
                }
            }
        }
    }

    if (domainGetAssemblies == nullptr || assemblyGetImage == nullptr) {
        return nullptr;
    }
    size_t count = 0;
    const Il2CppAssembly* const* const assemblies = domainGetAssemblies(domain, &count);
    if (assemblies == nullptr) {
        return nullptr;
    }
    for (size_t i = 0; i < count; ++i) {
        if (assemblies[i] == nullptr) {
            continue;
        }
        const Il2CppImage* const image = assemblyGetImage(assemblies[i]);
        if (image == nullptr) {
            continue;
        }
        Il2CppClass* const klass = classFromName(image, namespaze, className);
        if (klass == nullptr) {
            continue;
        }
        const MethodInfo* const method = classGetMethodFromName(klass, methodName, argumentCount);
        if (method != nullptr) {
            return method;
        }
    }
    return nullptr;
}

void* MethodPointer(const MethodInfo* method) {
    return method != nullptr ? method->methodPointer : nullptr;
}

}  // namespace bypass
