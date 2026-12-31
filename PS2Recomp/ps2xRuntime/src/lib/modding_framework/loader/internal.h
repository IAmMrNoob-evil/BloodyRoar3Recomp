#pragma once
// Shared by the files of the loader and the game part.
#include "br3_mod_api.h"
#include "ps2_runtime.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>
#if defined(_WIN32)
#include <malloc.h>
#include <excpt.h>
#endif

// A call as hooks see it.
struct br3_call
{
    R5900Context *context;
    uint32_t address;
    uint64_t args[8];
};

namespace br3_mods
{
    struct Mod
    {
        std::string folder, name, version, author, description;
        std::filesystem::path path, dll;
        std::string dirUtf8;
        std::string problem; // under modsLock()
        size_t files = 0;    // in its folder "files"
        std::atomic<bool> enabled{true};
        std::atomic<bool> running{false}; // every callback asks this, so stopping a mod is one store
        void *handle = nullptr;
        br3_mod_shutdown_fn shutdown = nullptr;
        br3_mod_api api{};
    };
    std::vector<std::unique_ptr<Mod>> &all(); // does not change after start()
    PS2Runtime &runtime();
    uint8_t *ram();
    void stopMod(Mod &mod, const std::string &why); // any thread

    // The mod whose code runs on this thread, and on which side.
    enum class Side { None, Init, Game, Window };
    struct Current { Mod *mod = nullptr; Side side = Side::None; };
    Current &current();

    std::string utf8(const std::filesystem::path &path);
    std::filesystem::path fromUtf8(const char *text);

    // Runs a mod's code. False: it crashed. Only plain values in f, because __try allows no destructors here.
    template <class F>
    bool guarded(const F &f)
    {
#if defined(_WIN32)
        bool overflow = false;
        __try
        {
            f();
            return true;
        }
        __except (overflow = _exception_code() == 0xC00000FDul, EXCEPTION_EXECUTE_HANDLER)
        {
            if (overflow)
                _resetstkoflw();
            return false;
        }
#else
        f();
        return true;
#endif
    }

    template <class F>
    bool runMod(Mod &mod, Side side, const char *where, const F &f)
    {
        if (!mod.running.load(std::memory_order_acquire) && side != Side::Init)
            return false;
        const Current before = current();
        current() = {&mod, side};
        const bool ok = guarded(f);
        current() = before;
        if (!ok)
            stopMod(mod, std::string("crashed in ") + where);
        return ok;
    }

    // mod_log.cpp
    void addLog(const std::string &line);
    std::vector<std::string> logLines();
    void openLogFile(const std::filesystem::path &file);

    // callbacks.cpp
    void fillCallbacks(br3_mod_api &api);
    void runFrame(uint64_t frame);
    void runScreen(const br3_screen &now, const br3_screen &before);
    void runMatch(const br3_match &now, const br3_match &before);
    void runHit(br3_hit &hit);          // mods may change the damage
    void runDamage(br3_damage &damage); // this too
    void runFile(const br3_file &file);
    bool wantsCamera();
    bool wantsPads();
    void runCamera(br3_camera &camera);
    void runSound(br3_sound &sound);
    void runPad(int player, br3_pad &pad);
    bool wantsPicture();
    void runPicture();

    // hooks.cpp
    using BeforeCall = bool (*)(br3_call &call); // false: do not run the function
    using AfterCall = void (*)(br3_call &call);
    bool addHook(uint32_t address, BeforeCall before, AfterCall after); // of the framework itself; runs next to the function
    void installHooks();
    void removeHooks();
    size_t hookCount();
    void fillHooks(br3_mod_api &api);
    uint32_t argument(const br3_call &call, int index);
    uint32_t result(const br3_call &call);
    void setResult(br3_call &call, uint32_t value);
    void setArgument(br3_call &call, int index, uint32_t value); // before the function runs
    // Game thread; at the next safe moment. number is the first value that is not a whole number. done gets the result.
    bool callGuest(uint32_t address, std::initializer_list<uint32_t> values, float number = 0.0f, std::function<void(uint32_t)> done = {});
}
