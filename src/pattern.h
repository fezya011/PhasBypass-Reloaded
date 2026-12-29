#pragma once

#include <Windows.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace bypass {

std::vector<const uint8_t*> FindPatternInModule(HMODULE module, const std::string& pattern);
bool WriteNops(void* address, size_t count);

}  // namespace bypass
