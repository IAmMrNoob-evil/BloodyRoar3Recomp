// Finds the mods, starts them and ends them.
#include "mods.h"
#include "internal.h"
#include "game.h"
#include "ui.h"
#include "runtime/ps2_call_watch.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace br3_mods
{
    namespace
    {
        PS2Runtime *g_runtime = nullptr;
        std::vector<std::unique_ptr<Mod>> g_mods;
        std::mutex g_lock;
        fs::path g_folder;
        std::string g_gameId;
        constexpr const char *kStates = "mods.ini";

        std::map<std::string, std::string> readIni(const fs::path &file)
        {
            std::map<std::string, std::string> out;
            std::ifstream in(file);
            const auto trim = [](std::string text)
            {
                const char *const blank = " \t\r\n";
                const size_t a = text.find_first_not_of(blank);
                return a == std::string::npos ? std::string() : text.substr(a, text.find_last_not_of(blank) - a + 1);
            };
            for (std::string line; std::getline(in, line);)
            {
                if (line.rfind("\xEF\xBB\xBF", 0) == 0)
                    line.erase(0, 3);
                const size_t equals = line.find('=');
                if (equals != std::string::npos && line[0] != '#' && line[0] != ';')
                    out[trim(line.substr(0, equals))] = trim(line.substr(equals + 1));
            }
            return out;
        }

        void scan()
        {
            std::error_code error;
            const auto states = readIni(g_folder / kStates);
            std::vector<fs::path> folders;
            for (fs::directory_iterator it(g_folder, error), end; !error && it != end; it.increment(error))
                if (it->is_directory(error))
                    folders.push_back(it->path());
            std::sort(folders.begin(), folders.end());
            for (const fs::path &folder : folders)
            {
                auto mod = std::make_unique<Mod>();
                auto ini = readIni(folder / "mod.ini");
                mod->path = folder;
                mod->folder = utf8(folder.filename());
                mod->name = ini["name"].empty() ? mod->folder : ini["name"];
                mod->version = ini["version"];
                mod->author = ini["author"];
                mod->description = ini["description"];
                if (const auto state = states.find(mod->folder); state != states.end())
                    mod->enabled = state->second != "0";
                if (!ini["dll"].empty())
                    mod->dll = folder / fromUtf8(ini["dll"].c_str());
                else
                    for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
                        if (it->path().extension() == ".dll")
                        {
                            mod->dll = it->path();
                            break;
                        }
                mod->files = game::addFolder(*mod);
                if (mod->dll.empty() && !mod->files)
                    mod->problem = "there is no .dll and no file for the game in its folder";
                mod->dirUtf8 = utf8(folder / "");
                g_mods.push_back(std::move(mod));
            }
        }

        void apiLog(const char *text)
        {
            const Mod *const mod = current().mod;
            addLog("[" + (mod ? mod->name : std::string("a mod")) + "] " + (text ? text : ""));
        }

        // 0x80000000 and up are the same memory for the PS2.
        bool inRam(uint32_t &address, uint32_t size)
        {
            address &= 0x1FFFFFFFu;
            return address < PS2_RAM_SIZE && size <= PS2_RAM_SIZE - address;
        }

        int apiRead(uint32_t address, void *to, uint32_t size)
        {
            if (!to || !inRam(address, size))
                return 0;
            std::memcpy(to, ram() + address, size);
            return 1;
        }

        int apiWrite(uint32_t address, const void *from, uint32_t size)
        {
            if (!from || !inRam(address, size))
                return 0;
            std::memcpy(ram() + address, from, size);
            return 1;
        }

        void fail(Mod &mod, const std::string &why)
        {
            {
                std::lock_guard lock(g_lock);
                mod.problem = why;
            }
            addLog("[mods] " + mod.name + ": " + why);
        }

        void startOne(Mod &mod)
        {
#if defined(_WIN32)
            HMODULE handle = LoadLibraryExW(mod.dll.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (!handle)
                return fail(mod, "could not load " + utf8(mod.dll.filename()) + ", Windows error " + std::to_string(GetLastError()));
            mod.handle = handle;
            const auto init = reinterpret_cast<br3_mod_init_fn>(GetProcAddress(handle, "br3_mod_init"));
            mod.shutdown = reinterpret_cast<br3_mod_shutdown_fn>(GetProcAddress(handle, "br3_mod_shutdown"));
#else
            const br3_mod_init_fn init = nullptr;
#endif
            if (!init)
                return fail(mod, "its .dll has no br3_mod_init");
            br3_mod_api &api = mod.api;
            api.size = sizeof(api);
            api.version = BR3_MOD_API_VERSION;
            api.game_id = g_gameId.c_str();
            api.mod_dir = mod.dirUtf8.c_str();
            api.log = &apiLog;
            api.ram = ram();
            api.ram_size = PS2_CONSOLE_RAM_SIZE; // memory.cpp changes it when a mod asks for more
            api.read = &apiRead;
            api.write = &apiWrite;
            fillHooks(api);
            fillCallbacks(api);
            fillUi(api);
            game::fill(api);
            int answer = 0;
            int *const to = &answer;
            const br3_mod_api *const table = &api;
            if (!runMod(mod, Side::Init, "br3_mod_init", [init, table, to] { *to = init(table); }))
                return;
            if (!answer)
                return fail(mod, "chose not to start");
            mod.running = true;
            addLog("[mods] started " + mod.name + (mod.version.empty() ? "" : " " + mod.version));
        }

        void stopAll() // after the game thread has ended
        {
            for (auto it = g_mods.rbegin(); it != g_mods.rend(); ++it)
            {
                Mod &mod = **it;
                const br3_mod_shutdown_fn shutdown = mod.shutdown;
                if (mod.running && shutdown)
                    runMod(mod, Side::Window, "br3_mod_shutdown", [shutdown] { shutdown(); });
                mod.running = false;
            }
            removeHooks();
        }
    }

    std::vector<std::unique_ptr<Mod>> &all() { return g_mods; }
    PS2Runtime &runtime() { return *g_runtime; }
    uint8_t *ram() { return g_runtime->memory().getRDRAM(); }
    std::mutex &modsLock() { return g_lock; }
    fs::path modsFolder() { return g_folder; }

    Current &current()
    {
        thread_local Current now;
        return now;
    }

    std::string utf8(const fs::path &path)
    {
        const std::u8string text = path.u8string();
        return {reinterpret_cast<const char *>(text.data()), text.size()};
    }

    fs::path fromUtf8(const char *text) { return fs::path(reinterpret_cast<const char8_t *>(text)); }

    void stopMod(Mod &mod, const std::string &why)
    {
        mod.running = false;
        fail(mod, "stopped: " + why);
    }

    void saveEnabled()
    {
        std::ofstream out(g_folder / kStates, std::ios::trunc);
        out << "# 1 = on, 0 = off. F2, Mods changes it.\n";
        for (const auto &mod : g_mods)
            out << mod->folder << "=" << (mod->enabled ? 1 : 0) << "\n";
    }

    void start(PS2Runtime &runtime)
    {
        g_runtime = &runtime;
        const auto &paths = PS2Runtime::getIoPaths();
        // BR3_MODS_DIR=<folder> uses other mods, for tests.
        const char *const other = std::getenv("BR3_MODS_DIR");
        g_folder = other && *other ? fs::path(other) : paths.elfDirectory.parent_path() / "mods";
        g_gameId = paths.elfPath.filename().string();
        std::error_code error;
        if (!game::isRightGame(g_gameId) || !fs::is_directory(g_folder, error))
            return;
        scan();
        if (g_mods.empty())
            return;
        openLogFile(g_folder / "mods.log");
        size_t running = 0, files = 0;
        for (const auto &mod : g_mods)
        {
            if (mod->enabled && !mod->dll.empty())
                startOne(*mod);
            else if (mod->enabled && mod->files)
            {
                mod->running = true;
                addLog("[mods] started " + mod->name + (mod->version.empty() ? "" : " " + mod->version));
            }
            running += mod->running;
            files += mod->files;
        }
        if (running || files) // a mod with only files can be switched on later
        {
            game::install();
            installHooks();
        }
        ps2_call_watch::onStopped = &stopAll;
        addLog("[mods] " + std::to_string(running) + " of " + std::to_string(g_mods.size()) + " mods have started, " +
               std::to_string(hookCount()) + " functions of the game hooked");
    }
}
