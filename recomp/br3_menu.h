// Bloody Roar 3: in-game menu and SDL3 input. A copy is kept in game/.
#pragma once

#include <cstdint>

class PS2Runtime;

namespace br3
{
    // Reads game/br3-settings.ini and hooks the menu (F2 or Esc) into the window. Call once the window exists.
    void startMenu(PS2Runtime &runtime);

    // The pad's own layout: 0 = pressed, sticks 0..255 around 128. Any thread.
    struct PadState
    {
        uint16_t buttons;
        uint8_t lx, ly, rx, ry;
    };
    PadState padState(int port);
}
