// Stages, costumes and fighters that mods add.
//
// All of them are copies of one of the game's with some files changed. The game makes the names of its files out of numbers, and there is
// room behind its own: stages from 10 on, costumes from 3 to 9. A fighter runs with the number of the one he is a copy of, because
// much goes by tables that end at 14; only the names of his files are other ones ("chr/015/...", "se/chr/01500.cfg").
//
// On the select screens R2 opens a list with everything that was added.
#include "places.h"

#include <algorithm>
#include <fstream>
#include <map>

namespace fs = std::filesystem;

namespace br3_mods::game
{
    // What the names of its files begin with: of the game's one, and of the added one.
    static std::vector<std::pair<std::string, std::string>> prefixesOf(int kind, int number, int base, int fighter);

    namespace
    {
        constexpr uint32_t kPlayers = 0x1F5394, kPlayerSize = 0x58; // +6 is 2 when a person plays, +0xA fighter, +0xC costume
        constexpr uint32_t kMakeFighters = 0x12AEDC;
        constexpr uint32_t kMakePlayer = 0x136AD4;   // (player, ...)
        constexpr uint32_t kMakeComputer = 0x136B78; // (0 or 1, control, fighter, costume, ...)
        constexpr uint32_t kComputerScript = 0x1398B0; // (fighter)
        constexpr uint32_t kScriptFiles = 0x14F68C;  // the group of script commands for files: (script, thread, command)
        constexpr uint32_t kMakeName = 0x1C0B78;     // (to, kind, number, ...). Kind 1 and 3 are fighters
        constexpr uint32_t kSelectScreen = 0x12B8AC, kVersusScreen = 0x1AF68C; // it has nine pictures of stages
        constexpr const char *kFolders[]{"", "ali", "bak", "bus", "gad", "jen", "lon", "mar", "ron", "shu", "stu", "uli", "yug", "mba", "ura"};
        constexpr uint32_t kFighterList = 0x1F54F8;
        constexpr const char *kNames[]{"", "ALICE", "BAKURYU", "BUSUZIMA", "GADO", "JENNY", "LONG", "SHINA", "SHENLONG", "XION", "STUN", "URIKO", "YUGO", "KOHRYU", "URANUS"};
        constexpr int kLastFighter = 14, kStages = 9, kLastCostume = 9, kGameCostumes = 3;
        constexpr uint32_t kLoadSounds = 0x1C467C, kLoadSoundFiles = 0x1C8B8C; // (set, place), (place, name, name)
        constexpr uint32_t kSetsThere = 0x2113E0;                              // number of the set in each place
        enum Kind { Stage, Costume, Fighter };

        struct Added
        {
            Kind kind = Stage;
            int number = 0, base = 0, fighter = 0; // fighter: whose costume it is
            std::string name;
            Mod *mod = nullptr;
            bool listed = true; // on the select screens
            int costume = -1;   // of a slot: always this one
        };
        std::vector<std::unique_ptr<Added>> g_added; // does not change after the mods have started

        // Game thread, all of it.
        struct Player
        {
            const Added *one = nullptr; // fighter or costume, until the next select screen
            bool open = false;
            size_t line = 0;
            uint32_t before = 0; // buttons
        };
        Player g_players[2];
        const Added *g_stage = nullptr;
        const Added *g_fighting[2]{}; // fighters of ours in the fight that is there
        int g_side = -1;              // whose files the game asks for just now
        bool g_selecting = false;

        std::string number3(int number) { return (number < 10 ? "00" : number < 100 ? "0" : "") + std::to_string(number); }

        int add(Kind kind, const std::string &name, int base, int fighter)
        {
            const bool good = kind == Stage ? base >= 1 && base <= kStages : kind == Fighter ? base >= 1 && base <= kLastFighter
                                                                                             : fighter >= 1 && fighter <= kLastFighter && base >= 0 && base < kGameCostumes;
            if (!good || name.empty())
                return 0;
            int number = kind == Stage ? kStages + 1 : kind == Fighter ? kLastFighter + 1 : kGameCostumes;
            for (const auto &one : g_added)
                if (one->kind == kind && one->fighter == fighter)
                    number = std::max(number, one->number + 1);
            if (number > (kind == Costume ? kLastCostume : 99))
                return 0;
            std::string upper = name.substr(0, 24);
            for (char &c : upper)
                c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
            g_added.push_back(std::make_unique<Added>(Added{kind, number, base, fighter, upper, current().mod}));
            for (const auto &[from, to] : prefixesOf(kind, number, base, fighter))
                copyGameFiles(from.c_str(), to.c_str());
            return number;
        }

