// Effects. The game writes down which one, where and how, and tells all tasks. The script that knows the number begins.
#include "places.h"

#include <cmath>
#include <deque>

namespace br3_mods::game
{
    namespace
    {
        enum : uint32_t { kPlaceAt = 0x1F4070, kWayAt = 0x1F4080, kZeroAt = 0x1F421C, kNumberAt = 0x1F4220, kFirstAt = 0x1F4228, kStrengthAt = 0x1F4234, kWhoAt = 0x1F4240 };
        constexpr uint32_t kEffect = 0x800, kEndAll = 0x1000;
        constexpr uint32_t kOurs = 0x42523300; // a third value that the function does not have, to know our own calls
        std::deque<br3_effect> g_wanted;       // game thread

        // The values are written when the call begins: until then the game may use the places itself.
        bool before(br3_call &call)
        {
            if (argument(call, 0) != kEffect || argument(call, 2) != kOurs || g_wanted.empty())
                return true;
            const br3_effect effect = g_wanted.front();
            g_wanted.pop_front();
            const uint32_t who = fighterAddress(effect.player);
            if (!who)
                return effect.number == static_cast<int32_t>(kEndAll);
            const float place[4] = {effect.x, effect.y, effect.z, 1.0f}, way[4] = {effect.dir_x, effect.dir_y, effect.dir_z, 0.0f};
            for (uint32_t i = 0; i < 4; ++i)
            {
                put(kPlaceAt + i * 4u, place[i]);
                put(kWayAt + i * 4u, way[i]);
            }
            put<int32_t>(kZeroAt, 0);
            put<int32_t>(kNumberAt, effect.number);
            put<int32_t>(kFirstAt, effect.strength);
            put<int32_t>(kStrengthAt, effect.strength);
            put<uint32_t>(kWhoAt, who);
            return true;
        }

        int start(const br3_effect &effect)
        {
            return onGameThread([effect]
            {
                if (!fightIsOn() || g_wanted.size() >= 64)
                    return 0;
                g_wanted.push_back(effect);
                // One answer is enough, except for the end of all.
                const bool ok = callGuest(kMessage, {kEffect, effect.number == static_cast<int32_t>(kEndAll) ? 0u : 1u, kOurs});
                if (!ok)
                    g_wanted.pop_back();
                return ok ? 1 : 0;
            });
        }
    }

    void installEffects()
    {
        if (!addHook(kMessage, &before, nullptr))
            addLog("[mods] the function for effects was not found");
    }

    void fillEffects(br3_mod_api &api)
    {
        api.play_effect = [](const br3_effect *effect, uint32_t size)
        {
            br3_effect copy{};
            if (!effect)
                return 0;
            std::memcpy(&copy, effect, size < sizeof(copy) ? size : sizeof(copy));
            for (const float f : {copy.x, copy.y, copy.z, copy.dir_x, copy.dir_y, copy.dir_z})
                if (!std::isfinite(f) || std::fabs(f) > 1.0e5f)
                    return 0;
            if (copy.player < 0 || copy.player > 1 || copy.number < 0 || copy.number > 0xFFFF)
                return 0;
            copy.strength = copy.strength < 0 ? 0 : copy.strength > 60 ? 60 : copy.strength;
            if (copy.dir_x == 0.0f && copy.dir_y == 0.0f && copy.dir_z == 0.0f)
                copy.dir_y = -1.0f; // up
            return start(copy);
        };
        api.stop_effects = []
        {
            br3_effect all{};
            all.number = static_cast<int32_t>(kEndAll);
            return start(all);
        };
    }
}
