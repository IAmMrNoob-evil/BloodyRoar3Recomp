// The game's menus: more lines, menus of their own behind them, and changes of the lines that are there.
//
// There are two kinds. The pause menus are written with letters, line by line, by a function that gets the line's number: there everything can
// be changed. The ones on the title screen are choice fields made of finished pictures: a line can be hidden, get another name or do something
// else, but it keeps its place. What mods add there is in a list that R2 opens and on the page MOD OPTIONS. Pages of mods are drawn here.
#include "places.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>

namespace br3_mods::game
{
    namespace
    {
        constexpr uint32_t kRectangle = 0x114EB8;  // (how, place, size, color), place and size have two numbers each
        constexpr uint32_t kText = 0x1AE8E0;       // (two sizes; text, x, y, color, font)
        constexpr uint32_t kMove = 0x124284;       // (menu): moves the cursor of a text menu
        constexpr uint32_t kOpen = 0x1F405A;       // above 0 while a pause menu is open, below 0 while it closes
        constexpr uint32_t kChosenNow = 0x1F405C;
        constexpr uint32_t kConfirm = 0x840;       // cross and START
        constexpr uint32_t kUp = 0x1000, kRight = 0x2000, kDown = 0x4000, kLeft = 0x8000;
        enum : uint32_t { kBusy = 0x02, kCount = 0x06, kSelected = 0x07, kLinesOf = 0x08, kPadAt = 0x14, kStep = 0x18, kPadOf = 0x24 }; // in a text menu
        enum : uint32_t { kScriptOf = 0x08, kColumns = 0x20, kRows = 0x24, kLines = 0x28, kRow = 0x34, kPictures = 0xE4 };              // in a field
        constexpr uint32_t kMakeField = 0x1AB28C, kRunField = 0x1AB528, kEndField = 0x1AB4A4; // (field): makes the pictures, waits for a choice, ends them
        constexpr uint32_t kPicture = 0x1AC708;    // (picture): draws it
        constexpr uint32_t kLineSize = 0x18;
        const uint32_t kWhite = BR3_RGBA(255, 255, 255, 255), kGrey = BR3_RGBA(150, 160, 155, 255), kYellow = BR3_RGBA(255, 255, 64, 255);

        struct Kind
        {
            uint32_t run, lines;
            int own;               // lines of the game
            float x, y;            // of the title's line; each one is 18 lower
        };
        constexpr Kind kKinds[]{{0x14858C, 0x148914, 3, 0xAB, 0x64}, {0x148B48, 0x149238, 0xD, 0x6A, 0x48}};
        constexpr int kLine = 18;
        // The lines of the title screen's menus are pictures; these are the words on them.
        constexpr const char *kMainLines[]{"ARCADE", "VS BATTLE", "SURVIVAL", "PRACTICE", "OPTIONS"};
        constexpr const char *kOptionNames[]{"GAME SETTINGS", "CONTROLLER CONFIG", "SOUND OPTIONS", "PLAY DATA", "CPU BATTLE MODE", "PICTURES", "SAVE OPTIONS", "EXTRA MODES", "EXIT"};

        // ---- Menus and their lines ----
        struct Handler
        {
            br3_item_fn fn = nullptr;
            void *user = nullptr;
            Mod *mod = nullptr;
        };
        struct Item
        {
            int id = 0, menu = 0;
            std::string first, name; // the name it had in the beginning, and now
            bool hidden = false;
            int opens = 0;           // a menu
            std::vector<Handler> run{};
            Mod *mod = nullptr;      // null: the game's
            int lines[2]{};          // of the game: its number in both pause menus, or lines[0] in a picture menu, from 1
            // A value that left and right change
            int least = 0, most = 0;
            std::vector<std::string> words{};
            int (*value)(void *, int, int) = nullptr;
            void *user = nullptr;
            bool isThere() const { return !hidden && (!mod || mod->running); }
        };
        struct Menu
        {
            int id = 0;
            std::string title;
            Mod *mod = nullptr;
            std::vector<std::unique_ptr<Item>> items{}; // in the order they are shown
        };
        // Only added to in br3_mod_init; after that, only the game's thread changes something.
        std::vector<std::unique_ptr<Menu>> g_menus;
        int g_nextItem = 1;
        bool g_wanted = false, g_fields = false; // something is different in the pause menus, on the title screen

