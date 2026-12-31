// The screen where fighters are chosen: who can be chosen, where the cursor is, and health of their own for the fighters.
//
// There are no new places in the grid. Its frame and the small portraits are painted together in a few big pictures (6 to 9 of
// isshiki/chrsel.ti), and the choice field that moves the cursor ends at 20 pictures, 18 of which are used. What mods add is in the list
// that R2 opens (additions.cpp).
#include "places.h"

#include <algorithm>
#include <map>

namespace br3_mods::game
{
    namespace
    {
        constexpr uint32_t kPlayers = 0x1F5394, kPlayerSize = 0x58; // +0xA fighter, +0x2C life in percent
        constexpr uint32_t kSelectScreen = 0x12B8AC, kMakeField = 0x1AB28C, kRunField = 0x1AB528;
        constexpr uint32_t kMakePlayer = 0x136AD4, kMakeComputer = 0x136B78;
        constexpr uint32_t kKohryu = 0x1F5518, kUranus = 0x1F551C; // not 0: can be chosen, whatever the save says
        enum : uint32_t { kFlags = 0x04, kScriptOf = 0x08, kColumns = 0x20, kRows = 0x24, kLines = 0x28, kColumn = 0x30, kRow = 0x34, kPictures = 0xE4 }; // in a field
        constexpr int kWide = 9, kOfGame = 14;
        // Where each fighter stands in the grid: column and row, by his number.
        constexpr int kPlaces[kOfGame + 1][2]{{-1, -1}, {3, 0}, {3, 1}, {1, 1}, {5, 1}, {2, 1}, {4, 0}, {5, 0}, {7, 1}, {0, 1}, {6, 1}, {4, 1}, {2, 0}, {8, 1}, {8, 0}};

        // Game thread, or before the game runs.
        int g_locks[kOfGame + 1]{}; // 0 as in the save, 1 open, 2 closed
        std::map<int, int> g_health; // in percent, by fighter
        struct Cursor { uint32_t field = 0; uint64_t seen = 0; } g_cursors[2];
        int32_t g_life = 0;

        uint32_t pictureOf(uint32_t field, int column, int row) { return field + kPictures + 4 * static_cast<uint32_t>(row * kWide + column); }
        int fighterAt(int column, int row)
        {
            for (int i = 1; i <= kOfGame; ++i)
                if (kPlaces[i][0] == column && kPlaces[i][1] == row)
                    return i;
            return 0;
        }

        bool isGrid(uint32_t field)
        {
            if (!field || get<uint8_t>(kScreen) != BR3_SCREEN_GAME || get<int>(field + kColumns) != kWide || get<int>(field + kRows) != 2)
                return false;
            const uint32_t task = get<uint32_t>(field + kScriptOf) & 0x1FFFFFFFu, first = task ? get<uint32_t>(task + 0x10) & 0x1FFFFFFFu : 0;
            const uint32_t from = (get<uint32_t>(field + kLines) - (first ? get<uint32_t>(first + 0x5C) : 0)) & 0x1FFFFFFFu;
            return from == 0x8160 || from == 0x8330 || from == 0x8500 || from == 0x86D0; // both players, and in practice for the other side
        }

        // The two hidden ones. This is for the running game only, the save stays as it is.
        void afterSelect(br3_call &)
        {
            if (g_locks[13])
                put<int>(kKohryu, g_locks[13] == 1);
            if (g_locks[14])
                put<int>(kUranus, g_locks[14] == 1);
        }

