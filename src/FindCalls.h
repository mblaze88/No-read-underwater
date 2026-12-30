#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

struct Site
{
    std::uintptr_t address;
    bool isCall;  // false: a jump (tail call)
};

// Finds every 5-byte call/jump in [code, code + size) that goes to target.
// Scanning avoids hard-coded offsets, which differ between game versions.
inline std::vector<Site> FindCalls(const std::uint8_t* code, std::size_t size, std::uintptr_t target)
{
    std::vector<Site> sites;
    for (std::size_t i = 0; i + 5 <= size; ++i) {
        if (code[i] != 0xE8 && code[i] != 0xE9) continue;
        std::int32_t rel;
        std::memcpy(&rel, code + i + 1, sizeof(rel));
        const auto here = reinterpret_cast<std::uintptr_t>(code + i);
        if (here + 5 + static_cast<std::intptr_t>(rel) == target) {
            sites.push_back({ here, code[i] == 0xE8 });
        }
    }
    return sites;
}
