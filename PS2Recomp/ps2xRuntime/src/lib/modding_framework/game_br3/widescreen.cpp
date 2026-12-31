// Widescreen. 0x1F4454 is how wide the scene is drawn: 1 for a 4:3 picture, 0.75 for 16:9 (the number is from PCSX2's patch for this game).
// Smoke, sparks and other flat pictures in the scene do not use it, so they get their own correction here.
#include "../loader/mods.h"
#include "places.h"

#include <atomic>

namespace br3_mods
{
    namespace game
    {
        namespace
        {
            enum : uint32_t { kLens = 0x1F4450, kWide = 0x1F4454, kHigh = 0x1F4458, kAngle = 0x1F41BC };
            constexpr uint32_t kMovieBegins = 0x1C9BCC, kMovieEnds = 0x1C9CDC;
            constexpr uint32_t kScenePictures[] = {0x117F38, 0x118688, 0x119510, 0x17FB84};
            constexpr float kNarrow = 0.75f;

            std::atomic<bool> g_wanted{false}, g_movie{false};
            // Game thread
            int g_inside = 0;
            float g_lens = 0.0f, g_high = 0.0f;

            bool beforePicture(br3_call &)
            {
                if (g_inside++ == 0)
                {
                    g_lens = get<float>(kLens);
                    g_high = get<float>(kHigh);
                    const float wide = get<float>(kWide);
                    if (wide > 0.1f && wide < 1.0f)
                    {
                        put(kLens, g_lens * wide);
                        put(kHigh, g_high / wide);
                    }
                }
                return true;
            }
            void afterPicture(br3_call &)
            {
                if (--g_inside != 0)
                    return;
                put(kLens, g_lens);
                put(kHigh, g_high);
            }
        }

        void installWidescreen()
        {
            bool all = addHook(kMovieBegins, [](br3_call &) { g_movie = true; return true; }, nullptr) &&
                       addHook(kMovieEnds, [](br3_call &) { g_movie = false; return true; }, nullptr);
            for (const uint32_t address : kScenePictures)
                all = addHook(address, &beforePicture, &afterPicture) && all;
            if (!all)
                addLog("[mods] a function for widescreen was not found");
        }

        void watchWidescreen()
        {
            const float wanted = g_wanted ? kNarrow : 1.0f, now = get<float>(kWide);
            if (now == wanted || (now != 1.0f && now != kNarrow)) // not set up yet, or a mod has its own idea
                return;
            put(kWide, wanted);
            callGuest(kSetAngle, {get<uint32_t>(kAngle)}); // works the numbers of the view out again
        }
    }

    void setWidescreen(bool on) { game::g_wanted = on; }
    bool movieRuns() { return game::g_movie; }
}
