// The bars and texts of a fight. Everything there is drawn by four functions, and all of them add the same two numbers to its
// place (the game shakes the picture with them). So a part is moved by changing these while it is drawn.
#include "places.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>

namespace br3_mods::game
{
    namespace
    {
        constexpr uint32_t kDrawPicture = 0x1AC708;  // (picture)
        constexpr uint32_t kDrawBar = 0x146E5C;      // (bar, piece, last)
        constexpr uint32_t kDrawDigits = 0x1AEFA8;   // (-, -, -, text, place, ...)
        constexpr uint32_t kDrawLetters = 0x1AF1E8;  // the same
        constexpr uint32_t kDrawText = 0x1AE8E0;     // (text, x, y, ...)
        constexpr uint32_t kShiftX = 0x1F41B8, kShiftY = 0x1F41BA; // 2 bytes each
        constexpr int kParts = 7;

        struct Change
        {
            Mod *mod;
            bool hidden[kParts][2];
            float x[kParts][2], y[kParts][2];
        };
        std::mutex g_lock;
        std::vector<Change> g_changes;
        std::atomic<bool> g_any{false};

        struct Part { int part = -1, player = 0; };
        std::vector<std::pair<int, int>> g_shifted; // game thread: what has to be taken back after each call that runs

        struct Name { bool drawn; float x, y; };
        Name g_names[2]{}; // game thread: in this picture

        float number(uint32_t at) { return get<float>(at); }

        Part side(int part, float x) { return {part, x < 320.0f ? 0 : 1}; }

        // Model data have their names in them. The bars are in one picture file, the announcements in another.
        Part ofPicture(uint32_t at)
        {
            const float x = number(at + 0x50), y = number(at + 0x54);
            const uint32_t flags = get<uint32_t>(at + 0x04);
            if (flags & 6u) // in the scene
                return {};
            if (!(flags & 0x800u) || std::fabs(number(at + 0x60)) > 100.0f)
                return !(flags & 0x40u) && std::fabs(number(at + 0x60)) <= 100.0f && std::fabs(x - 320.0f) < 130.0f && std::fabs(y - 224.0f) < 60.0f ? Part{BR3_HUD_CALL, 0} : Part{};
            if (std::fabs(x - 320.0f) < 40.0f && y < 100.0f)
                return {BR3_HUD_TIMER, 0};
            if (y >= 340.0f)
                return side(BR3_HUD_GAUGE, x);
            if (y >= 62.0f && y < 90.0f)
                return side(BR3_HUD_ROUNDS, x);
            if (y < 62.0f)
                return side(BR3_HUD_NAME, x);
            return std::fabs(x - 320.0f) < 130.0f && std::fabs(y - 224.0f) < 60.0f ? Part{BR3_HUD_CALL, 0} : Part{};
        }

        Part find(const br3_call &call)
        {
            switch (call.address)
            {
            case kDrawPicture:
                return ofPicture(argument(call, 0));
            case kDrawBar:
            {
                const uint32_t bar = argument(call, 0), who = get<uint32_t>(bar + 0x0C);
                return {get<uint32_t>(bar + 0x04) & 1u ? BR3_HUD_LIFE : BR3_HUD_GAUGE, who == fighterAddress(1) ? 1 : 0};
            }
            case kDrawText:
            {
                // Only the line at the top, which belongs to the players' own functions.
                uint64_t from = 0;
                std::memcpy(&from, &call.context->r[BR3_REG_RA], sizeof(from));
                const uint32_t address = static_cast<uint32_t>(from);
                return address >= 0x12E000u && address < 0x12F000u ? side(BR3_HUD_TEXT, static_cast<float>(static_cast<int32_t>(argument(call, 1)))) : Part{};
            }
            default:
            {
                const uint32_t place = argument(call, 4);
                const float x = number(place), y = number(place + 4);
                if (call.address == kDrawDigits && y < 100.0f && std::fabs(x - 320.0f) < 60.0f)
                    return {BR3_HUD_TIMER, 0};
                return std::fabs(y - 224.0f) < 60.0f ? Part{BR3_HUD_CALL, 0} : Part{};
            }
            }
        }

