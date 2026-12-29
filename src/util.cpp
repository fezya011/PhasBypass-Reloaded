#include "util.h"

#include <bcrypt.h>
#include <cwctype>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

namespace bypass {

std::wstring GetModulePath(HMODULE module) {
    std::vector<wchar_t> buffer(MAX_PATH);
    for (;;) {
        const DWORD length = GetModuleFileNameW(module, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            return {};
        }
        if (length < buffer.size() - 1) {
            return std::wstring(buffer.data(), length);
        }
        if (buffer.size() >= 32768) {
            return std::wstring(buffer.data(), length);
        }
        buffer.resize(buffer.size() * 2);
    }
}

std::wstring GetModuleDirectory(HMODULE module) {
    std::wstring path = GetModulePath(module);
    const size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return {};
    }
    return path.substr(0, slash);
}

std::wstring GetProcessPath() {
    return GetModulePath(nullptr);
}

std::wstring GetProcessDirectory() {
    return GetModuleDirectory(nullptr);
}

std::wstring ToLower(std::wstring value) {
    for (wchar_t& ch : value) {
        ch = static_cast<wchar_t>(towlower(ch));
    }
    return value;
}

std::string WideToUtf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0) {
        return {};
    }
    std::string result(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr);
    return result;
}

std::wstring Utf8ToWide(const std::string& value) {
    if (value.empty()) {
        return {};
    }
    const int size = MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (size <= 0) {
        return {};
    }
    std::wstring result(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), size);
    return result;
}

std::wstring Sha256FileHex(const std::wstring& path) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    HANDLE file = INVALID_HANDLE_VALUE;
    std::vector<UCHAR> object;
    std::vector<UCHAR> digest(32);
    std::wstring result;

    do {
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) {
            break;
        }

        DWORD objectLength = 0;
        DWORD digestLength = 0;
        DWORD bytesWritten = 0;
        if (BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objectLength), sizeof(objectLength), &bytesWritten, 0) < 0) {
            break;
        }
        if (BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&digestLength), sizeof(digestLength), &bytesWritten, 0) < 0) {
            break;
        }
        if (digestLength != digest.size()) {
            break;
        }
        object.resize(objectLength);

        file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            break;
        }
        if (BCryptCreateHash(algorithm, &hash, object.data(), objectLength, nullptr, 0, 0) < 0) {
            break;
        }

        std::vector<UCHAR> buffer(64 * 1024);
        for (;;) {
            DWORD bytesRead = 0;
            if (!ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &bytesRead, nullptr)) {
                break;
            }
            if (bytesRead == 0) {
                if (BCryptFinishHash(hash, digest.data(), digestLength, 0) >= 0) {
                    static const wchar_t* hex = L"0123456789abcdef";
                    result.reserve(digestLength * 2);
                    for (DWORD i = 0; i < digestLength; ++i) {
                        result.push_back(hex[digest[i] >> 4]);
                        result.push_back(hex[digest[i] & 0x0f]);
                    }
                }
                break;
            }
            if (BCryptHashData(hash, buffer.data(), bytesRead, 0) < 0) {
                break;
            }
        }
    } while (false);

    if (hash != nullptr) {
        BCryptDestroyHash(hash);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    if (algorithm != nullptr) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
    }
    return result;
}

bool IsAddressInModule(HMODULE module, const void* address) {
    if (module == nullptr || address == nullptr) {
        return false;
    }
    const auto* base = reinterpret_cast<const uint8_t*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return false;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) {
        return false;
    }
    const auto* section = IMAGE_FIRST_SECTION(nt);
    const auto* target = reinterpret_cast<const uint8_t*>(address);
    if (target < base) {
        return false;
    }
    const size_t rva = static_cast<size_t>(target - base);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        const size_t start = section->VirtualAddress;
        const size_t end = start + (section->Misc.VirtualSize != 0 ? section->Misc.VirtualSize : section->SizeOfRawData);
        if (rva >= start && rva < end) {
            return true;
        }
    }
    return false;
}

}  // namespace bypass