        const Added *find(Kind kind, int number)
        {
            for (const auto &one : g_added)
                if (one->kind == kind && one->number == number && one->mod->running)
                    return one.get();
            return nullptr;
        }

        std::vector<const Added *> choices()
        {
            std::vector<const Added *> out;
            for (const auto &one : g_added)
                if (one->mod->running && one->listed)
                    out.push_back(one.get());
            return out;
        }

        uint32_t playerAt(int player) { return kPlayers + kPlayerSize * static_cast<uint32_t>(player); }
        bool isPerson(int player) { return get<uint16_t>(playerAt(player) + 6) == 2; }

        // ---- When a fight is made ----
        bool beforeFighters(br3_call &)
        {
            g_fighting[0] = g_fighting[1] = nullptr;
            if (g_stage && g_stage->mod->running)
                put<int16_t>(kStage, static_cast<int16_t>(g_stage->number));
            g_stage = nullptr;
            for (int i = 0; i < 2; ++i)
            {
                Player &player = g_players[i];
                const uint32_t at = playerAt(i);
                const int fighter = get<int16_t>(at + 0xA);
                if (const Added *const one = fighter > kLastFighter ? find(Fighter, fighter) : nullptr) // a mod's code asked for him
                    player.one = one;
                if (!isPerson(i))
                    continue;
                if (player.one && player.one->mod->running)
                {
                    const bool costume = player.one->kind == Costume;
                    put<int16_t>(at + 0xA, static_cast<int16_t>(costume ? player.one->fighter : player.one->base));
                    if (costume)
                        put<int16_t>(at + 0xC, static_cast<int16_t>(player.one->number));
                    else
                    {
                        g_fighting[i] = player.one;
                        if (player.one->costume >= 0)
                            put<int16_t>(at + 0xC, static_cast<int16_t>(player.one->costume));
                    }
                }
                else if (fighter > kLastFighter)
                    put<int16_t>(at + 0xA, 1);
            }
            return true;
        }

        bool beforePlayer(br3_call &call)
        {
            g_side = (argument(call, 0) & 0x1FFFFFFFu) == playerAt(1) ? 1 : 0;
            return true;
        }
        bool beforeComputer(br3_call &call)
        {
            g_side = argument(call, 0) & 1u;
            const int fighter = static_cast<int>(argument(call, 2));
            if (fighter > kLastFighter)
            {
                g_fighting[g_side] = find(Fighter, fighter);
                setArgument(call, 2, g_fighting[g_side] ? static_cast<uint32_t>(g_fighting[g_side]->base) : 1u);
                if (g_fighting[g_side] && g_fighting[g_side]->costume >= 0)
                    setArgument(call, 3, static_cast<uint32_t>(g_fighting[g_side]->costume));
            }
            return true;
        }
        int sideOf(uint32_t fighter)
        {
            for (int i = 0; i < 2; ++i)
                if (fighter && (fighter & 0x1FFFFFFFu) == (get<uint32_t>(kFighterList + 4 * static_cast<uint32_t>(i)) & 0x1FFFFFFFu))
                    return i;
            return -1;
        }
        bool beforeComputerScript(br3_call &call)
        {
            g_side = sideOf(argument(call, 0));
            return true;
        }
        bool beforeScriptFiles(br3_call &call)
        {
            g_side = sideOf((argument(call, 1) & 0x1FFFFFFFu) + 0x3C0u); // a fighter lies behind the first thread of his script
            return true;
        }
        void done(br3_call &) { g_side = -1; }

        bool g_opened = false;
        void afterSelect(br3_call &) { g_opened = true; }