        Menu *menuOf(int id)
        {
            for (const auto &one : g_menus)
                if (one->id == id)
                    return one.get();
            return nullptr;
        }
        Item *itemOf(int id)
        {
            for (const auto &menu : g_menus)
                for (const auto &one : menu->items)
                    if (one->id == id)
                        return one.get();
            return nullptr;
        }
        Item &newItem(Menu &menu, std::string name, Mod *mod)
        {
            auto one = std::make_unique<Item>();
            one->id = g_nextItem++, one->menu = menu.id, one->first = name, one->name = std::move(name), one->mod = mod;
            menu.items.push_back(std::move(one));
            return *menu.items.back();
        }
        void makeMenus()
        {
            const auto add = [](int id, const char *title) -> Menu &
            {
                g_menus.push_back(std::make_unique<Menu>());
                g_menus.back()->id = id, g_menus.back()->title = title;
                return *g_menus.back();
            };
            Menu &pause = add(BR3_MENU_PAUSE, "PAUSED");
            const auto line = [](Menu &menu, const char *name, int fight, int practice)
            {
                Item &one = newItem(menu, name, nullptr);
                one.lines[0] = fight, one.lines[1] = practice;
            };
            line(pause, "RESUME", 1, 1);
            int number = 2;
            for (const char *name : {"ACTION", "LEVER RECOVERY", "DAMAGE RECOVERY", "COUNTER HIT", "BEASTORIZE", "THROW ESCAPE", "GUARD", "ALL DISPLAY", "KEY DISPLAY", "CHARACTER SELECT"})
                line(pause, name, 0, number++);
            line(pause, "CONTROLLER CONFIG", 2, 12);
            line(pause, "QUIT", 3, 13);
            Menu &main = add(BR3_MENU_MAIN, "MODS");
            number = 1;
            for (const char *name : kMainLines)
                line(main, name, number++, 0);
            Menu &options = add(BR3_MENU_OPTIONS, "MOD OPTIONS");
            number = 1;
            for (const char *name : kOptionNames)
                line(options, name, number++, 0);
        }

        bool ofKind(const Item &one, int kind) { return one.mod || one.lines[kind] != 0; }
        std::vector<Item *> shown(int menu, int kind) // kind: of the pause menu, -1 only what mods have added
        {
            std::vector<Item *> out;
            if (const Menu *const which = menuOf(menu))
                for (const auto &one : which->items)
                    if (one->isThere() && (kind < 0 ? one->mod != nullptr : ofKind(*one, kind)))
                        out.push_back(one.get());
            return out;
        }

        int valueOf(const Item &one, int set = 0, int to = 0)
        {
            int value = one.least;
            const Item *const which = &one;
            int *const back = &value;
            runMod(*one.mod, Side::Game, "its line in a menu", [=] { *back = which->value(which->user, set, to); });
            return std::clamp(value, one.least, one.most);
        }
        void sound(uint32_t number) { callGuest(kSoundRow, {0x300, number, 0x7F00, 0}); }

        // The biggest answer counts: BR3_AFTER_NOTHING, STAY, CLOSE.
        int runItem(int id)
        {
            const Item *const item = itemOf(id);
            if (!item)
                return BR3_AFTER_NOTHING;
            int answer = BR3_AFTER_NOTHING;
            int *const to = &answer;
            for (const Handler one : std::vector<Handler>(item->run)) // it may change the menu
                if (one.mod->running)
                    runMod(*one.mod, Side::Game, "its line in a menu", [&one, id, to] { *to = std::max(*to, one.fn(id, one.user)); });
            return std::clamp<int>(answer, BR3_AFTER_NOTHING, BR3_AFTER_CLOSE);
        }

        // ---- Pages of mods ----
        struct Page { int menu; size_t line; };
        std::vector<Page> g_pages;  // the last one is on the screen
        int g_from = 0;             // the game's menu they were opened from
        constexpr size_t kOnPage = 14;

        void openPage(int menu, int from)
        {
            if (g_pages.empty())
                g_from = from;
            if (menuOf(menu) && g_pages.size() < 16)
                g_pages.push_back({menu, 0});
        }
        int resumeNow() // As when START is pressed in the menu.
        {
            if (get<int16_t>(kOpen) <= 0)
                return 0;
            put<int16_t>(kOpen, -10);
            put<int16_t>(kChosenNow, 0);
            put<int16_t>(kPause, 0xF);
            return 1;
        }
        void closePages()
        {
            g_pages.clear();
            if (g_from == BR3_MENU_PAUSE)
                resumeNow();
        }
        // What a line of a mod does when it is chosen.
        void choose(int id, int from)
        {
            sound(9);
            const int after = runItem(id);
            if (after == BR3_AFTER_CLOSE)
            {
                if (g_pages.empty())
                    g_from = from;
                closePages();
            }
            else if (const Item *const item = itemOf(id); item && item->opens)
                openPage(item->opens, from);
        }

