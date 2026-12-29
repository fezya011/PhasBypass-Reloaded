#pragma once

#include <Windows.h>
#include <cstdint>
#include <string>

namespace bypass {

std::wstring GetModulePath(HMODULE module);
std::wstring GetModuleDirectory(HMODULE module);
std::wstring GetProcessPath();
std::wstring GetProcessDirectory();
std::wstring ToLower(std::wstring value);
std::string WideToUtf8(const std::wstring& value);
std::wstring Utf8ToWide(const std::string& value);
std::wstring Sha256FileHex(const std::wstring& path);
bool IsAddressInModule(HMODULE module, const void* address);

}  // namespace bypass
