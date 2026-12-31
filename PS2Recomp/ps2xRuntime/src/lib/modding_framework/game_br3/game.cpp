// What the loader needs to know about Bloody Roar 3 (USA, SLUS_202.12).
#include "../loader/game.h"
#include "places.h"

#include <mutex>

namespace br3_mods::game
{
    namespace
    {
        uint64_t g_frame = 0;
        std::mutex g_laterLock;
        std::vector<std::function<int()>> g_later;

        bool everyPicture(br3_call &)
        {
            runLater();
            watchFights();
            watchMotions();
            watchSounds();
            watchWidescreen();
            runFrame(g_frame++);
            return true;
        }
    }

    int onGameThread(std::function<int()> what)
    {
        if (current().side == Side::Game)
            return what();
        if (current().side != Side::Window)
            return 0;
        std::lock_guard lock(g_laterLock);
        if (g_later.size() >= 256)
            return 0;
        g_later.push_back(std::move(what));
        return 1;
    }

    void runLater()
    {
        std::vector<std::function<int()>> later;
        {
            std::lock_guard lock(g_laterLock);
            later.swap(g_later);
        }
        for (const auto &one : later)
            one();
    }

    bool isRightGame(const std::string &elfName) { return elfName == "SLUS_202.12"; }

    void fill(br3_mod_api &api)
    {
        fillMemory(api);
        fillFights(api);
        fillFiles(api);
        fillCamera(api);
        fillSound(api);
        fillEffects(api);
        fillPads(api);
        fillHud(api);
        fillMotions(api);
        fillScene(api);
        fillMenus(api);
        fillAdditions(api);
        fillSelect(api);
    }

    void install()
    {
        if (!addHook(kEndOfPicture, &everyPicture, nullptr))
            addLog("[mods] the game's loop was not found");
        installMemory();
        installFights();
        installFiles();
        installCamera();
        installSound();
        installEffects();
        installPads();
        installHud();
        installMotions();
        installScene();
        installMenus();
        installWidescreen();
        installSelect(); // before the added ones, which it asks for
        installAdditions();
    }
}