        void pagePad(uint32_t pressed)
        {
            Page &page = g_pages.back();
            const auto all = shown(page.menu, -1);
            page.line = all.empty() ? 0 : std::min(page.line, all.size() - 1);
            if (!all.empty())
            {
                if (pressed & (kUp | kDown))
                {
                    page.line = (page.line + (pressed & kDown ? 1 : all.size() - 1)) % all.size();
                    sound(10);
                }
                const Item &one = *all[page.line];
                const int step = pressed & kRight ? 1 : pressed & kLeft ? -1 : 0;
                if (one.value && one.least < one.most)
                {
                    if (step || (pressed & kConfirm))
                    {
                        sound(11);
                        const int to = valueOf(one) + (step ? step : 1);
                        valueOf(one, 1, to > one.most ? one.least : to < one.least ? one.most : to);
                        return;
                    }
                }
                else if (pressed & kConfirm)
                {
                    if (one.value)
                        sound(9), valueOf(one, 1, one.least);
                    else
                        choose(one.id, g_from);
                    return;
                }
            }
            if (pressed & 0x30u) // triangle, circle
            {
                g_pages.pop_back();
                sound(6);
            }
        }
        void drawPage()
        {
            const Page &page = g_pages.back();
            const Menu *const menu = menuOf(page.menu);
            const auto all = shown(page.menu, -1);
            const size_t line = all.empty() ? 0 : std::min(page.line, all.size() - 1), first = line < kOnPage ? 0 : line - kOnPage + 1;
            drawBox(0, 0, 640, 448, BR3_RGBA(0, 0, 0, 240));
            writeText(53, 22, menu->title.c_str(), kYellow, 20, 0);
            for (size_t i = first; i < all.size() && i < first + kOnPage; ++i)
            {
                const Item &one = *all[i];
                const float y = 64 + 24 * static_cast<float>(i - first);
                const uint32_t color = i == line ? kWhite : kGrey;
                writeText(53, y, one.name.c_str(), color, 18, 0);
                if (one.opens)
                    writeText(587, y, ">", color, 18, 2);
                if (!one.value || one.least == one.most)
                    continue;
                const int is = valueOf(one);
                const std::string text = one.words.empty() ? std::to_string(is) : one.words[static_cast<size_t>(is - one.least)];
                writeText(587, y, (i == line ? "< " + text + " >" : text).c_str(), color, 18, 2);
            }
            writeText(320, 416, "TRIANGLE: BACK", kGrey, 14, 1);
        }

        // ---- The pause menus ----
        struct Line
        {
            float x, y;
            std::string name;
            uint32_t color;
            float size = 18;
        };
        std::vector<Line> g_lines; // for this picture, game thread
        int g_taller = 0;          // the dark box behind the lines, in lines
        int g_lower = 0;           // how far down the texts of this line go, in pixels
        const Item *g_renamed = nullptr;

        // A line of a mod has the numbers behind the game's.
        int numberOf(const Item &one, int kind)
        {
            if (!one.mod)
                return one.lines[kind];
            int number = kKinds[kind].own;
            for (const auto &other : menuOf(BR3_MENU_PAUSE)->items)
                if (other->mod && other->mod->running && !other->hidden && other->id <= one.id)
                    ++number;
            return number;
        }
        int placeOf(const std::vector<Item *> &all, int number, int kind)
        {
            for (size_t i = 0; i < all.size(); ++i)
                if (numberOf(*all[i], kind) == number)
                    return static_cast<int>(i);
            return -1;
        }

        template <int kind>
        bool beforeRun(br3_call &call)
        {
            const uint32_t menu = argument(call, 0) & 0x1FFFFFFFu;
            if (!menu || get<int>(menu + kStep) != 1 || get<int16_t>(kOpen) <= 0 || get<uint8_t>(menu + kBusy) > 1)
                return true;
            const uint32_t pad = kind ? argument(call, 1) & 0x1FFFFFFFu : get<uint32_t>(menu + kPadOf) & 0x1FFFFFFFu;
            const auto all = shown(BR3_MENU_PAUSE, kind);
            const int place = placeOf(all, get<uint8_t>(menu + kSelected), kind);
            if (!pad || place < 0 || !(get<uint16_t>(pad + 0xC) & kConfirm))
                return true;
            const Item &item = *all[static_cast<size_t>(place)];
            if (item.mod)
                choose(item.id, BR3_MENU_PAUSE);
            else if (!item.run.empty() || item.opens)
            {
                const int after = runItem(item.id);
                if (after == BR3_AFTER_NOTHING && !item.opens)
                    return true;
                sound(9);
                if (after == BR3_AFTER_CLOSE)
                    resumeNow();
                else if (item.opens)
                    openPage(item.opens, BR3_MENU_PAUSE);
            }
            else
                return true;
            put<uint16_t>(pad + 0xC, static_cast<uint16_t>(get<uint16_t>(pad + 0xC) & ~kConfirm)); // the game does nothing more with it
            return true;
        }