        void afterName(br3_call &call)
        {
            const uint32_t kind = argument(call, 1);
            const Added *const one = g_side >= 0 ? g_fighting[g_side] : nullptr;
            if (!one || (kind != 1 && kind != 3) || static_cast<int>(argument(call, 2)) != one->base)
                return;
            const std::string folder = number3(one->number); // CHR/YUG/0000
            for (uint32_t i = 0; i < 3; ++i)
                put<char>(argument(call, 0) + 4 + i, folder[i]);
        }

        // The sounds of a fighter have a place for each side, 2 and 3. The game does not load a set again that is there already, and it cannot
        // know that ours is another one.
        bool beforeSounds(br3_call &call)
        {
            static int there[2]{};
            const uint32_t place = argument(call, 1);
            if (place != 2 && place != 3)
                return true;
            const int side = static_cast<int>(place) - 2, is = g_fighting[side] ? g_fighting[side]->number : 0;
            if (std::exchange(there[side], is) != is)
                put<int32_t>(kSetsThere + 4 * place, -1);
            return true;
        }
        bool beforeSoundFiles(br3_call &call) // (place, "SE\\CHR\\YUG00.CFG", "SE\\CHR\\YUG00.WFP")
        {
            const uint32_t place = argument(call, 0);
            const Added *const one = place == 2 || place == 3 ? g_fighting[place - 2] : nullptr;
            if (!one)
                return true;
            const std::string folder = number3(one->number);
            for (int i = 1; i <= 2; ++i)
                if (const uint32_t name = argument(call, i); (get<uint8_t>(name + 3) | 0x20) == 'c' && (get<uint8_t>(name + 5) | 0x20) == 'r') // not the common ones
                    for (uint32_t k = 0; k < 3; ++k)
                        put<char>(name + 7 + k, folder[k]);
            return true;
        }

        int g_realStage = 0;
        bool beforeVersus(br3_call &)
        {
            g_realStage = get<int16_t>(kStage);
            const Added *const one = find(Stage, g_realStage);
            if (one)
                put<int16_t>(kStage, static_cast<int16_t>(one->base));
            else
                g_realStage = 0;
            return true;
        }
        void afterVersus(br3_call &)
        {
            if (g_realStage)
                put<int16_t>(kStage, static_cast<int16_t>(g_realStage));
        }

        // ---- Folders without code ----
        std::map<std::string, std::string> readIni(const fs::path &file)
        {
            std::map<std::string, std::string> out;
            std::ifstream in(file);
            const auto trim = [](const std::string &text)
            {
                const size_t a = text.find_first_not_of(" \t\r\xEF\xBB\xBF");
                return a == std::string::npos ? std::string() : text.substr(a, text.find_last_not_of(" \t\r") - a + 1);
            };
            for (std::string line; std::getline(in, line);)
                if (const size_t equals = line.find('='); equals != std::string::npos)
                    out[trim(line.substr(0, equals))] = trim(line.substr(equals + 1));
            return out;
        }

        int fighterCalled(std::string name)
        {
            for (char &c : name)
                c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
            for (int i = 1; i <= kLastFighter; ++i)
                if (name == kNames[i] || name == std::to_string(i))
                    return i;
            return 0;
        }
    }

    static std::vector<std::pair<std::string, std::string>> prefixesOf(int kind, int number, int base, int fighter)
    {
        if (kind == Stage)
            return {{"stg/" + number3(base) + "/", "stg/" + number3(number) + "/"}, {"se/stg/stg" + number3(base).substr(1), "se/stg/stg" + number3(number).substr(1)}};
        if (kind == Fighter)
            return {{std::string("chr/") + kFolders[base] + "/", "chr/" + number3(number) + "/"}, {std::string("se/chr/") + kFolders[base], "se/chr/" + number3(number)}};
        const std::string folder = std::string("chr/") + kFolders[fighter] + "/0";
        return {{folder + std::to_string(base), folder + std::to_string(number)}};
    }

