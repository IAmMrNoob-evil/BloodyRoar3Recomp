// The camera. The game works out where it wants to be, and one function puts that into the view, bit by bit. Mods come in between.
#include "places.h"

#include <algorithm>
#include <cmath>

namespace br3_mods::game
{
    namespace
    {
        enum : uint32_t { kFlagsOf = 0x00, kKindOf = 0x04, kAngleOf = 0x94, kPlaceOf = 0xB0, kTargetOf = 0xC0 }; // in a camera
        enum : uint32_t { kUp = 0x1F4500, kViewPlace = 0x1F4520, kViewTarget = 0x1F4530, kViewAngle = 0x1F41BC };
        constexpr float kDegree = 65536.0f / 360.0f;

        struct Three { float x, y, z; };
        Three operator*(const Three &a, float f) { return {a.x * f, a.y * f, a.z * f}; }
        Three operator+(const Three &a, const Three &b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }

        // Game thread, all of it.
        struct
        {
            bool inside = false, changed = false, tilted = false, angleChanged = false, angleSeen = false;
            uint32_t at = 0;
            Three place{}, target{}, up{};
            int angle = 0, ownAngle = 0;
        } g_now;
        uint32_t g_camera = 0;
        std::atomic<float> g_tilt{0.0f};

        br3_camera read(uint32_t camera, uint32_t place, uint32_t target, int angle)
        {
            const Three a = get<Three>(place), b = get<Three>(target);
            return {a.x, a.y, a.z, b.x, b.y, b.z, static_cast<float>(angle) / kDegree, 0.0f, 0, camera ? get<int32_t>(camera + kKindOf) : 0};
        }

        bool good(const br3_camera &c)
        {
            for (const float f : {c.x, c.y, c.z, c.to_x, c.to_y, c.to_z, c.angle, c.tilt})
                if (!std::isfinite(f) || std::fabs(f) > 1.0e6f)
                    return false;
            const float x = c.to_x - c.x, y = c.to_y - c.y, z = c.to_z - c.z;
            return x * x + y * y + z * z > 0.01f;
        }

        bool before(br3_call &call)
        {
            g_now.inside = false;
            if (g_now.tilted) // of the last picture
            {
                put(kUp, g_now.up);
                g_now.tilted = false;
            }
            g_tilt = 0.0f;
            g_camera = argument(call, 0) & 0x1FFFFFFFu;
            if (!wantsCamera() || (argument(call, 1) & 0x1FFFFFFFu) != kUp || !fightIsOn())
                return true;
            const br3_camera own = read(g_camera, g_camera + kPlaceOf, g_camera + kTargetOf, get<int32_t>(g_camera + kAngleOf));
            br3_camera wanted = own;
            runCamera(wanted);
            if (!good(wanted))
                return true;
            g_now.inside = g_now.changed = true;
            g_now.at = g_camera;
            g_now.place = get<Three>(g_camera + kPlaceOf);
            g_now.target = get<Three>(g_camera + kTargetOf);
            put(g_camera + kPlaceOf, Three{wanted.x, wanted.y, wanted.z});
            put(g_camera + kTargetOf, Three{wanted.to_x, wanted.to_y, wanted.to_z});
            if (wanted.jump)
                put<uint32_t>(g_camera + kFlagsOf, get<uint32_t>(g_camera + kFlagsOf) | 0x10u);
            g_now.angleSeen = false;
            g_now.angleChanged = std::fabs(wanted.angle - own.angle) > 0.001f;
            g_now.angle = static_cast<int>(std::min(std::max(wanted.angle, 5.0f), 150.0f) * kDegree);
            g_tilt = wanted.tilt;
            return true;
        }

        // The game sets the angle of view inside of it. It keeps its own one, so that ours does not add up.
        bool beforeAngle(br3_call &call)
        {
            if (!g_now.inside || !g_now.angleChanged)
                return true;
            g_now.ownAngle = static_cast<int32_t>(argument(call, 0));
            g_now.angleSeen = true;
            setArgument(call, 0, static_cast<uint32_t>(g_now.angle));
            return true;
        }

        void after(br3_call &)
        {
            if (!g_now.inside)
                return;
            g_now.inside = false;
            put(g_now.at + kPlaceOf, g_now.place);
            put(g_now.at + kTargetOf, g_now.target);
            if (g_now.angleSeen)
                put<int32_t>(g_now.at + kAngleOf, g_now.ownAngle);
            const float tilt = g_tilt * 3.14159265f / 180.0f;
            if (tilt == 0.0f)
                return;
            const Three a = get<Three>(kViewPlace), b = get<Three>(kViewTarget), up = get<Three>(kUp);
            Three to{b.x - a.x, b.y - a.y, b.z - a.z};
            const float length = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
            if (length < 0.001f)
                return;
            to = to * (1.0f / length);
            const Three side{to.y * up.z - to.z * up.y, to.z * up.x - to.x * up.z, to.x * up.y - to.y * up.x};
            g_now.up = up;
            g_now.tilted = true;
            put(kUp, up * std::cos(tilt) + side * std::sin(tilt));
        }
    }

    void installCamera()
    {
        if (!addHook(kCameraToView, &before, &after) || !addHook(kSetAngle, &beforeAngle, nullptr))
            addLog("[mods] the functions of the camera were not found");
    }

    void fillCamera(br3_mod_api &api)
    {
        api.get_camera = [](br3_camera *to, uint32_t size)
        {
            br3_camera now{};
            const bool on = fightIsOn();
            if (on)
            {
                now = read(g_camera, kViewPlace, kViewTarget, get<int32_t>(kViewAngle));
                now.tilt = g_tilt;
            }
            copyOut(now, to, size);
            return on ? 1 : 0;
        };
        api.camera_shake = [](int strength)
        {
            return onGameThread([=]
            { return fightIsOn() && callGuest(kCameraShake, {static_cast<uint32_t>(std::min(std::max(strength, 0), 1000)), 4u}) ? 1 : 0; });
        };
    }
}
