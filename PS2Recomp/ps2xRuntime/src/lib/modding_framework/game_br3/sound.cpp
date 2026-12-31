// Sound effects and music. The game puts everything into one row, and that function is the place to start something and to listen.
#include "places.h"

#include "raylib.h"

#include <algorithm>
#include <deque>

namespace br3_mods::game
{
    namespace
    {
        constexpr uint32_t kCommands[] = {0x300, 0x303, 0x100, 0x103, 0x101, 0x102, 0x104}; // in the order of BR3_SOUND_*

        bool before(br3_call &call)
        {
            for (int32_t what = 0; what < 7; ++what)
            {
                if (argument(call, 0) != kCommands[what])
                    continue;
                br3_sound sound{what, static_cast<int16_t>(argument(call, 1)), 0};
                const int32_t number = sound.number;
                runSound(sound);
                if (sound.number != number)
                    setArgument(call, 1, static_cast<uint32_t>(sound.number));
                return !sound.skip;
            }
            return true;
        }

        // ---- Sounds that mods bring. The runner plays them beside the game's ----
        constexpr uint32_t kEffectsVolume = 0x1F4BBA; // in the options, percent
        struct Own
        {
            Mod *mod = nullptr;
            std::filesystem::path file;
            ::Sound sounds[4]{}; // the first has the data
            bool loaded = false, bad = false, loop = false;
            float volume = 1.0f;
            size_t next = 0;
        };
        std::deque<Own> g_own; // number 1 is the first. They stay until the game is closed

        Own *own(int number) { return number >= 1 && number <= static_cast<int>(g_own.size()) ? &g_own[static_cast<size_t>(number) - 1] : nullptr; }

        int loadOwn(const char *file)
        {
            Mod *const mod = current().mod;
            if (!file || !mod || (current().side != Side::Game && current().side != Side::Init))
                return 0;
            const auto path = (mod->path / fromUtf8(file)).lexically_normal();
            const auto inside = path.lexically_relative(mod->path);
            std::error_code error;
            if (inside.empty() || *inside.begin() == ".." || !std::filesystem::is_regular_file(path, error))
            {
                addLog("[mods] " + mod->name + ": there is no sound " + file + " in the mod's folder");
                return 0;
            }
            for (size_t i = 0; i < g_own.size(); ++i)
                if (g_own[i].file == path)
                    return static_cast<int>(i) + 1;
            Own one;
            one.mod = mod, one.file = path;
            g_own.push_back(std::move(one));
            return static_cast<int>(g_own.size());
        }

        void begin(Own &one)
        {
            ::Sound &sound = one.sounds[one.next++ % 4];
            const float all = static_cast<float>(std::clamp<int>(get<int16_t>(kEffectsVolume), 0, 100)) / 100.0f;
            SetSoundVolume(sound, std::clamp(one.volume * all, 0.0f, 1.0f));
            PlaySound(sound);
        }

        int playOwn(int number, float volume, int loop)
        {
            if (!own(number) || own(number)->mod != current().mod || !(volume >= 0.0f))
                return 0;
            return onGameThread([=]
            {
                Own &one = *own(number);
                if (!one.loaded && !one.bad) // only now, because at the start of the mods there are no loudspeakers yet
                {
                    if (!IsAudioDeviceReady())
                        return 0;
                    one.sounds[0] = LoadSound(utf8(one.file).c_str());
                    one.bad = !IsSoundValid(one.sounds[0]);
                    one.loaded = !one.bad;
                    if (one.bad)
                        addLog("[mods] " + one.mod->name + ": " + utf8(one.file.filename()) + " is no sound that can be played (.wav, .ogg, .mp3, .flac)");
                    else
                        for (int i = 1; i < 4; ++i)
                            one.sounds[i] = LoadSoundAlias(one.sounds[0]);
                }
                if (!one.loaded)
                    return 0;
                if (loop)
                    for (const ::Sound &sound : one.sounds)
                        StopSound(sound);
                one.volume = volume, one.loop = loop != 0;
                begin(one);
                return 1;
            });
        }
        int stopOwn(int number)
        {
            if (!own(number) || own(number)->mod != current().mod)
                return 0;
            return onGameThread([number]
            {
                Own &one = *own(number);
                one.loop = false;
                if (one.loaded)
                    for (const ::Sound &sound : one.sounds)
                        StopSound(sound);
                return 1;
            });
        }

        int start(int what, int number)
        {
            if (number < -1 || number > 0x7FFF)
                return 0;
            return onGameThread([=] { return callGuest(kSoundRow, {kCommands[what], static_cast<uint32_t>(number), 0x7F00u, 0u}) ? 1 : 0; });
        }
    }

    void watchSounds()
    {
        for (Own &one : g_own)
        {
            if (!one.loop || !one.loaded)
                continue;
            if (!one.mod->running)
            {
                one.loop = false;
                for (const ::Sound &sound : one.sounds)
                    StopSound(sound);
            }
            else if (std::none_of(std::begin(one.sounds), std::end(one.sounds), [](const ::Sound &sound) { return IsSoundPlaying(sound); }))
                begin(one);
        }
    }

    void installSound()
    {
        if (!addHook(kSoundRow, &before, nullptr))
            addLog("[mods] the function for sounds was not found");
    }

    void fillSound(br3_mod_api &api)
    {
        api.play_sound = [](int number) { return number < 0 ? 0 : start(BR3_SOUND_EFFECT, number); };
        api.stop_sound = [](int number) { return start(BR3_SOUND_EFFECT_STOP, number); };
        api.play_music = [](int number)
        {
            // Like the game itself does it: first the old one ends. There are 23 pieces.
            return number >= 0 && number < 23 && start(BR3_SOUND_MUSIC_STOP, number) ? start(BR3_SOUND_MUSIC, number) : 0;
        };
        api.stop_music = [](int slowly) { return start(slowly ? BR3_SOUND_MUSIC_FADE : BR3_SOUND_MUSIC_STOP, 0); };
        api.load_sound = &loadOwn;
        api.play_own_sound = &playOwn;
        api.stop_own_sound = &stopOwn;
        api.hold_music = [](int hold) { return start(hold ? BR3_SOUND_MUSIC_HOLD : BR3_SOUND_MUSIC_GO_ON, 0); };
    }
}
