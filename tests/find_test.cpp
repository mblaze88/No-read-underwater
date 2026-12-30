#include "../src/FindCalls.h"
#include <cassert>
#include <cstdio>
int main()
{
    std::uint8_t c[64]{};
    const auto target = reinterpret_cast<std::uintptr_t>(c + 50);
    auto put = [&](int at, std::uint8_t op) {
        c[at] = op;
        std::int32_t rel = 50 - (at + 5);
        std::memcpy(c + at + 1, &rel, 4);
    };
    put(2, 0xE8); put(20, 0xE9); put(59, 0xE8);  // forward, forward, backward
    const auto s = FindCalls(c, sizeof(c), target);
    assert(s.size() == 3 && s[0].isCall && !s[1].isCall && s[2].address == reinterpret_cast<std::uintptr_t>(c + 59));
    std::puts("ok");
}
