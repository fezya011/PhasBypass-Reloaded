#include "pattern.h"

#include <cstring>
#include <vector>

namespace bypass {
namespace {

struct PatternByte {
    uint8_t value = 0;
    bool wildcard = false;
};

bool ParsePattern(const std::string& text, std::vector<PatternByte>& output) {
    size_t position = 0;
    while (position < text.size()) {
        while (position < text.size() && text[position] == ' ') {
            ++position;
        }
        if (position >= text.size()) {
            break;
        }
        const size_t end = text.find(' ', position);
        const std::string token = text.substr(position, end == std::string::npos ? std::string::npos : end - position);
        position = end == std::string::npos ? text.size() : end;

        PatternByte byte;
        if (token == "?" || token == "??") {
            byte.wildcard = true;
        } else {
            if (token.size() != 2) {
                return false;
            }
            wchar_t* parsedEnd = nullptr;
            const std::wstring wide(token.begin(), token.end());
            const unsigned long value = wcstoul(wide.c_str(), &parsedEnd, 16);
            if (parsedEnd == wide.c_str() || *parsedEnd != L'\0' || value > 0xff) {
                return false;
            }
            byte.value = static_cast<uint8_t>(value);
        }
        output.push_back(byte);
    }
    return !output.empty();
}

}  // namespace

std::vector<const uint8_t*> FindPatternInModule(HMODULE module, const std::string& pattern) {
    std::vector<const uint8_t*> results;
    if (module == nullptr) {
        return results;
    }

    std::vector<PatternByte> bytes;
    if (!ParsePattern(pattern, bytes)) {
        return results;
    }

    const auto* base = reinterpret_cast<const uint8_t*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return results;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) {
        return results;
    }

    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (WORD sectionIndex = 0; sectionIndex < nt->FileHeader.NumberOfSections; ++sectionIndex, ++section) {
        if ((section->Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0) {
            continue;
        }
        const size_t size = section->Misc.VirtualSize != 0 ? section->Misc.VirtualSize : section->SizeOfRawData;
        if (size < bytes.size()) {
            continue;
        }
        const uint8_t* const start = base + section->VirtualAddress;
        const uint8_t* const last = start + size - bytes.size();
        for (const uint8_t* cursor = start; cursor <= last; ++cursor) {
            if (!bytes[0].wildcard && cursor[0] != bytes[0].value) {
                continue;
            }
            bool match = true;
            for (size_t i = 0; i < bytes.size(); ++i) {
                if (!bytes[i].wildcard && cursor[i] != bytes[i].value) {
                    match = false;
                    break;
                }
            }
            if (match) {
                results.push_back(cursor);
            }
        }
    }
    return results;
}

bool WriteNops(void* address, size_t count) {
    if (address == nullptr || count == 0) {
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(address, count, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        return false;
    }
    std::memset(address, 0x90, count);
    FlushInstructionCache(GetCurrentProcess(), address, count);
    DWORD ignored = 0;
    VirtualProtect(address, count, oldProtect, &ignored);
    return true;
}

}  // namespace bypass