    size_t addFolders(Mod &mod)
    {
        size_t count = 0;
        const Current before = current();
        current() = {&mod, Side::Init};
        constexpr struct { const char *folder, *ini; Kind kind; } kinds[]{{"stages", "stage.ini", Stage}, {"costumes", "costume.ini", Costume}, {"fighters", "fighter.ini", Fighter}};
        for (const auto &kind : kinds)
        {
            std::error_code error;
            std::vector<fs::path> folders;
            for (fs::directory_iterator it(mod.path / kind.folder, error), end; !error && it != end; it.increment(error))
                if (fs::exists(it->path() / kind.ini, error))
                    folders.push_back(it->path());
            std::sort(folders.begin(), folders.end());
            for (const fs::path &folder : folders)
            {
                auto ini = readIni(folder / kind.ini);
                const std::string name = ini["name"].empty() ? utf8(folder.filename()) : ini["name"];
                const int fighter = kind.kind == Costume ? fighterCalled(ini["fighter"]) : 0;
                const int base = kind.kind == Fighter ? fighterCalled(ini["base"]) : std::atoi(ini["base"].c_str());
                const int number = add(kind.kind, name, base, fighter);
                if (!number)
                {
                    addLog("[mods] " + mod.name + ": " + utf8(folder.filename()) + "/" + kind.ini + " needs " + (kind.kind == Stage ? "base = 1 to 9" : kind.kind == Fighter ? "base = a fighter's name" : "fighter = a fighter's name, and base = 0 to 2. At most 7 for each fighter"));
                    continue;
                }
                ++count;
                if (const int health = std::atoi(ini["health"].c_str()); kind.kind == Fighter && health > 0)
                    mod.api.fighter_health(number, health);
                const auto prefixes = prefixesOf(kind.kind, number, base, fighter);
                for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
                    if (it->is_regular_file(error) && it->path().extension() != ".ini" && it->path().extension() != ".txt")
                    {
                        const bool sound = prefixes.size() > 1 && (it->path().extension() == ".cfg" || it->path().extension() == ".wfp");
                        replaceFromFolder(mod, prefixes[sound].second + utf8(it->path().filename()), it->path()); // "00.cfg" and "00.wfp" are his sounds
                    }
            }
        }
        current() = before;
        return count;
    }

    // ---- The list on the select screens ----
    uint32_t selectionPad(int player, uint32_t held)
    {
        Player &one = g_players[player];
        const uint32_t pressed = held & ~one.before;
        one.before = held;
        const auto all = g_selecting && isPerson(player) ? choices() : std::vector<const Added *>();
        if (all.empty())
        {
            one.open = false;
            return held;
        }
        if (!one.open)
        {
            if (!(pressed & 2u)) // R2. SELECT quits there, L1 takes anybody
                return held;
            one.open = true;
            one.line = 0;
            return 0;
        }
        const size_t lines = all.size() + 1;
        one.line = std::min(one.line, lines - 1);
        if (pressed & 0x5000u) // up, down
        {
            one.line = (one.line + (pressed & 0x4000u ? 1 : lines - 1)) % lines;
            callGuest(kSoundRow, {0x300, 1, 0x7F00, 0});
        }
        if (pressed & 0x840u)
        {
            const Added *const chosen = one.line ? all[one.line - 1] : nullptr;
            if (!chosen)
                one.one = nullptr, g_stage = nullptr;
            else if (chosen->kind == Stage)
                g_stage = chosen;
            else
                one.one = chosen;
            one.open = false;
            callGuest(kSoundRow, {0x300, 9, 0x7F00, 0});
        }
        else if (pressed & 0x32u) // triangle, circle, R2
            one.open = false;
        return 0;
    }

    bool selectionToDraw()
    {
        const int now = get<int16_t>(kGoingOn);
        if (get<uint8_t>(kScreen) != BR3_SCREEN_GAME || (now != 4 && now != 6) || fightIsOn())
            g_opened = false; // 4 is also "NEW CHALLENGER!"
        const bool selecting = !g_added.empty() && g_opened;
        if (selecting && !g_selecting)
        {
            for (int i = 0; i < 2; ++i)
                if (g_players[i].open = false; !(get<uint32_t>(playerAt(i)) & 0x40u)) // else he has chosen already, and only the other one is new
                    g_players[i].one = nullptr;
            g_stage = nullptr;
        }
        return g_selecting = selecting;
    }