        template <int kind>
        void afterRun(br3_call &call)
        {
            const uint32_t menu = argument(call, 0) & 0x1FFFFFFFu;
            if (!menu || get<int>(menu + kStep) != 1)
                return;
            const auto all = shown(BR3_MENU_PAUSE, kind);
            int most = kKinds[kind].own;
            for (const Item *const one : all)
                most = std::max(most, numberOf(*one, kind));
            put<uint8_t>(menu + kCount, static_cast<uint8_t>(most));
            if (!all.empty() && placeOf(all, get<uint8_t>(menu + kSelected), kind) < 0) // hidden, or its mod was stopped
                put<uint8_t>(menu + kSelected, static_cast<uint8_t>(numberOf(*all.front(), kind)));
        }

        // The game goes from number to number; the lines may stand in another order.
        bool beforeMove(br3_call &call)
        {
            const uint32_t menu = argument(call, 0) & 0x1FFFFFFFu, lines = get<uint32_t>(menu + kLinesOf);
            const int kind = lines == kKinds[0].lines ? 0 : lines == kKinds[1].lines ? 1 : -1;
            if (kind < 0)
                return true;
            uint32_t pad = get<uint32_t>(menu + kPadAt) & 0x1FFFFFFFu;
            pad = pad ? pad : 0x1F4D30u;
            const uint32_t go = get<uint16_t>(pad + 0x10) & (kUp | kDown);
            const auto all = shown(BR3_MENU_PAUSE, kind);
            if ((get<uint16_t>(pad + 0xA) & 0xFFFu) || !go || all.empty())
                return false;
            const int count = static_cast<int>(all.size()), at = placeOf(all, get<uint8_t>(menu + kSelected), kind);
            const int to = at < 0 ? 0 : (at + (go & kDown ? 1 : count - 1)) % count;
            put<uint8_t>(menu + kSelected, static_cast<uint8_t>(numberOf(*all[static_cast<size_t>(to)], kind)));
            sound(10);
            return false;
        }

        template <int kind>
        bool beforeLine(br3_call &call)
        {
            const uint32_t menu = argument(call, 0) & 0x1FFFFFFFu, code = argument(call, 1) & 0xFFFFu;
            const int number = static_cast<int>(code & 0xFFu);
            if (code >= 0x1FF)
                return true;
            const auto all = shown(BR3_MENU_PAUSE, kind);
            if (code == 0x100)
            {
                g_taller = static_cast<int>(all.size()) - kKinds[kind].own;
                return true;
            }
            if (!number)
                return true;
            const int place = placeOf(all, number, kind);
            const bool own = number <= kKinds[kind].own;
            if (own && place >= 0)
            {
                if (code > 0x100)
                {
                    g_lower = (place + 1 - number) * kLine;
                    const Item &one = *all[static_cast<size_t>(place)];
                    g_renamed = one.name != one.first ? &one : nullptr;
                }
                return true;
            }
            if (place >= 0 && code > 0x100)
                g_lines.push_back({kKinds[kind].x - 9, kKinds[kind].y + static_cast<float>(kLine * (place + 1)) - 9, all[static_cast<size_t>(place)]->name, get<uint8_t>(menu + kSelected) == number ? kYellow : kWhite});
            setResult(call, 0);
            return false;
        }
        void afterLine(br3_call &)
        {
            g_taller = g_lower = 0;
            g_renamed = nullptr;
        }

        bool beforeText(br3_call &call)
        {
            if (!g_lower && !g_renamed)
                return true;
            const int y = static_cast<int>(argument(call, 2)) + g_lower;
            setArgument(call, 2, static_cast<uint32_t>(y));
            const Item *const other = std::exchange(g_renamed, nullptr); // the first text of a line is its name
            if (!other)
                return true;
            const uint32_t color = argument(call, 3);
            g_lines.push_back({static_cast<float>(static_cast<int>(argument(call, 1))) - 9, static_cast<float>(y) - 9, other->name, color == 0x802080FFu ? kYellow : (color & 255) < 0x60 ? kGrey : kWhite});
            setResult(call, 0);
            return false;
        }

        bool beforeRectangle(br3_call &call)
        {
            if (!g_taller)
                return true;
            call.args[2] += static_cast<uint64_t>(static_cast<int64_t>(g_taller) * kLine) << 32;
            std::memcpy(&call.context->r[BR3_REG_A0 + 2], &call.args[2], sizeof(uint64_t));
            return true;
        }