        // -1 is what the game itself writes for a place that cannot be chosen.
        bool beforeMakeField(br3_call &call)
        {
            const uint32_t field = argument(call, 0) & 0x1FFFFFFFu;
            if (!isGrid(field) || std::none_of(g_locks, g_locks + kOfGame + 1, [](int one) { return one == 2; }))
                return true;
            for (int i = 1; i <= kOfGame; ++i)
                if (g_locks[i] == 2)
                    put<uint32_t>(pictureOf(field, kPlaces[i][0], kPlaces[i][1]), 0xFFFFFFFFu);
            // The cursor must not begin on one of these.
            const int at = std::clamp(get<int>(field + kRow) * kWide + get<int>(field + kColumn), 0, 2 * kWide - 1);
            for (int i = 0; i < 2 * kWide; ++i)
                if (const int now = (at + i) % (2 * kWide); fighterAt(now % kWide, now / kWide) && get<uint32_t>(pictureOf(field, now % kWide, now / kWide)) != 0xFFFFFFFFu)
                {
                    put<int>(field + kColumn, now % kWide), put<int>(field + kRow, now / kWide);
                    break;
                }
            return true;
        }

        bool beforeRunField(br3_call &call)
        {
            if (const uint32_t field = argument(call, 0) & 0x1FFFFFFFu; isGrid(field))
                g_cursors[get<uint32_t>(field + kFlags) & 0x200u ? 1 : 0] = {field, get<uint32_t>(0x1F4204)};
            return true;
        }

        int healthOf(int fighter)
        {
            const auto found = g_health.find(fighter);
            return found == g_health.end() ? 100 : found->second;
        }
        bool beforePlayer(br3_call &call)
        {
            const uint32_t at = argument(call, 0) & 0x1FFFFFFFu;
            const int player = at == kPlayers + kPlayerSize ? 1 : 0, added = addedNumber(player);
            g_life = get<int32_t>(at + 0x2C);
            put<int32_t>(at + 0x2C, std::max(1, g_life * healthOf(added ? added : get<int16_t>(at + 0xA)) / 100));
            return true;
        }
        void afterPlayer(br3_call &call) { put<int32_t>((argument(call, 0) & 0x1FFFFFFFu) + 0x2C, g_life); }
        bool beforeComputer(br3_call &call) // (player, control, fighter, costume, strength, life, ...)
        {
            const int percent = healthOf(static_cast<int>(argument(call, 2))); // added ones still have their own number here
            if (percent != 100)
                setArgument(call, 5, static_cast<uint32_t>(std::max(1, static_cast<int>(argument(call, 5)) * percent / 100)));
            return true;
        }

        int onAnyThread(std::function<void()> what)
        {
            if (current().side == Side::Init)
                return what(), 1;
            return onGameThread([what = std::move(what)] { return what(), 1; });
        }
        int lockFighter(int fighter, int how)
        {
            return fighter >= 1 && fighter <= kOfGame && how >= 0 && how <= 2 ? onAnyThread([fighter, how] { g_locks[fighter] = how; }) : 0;
        }
        int fighterHealth(int fighter, int percent)
        {
            const bool good = fighter >= 1 && (fighter <= kOfGame || baseOfAdded(fighter)) && percent >= 1 && percent <= 1000;
            return good ? onAnyThread([fighter, percent] { g_health[fighter] = percent; }) : 0;
        }
        int getCursor(int player)
        {
            if (player < 0 || player > 1 || !g_cursors[player].field || get<uint32_t>(0x1F4204) - g_cursors[player].seen > 3 || get<uint8_t>(kScreen) != BR3_SCREEN_GAME)
                return 0;
            return fighterAt(get<int>(g_cursors[player].field + kColumn), get<int>(g_cursors[player].field + kRow));
        }
    }

    void fillSelect(br3_mod_api &api)
    {
        api.fighter_lock = &lockFighter;
        api.fighter_health = &fighterHealth;
        api.get_cursor = &getCursor;
    }

    void installSelect()
    {
        if (!addHook(kSelectScreen, nullptr, &afterSelect) || !addHook(kMakeField, &beforeMakeField, nullptr) || !addHook(kRunField, &beforeRunField, nullptr) ||
            !addHook(kMakePlayer, &beforePlayer, &afterPlayer) || !addHook(kMakeComputer, &beforeComputer, nullptr))
            addLog("[mods] the select screen was not found");
    }
}
