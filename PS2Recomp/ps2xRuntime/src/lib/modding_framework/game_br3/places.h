#pragma once
// Where Bloody Roar 3 (USA, SLUS_202.12) keeps things, and small helpers. documentation/game explains them.
#include "../loader/internal.h"

#include <cstring>
#include <functional>
#include <utility>

namespace br3_mods::game
{
    // The program
    constexpr uint32_t kScreen = 0x1F4218;      // 1 byte
    constexpr uint32_t kPause = 0x1F4058;       // 0 runs, 1 stands still for a moment after a hit, 0xF and others a menu
    constexpr uint32_t kGoingOn = 0x1F5292;     // 3 is a fight
    constexpr uint32_t kKind = 0x1F5294;
    constexpr uint32_t kStage = 0x1F52B8;
    constexpr uint32_t kRoundsToWin = 0x1F52C2;
    constexpr uint32_t kRound = 0x1F54F4;       // address of the round
    constexpr uint32_t kFighters = 0x1F54F8;    // addresses of both
    constexpr uint32_t kStore = 0x1F4E78;       // the memory that the game shares out
    constexpr uint32_t kExtraMode = 0x20D5F0;
    constexpr uint32_t kReplay = 0x20EF68;      // 3 plays, 4 is at the end
    // Functions
    constexpr uint32_t kEndOfPicture = 0x11E788; // the game calls it once for every picture
    constexpr uint32_t kHit = 0x13AAB4;          // (attacker, defender, ...), gives 2 guarded, 3 hit
    constexpr uint32_t kLifeOfPicture = 0x13D86C; // (fighter), takes the new damage off his life, for every picture
    constexpr uint32_t kFileLoad = 0x119BF0;     // (name, to)
    constexpr uint32_t kFileIsThere = 0x11A3C0;  // (name), 0 is yes
    constexpr uint32_t kFileSize = 0x11A4DC;     // (name), whole pieces of the disc
    constexpr uint32_t kFileExactSize = 0x11A68C; // (name)
    constexpr uint32_t kCameraToView = 0x1429BC;  // (camera, view)
    constexpr uint32_t kCameraShake = 0x142BBC;   // (strength, kind)
    constexpr uint32_t kSetAngle = 0x11E1B8;      // (angle)
    constexpr uint32_t kSoundRow = 0x1C5128;      // (command, number, -, pictures to wait)
    constexpr uint32_t kMessage = 0x124D98;       // (message, how many may answer)
    constexpr uint32_t kMemorySetUp = 0x1233B0;   // (store, ...)
    constexpr uint32_t kMemoryAllBack = 0x1234E8; // (store)
    constexpr uint32_t kMemoryGet = 0x123544;     // (store, size)
    constexpr uint32_t kMotionByNumber = 0x177510; // (seconds of blending; player, number)
    constexpr uint32_t kMotionFromFile = 0x177C68; // (seconds of blending; player, file, number)
    constexpr uint32_t kReadPad = 0x11EB58;       // (number, slot, pad)

    template <class T>
    T get(uint32_t address)
    {
        T value{};
        address &= 0x1FFFFFFFu;
        if (address <= PS2_RAM_SIZE - sizeof(T))
            std::memcpy(&value, ram() + address, sizeof(T));
        return value;
    }

    template <class T>
    void put(uint32_t address, T value)
    {
        address &= 0x1FFFFFFFu;
        if (address <= PS2_RAM_SIZE - sizeof(T))
            std::memcpy(ram() + address, &value, sizeof(T));
    }

    // fights.cpp
    void fillFights(br3_mod_api &api);
    void installFights();
    void watchFights(); // every picture: tells mods what has changed
    bool fightIsOn();                   // there are two fighters
    uint32_t fighterAddress(int player); // 0 if there is none
    // files.cpp
    void fillFiles(br3_mod_api &api);
    void installFiles();
    int copyGameFiles(const char *from, const char *to);
    void replaceFromFolder(Mod &mod, const std::string &name, const std::filesystem::path &file);
    uint32_t readGameFile(const char *name, void *to, uint32_t size); // as on the disc, gives its size
    // memory.cpp
    void fillMemory(br3_mod_api &api);
    void installMemory();
    uint32_t memorySize(); // of the game, in bytes
    // camera.cpp, sound.cpp, effects.cpp, pads.cpp, hud.cpp
    void fillCamera(br3_mod_api &api);
    void installCamera();
    void fillSound(br3_mod_api &api);
    void installSound();
    void watchSounds(); // every picture
    void fillEffects(br3_mod_api &api);
    void installEffects();
    void fillPads(br3_mod_api &api);
    void installPads();
    void fillHud(br3_mod_api &api);
    void installHud();
    // motions.cpp
    void fillMotions(br3_mod_api &api);
    void installMotions();
    void watchMotions(); // every picture
    // images.cpp: pictures and models that mods bring
    struct Image
    {
        int width = 0, height = 0;    // powers of two
        std::vector<uint8_t> pixels{}; // red, green, blue, opacity with 0x80 as full
        uint32_t page = 0;            // where it is in the video memory, 0: it is not there
        uint64_t used = 0;
    };
    int addImage(Image image);
    int loadImage(const std::filesystem::path &file, std::string &problem); // 0: problem says why
    Image *image(int number);
    struct Point
    {
        float place[3]{}, normal[3]{}, texture[2]{};
    };
    struct ModelPart
    {
        int image = 0;
        uint32_t color = 0xFFFFFFFFu;
        std::vector<Point> points{}; // three for a triangle
    };
    using Shape = std::vector<ModelPart>;
    std::shared_ptr<const Shape> loadShape(const std::filesystem::path &file, std::string &problem);
    // scene.cpp
    void fillScene(br3_mod_api &api);
    void installScene();
    void drawBox(float x, float y, float wide, float high, uint32_t color); // these two only while a picture is being drawn
    float writeText(float x, float y, const char *what, uint32_t color, float size, int align);
    // menus.cpp
    void fillMenus(br3_mod_api &api);
    // widescreen.cpp
    void installWidescreen();
    void watchWidescreen(); // for every picture

    void installMenus();
    bool menusToDraw();
    uint32_t mainMenuPad(int player, uint32_t held); // gives the buttons that are left for the game
    void drawMenus();
    // additions.cpp
    void fillAdditions(br3_mod_api &api);
    void installAdditions();
    size_t addFolders(Mod &mod); // its stages, costumes and fighters without code
    uint32_t selectionPad(int player, uint32_t held); // gives the buttons that are left for the game
    bool selectionToDraw();
    void drawSelection();
    int baseOfAdded(int fighter);              // the game's one that he is a copy of, 0: there is none with this number
    int addedNumber(int player);               // of an added fighter in the fight, or 0
    // select.cpp
    void fillSelect(br3_mod_api &api);
    void installSelect();
    bool namesToDraw();
    void drawNames();
    const char *addedName(int player); // of a fighter that a mod has added, or null

    template <class T>
    void copyOut(const T &from, T *to, uint32_t size)
    {
        if (!to)
            return;
        std::memset(to, 0, size);
        std::memcpy(to, &from, size < sizeof(T) ? size : sizeof(T)); // a mod may know an older or newer struct
    }

    // Does it now on the game's thread, or before its next picture when it was asked for on the window's. Gives 0 elsewhere.
    int onGameThread(std::function<int()> what);
    void runLater();
}