        // ---- The title screen ----
        // MOD OPTIONS is a tenth line in the options, below EXIT. (The empty one above EXIT is no free place: EXTRA MODES comes there when it is
        // unlocked.) The game makes a picture for each line and moves the cursor over them, so it gets a longer list where the last line is a
        // copy of EXIT; that picture is not drawn, and our letters stand in its place.
        constexpr int kOurs = 9;
        struct Field { int menu, rows; uint32_t lines; }; // where its lines are in the script of the title screen
        constexpr Field kTitleFields[]{{BR3_MENU_MAIN, 5, 0x4110}, {BR3_MENU_OPTIONS, 9, 0x5A00}};

        constexpr float kMainHeights[]{80, 149, 224, 299, 368};
        int g_seen = 0;                 // above 0 while there is a menu on the title screen
        bool g_listOpen = false;
        size_t g_listLine = 0;
        uint32_t g_listBefore[2]{};
        int g_optionsSeen = 0;          // above 0 while the options are there
        uint32_t g_field = 0, g_longer = 0, g_picture = 0; // the options, our longer list, the picture that is not drawn
        bool g_onOurs = false;
        uint32_t g_now = 0;             // the field that waits, if it is one of ours
        int g_nowMenu = 0;

        int titleField(uint32_t field)
        {
            if (!field || get<uint8_t>(kScreen) != BR3_SCREEN_TITLE || get<int>(field + kColumns) != 1)
                return 0;
            const uint32_t task = get<uint32_t>(field + kScriptOf) & 0x1FFFFFFFu, script = task ? get<uint32_t>(task + 0x10) & 0x1FFFFFFFu : 0;
            const uint32_t lines = get<uint32_t>(field + kLines);
            if (field == g_field && g_longer && lines == g_longer)
                return BR3_MENU_OPTIONS;
            for (const Field &one : kTitleFields)
                if (script && get<int>(field + kRows) == one.rows && ((lines - get<uint32_t>(script + 0x5C)) & 0x1FFFFFFFu) == one.lines)
                    return one.menu;
            return 0;
        }
        Item *lineOf(int menu, int row)
        {
            if (const Menu *const which = menuOf(menu))
                for (const auto &one : which->items)
                    if (!one->mod && one->lines[0] == row + 1)
                        return one.get();
            return nullptr;
        }

