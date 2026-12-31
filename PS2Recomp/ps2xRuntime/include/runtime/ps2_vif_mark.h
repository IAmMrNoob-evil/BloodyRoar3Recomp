#pragma once
// LOCAL: lets the modding framework draw between two things of the game. It puts a MARK command into the game's own list, and this
// is called when the list has come to it. Nobody else uses that command in Bloody Roar 3.
#include <cstdint>

namespace ps2_vif_mark
{
    constexpr uint16_t kNumber = 0xB3A5;
    inline void (*onMark)() = nullptr;
}