        bool before(br3_call &call)
        {
            int x = 0, y = 0;
            if ((g_any || addedName(0) || addedName(1)) && fightIsOn())
            {
                const Part it = find(call);
                if (it.part >= 0)
                {
                    float fx = 0.0f, fy = 0.0f;
                    bool hidden = false;
                    {
                        std::lock_guard lock(g_lock);
                        for (const Change &one : g_changes)
                            if (one.mod->running)
                            {
                                hidden = hidden || one.hidden[it.part][it.player];
                                fx += one.x[it.part][it.player];
                                fy += one.y[it.part][it.player];
                            }
                    }
                    if (hidden)
                        return false;
                    x = static_cast<int>(std::lround(std::min(std::max(fx, -2000.0f), 2000.0f)));
                    y = static_cast<int>(std::lround(std::min(std::max(fy, -2000.0f), 2000.0f)));
                    if (it.part == BR3_HUD_NAME)
                        g_names[it.player] = {true, static_cast<float>(x), static_cast<float>(y)};
                }
            }
            g_shifted.push_back({x, y});
            if (x || y)
            {
                put<int16_t>(kShiftX, static_cast<int16_t>(get<int16_t>(kShiftX) + x));
                put<int16_t>(kShiftY, static_cast<int16_t>(get<int16_t>(kShiftY) + y));
            }
            return true;
        }

        void after(br3_call &)
        {
            if (g_shifted.empty())
                return;
            const auto [x, y] = g_shifted.back();
            g_shifted.pop_back();
            if (x || y)
            {
                put<int16_t>(kShiftX, static_cast<int16_t>(get<int16_t>(kShiftX) - x));
                put<int16_t>(kShiftY, static_cast<int16_t>(get<int16_t>(kShiftY) - y));
            }
        }

        template <class F>
        int change(int part, int player, const F &f)
        {
            Mod *const mod = current().mod;
            if (!mod || part < 0 || part >= kParts || player < -1 || player > 1)
                return 0;
            std::lock_guard lock(g_lock);
            auto it = std::find_if(g_changes.begin(), g_changes.end(), [mod](const Change &one) { return one.mod == mod; });
            if (it == g_changes.end())
                it = g_changes.insert(g_changes.end(), Change{mod, {}, {}, {}});
            const bool both = player < 0 || part >= BR3_HUD_TIMER;
            for (int i = 0; i < 2; ++i)
                if (both || i == player)
                    f(*it, i);
            g_any = true;
            return 1;
        }
    }

    // The names are pictures, and an added fighter has none. So his is written over the one of the fighter he is a copy of.
    bool namesToDraw() { return (addedName(0) && g_names[0].drawn) || (addedName(1) && g_names[1].drawn); }
    void drawNames()
    {
        for (int i = 0; i < 2; ++i)
        {
            const Name now = std::exchange(g_names[i], Name{});
            const char *const name = now.drawn ? addedName(i) : nullptr;
            if (!name)
                continue;
            const float middle = (i ? 559.0f : 81.0f) + now.x;
            drawBox(middle - 37, 52 + now.y, 74, 14, BR3_RGBA(22, 44, 46, 255));
            std::string text = name;
            for (char &letter : text)
                letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
            writeText(middle, 53 + now.y, text.substr(0, 9).c_str(), BR3_RGBA(255, 255, 255, 255), 12, 1);
        }
    }

    void installHud()
    {
        for (const uint32_t address : {kDrawPicture, kDrawBar, kDrawDigits, kDrawLetters, kDrawText})
            if (!addHook(address, &before, &after))
                addLog("[mods] a function of the HUD was not found");
    }

    void fillHud(br3_mod_api &api)
    {
        api.hud_show = [](int part, int player, int show)
        { return change(part, player, [=](Change &one, int i) { one.hidden[part][i] = !show; }); };
        api.hud_move = [](int part, int player, float x, float y)
        {
            return std::isfinite(x) && std::isfinite(y) ? change(part, player, [=](Change &one, int i)
            {
                one.x[part][i] = x;
                one.y[part][i] = y;
            }) : 0;
        };
    }
}