        // The longer list needs memory of the game. It is asked for in the menu before, and is gone when the game clears its memory.
        bool g_asked = false;
        uint32_t g_life = 0;
        bool memoryCleared(br3_call &)
        {
            ++g_life;
            g_asked = false;
            g_field = g_picture = g_longer = g_now = 0;
            return true;
        }
        void askMemory()
        {
            if (g_asked || shown(BR3_MENU_OPTIONS, -1).empty())
                return;
            g_asked = callGuest(kMemoryGet, {kStore, (kOurs + 1) * kLineSize}, 0.0f, [life = g_life](uint32_t address)
            {
                if (address &= 0x1FFFFFFFu; life == g_life && address && address < memorySize() - (kOurs + 1) * kLineSize)
                    g_longer = address;
            });
        }
        bool beforeMakeField(br3_call &call)
        {
            const uint32_t field = argument(call, 0) & 0x1FFFFFFFu;
            const int menu = titleField(field);
            if (!menu)
                return true;
            // -1 is what the game itself writes for a line that cannot be chosen.
            for (int row = 0; row < get<int>(field + kRows); ++row)
                if (const Item *const one = lineOf(menu, row); one && one->hidden)
                {
                    put<uint32_t>(field + kPictures + 4 * static_cast<uint32_t>(row), 0xFFFFFFFFu);
                    if (get<int>(field + kRow) == row)
                        put<int>(field + kRow, (row + 1) % get<int>(field + kRows));
                }
            if (menu != BR3_MENU_OPTIONS || get<int>(field + kRows) != kOurs || shown(BR3_MENU_OPTIONS, -1).empty() || !g_longer)
                return true;
            const uint32_t longer = g_longer, lines = get<uint32_t>(field + kLines) & 0x1FFFFFFFu;
            for (uint32_t i = 0; i < kOurs * kLineSize; i += 4)
                put<uint32_t>(longer + i, get<uint32_t>(lines + i));
            const uint32_t last = longer + kOurs * kLineSize;
            for (uint32_t i = 0; i < kLineSize; i += 4)
                put<uint32_t>(last + i, i == 0x14 ? 0 : get<uint32_t>(last - kLineSize + i)); // 0x14: what the cross button starts
            put<uint32_t>(field + kLines, longer);
            put<int>(field + kRows, kOurs + 1);
            g_field = field;
            return true;
        }
        bool isOurs(uint32_t field) { return field && field == g_field && get<uint32_t>(field + kLines) == g_longer && get<int>(field + kRows) == kOurs + 1; }
        void afterMakeField(br3_call &call)
        {
            const uint32_t field = argument(call, 0) & 0x1FFFFFFFu;
            if (isOurs(field))
                g_picture = get<uint32_t>(field + kPictures + 4 * kOurs) & 0x1FFFFFFFu, g_optionsSeen = 3;
            if (const int menu = titleField(field))
                g_now = field, g_nowMenu = menu;
        }
        void afterEndField(br3_call &call)
        {
            const uint32_t field = argument(call, 0) & 0x1FFFFFFFu;
            if (field == g_now)
                g_now = 0;
            if (!isOurs(field))
                return;
            g_picture = 0; // the game keeps the menu itself and makes its pictures again on the next visit
            g_optionsSeen = 0;
        }
        bool beforePicture(br3_call &call)
        {
            const uint32_t picture = argument(call, 0) & 0x1FFFFFFFu;
            if (g_optionsSeen > 0 && g_picture && picture == g_picture)
                return false;
            if (!g_now || get<uint8_t>(kScreen) != BR3_SCREEN_TITLE)
                return true;
            if (g_nowMenu == BR3_MENU_MAIN) // here the picture of a line is its bar, and the letters are another one at the same height
            {
                if (get<int>(picture + 0x14) != 1)
                    return true;
                const float x = get<float>(picture + 0x50), y = get<float>(picture + 0x54);
                for (int row = 0; row < 5; ++row)
                    if (const Item *const one = lineOf(BR3_MENU_MAIN, row); one && std::abs(y - kMainHeights[row]) < 24 && x > 200)
                    {
                        if (one->hidden)
                            return false;
                        if (one->name == one->first)
                            return true;
                        const float size = std::clamp(24 * std::abs(get<float>(picture + 0x60)), 8.0f, 48.0f);
                        if (get<uint32_t>(picture + 0x78) >> 24)
                            g_lines.push_back({x - size * 0.6f, y - size * 0.67f, one->name, get<int>(g_now + kRow) == row ? kWhite : BR3_RGBA(180, 195, 225, 255), size});
                        return false;
                    }
                return true;
            }
            for (int row = 0; row < std::min(get<int>(g_now + kRows), kOurs); ++row)
                if ((get<uint32_t>(g_now + kPictures + 4 * static_cast<uint32_t>(row)) & 0x1FFFFFFFu) == picture)
                {
                    const Item *const one = lineOf(g_nowMenu, row);
                    if (!one || one->name == one->first)
                        return true;
                    const uint32_t color = get<uint32_t>(picture + 0x78);
                    if (color >> 24)
                        g_lines.push_back({get<float>(picture + 0x50) - 11, get<float>(picture + 0x54) - 12, one->name, get<int>(g_now + kRow) == row ? kWhite : kGrey});
                    return false;
                }
            return true;
        }
        bool beforeField(br3_call &call)
        {
            const uint32_t field = argument(call, 0) & 0x1FFFFFFFu;
            if (get<uint8_t>(kScreen) != BR3_SCREEN_TITLE)
                return true;
            g_seen = 3, askMemory();
            const int menu = titleField(field);
            g_now = menu ? field : 0, g_nowMenu = menu;
            if (isOurs(field))
            {
                g_optionsSeen = 3;
                g_onOurs = get<int>(field + kRow) == kOurs;
            }
            return true;
        }

        // ---- For the mods ----
        int menuAdd(const char *title)
        {
            if (current().side != Side::Init || !title || g_menus.size() >= 200)
                return 0;
            g_menus.push_back(std::make_unique<Menu>());
            g_menus.back()->id = static_cast<int>(g_menus.size()) + 100, g_menus.back()->title = title, g_menus.back()->mod = current().mod;
            return g_menus.back()->id;
        }
        void usedMenu(int menu) { g_fields |= menu == BR3_MENU_MAIN || menu == BR3_MENU_OPTIONS, g_wanted |= menu == BR3_MENU_PAUSE; }

