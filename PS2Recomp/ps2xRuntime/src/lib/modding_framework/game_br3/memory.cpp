// More memory than the console has.
//
// The game takes 28.75 MB in one piece when it starts (0x11C04C) and shares it out from there. It is a ring of pieces: next, last, size, in use.
// The memory from 32 MB on becomes one more free piece. What lies between counts as a piece that is always in use, because the game joins
// free pieces that stand next to each other in the ring.
#include "places.h"

#include <algorithm>

namespace br3_mods::game
{
    namespace
    {
        int g_megabytes = static_cast<int>(PS2_CONSOLE_RAM_SIZE >> 20);
        uint32_t g_first = 0, g_size = 0; // the game's own piece

        constexpr uint32_t kRing = kStore + 4; // the end of the ring lies in the store itself; the store's first word is where it looks next

        void piece(uint32_t at, uint32_t next, uint32_t last, uint32_t size, uint32_t used)
        {
            put<uint32_t>(at, next), put<uint32_t>(at + 4, last), put<uint32_t>(at + 8, size), put<uint32_t>(at + 12, used);
        }

        void addMemory()
        {
            const uint32_t extra = memorySize() - PS2_CONSOLE_RAM_SIZE;
            if (!extra || !g_first)
                return;
            // For addresses that can be divided by 64 the game may enlarge the piece before one. That must never be the one between, so the
            // first address (16 behind its head) is a good one already.
            const uint32_t between = g_first + g_size - 32, start = PS2_CONSOLE_RAM_SIZE + 48;
            piece(g_first, between, kRing, g_size - 32, 0);
            piece(between, start, g_first, 32, 1);
            piece(start, kRing, between, extra - 64, 0);
            put<uint32_t>(kRing + 4, start);
            put<uint32_t>(kStore, g_first);
        }

        void afterSetUp(br3_call &call)
        {
            if ((argument(call, 0) & 0x1FFFFFFFu) != kStore)
                return;
            const uint32_t first = argument(call, 1) & 0x1FFFFFFFu, size = argument(call, 2);
            if (first < 0x100000u || first >= PS2_CONSOLE_RAM_SIZE || size < 0x1000u || get<uint32_t>(first) != kRing || get<uint32_t>(first + 8) != size)
            {
                addLog("[mods] the game's memory is not as expected, so it gets no more");
                g_megabytes = static_cast<int>(PS2_CONSOLE_RAM_SIZE >> 20);
                return;
            }
            g_first = first, g_size = size;
            addMemory();
            addLog("[mods] the game has " + std::to_string(g_megabytes) + " MB of memory");
        }
        void afterAllBack(br3_call &call) // that joined the piece between with the others
        {
            if ((argument(call, 0) & 0x1FFFFFFFu) == kStore)
                addMemory();
        }

        int gameMemory(int megabytes)
        {
            if (megabytes > 0 && current().side == Side::Init)
                g_megabytes = std::max(g_megabytes, std::min(megabytes, static_cast<int>(PS2_RAM_SIZE >> 20)));
            return g_megabytes;
        }

        int freeMemory(int *biggest)
        {
            uint32_t all = 0, most = 0;
            uint32_t at = get<uint32_t>(kRing) & 0x1FFFFFFFu;
            for (int i = 0; at && at != kRing && i < 100000; ++i, at = get<uint32_t>(at) & 0x1FFFFFFFu)
                if (const uint32_t size = get<uint32_t>(at + 8); !get<uint32_t>(at + 12))
                    all += size, most = std::max(most, size);
            if (biggest)
                *biggest = static_cast<int>(most);
            return static_cast<int>(all);
        }
    }

    uint32_t memorySize() { return static_cast<uint32_t>(g_megabytes) << 20; }

    void fillMemory(br3_mod_api &api)
    {
        api.game_memory = &gameMemory;
        api.free_memory = &freeMemory;
    }

    void installMemory()
    {
        if (memorySize() == PS2_CONSOLE_RAM_SIZE)
            return;
        for (const auto &mod : all())
            mod->api.ram_size = memorySize();
        if (!addHook(kMemorySetUp, nullptr, &afterSetUp) || !addHook(kMemoryAllBack, nullptr, &afterAllBack))
        {
            addLog("[mods] the game's memory was not found, so it gets no more");
            g_megabytes = static_cast<int>(PS2_CONSOLE_RAM_SIZE >> 20);
        }
    }
}
