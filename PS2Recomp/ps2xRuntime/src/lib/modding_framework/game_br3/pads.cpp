// The controllers. One function of the game reads one of them; what it finds out about pressing comes after that.
#include "places.h"

namespace br3_mods::game
{
    namespace
    {
        constexpr uint32_t kPads = 0x1F4C30, kPadSize = 0x40;
        enum : uint32_t { kHeld = 0x0A, kPressed = 0x0C, kReleased = 0x0E, kSticks = 0x14 };

        br3_pad readPad(uint32_t at)
        {
            br3_pad out{};
            out.held = get<uint16_t>(at + kHeld);
            out.pressed = get<uint16_t>(at + kPressed);
            out.released = get<uint16_t>(at + kReleased);
            float *const sticks[] = {&out.left_x, &out.left_y, &out.right_x, &out.right_y};
            for (uint32_t i = 0; i < 4; ++i)
                *sticks[i] = static_cast<float>(get<int16_t>(at + kSticks + i * 2u)) / 128.0f;
            return out;
        }

        void askMods(int player, uint32_t at);
        void afterRead(br3_call &call)
        {
            const uint32_t player = argument(call, 0), at = argument(call, 2);
            if (player > 1)
                return;
            const int which = static_cast<int>(player);
            if (wantsPads())
                askMods(which, at);
            // Our own lists come last, so what a mod presses counts there too.
            if (const uint32_t held = get<uint16_t>(at + kHeld), left = mainMenuPad(which, selectionPad(which, held)); left != held)
                put<uint16_t>(at + kHeld, static_cast<uint16_t>(left));
        }
        void askMods(int player, uint32_t at)
        {
            br3_pad pad = readPad(at);
            pad.pressed = pad.released = 0; // still those of the last picture
            const br3_pad own = pad;
            runPad(player, pad);
            if (pad.held != own.held)
                put<uint16_t>(at + kHeld, static_cast<uint16_t>(pad.held));
            const float was[] = {own.left_x, own.left_y, own.right_x, own.right_y}, is[] = {pad.left_x, pad.left_y, pad.right_x, pad.right_y};
            for (uint32_t i = 0; i < 4; ++i)
                if (is[i] != was[i])
                    put<int16_t>(at + kSticks + i * 2u, static_cast<int16_t>(is[i] >= 1.0f ? 126 : is[i] <= -1.0f ? -128 : is[i] == is[i] ? is[i] * 127.0f : 0.0f));
        }
    }

    void installPads()
    {
        if (!addHook(kReadPad, nullptr, &afterRead))
            addLog("[mods] the function for controllers was not found");
    }

    void fillPads(br3_mod_api &api)
    {
        api.get_pad = [](int player, br3_pad *to, uint32_t size)
        {
            const bool good = player == 0 || player == 1;
            copyOut(good ? readPad(kPads + static_cast<uint32_t>(player) * kPadSize) : br3_pad{}, to, size);
            return good ? 1 : 0;
        };
    }
}
