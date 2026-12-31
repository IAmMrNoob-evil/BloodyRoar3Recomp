// Motions out of a mod's own file. The file gets a piece of the game's memory, and the game's own function starts the motion on
// the fighter. When the game clears its memory (a new fight, a menu), the piece is gone and is asked for again the next time.
#include "places.h"

#include <cmath>
#include <fstream>
#include <memory>
#include <mutex>
#include <map>

namespace fs = std::filesystem;

namespace br3_mods::game
{
    namespace
    {
        constexpr size_t kMost = 1024 * 1024; // of one file
        constexpr uint32_t kPlayer = 0x40;    // in a fighter: what plays motions on his body
        enum : uint32_t { kFlags = 0x00, kTime = 0x10, kStep = 0x14, kFrom = 0x1C, kMotion = 0x20, kNumber = 0x24 }; // in a player
        constexpr uint32_t kRepeats = 8, kTurnRound = 4, kTurnRoundNext = 0x200;
        constexpr uint32_t kStartTime = 0x20C1AC;

        struct Loaded
        {
            uint32_t address = 0;
            bool asked = false;
        };
        struct Wish
        {
            Mod *mod = nullptr;
            std::string file; // whole path
            int number = 0;
            float blend = 0.0f;
            bool loop = false;
        };
        struct Now
        {
            Wish wish;
            uint32_t motion = 0; // 0: nothing of ours
            int before = 0;      // what he did, to go back to
            bool beforeRepeats = false, busy = false;
            uint32_t start = 0; // which start this is, so that an answer that comes late is not used
        };

        // Game thread, all of it.
        std::map<std::string, Loaded> g_loaded;
        Now g_now[2];
        uint32_t g_life = 0, g_starts = 0; // g_life counts how often the memory was cleared

