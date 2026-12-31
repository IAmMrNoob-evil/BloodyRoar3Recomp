// The functions that mods want to be called: for every picture and for what happens in a fight. The
// lists are filled while the mods start and do not change after that. Drawing is in ui.cpp.
#include "internal.h"

namespace br3_mods
{
    namespace
    {
        template <class Fn>
        struct List
        {
            struct Entry { Fn fn; void *user; Mod *mod; };
            std::vector<Entry> entries;

            static int add(List &list, Fn fn, void *user)
            {
                if (!fn || current().side != Side::Init)
                    return 0;
                list.entries.push_back({fn, user, current().mod});
                return 1;
            }
        };
        List<br3_frame_fn> g_frame;
        List<br3_screen_fn> g_screen;
        List<br3_match_fn> g_match;
        List<br3_hit_fn> g_hit;
        List<br3_damage_fn> g_damage;
        List<br3_file_fn> g_file;
        List<br3_camera_fn> g_camera;
        List<br3_sound_fn> g_sound;
        List<br3_pad_fn> g_pad;
        List<br3_draw_fn> g_picture;
    }

    void runFrame(uint64_t frame)
    {
        for (const auto entry : g_frame.entries)
            runMod(*entry.mod, Side::Game, "on_frame", [entry, frame] { entry.fn(frame, entry.user); });
    }

    // Every mod gets a copy, so that it cannot change what the next one sees. Of a hit only the damage goes on.
    void runScreen(const br3_screen &now, const br3_screen &before)
    {
        for (const auto entry : g_screen.entries)
        {
            br3_screen a = now, b = before;
            br3_screen *const pa = &a, *const pb = &b;
            runMod(*entry.mod, Side::Game, "on_screen", [entry, pa, pb] { entry.fn(pa, pb, entry.user); });
        }
    }

    void runMatch(const br3_match &now, const br3_match &before)
    {
        for (const auto entry : g_match.entries)
        {
            br3_match a = now, b = before;
            br3_match *const pa = &a, *const pb = &b;
            runMod(*entry.mod, Side::Game, "on_match", [entry, pa, pb] { entry.fn(pa, pb, entry.user); });
        }
    }

    void runHit(br3_hit &hit)
    {
        for (const auto entry : g_hit.entries)
        {
            br3_hit copy = hit;
            br3_hit *const to = &copy;
            if (runMod(*entry.mod, Side::Game, "on_hit", [entry, to] { entry.fn(to, entry.user); }))
                hit.damage = copy.damage;
        }
    }

    void runDamage(br3_damage &damage)
    {
        for (const auto entry : g_damage.entries)
        {
            br3_damage copy = damage;
            br3_damage *const to = &copy;
            if (runMod(*entry.mod, Side::Game, "on_damage", [entry, to] { entry.fn(to, entry.user); }))
                damage.damage = copy.damage;
        }
    }

    void runFile(const br3_file &file)
    {
        for (const auto entry : g_file.entries)
        {
            br3_file copy = file;
            const br3_file *const to = &copy;
            runMod(*entry.mod, Side::Game, "on_file", [entry, to] { entry.fn(to, entry.user); });
        }
    }

    bool wantsCamera() { return !g_camera.entries.empty(); }
    bool wantsPads() { return !g_pad.entries.empty(); }

    // These go from one mod to the next, each sees what the one before has made of it.
    void runCamera(br3_camera &camera)
    {
        for (const auto entry : g_camera.entries)
        {
            br3_camera copy = camera;
            br3_camera *const to = &copy;
            if (runMod(*entry.mod, Side::Game, "on_camera", [entry, to] { entry.fn(to, entry.user); }))
                camera = copy;
        }
    }

    void runSound(br3_sound &sound)
    {
        for (const auto entry : g_sound.entries)
        {
            br3_sound copy = sound;
            br3_sound *const to = &copy;
            if (runMod(*entry.mod, Side::Game, "on_sound", [entry, to] { entry.fn(to, entry.user); }))
            {
                sound.number = copy.number;
                sound.skip = sound.skip || copy.skip;
            }
        }
    }

    void runPad(int player, br3_pad &pad)
    {
        for (const auto entry : g_pad.entries)
        {
            br3_pad copy = pad;
            br3_pad *const to = &copy;
            if (runMod(*entry.mod, Side::Game, "on_pad", [entry, player, to] { entry.fn(player, to, entry.user); }))
                pad = copy;
        }
    }

    bool wantsPicture() { return !g_picture.entries.empty(); }
    void runPicture()
    {
        for (const auto entry : g_picture.entries)
            runMod(*entry.mod, Side::Game, "on_picture", [entry] { entry.fn(entry.user); });
    }

    void fillCallbacks(br3_mod_api &api)
    {
        api.on_frame = [](br3_frame_fn fn, void *user) { return g_frame.add(g_frame, fn, user); };
        api.on_screen = [](br3_screen_fn fn, void *user) { return g_screen.add(g_screen, fn, user); };
        api.on_match = [](br3_match_fn fn, void *user) { return g_match.add(g_match, fn, user); };
        api.on_hit = [](br3_hit_fn fn, void *user) { return g_hit.add(g_hit, fn, user); };
        api.on_damage = [](br3_damage_fn fn, void *user) { return g_damage.add(g_damage, fn, user); };
        api.on_file = [](br3_file_fn fn, void *user) { return g_file.add(g_file, fn, user); };
        api.on_camera = [](br3_camera_fn fn, void *user) { return g_camera.add(g_camera, fn, user); };
        api.on_sound = [](br3_sound_fn fn, void *user) { return g_sound.add(g_sound, fn, user); };
        api.on_pad = [](br3_pad_fn fn, void *user) { return g_pad.add(g_pad, fn, user); };
        api.on_picture = [](br3_draw_fn fn, void *user) { return g_picture.add(g_picture, fn, user); };
    }
}