    void drawSelection()
    {
        if (!g_selecting)
            return;
        const auto all = choices();
        if (all.empty())
            return;
        const auto nameOf = [](const Added &one) { return one.kind == Costume ? std::string(kNames[one.fighter]) + ": " + one.name : one.kind == Stage ? "STAGE: " + one.name : one.name; };
        constexpr uint32_t kPlain = BR3_RGBA(255, 255, 255, 255), kBright = BR3_RGBA(255, 255, 64, 255);
        constexpr size_t kShown = 10;
        for (int i = 0; i < 2; ++i)
        {
            if (!isPerson(i))
                continue;
            const Player &player = g_players[i];
            const float x = i ? 325.0f : 20.0f;
            if (!player.open)
            {
                const std::string text = player.one ? nameOf(*player.one) : g_stage ? nameOf(*g_stage) : "R2: MORE";
                writeText(i ? 620.0f : 20.0f, 426, text.c_str(), player.one || g_stage ? kBright : kPlain, 14, i ? 2 : 0);
                continue;
            }
            const size_t lines = all.size() + 1, first = player.line >= kShown ? player.line - kShown + 1 : 0, last = std::min(lines, first + kShown);
            drawBox(x, 130, 295, 20 + 20 * static_cast<float>(last - first), BR3_RGBA(0, 0, 0, 200));
            for (size_t line = first; line < last; ++line)
                writeText(x + 10, 140 + 20 * static_cast<float>(line - first), line ? nameOf(*all[line - 1]).c_str() : "NOTHING ADDED", line == player.line ? kBright : kPlain, 16, 0);
        }
    }

    int baseOfAdded(int fighter)
    {
        for (const auto &one : g_added) // also before its mod has started
            if (one->kind == Fighter && one->number == fighter)
                return one->base;
        return 0;
    }
    int addedNumber(int player) { return player >= 0 && player < 2 && g_fighting[player] ? g_fighting[player]->number : 0; }

    const char *addedName(int player) { return player >= 0 && player < 2 && g_fighting[player] ? g_fighting[player]->name.c_str() : nullptr; }

    void fillAdditions(br3_mod_api &api)
    {
        api.add_stage = [](const char *name, int base) { return current().side == Side::Init ? add(Stage, name ? name : "", base, 0) : 0; };
        api.add_costume = [](const char *name, int fighter, int base) { return current().side == Side::Init ? add(Costume, name ? name : "", base, fighter) : 0; };
        api.add_fighter = [](const char *name, int base) { return current().side == Side::Init ? add(Fighter, name ? name : "", base, 0) : 0; };
        api.slot_add = [](const char *name, int base, int costume)
        {
            const int number = current().side == Side::Init && costume >= -1 && costume <= kLastCostume ? add(Fighter, name ? name : "", base, 0) : 0;
            if (number)
                g_added.back()->listed = false, g_added.back()->costume = costume;
            return number;
        };
        api.added_fighter = [](int player) { return player >= 0 && player < 2 && g_fighting[player] ? g_fighting[player]->number : 0; };
    }

    void installAdditions()
    {
        if (g_added.empty())
            return;
        if (!addHook(kMakeFighters, &beforeFighters, nullptr) || !addHook(kMakePlayer, &beforePlayer, &done) || !addHook(kMakeComputer, &beforeComputer, &done) ||
            !addHook(kComputerScript, &beforeComputerScript, &done) || !addHook(kScriptFiles, &beforeScriptFiles, &done) || !addHook(kMakeName, nullptr, &afterName) ||
            !addHook(kVersusScreen, &beforeVersus, &afterVersus) || !addHook(kSelectScreen, nullptr, &afterSelect) ||
            !addHook(kLoadSounds, &beforeSounds, nullptr) || !addHook(kLoadSoundFiles, &beforeSoundFiles, nullptr))
            addLog("[mods] the functions for added fighters and stages were not found");
    }
}