        int addTo(int menu, const char *name, size_t most)
        {
            Menu *const which = menuOf(menu);
            if (current().side != Side::Init || !which || !name || !*name ||
                static_cast<size_t>(std::count_if(which->items.begin(), which->items.end(), [](const auto &one) { return one->mod != nullptr; })) >= most)
                return 0;
            usedMenu(menu);
            return newItem(*which, name, current().mod).id;
        }
        size_t roomIn(int menu) { return menu == BR3_MENU_PAUSE ? 6 : menu == BR3_MENU_MAIN ? 14 : 60; } // more do not fit under the practice menu
        int itemAdd(int menu, const char *name, br3_item_fn fn, void *user)
        {
            const int id = addTo(menu, name, roomIn(menu));
            if (id && fn)
                itemOf(id)->run.push_back({fn, user, current().mod});
            return id;
        }
        int itemValue(int menu, const char *name, int least, int most, const char *const *words, int (*value)(void *, int, int), void *user)
        {
            if (!value || most < least || most - least > 10000 || menu == BR3_MENU_PAUSE || menu == BR3_MENU_MAIN)
                return 0;
            const int id = addTo(menu, name, roomIn(menu));
            if (!id)
                return 0;
            Item &one = *itemOf(id);
            one.least = least, one.most = most, one.value = value, one.user = user;
            for (int i = 0; words && i <= most - least; ++i)
                one.words.push_back(words[i] ? words[i] : "");
            return id;
        }
        int itemFind(int menu, const char *name)
        {
            if (const Menu *const which = menuOf(menu); which && name)
                for (const auto &one : which->items)
                    if (one->first == name)
                        return one->id;
            return 0;
        }
        // Before the game runs at once, later on its thread.
        template <class Do>
        int changeItem(int id, const Do &what)
        {
            const Item *const item = itemOf(id);
            if (!item)
                return 0;
            usedMenu(item->menu);
            if (current().side == Side::Init)
                return what(), 1;
            return onGameThread([what] { return what(), 1; });
        }
        int itemName(int id, const char *name)
        {
            return name && *name ? changeItem(id, [id, name = std::string(name)] { itemOf(id)->name = name; }) : 0;
        }
        int itemHide(int id, int hidden)
        {
            return changeItem(id, [id, hidden] { itemOf(id)->hidden = hidden != 0; });
        }
        int itemOpens(int id, int menu)
        {
            return !menu || (menu > 100 && menuOf(menu)) ? changeItem(id, [id, menu] { itemOf(id)->opens = menu; }) : 0;
        }
        int itemBefore(int id, int other)
        {
            const Item *const item = itemOf(id), *const next = other ? itemOf(other) : nullptr;
            if (!item || id == other || (other && (!next || next->menu != item->menu)) ||
                ((item->menu == BR3_MENU_MAIN || item->menu == BR3_MENU_OPTIONS) && (!item->mod || (next && !next->mod)))) // finished pictures stay where they are
                return 0;
            return changeItem(id, [id, other]
            {
                auto &all = menuOf(itemOf(id)->menu)->items;
                const auto at = [&](int which) { return std::find_if(all.begin(), all.end(), [&](const auto &one) { return one->id == which; }); };
                const auto from = at(id);
                std::unique_ptr<Item> one = std::move(*from);
                all.erase(from);
                all.insert(other ? at(other) : all.end(), std::move(one));
            });
        }
        int onItem(int id, br3_item_fn fn, void *user)
        {
            Item *const item = itemOf(id);
            if (current().side != Side::Init || !item || !fn)
                return 0;
            usedMenu(item->menu);
            item->run.push_back({fn, user, current().mod});
            return 1;
        }

        // The simple ones from before.
        struct Simple { br3_draw_fn fn; void *user; };
        std::vector<std::unique_ptr<Simple>> g_simple;
        int simpleItem(int menu, const char *name, br3_draw_fn fn, void *user)
        {
            if (!fn)
                return 0;
            g_simple.push_back(std::make_unique<Simple>(fn, user));
            return itemAdd(menu, name, [](int, void *which) { static_cast<const Simple *>(which)->fn(static_cast<const Simple *>(which)->user); return 0; }, g_simple.back().get()) != 0;
        }
        int resume() { return onGameThread(&resumeNow); }
    }