        std::vector<char> readAll(const std::string &file)
        {
            std::ifstream in(fromUtf8(file.c_str()), std::ios::binary);
            std::vector<char> out((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            return out;
        }

        template <class T>
        T at(const std::vector<char> &data, size_t where)
        {
            T value{};
            std::memcpy(&value, data.data() + where, sizeof(T));
            return value;
        }

        // Is everything inside of the file? The game does not look. With a base, distances become addresses like in 0x179C78.
        bool prepare(std::vector<char> &data, uint32_t base)
        {
            const auto room = [&](uint64_t where, uint64_t size) { return !(where & 3u) && where + size <= data.size(); };
            const auto set = [&](size_t where, uint32_t value) { std::memcpy(data.data() + where, &value, 4); };
            if (!room(0, 16) || at<int32_t>(data, 0) != 0)
                return false;
            const int count = at<int16_t>(data, 6);
            const uint32_t list = at<uint32_t>(data, 8);
            if (count <= 0 || !room(list, 4ull * static_cast<uint32_t>(count)))
                return false;
            for (int i = 0; i < count; ++i)
            {
                const uint32_t motion = at<uint32_t>(data, list + 4u * i);
                if (!motion)
                    continue;
                if (!room(motion, 16))
                    return false;
                const int tracks = at<int16_t>(data, motion + 2);
                const uint32_t first = motion + at<uint32_t>(data, motion + 4);
                const float length = at<float>(data, motion + 12);
                if (tracks <= 0 || first < motion || !room(first, 32ull * static_cast<uint32_t>(tracks)) || !(length >= 0.0f && length < 600.0f))
                    return false;
                for (int k = 0; k < tracks; ++k)
                {
                    const uint32_t track = first + 32u * k, kind = at<uint32_t>(data, track);
                    const int keys = at<int16_t>(data, track + 6);
                    const uint32_t times = at<uint32_t>(data, track + 16), values = at<uint32_t>(data, track + 20);
                    const uint32_t size = kind & 0x40u ? 0u : kind & 0x4000000u ? 0x50u : 0x10u;
                    if (keys <= 0 || !room(uint64_t{motion} + times, 4ull * static_cast<uint32_t>(keys)) ||
                        (size && (((motion + values) & 15u) || !room(uint64_t{motion} + values, uint64_t{size} * static_cast<uint32_t>(keys)))))
                        return false;
                    if (base)
                    {
                        set(track + 16, base + motion + times);
                        set(track + 20, base + motion + values);
                    }
                }
                if (base)
                {
                    set(motion + 4, base + first);
                    set(list + 4u * i, base + motion);
                }
            }
            if (base)
            {
                const uint16_t done = 1;
                std::memcpy(data.data() + 2, &done, 2);
                set(8, base + list);
            }
            return true;
        }

        bool has(const std::vector<char> &data, int number) // of a file that was checked
        {
            const int i = number - at<int16_t>(data, 4);
            return i >= 0 && i < at<int16_t>(data, 6) && at<uint32_t>(data, at<uint32_t>(data, 8) + 4u * i) != 0;
        }

        uint32_t playerOf(int player)
        {
            const uint32_t fighter = fighterAddress(player);
            const uint32_t plays = fighter ? get<uint32_t>(fighter + kPlayer) : 0;
            return plays >= 0x100000u && plays < PS2_RAM_SIZE - 0x44u && !(plays & 3u) ? plays : 0;
        }

        void start(int player)
        {
            Now &now = g_now[player];
            const uint32_t plays = playerOf(player), file = g_loaded[now.wish.file].address;
            if (!plays || !file)
            {
                now = {};
                return;
            }
            if (!now.motion || get<uint32_t>(plays + kMotion) != now.motion) // not one of ours
            {
                now.before = get<int32_t>(plays + kNumber);
                now.beforeRepeats = get<uint32_t>(plays + kMotion) != 0 && (get<uint32_t>(plays + kFlags) & kRepeats) != 0;
            }
            // What the game does itself before it looks for a motion by its number (0x177510)
            put(plays + kTime, get<float>(kStartTime));
            put(plays + kFrom, get<float>(kStartTime));
            if (const uint32_t flags = get<uint32_t>(plays + kFlags); flags & kTurnRoundNext)
                put<uint32_t>(plays + kFlags, (flags & ~kTurnRoundNext) ^ kTurnRound);
            now.start = ++g_starts;
            now.busy = callGuest(kMotionFromFile, {plays, file, static_cast<uint32_t>(now.wish.number)}, now.wish.blend,
                                 [player, plays, mine = now.start](uint32_t worked)
            {
                Now &then = g_now[player];
                if (then.start != mine)
                    return;
                if (worked)
                {
                    then.busy = false;
                    then.motion = get<uint32_t>(plays + kMotion);
                }
                else
                    then = {};
            });
        }

        void load(int player)
        {
            const std::string name = g_now[player].wish.file;
            Loaded &one = g_loaded[name];
            g_now[player].busy = true;
            if (one.address)
                return start(player);
            if (one.asked)
                return; // the answer starts both
            auto data = std::make_shared<std::vector<char>>(readAll(name));
            const uint32_t size = static_cast<uint32_t>(data->size());
            one.asked = callGuest(kMemoryGet, {kStore, size}, 0.0f, [name, data, size, life = g_life](uint32_t address)
            {
                if (life != g_life)
                    return;
                Loaded &there = g_loaded[name];
                there.asked = false;
                address &= 0x1FFFFFFFu;
                const bool good = address && address < PS2_RAM_SIZE - size && prepare(*data, address);
                if (good)
                {
                    std::memcpy(ram() + address, data->data(), size);
                    there.address = address;
                }
                else
                    addLog("[mods] no room in the game's memory for " + name);
                for (int i = 0; i < 2; ++i)
                    if (g_now[i].busy && g_now[i].wish.file == name)
                        good ? start(i) : static_cast<void>(g_now[i] = {});
            });
        }

        void goBack(int player)
        {
            Now &now = g_now[player];
            const uint32_t plays = playerOf(player);
            if (plays && now.beforeRepeats)
                callGuest(kMotionByNumber, {plays, static_cast<uint32_t>(now.before)}, 0.1f);
            else if (plays && now.motion && get<uint32_t>(plays + kMotion) == now.motion)
                put(plays + kTime, get<float>(now.motion + 12)); // it is over, and his script goes on by itself
            now = {};
        }

        bool clear(br3_call &call)
        {
            if ((argument(call, 0) & 0x1FFFFFFFu) == kStore)
            {
                ++g_life;
                g_loaded.clear();
                g_now[0] = g_now[1] = {};
            }
            return true;
        }
    }

    void watchMotions()
    {
        for (int player = 0; player < 2; ++player)
        {
            Now &now = g_now[player];
            if (!now.motion || now.busy)
                continue;
            const uint32_t plays = playerOf(player);
            if (!plays || get<uint32_t>(plays + kMotion) != now.motion) // he does something else
            {
                now = {};
                continue;
            }
            if (!now.wish.mod->running)
            {
                goBack(player);
                continue;
            }
            // One picture before the end, because after that the game would begin again.
            if (get<float>(plays + kTime) + 1.5f * get<float>(plays + kStep) < get<float>(now.motion + 12))
                continue;
            if (!now.wish.loop)
                goBack(player);
            else if (!(get<uint32_t>(plays + kFlags) & kRepeats))
                start(player);
        }
    }

    void installMotions()
    {
        if (!addHook(kMemorySetUp, &clear, nullptr) || !addHook(kMemoryAllBack, &clear, nullptr))
            addLog("[mods] the functions for memory were not found");
    }

    void fillMotions(br3_mod_api &api)
    {
        api.play_motion = [](int player, const char *file, int number, float blend, int loop)
        {
            Mod *const mod = current().mod;
            if (player < 0 || player > 1 || !file || !mod || !(blend >= 0.0f && blend < 60.0f) || !fightIsOn())
                return 0;
            const std::string path = utf8(mod->path / fromUtf8(file));
            // Looking into the file each time would be slow, so what was checked is kept until it changes.
            static std::mutex lock;
            static std::map<std::string, std::pair<fs::file_time_type, std::vector<char>>> seen;
            {
                std::lock_guard guard(lock);
                std::error_code error;
                const auto when = fs::last_write_time(fromUtf8(path.c_str()), error);
                if (error)
                    return 0;
                auto &one = seen[path];
                if (one.second.empty() || one.first != when)
                {
                    one = {when, readAll(path)};
                    if (one.second.size() > kMost || !prepare(one.second, 0))
                    {
                        addLog("[mods] " + mod->name + ": " + file + " is not a good motion file, or is bigger than 1 MB");
                        one.second.assign(16, 0); // no motions in it
                    }
                }
                if (!has(one.second, number))
                    return 0;
            }
            const Wish wish{mod, path, number, blend, loop != 0};
            return onGameThread([=]
            {
                if (!playerOf(player))
                    return 0;
                g_now[player].wish = wish;
                g_now[player].start = 0;
                load(player);
                return 1;
            });
        };
        api.stop_motion = [](int player)
        {
            if (player < 0 || player > 1)
                return 0;
            return onGameThread([=]
            {
                const uint32_t plays = playerOf(player);
                if (g_now[player].busy && !g_now[player].motion) // it has not begun yet
                {
                    if (g_now[player].start)
                        goBack(player);
                    g_now[player] = {};
                    return 1;
                }
                if (!plays || !g_now[player].motion || get<uint32_t>(plays + kMotion) != g_now[player].motion)
                    return 0;
                goBack(player);
                return 1;
            });
        };
    }
}