    // Gives the buttons that are left for the game.
    uint32_t mainMenuPad(int player, uint32_t held)
    {
        const uint32_t pressed = held & ~std::exchange(g_listBefore[player], held);
        if (!g_pages.empty())
        {
            if (g_from == BR3_MENU_PAUSE ? get<int16_t>(kOpen) <= 0 : g_seen <= 0)
                g_pages.clear();
            else
            {
                if (g_from != BR3_MENU_PAUSE)
                {
                    g_seen = 3; // without buttons the menu itself stays as it is
                    if (g_optionsSeen > 0)
                        g_optionsSeen = 3;
                }
                pagePad(pressed);
                return 0;
            }
        }
        if (g_optionsSeen > 0 && g_onOurs && !g_listOpen && (pressed & kConfirm))
        {
            openPage(BR3_MENU_OPTIONS, BR3_MENU_OPTIONS);
            sound(9);
            return 0;
        }
        const auto all = g_seen > 0 ? shown(BR3_MENU_MAIN, -1) : std::vector<Item *>();
        if (all.empty())
            g_listOpen = false;
        if (!g_listOpen)
        {
            if (!all.empty() && (pressed & 2u)) // R2
            {
                g_listOpen = true, g_listLine = 0;
                return 0;
            }
            if (g_seen > 0 && g_now && (pressed & kConfirm))
                if (const Item *const own = lineOf(g_nowMenu, get<int>(g_now + kRow)); own && (!own->run.empty() || own->opens))
                {
                    const int after = runItem(own->id);
                    if (after == BR3_AFTER_NOTHING && !own->opens)
                        return held;
                    sound(9);
                    if (own->opens && after != BR3_AFTER_CLOSE)
                        openPage(own->opens, g_nowMenu);
                    return held & ~kConfirm;
                }
            return held;
        }
        g_seen = 3;
        g_listLine = std::min(g_listLine, all.size() - 1);
        if (pressed & (kUp | kDown))
        {
            g_listLine = (g_listLine + (pressed & kDown ? 1 : all.size() - 1)) % all.size();
            sound(1);
        }
        if (pressed & kConfirm)
        {
            g_listOpen = false;
            choose(all[g_listLine]->id, BR3_MENU_MAIN);
        }
        else if (pressed & 0x32u) // triangle, circle, R2
            g_listOpen = false;
        return 0;
    }

    bool menusToDraw()
    {
        if (g_seen > 0)
            --g_seen;
        if (g_optionsSeen > 0)
            --g_optionsSeen;
        return g_optionsSeen > 0 || !g_lines.empty() || !g_pages.empty() || (g_seen > 0 && g_fields);
    }
    void drawMenus()
    {
        for (const Line &line : g_lines)
            writeText(line.x, line.y, line.name.c_str(), line.color, line.size, 0);
        g_lines.clear();
        if (!g_pages.empty())
            return drawPage();
        if (g_optionsSeen > 0)
            writeText(53, 372, "MOD OPTIONS", g_onOurs ? kWhite : kGrey, 18, 0);
        const auto all = g_seen > 0 ? shown(BR3_MENU_MAIN, -1) : std::vector<Item *>();
        if (all.empty())
            return;
        if (!g_listOpen)
        {
            writeText(620, 426, "R2: MODS", kWhite, 14, 2);
            return;
        }
        const float high = 20 + 22 * static_cast<float>(all.size()), top = 224 - high / 2;
        drawBox(150, top, 340, high, BR3_RGBA(0, 0, 0, 215));
        for (size_t i = 0; i < all.size(); ++i)
            writeText(320, top + 11 + 22 * static_cast<float>(i), all[i]->name.c_str(), i == g_listLine ? kYellow : kWhite, 18, 1);
    }

    void fillMenus(br3_mod_api &api)
    {
        makeMenus();
        api.pause_item = [](const char *name, br3_draw_fn fn, void *user) { return simpleItem(BR3_MENU_PAUSE, name, fn, user); };
        api.main_item = [](const char *name, br3_draw_fn fn, void *user) { return simpleItem(BR3_MENU_MAIN, name, fn, user); };
        api.option_item = [](const char *name, int least, int most, const char *const *words, int (*value)(void *, int, int), void *user)
        { return itemValue(BR3_MENU_OPTIONS, name, least, most, words, value, user) ? 1 : 0; };
        api.resume = &resume;
        api.menu_add = &menuAdd;
        api.item_add = &itemAdd;
        api.item_value = &itemValue;
        api.item_find = &itemFind;
        api.item_name = &itemName;
        api.item_hide = &itemHide;
        api.item_opens = &itemOpens;
        api.item_before = &itemBefore;
        api.on_item = &onItem;
    }

    void installMenus()
    {
        if (g_fields && (!addHook(kRunField, &beforeField, nullptr) || !addHook(kMakeField, &beforeMakeField, &afterMakeField) || !addHook(kEndField, nullptr, &afterEndField) ||
                         !addHook(kPicture, &beforePicture, nullptr) || !addHook(kMemorySetUp, &memoryCleared, nullptr) || !addHook(kMemoryAllBack, &memoryCleared, nullptr)))
            addLog("[mods] the menus of the title screen were not found");
        if (g_wanted && (!addHook(kKinds[0].run, &beforeRun<0>, &afterRun<0>) || !addHook(kKinds[0].lines, &beforeLine<0>, &afterLine) ||
                         !addHook(kKinds[1].run, &beforeRun<1>, &afterRun<1>) || !addHook(kKinds[1].lines, &beforeLine<1>, &afterLine) ||
                         !addHook(kRectangle, &beforeRectangle, nullptr) || !addHook(kText, &beforeText, nullptr) || !addHook(kMove, &beforeMove, nullptr)))
            addLog("[mods] the pause menus were not found");
    }
}
