// Bloody Roar 3: the in-game menu (F2 or Esc) with the controls of both players and the renderer, and the SDL3 input
// behind it. A copy is kept in game/. Everything except padState() runs on the window thread.
#include "br3_menu.h"
#include "mods.h"

#include "ps2_debug_panel.h"
#include "ps2_runtime.h"
#include "runtime/ee_scheduler.h"
#include "runtime/gs/gs_renderer_control.h"
#include "runtime/ps2_speed.h"
#include "runtime/ps2_text_window.h"
#include "runtime/ps2_vu_thread.h"

#include "imgui.h"
#include "raylib.h"
#include "rlImGui.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{
    // Debug aid: BR3_SETTINGS=<file> uses other settings, so that a test run leaves the player's alone.
    // Next to the game, wherever this was started from.
    std::string settingsFile()
    {
        const char *other = std::getenv("BR3_SETTINGS");
        return other ? other : (PS2Runtime::getIoPaths().elfDirectory / "br3-settings.ini").string();
    }
    constexpr int kPlayers = 2;
    constexpr int kMenuKey = KEY_F2;
    constexpr int kFullscreenKey = KEY_F11;

    // ---- What can be bound -------------------------------------------------------------------------------
    // Controller bindings: 0 = nothing, 1 + SDL button, or 100 + 2 * SDL axis (+ 1 for its negative half).
    constexpr int button(SDL_GamepadButton b) { return 1 + static_cast<int>(b); }
    constexpr int axis(SDL_GamepadAxis a, bool negative = false) { return 100 + 2 * static_cast<int>(a) + (negative ? 1 : 0); }

    struct Input
    {
        const char *id;    // name in the settings file
        const char *label;
        uint16_t mask;     // the pad's button bit, or 0 for a stick direction
        int stick;         // 0 left x, 1 left y, 2 right x, 3 right y
        int direction;     // -1 or 1
        int keys[kPlayers];
        int pad;
    };

    constexpr Input kInputs[] = {
        {"up", "D-pad up", 0x0010, 0, 0, {KEY_UP, KEY_I}, button(SDL_GAMEPAD_BUTTON_DPAD_UP)},
        {"down", "D-pad down", 0x0040, 0, 0, {KEY_DOWN, KEY_K}, button(SDL_GAMEPAD_BUTTON_DPAD_DOWN)},
        {"left", "D-pad left", 0x0080, 0, 0, {KEY_LEFT, KEY_J}, button(SDL_GAMEPAD_BUTTON_DPAD_LEFT)},
        {"right", "D-pad right", 0x0020, 0, 0, {KEY_RIGHT, KEY_L}, button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)},
        {"cross", "Cross", 0x4000, 0, 0, {KEY_X, KEY_M}, button(SDL_GAMEPAD_BUTTON_SOUTH)},
        {"circle", "Circle", 0x2000, 0, 0, {KEY_C, KEY_COMMA}, button(SDL_GAMEPAD_BUTTON_EAST)},
        {"square", "Square", 0x8000, 0, 0, {KEY_Z, KEY_N}, button(SDL_GAMEPAD_BUTTON_WEST)},
        {"triangle", "Triangle", 0x1000, 0, 0, {KEY_V, KEY_PERIOD}, button(SDL_GAMEPAD_BUTTON_NORTH)},
        {"l1", "L1", 0x0400, 0, 0, {KEY_Q, KEY_U}, button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)},
        {"r1", "R1", 0x0800, 0, 0, {KEY_E, KEY_O}, button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)},
        {"l2", "L2", 0x0100, 0, 0, {KEY_LEFT_SHIFT, KEY_Y}, axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER)},
        {"r2", "R2", 0x0200, 0, 0, {KEY_RIGHT_SHIFT, KEY_P}, axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)},
        {"start", "Start", 0x0008, 0, 0, {KEY_ENTER, KEY_BACKSPACE}, button(SDL_GAMEPAD_BUTTON_START)},
        {"select", "Select", 0x0001, 0, 0, {KEY_TAB, KEY_BACKSLASH}, button(SDL_GAMEPAD_BUTTON_BACK)},
        {"l3", "L3 (stick click)", 0x0002, 0, 0, {0, 0}, button(SDL_GAMEPAD_BUTTON_LEFT_STICK)},
        {"r3", "R3 (stick click)", 0x0004, 0, 0, {0, 0}, button(SDL_GAMEPAD_BUTTON_RIGHT_STICK)},
        {"lstick_up", "Left stick up", 0, 1, -1, {KEY_W, 0}, axis(SDL_GAMEPAD_AXIS_LEFTY, true)},
        {"lstick_down", "Left stick down", 0, 1, 1, {KEY_S, 0}, axis(SDL_GAMEPAD_AXIS_LEFTY)},
        {"lstick_left", "Left stick left", 0, 0, -1, {KEY_A, 0}, axis(SDL_GAMEPAD_AXIS_LEFTX, true)},
        {"lstick_right", "Left stick right", 0, 0, 1, {KEY_D, 0}, axis(SDL_GAMEPAD_AXIS_LEFTX)},
        {"rstick_up", "Right stick up", 0, 3, -1, {0, 0}, axis(SDL_GAMEPAD_AXIS_RIGHTY, true)},
        {"rstick_down", "Right stick down", 0, 3, 1, {0, 0}, axis(SDL_GAMEPAD_AXIS_RIGHTY)},
        {"rstick_left", "Right stick left", 0, 2, -1, {0, 0}, axis(SDL_GAMEPAD_AXIS_RIGHTX, true)},
        {"rstick_right", "Right stick right", 0, 2, 1, {0, 0}, axis(SDL_GAMEPAD_AXIS_RIGHTX)},
    };
    constexpr size_t kInputCount = std::size(kInputs);

    enum class Slot
    {
        Key,
        Key2,
        Pad
    };

    struct Player
    {
        bool on = true;
        // "auto" (the next free controller), or a controller as <SDL GUID>#<n> for the nth of that model.
        std::string device = "auto";
        std::array<int, kInputCount> keys{};
        std::array<int, kInputCount> keys2{};
        std::array<int, kInputCount> pad{};
        float deadzone = 0.2f;
        std::array<float, kInputCount> live{}; // how far each input is pressed now, for the menu

        int &binding(Slot slot, size_t input) { return (slot == Slot::Key ? keys : slot == Slot::Key2 ? keys2 : pad)[input]; }
    };

    struct Controller
    {
        SDL_JoystickID instance = 0;
        SDL_Gamepad *gamepad = nullptr;
        std::string id;
        std::string name;
    };

    Player g_players[kPlayers];
    std::vector<Controller> g_controllers;
    // Without a settings file. When it cannot start, PS2Recomp's own renderer draws.
    const gs_renderer::Choice kDefaultRenderer{"vulkan", 1.0f};
    gs_renderer::Choice g_renderer = kDefaultRenderer;
    bool g_rendererFromEnvironment = false;
    bool g_open = false;
    bool g_showFps = true, g_showVps = false, g_focusOnly = true, g_vu1Thread = true, g_textWindow = false;
    constexpr int kNoVpsLimit = 999; // as fast as the PC can
    bool g_vpsUnlocked = false;      // the game runs at g_vpsLimit instead of 60
    int g_vpsLimit = kNoVpsLimit;

    void applySpeed()
    {
        ps2_speed::setVps(!g_vpsUnlocked ? ps2_speed::kNormal : g_vpsLimit >= kNoVpsLimit ? ps2_speed::kMax : g_vpsLimit);
    }
    int g_shownPlayer = 0;
    std::string g_message;

    constexpr uint64_t kNeutral = 0x80808080FFFFull; // sticks centred, no buttons (0 = pressed)
    std::atomic<uint64_t> g_state[kPlayers] = {kNeutral, kNeutral};

    struct Capture
    {
        int player = -1;
        size_t input = 0;
        Slot slot = Slot::Key;
        bool armed = false; // everything was released since the click
    } g_capture;

    // ---- Settings file -----------------------------------------------------------------------------------
    void setDefaultBindings(int player)
    {
        for (size_t i = 0; i < kInputCount; ++i)
        {
            g_players[player].keys[i] = kInputs[i].keys[player];
            g_players[player].keys2[i] = 0;
            g_players[player].pad[i] = kInputs[i].pad;
        }
        g_players[player].deadzone = 0.2f;
    }

    // 0 off, 1 FXAA, 2 SSAA, 4 SMAA. 3 and 6 were SSAA with one of the others: a settings file that still has them gets SSAA.
    int g_antialiasing = 0;
    int knownAntialiasing(int value)
    {
        return value == 1 || value == 4 ? value : value == 2 || value == 3 || value == 6 ? 2 : 0;
    }
    bool g_widescreen = false;

    // For every host frame: movies are 4:3, so the picture changes its shape for them.
    void applyLook()
    {
        gs_renderer::Look &look = gs_renderer::look();
        look.smoothing = g_antialiasing == 4 ? 2 : g_antialiasing == 1 ? 1 : 0;
        look.supersample = g_antialiasing == 2;
        look.shape = g_widescreen ? (br3_mods::movieRuns() ? 4.0f / 3.0f : 16.0f / 9.0f) : 0.0f;
        br3_mods::setWidescreen(g_widescreen);
    }

    // A window gets the new shape too, as long as it fits on the screen.
    void fitWindow()
    {
        if (IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) || IsWindowMaximized())
            return;
        const int height = GetScreenHeight(), width = g_widescreen ? height * 16 / 9 : height * 4 / 3;
        if (width <= GetMonitorWidth(GetCurrentMonitor()))
            SetWindowSize(width, height);
    }

    void saveSettings()
    {
        std::ofstream file(settingsFile(), std::ios::trunc);
        if (!file)
        {
            std::fprintf(stderr, "[br3:menu] cannot write %s\n", settingsFile().c_str());
            return;
        }
        if (!g_rendererFromEnvironment)
            file << "renderer=" << g_renderer.name << "\nupscale=" << g_renderer.upscale << "\n";
        file << "antialiasing=" << g_antialiasing << "\nwidescreen=" << g_widescreen << "\n";
        file << "show_fps=" << g_showFps << "\nshow_vps=" << g_showVps << "\nfocus_only=" << g_focusOnly << "\nvu1_thread=" << g_vu1Thread << "\ntext_window=" << g_textWindow
             << "\nvps_unlocked=" << g_vpsUnlocked << "\nvps=" << g_vpsLimit << "\n";
        for (int p = 0; p < kPlayers; ++p)
        {
            const std::string prefix = "p" + std::to_string(p + 1) + ".";
            file << prefix << "on=" << g_players[p].on << "\n";
            file << prefix << "device=" << g_players[p].device << "\n";
            file << prefix << "deadzone=" << g_players[p].deadzone << "\n";
            for (size_t i = 0; i < kInputCount; ++i)
                file << prefix << "key." << kInputs[i].id << "=" << g_players[p].keys[i] << "\n"
                     << prefix << "key2." << kInputs[i].id << "=" << g_players[p].keys2[i] << "\n"
                     << prefix << "pad." << kInputs[i].id << "=" << g_players[p].pad[i] << "\n";
        }
    }

    void loadSettings()
    {
        std::map<std::string, std::string> values;
        std::ifstream file(settingsFile());
        for (std::string line; std::getline(file, line);)
            if (const size_t equals = line.find('='); equals != std::string::npos)
                values[line.substr(0, equals)] = line.substr(equals + 1);

        auto number = [&](const std::string &key, auto &out)
        {
            const auto it = values.find(key);
            if (it != values.end())
                out = static_cast<std::remove_reference_t<decltype(out)>>(std::atof(it->second.c_str()));
        };
        if (const auto it = values.find("renderer"); it != values.end())
            g_renderer.name = it->second;
        number("upscale", g_renderer.upscale);
        g_renderer.upscale = std::clamp(g_renderer.upscale, 1.0f, 8.0f);
        number("antialiasing", g_antialiasing);
        g_antialiasing = knownAntialiasing(g_antialiasing);
        number("widescreen", g_widescreen);
        number("show_fps", g_showFps);
        number("show_vps", g_showVps);
        number("focus_only", g_focusOnly);
        number("vu1_thread", g_vu1Thread);
        number("text_window", g_textWindow);
        number("vps_unlocked", g_vpsUnlocked);
        number("vps", g_vpsLimit);
        if (g_vpsLimit == ps2_speed::kNormal)
            g_vpsLimit = kNoVpsLimit; // unlocked at 60 would be the same as locked
        g_vpsLimit = std::clamp(g_vpsLimit, ps2_speed::kMinVps, kNoVpsLimit);
        applySpeed();
        for (int p = 0; p < kPlayers; ++p)
        {
            const std::string prefix = "p" + std::to_string(p + 1) + ".";
            setDefaultBindings(p);
            if (const auto it = values.find(prefix + "device"); it != values.end())
                g_players[p].device = it->second;
            number(prefix + "on", g_players[p].on);
            number(prefix + "deadzone", g_players[p].deadzone);
            g_players[p].deadzone = std::clamp(g_players[p].deadzone, 0.0f, 0.9f);
            for (size_t i = 0; i < kInputCount; ++i)
            {
                number(prefix + "key." + kInputs[i].id, g_players[p].keys[i]);
                number(prefix + "key2." + kInputs[i].id, g_players[p].keys2[i]);
                number(prefix + "pad." + kInputs[i].id, g_players[p].pad[i]);
                for (int *key : {&g_players[p].keys[i], &g_players[p].keys2[i]})
                    if (*key < 0 || *key > KEY_KB_MENU)
                        *key = 0;
            }
        }
    }

    // ---- SDL3 --------------------------------------------------------------------------------------------
    void refreshControllers()
    {
        for (Controller &c : g_controllers)
            SDL_CloseGamepad(c.gamepad);
        g_controllers.clear();
        int count = 0;
        SDL_JoystickID *ids = SDL_GetGamepads(&count);
        std::map<std::string, int> seen;
        for (int i = 0; ids && i < count; ++i)
        {
            Controller c;
            c.instance = ids[i];
            c.gamepad = SDL_OpenGamepad(ids[i]);
            if (!c.gamepad)
            {
                std::fprintf(stderr, "[br3:menu] cannot open controller: %s\n", SDL_GetError());
                continue;
            }
            char guid[33] = {};
            SDL_GUIDToString(SDL_GetGamepadGUIDForID(ids[i]), guid, sizeof(guid));
            const int number = ++seen[guid];
            const char *name = SDL_GetGamepadName(c.gamepad);
            c.id = std::string(guid) + "#" + std::to_string(number);
            c.name = name ? name : "Controller";
            if (number > 1)
                c.name += " (" + std::to_string(number) + ")";
            std::fprintf(stderr, "[br3:menu] controller: %s\n", c.name.c_str());
            g_controllers.push_back(c);
        }
        SDL_free(ids);
    }

    void pollControllers()
    {
        static bool started = false;
        if (!started)
        {
            started = true;
            SDL_SetMainReady();
            SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
            SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); // the window is raylib's, not SDL's
            if (!SDL_Init(SDL_INIT_GAMEPAD))
                std::fprintf(stderr, "[br3:menu] SDL3 did not start: %s\n", SDL_GetError());
            const int version = SDL_GetVersion();
            std::fprintf(stderr, "[br3:menu] SDL %d.%d.%d\n", SDL_VERSIONNUM_MAJOR(version),
                         SDL_VERSIONNUM_MINOR(version), SDL_VERSIONNUM_MICRO(version));
            refreshControllers();
        }
        bool changed = false;
        for (SDL_Event event; SDL_PollEvent(&event);)
            changed |= event.type == SDL_EVENT_GAMEPAD_ADDED || event.type == SDL_EVENT_GAMEPAD_REMOVED;
        if (changed)
            refreshControllers();
    }

    float padValue(SDL_Gamepad *gamepad, int binding)
    {
        if (!gamepad || binding <= 0)
            return 0.0f;
        if (binding < 100)
            return SDL_GetGamepadButton(gamepad, static_cast<SDL_GamepadButton>(binding - 1)) ? 1.0f : 0.0f;
        const float value = SDL_GetGamepadAxis(gamepad, static_cast<SDL_GamepadAxis>((binding - 100) / 2)) / 32767.0f;
        return std::clamp((binding & 1) ? -value : value, 0.0f, 1.0f);
    }

    // The controller a player uses now. Automatic players get the first ones that nobody picked.
    Controller *controllerOf(int player)
    {
        std::vector<Controller *> assigned(kPlayers, nullptr);
        auto taken = [&](const Controller &c)
        { return std::find(assigned.begin(), assigned.end(), &c) != assigned.end(); };
        for (int p = 0; p < kPlayers; ++p)
            for (Controller &c : g_controllers)
                if (g_players[p].device == c.id)
                    assigned[p] = &c;
        for (int p = 0; p < kPlayers; ++p)
            if (g_players[p].device == "auto")
                for (Controller &c : g_controllers)
                    if (!taken(c))
                    {
                        assigned[p] = &c;
                        break;
                    }
        return assigned[player];
    }

    void updatePlayers()
    {
        const bool focused = IsWindowFocused() || !g_focusOnly;
        for (int p = 0; p < kPlayers; ++p)
        {
            Player &player = g_players[p];
            const Controller *controller = controllerOf(p);
            uint16_t buttons = 0xFFFFu;
            float sticks[4] = {};
            for (size_t i = 0; i < kInputCount; ++i)
            {
                float value = 0.0f;
                for (const int key : {player.keys[i], player.keys2[i]})
                    if (focused && key != 0 && IsKeyDown(key))
                        value = 1.0f;
                if (focused && controller)
                    value = std::max(value, padValue(controller->gamepad, player.pad[i]));
                player.live[i] = value;
                if (kInputs[i].mask != 0u)
                {
                    if (value >= 0.4f)
                        buttons &= static_cast<uint16_t>(~kInputs[i].mask);
                }
                else
                    sticks[kInputs[i].stick] += value * static_cast<float>(kInputs[i].direction);
            }
            uint64_t state = buttons;
            for (int stick = 0; stick < 4; stick += 2)
            {
                float x = sticks[stick], y = sticks[stick + 1];
                if (std::sqrt(x * x + y * y) < player.deadzone)
                    x = y = 0.0f;
                auto byte = [](float v) { return static_cast<uint64_t>(std::clamp(128.0f + v * 127.0f, 0.0f, 255.0f)); };
                state |= byte(x) << (16 + stick * 8);
                state |= byte(y) << (24 + stick * 8);
            }
            g_state[p].store(g_open || !player.on ? kNeutral : state, std::memory_order_relaxed);
        }
    }

    // ---- Names -------------------------------------------------------------------------------------------
    std::string keyName(int key)
    {
        static const std::map<int, const char *> names = {
            {0, "-"}, {KEY_SPACE, "Space"}, {KEY_ENTER, "Enter"}, {KEY_TAB, "Tab"}, {KEY_BACKSPACE, "Backspace"},
            {KEY_INSERT, "Insert"}, {KEY_DELETE, "Delete"}, {KEY_RIGHT, "Right arrow"}, {KEY_LEFT, "Left arrow"},
            {KEY_DOWN, "Down arrow"}, {KEY_UP, "Up arrow"}, {KEY_PAGE_UP, "Page up"}, {KEY_PAGE_DOWN, "Page down"},
            {KEY_HOME, "Home"}, {KEY_END, "End"}, {KEY_CAPS_LOCK, "Caps lock"}, {KEY_LEFT_SHIFT, "Left shift"},
            {KEY_LEFT_CONTROL, "Left ctrl"}, {KEY_LEFT_ALT, "Left alt"}, {KEY_RIGHT_SHIFT, "Right shift"},
            {KEY_RIGHT_CONTROL, "Right ctrl"}, {KEY_RIGHT_ALT, "Right alt"}, {KEY_KP_DECIMAL, "Numpad ."},
            {KEY_KP_DIVIDE, "Numpad /"}, {KEY_KP_MULTIPLY, "Numpad *"}, {KEY_KP_SUBTRACT, "Numpad -"},
            {KEY_KP_ADD, "Numpad +"}, {KEY_KP_ENTER, "Numpad enter"}};
        if (const auto it = names.find(key); it != names.end())
            return it->second;
        if (key >= KEY_KP_0 && key <= KEY_KP_9)
            return "Numpad " + std::to_string(key - KEY_KP_0);
        if (key >= KEY_F1 && key <= KEY_F12)
            return "F" + std::to_string(key - KEY_F1 + 1);
        if (key > 32 && key < 127)
            return std::string(1, static_cast<char>(key));
        return "Key " + std::to_string(key);
    }

    std::string padName(int binding, SDL_Gamepad *gamepad)
    {
        if (binding <= 0)
            return "-";
        if (binding >= 100)
        {
            static const char *axes[] = {"Left stick right", "Left stick left", "Left stick down", "Left stick up",
                                         "Right stick right", "Right stick left", "Right stick down", "Right stick up",
                                         "Left trigger", "Left trigger", "Right trigger", "Right trigger"};
            const size_t index = static_cast<size_t>(binding - 100);
            return index < std::size(axes) ? axes[index] : "Axis";
        }
        const auto id = static_cast<SDL_GamepadButton>(binding - 1);
        // The letter printed on this controller: a Switch controller's bottom button is B, an Xbox one's is A.
        switch (gamepad ? SDL_GetGamepadButtonLabel(gamepad, id) : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN)
        {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
        case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
        case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
        default: break;
        }
        static const char *names[] = {"Bottom button", "Right button", "Left button", "Top button", "Back / minus",
                                      "Guide / home", "Start / plus", "Left stick click", "Right stick click",
                                      "Left shoulder", "Right shoulder", "D-pad up", "D-pad down", "D-pad left",
                                      "D-pad right"};
        const size_t index = static_cast<size_t>(id);
        return index < std::size(names) ? names[index] : "Button " + std::to_string(index);
    }

    // ---- The menu ----------------------------------------------------------------------------------------
    // Its layout follows the menu of our Bloody Roar 4 recompilation.
    bool usesKeyInMenu(int key) { return key == KEY_F1 || key == kMenuKey || key == kFullscreenKey || key == KEY_ESCAPE; }

    // Takes a key or button away from whatever had it and says from what.
    std::string takeAway(int player, Slot slot, int code)
    {
        std::string from;
        for (int p = 0; p < kPlayers; ++p)
        {
            if (slot == Slot::Pad && p != player)
                continue; // each player has a controller of their own
            for (size_t i = 0; i < kInputCount; ++i)
                for (const Slot other : {Slot::Key, Slot::Key2, Slot::Pad})
                {
                    int &binding = g_players[p].binding(other, i);
                    if ((other == Slot::Pad) != (slot == Slot::Pad) || binding != code)
                        continue;
                    binding = 0;
                    from = (p != player ? "player " + std::to_string(p + 1) + "'s " : std::string()) + kInputs[i].label;
                }
        }
        return from;
    }

    void updateCapture()
    {
        if (g_capture.player < 0)
            return;
        if (IsKeyPressed(KEY_ESCAPE))
        {
            g_capture.player = -1;
            g_message.clear();
            return;
        }
        int found = 0;
        if (g_capture.slot != Slot::Pad)
        {
            for (int key = KEY_SPACE; key <= KEY_KB_MENU && !found; ++key)
                if (!usesKeyInMenu(key) && IsKeyPressed(key))
                    found = key;
        }
        else if (const Controller *controller = controllerOf(g_capture.player))
        {
            for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT && !found; ++b)
                if (padValue(controller->gamepad, 1 + b) > 0.5f)
                    found = 1 + b;
            for (int a = 0; a < 2 * SDL_GAMEPAD_AXIS_COUNT && !found; ++a)
                if (padValue(controller->gamepad, 100 + a) > 0.6f)
                    found = 100 + a;
            if (!g_capture.armed)
            {
                g_capture.armed = found == 0;
                return;
            }
        }
        if (!found)
            return;
        const std::string from = takeAway(g_capture.player, g_capture.slot, found);
        g_players[g_capture.player].binding(g_capture.slot, g_capture.input) = found;
        g_message = from.empty() || from == kInputs[g_capture.input].label ? "Saved." : "Taken from " + from + ".";
        g_capture.player = -1;
        saveSettings();
    }

    void swapControllers()
    {
        const Controller *first = controllerOf(0), *second = controllerOf(1);
        g_players[0].device = second ? second->id : "auto";
        g_players[1].device = first ? first->id : "auto";
        g_message = "Player 1 and player 2 swapped controllers.";
        saveSettings();
    }

    void drawControls()
    {
        const bool capturing = g_capture.player >= 0;
        ImGui::BeginDisabled(capturing);
        for (int p = 0; p < kPlayers; ++p)
        {
            if (p != 0)
                ImGui::SameLine();
            if (ImGui::RadioButton(("Player " + std::to_string(p + 1)).c_str(), g_shownPlayer == p))
            {
                g_shownPlayer = p;
                g_message.clear();
            }
        }
        ImGui::EndDisabled();
        for (int p = 0; p < kPlayers; ++p)
        {
            if (p != 0)
                ImGui::SameLine();
            if (ImGui::Checkbox(("Player " + std::to_string(p + 1) + " controls on").c_str(), &g_players[p].on))
                saveSettings();
        }
        Player &player = g_players[g_shownPlayer];
        const Controller *controller = controllerOf(g_shownPlayer);
        if (!player.on)
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.35f, 1.0f), "Off: player %d's keys and controller do nothing in the game.", g_shownPlayer + 1);

        ImGui::TextWrapped("Click a box, then press the new key or button. Right-click a box to clear it.");
        ImGui::TextDisabled("Controller: %s", controller ? controller->name.c_str() : g_shownPlayer == 0 ? "none connected" : "none (connect a second one)");
        if (ImGui::Button("Reset to defaults"))
        {
            setDefaultBindings(g_shownPlayer);
            // The default keys may have been given to the other player.
            for (int &key : g_players[1 - g_shownPlayer].keys)
                if (std::find(player.keys.begin(), player.keys.end(), key) != player.keys.end())
                    key = 0;
            for (int &key : g_players[1 - g_shownPlayer].keys2)
                if (std::find(player.keys.begin(), player.keys.end(), key) != player.keys.end())
                    key = 0;
            g_message = "Buttons are back to the defaults.";
            saveSettings();
        }
        ImGui::SameLine();
        if (ImGui::Button("Swap controllers"))
            swapControllers();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(150.0f);
        ImGui::SliderFloat("##deadzone", &player.deadzone, 0.0f, 0.9f, "Stick dead zone %.2f");
        if (ImGui::IsItemDeactivatedAfterEdit())
            saveSettings();
        ImGui::SameLine();
        ImGui::TextUnformatted(g_message.c_str());

        constexpr ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY |
                                          ImGuiTableFlags_SizingStretchSame;
        if (!ImGui::BeginTable("bindings", 4, flags))
            return;
        ImGui::TableSetupScrollFreeze(0, 1);
        for (const char *column : {"PS2 button", "Key", "Second key", "Controller"})
            ImGui::TableSetupColumn(column);
        ImGui::TableHeadersRow();
        ImGui::BeginDisabled(capturing);
        for (size_t i = 0; i < kInputCount; ++i)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            // Green while it is pressed.
            if (player.live[i] >= 0.4f)
                ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.4f, 1.0f), "%s", kInputs[i].label);
            else
                ImGui::TextUnformatted(kInputs[i].label);
            for (const Slot slot : {Slot::Key, Slot::Key2, Slot::Pad})
            {
                ImGui::TableNextColumn();
                int &binding = player.binding(slot, i);
                std::string text = slot == Slot::Pad ? padName(binding, controller ? controller->gamepad : nullptr) : keyName(binding);
                if (capturing && g_capture.input == i && g_capture.slot == slot)
                    text = "Press...";
                text += "##" + std::to_string(i * 3 + static_cast<size_t>(slot));
                if (ImGui::Button(text.c_str(), ImVec2(-1.0f, 0.0f)))
                {
                    g_capture = {g_shownPlayer, i, slot, false};
                    g_message = "Press Esc to cancel.";
                }
                if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
                {
                    binding = 0;
                    g_message.clear();
                    saveSettings();
                }
            }
        }
        ImGui::EndDisabled();
        ImGui::EndTable();
    }

    // ---- Speed -------------------------------------------------------------------------------------------
    PS2Runtime *g_runtime = nullptr;

    // The game keeps the strength of both motors for each controller (0x1F4C30, 0x40 bytes each) and lets their time run down
    // itself. SDL gets them again and again for a short time, so they stop when the game does.
    void vibrate()
    {
        static uint32_t lastPicture = 0;
        static double since = 0.0;
        static bool shakes[kPlayers] = {};
        static const bool trace = std::getenv("BR3_TRACE_VIBRATION") != nullptr;
        if (!g_runtime)
            return;
        const uint8_t *ram = g_runtime->memory().getRDRAM();
        uint32_t picture = 0;
        std::memcpy(&picture, ram + 0x001F4204u, sizeof(picture));
        if (std::exchange(lastPicture, picture) != picture)
            since = GetTime();
        const bool goes = GetTime() - since < 0.2 && !g_open && (IsWindowFocused() || !g_focusOnly);
        for (int p = 0; p < kPlayers; ++p)
        {
            const uint8_t *pad = ram + 0x001F4C30u + 0x40u * static_cast<uint32_t>(p);
            const uint16_t small = goes && pad[0x1C] ? 0xFFFFu : 0u, big = goes ? static_cast<uint16_t>(pad[0x1D] * 257u) : 0u;
            const bool on = small || big;
            if (trace && on != shakes[p])
                std::fprintf(stderr, "[br3:menu] player %d vibration %u %u\n", p + 1, big, small);
            if (on || shakes[p])
                if (const Controller *controller = g_players[p].on ? controllerOf(p) : nullptr; controller && controller->gamepad)
                    SDL_RumbleGamepad(controller->gamepad, big, small, on ? 200 : 0);
            shakes[p] = on;
        }
    }
    double g_fps = 0.0, g_vps = 0.0;

    // The game counts its pictures at 0x1F4204 (its main loop, 0x11E844), the console its vertical blanks.
    void measureSpeed()
    {
        static double since = -1.0;
        static uint32_t sinceFrames = 0;
        static uint64_t sinceTick = 0;
        uint32_t frames = 0;
        std::memcpy(&frames, g_runtime->memory().getRDRAM() + 0x001F4204u, sizeof(frames));
        const uint64_t tick = g_runtime->eeScheduler().currentVSyncTick();
        const double now = GetTime();
        if (since >= 0.0 && now - since < 1.0)
            return;
        if (since >= 0.0)
        {
            const uint32_t shown = frames - sinceFrames;
            // While it loads, the game uses that memory for something else.
            g_fps = shown <= 1000u ? shown / (now - since) : 0.0;
            g_vps = static_cast<double>(tick - sinceTick) / (now - since);
        }
        since = now;
        sinceFrames = frames;
        sinceTick = tick;
    }

    // In the corner of the picture.
    void showSpeed()
    {
        char text[64] = "";
        if (g_showFps)
            std::snprintf(text, sizeof(text), "FPS %.0f", g_fps);
        if (g_showVps)
            std::snprintf(text + std::strlen(text), sizeof(text) - std::strlen(text), "%sVPS %.0f", g_showFps ? "  " : "", g_vps);
        if (gs_renderer::debuggerShown())
            return; // it has had this picture's ImGui frame
        const bool mods = br3_mods::wantsToDraw();
        if (!text[0] && !mods)
        {
            gs_renderer::setPictureShapes(nullptr);
            return;
        }

        rlImGuiBegin();
        if (mods)
            br3_mods::drawOverlays();
        const ImGuiViewport *view = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(view->WorkPos.x + view->WorkSize.x - 6.0f, view->WorkPos.y + view->WorkSize.y - 6.0f),
                                ImGuiCond_Always, ImVec2(1.0f, 1.0f));
        ImGui::SetNextWindowBgAlpha(0.6f);
        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                                           ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoFocusOnAppearing;
        const bool shown = text[0] && ImGui::Begin("##speed", nullptr, flags);
        if (shown)
        {
            // Green: at the chosen speed, or at least at the console's.
            const double full = std::min(ps2_speed::vps(), ps2_speed::kNormal);
            const ImVec4 color = g_vps >= full * 0.95 ? ImVec4(0.45f, 1.0f, 0.45f, 1.0f)
                                 : g_vps >= full * 0.5 ? ImVec4(1.0f, 0.85f, 0.3f, 1.0f)
                                                 : ImVec4(1.0f, 0.45f, 0.4f, 1.0f);
            ImGui::TextColored(color, "%s", text);
        }
        if (text[0])
            ImGui::End();
        rlImGuiEnd();
        showImGuiOnPicture();
    }

    // ---- Settings page -----------------------------------------------------------------------------------
    constexpr struct
    {
        const char *name;
        const char *label;
    } kRenderers[] = {{"builtin", "PS2Recomp software"},
                      {"vulkan", "Vulkan (PCSX2)"},
                      {"dx11", "Direct3D 11 (PCSX2)"},
                      {"dx12", "Direct3D 12 (PCSX2)"},
                      {"software", "Software (PCSX2)"}};

    void applyRenderer()
    {
        g_rendererFromEnvironment = false;
        gs_renderer::request(g_renderer);
        saveSettings();
    }

    void toggleFullscreen()
    {
        ToggleBorderlessWindowed();
        if (!IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE))
            return;
        // An OpenGL window of exactly the screen's size can be given the whole screen by the graphics driver. PCSX2's
        // picture, a window inside it, then stays hidden behind the last picture of the built-in renderer. One row more
        // prevents that. It also avoids real (exclusive) fullscreen, which once crashed Windows with Bloody Roar 4 here.
        const int monitor = GetCurrentMonitor();
        SetWindowSize(GetMonitorWidth(monitor), GetMonitorHeight(monitor) + 1);
        ClearWindowState(FLAG_WINDOW_TOPMOST); // raylib keeps it above everything, also after Alt+Tab
    }

    // As in the Bloody Roar 4 menu: a switch with a number box next to it and a 50% to 200% slider (of 60) under both.
    // Returns true when the value is to be used, `done` when it is also to be saved.
    bool rateSetting(const char *label, bool &on, int &value, bool &done)
    {
        bool changed = ImGui::Checkbox(label, &on);
        done = done || changed;
        ImGui::BeginDisabled(!on);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70.0f);
        // Used once typing is finished: on the way to 120 the box says 1. An emptied box changes nothing.
        static bool typing = false;
        static char typed[8] = "";
        char text[8];
        std::snprintf(text, sizeof text, "%d", value);
        if (typing)
            std::memcpy(text, typed, sizeof text);
        ImGui::InputText("##vps", text, sizeof text, ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll);
        if (ImGui::IsItemActive())
        {
            typing = true;
            std::memcpy(typed, text, sizeof text);
        }
        else if (typing)
        {
            typing = false;
            if (const int number = std::atoi(text); number > 0)
            {
                value = std::clamp(number, ps2_speed::kMinVps, kNoVpsLimit);
                changed = done = true;
            }
        }
        ImGui::SetNextItemWidth(260.0f);
        int percent = (value * 100 + ps2_speed::kNormal / 2) / ps2_speed::kNormal;
        if (ImGui::SliderInt("##percent", &percent, 50, 200, value >= kNoVpsLimit ? "no limit" : "%d%%", ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp))
        {
            value = (percent * ps2_speed::kNormal + 50) / 100;
            changed = true;
        }
        done = done || ImGui::IsItemDeactivatedAfterEdit();
        ImGui::EndDisabled();
        return changed;
    }

    void drawSettings()
    {
        if (ImGui::Checkbox("Show FPS", &g_showFps))
            saveSettings();
        ImGui::TextDisabled("Now: FPS %.0f (pictures the game makes per second)", g_fps);
        if (ImGui::Checkbox("Show VPS", &g_showVps))
            saveSettings();
        ImGui::TextDisabled("Now: VPS %.0f (the console's speed: 60 is full speed)", g_vps);
        ImGui::TextDisabled("Shown in the bottom right corner while you play.");
        ImGui::Spacing();
        bool saveNow = false;
        if (rateSetting("Unlock VPS", g_vpsUnlocked, g_vpsLimit, saveNow))
            applySpeed();
        if (saveNow)
            saveSettings();
        ImGui::TextDisabled("Makes the whole game faster or slower, with its sound. Off: 60.");
        ImGui::TextDisabled("999 is no limit: as fast as this PC can. Pick less to hold it at that speed.");
        ImGui::Spacing();

        const char *current = g_renderer.name.c_str();
        for (const auto &r : kRenderers)
            if (g_renderer.name == r.name)
                current = r.label;
        if (ImGui::BeginCombo("Renderer", current))
        {
            for (const auto &r : kRenderers)
                if (ImGui::Selectable(r.label, g_renderer.name == r.name) && g_renderer.name != r.name)
                {
                    g_renderer.name = r.name;
                    g_message = std::string("Now drawing with ") + r.label + ".";
                    applyRenderer();
                }
            ImGui::EndCombo();
        }
        if (gs_renderer::status().failed)
            ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "That renderer could not start; using PS2Recomp's.");

        const bool scales = g_renderer.name != "builtin" && g_renderer.name != "software";
        const auto sizeName = [](int times)
        {
            char text[48];
            std::snprintf(text, sizeof(text), "%dx (%d x %d)%s", times, 640 * times, 448 * times, times == 1 ? ", like the PS2" : "");
            return std::string(text);
        };
        ImGui::BeginDisabled(!scales);
        const int upscale = scales ? static_cast<int>(g_renderer.upscale) : 1;
        if (ImGui::BeginCombo("Resolution", sizeName(upscale).c_str()))
        {
            for (const int times : {1, 2, 3, 4, 6, 8})
                if (ImGui::Selectable(sizeName(times).c_str(), times == upscale) && times != upscale)
                {
                    g_renderer.upscale = static_cast<float>(times);
                    applyRenderer();
                }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        ImGui::TextDisabled(scales ? "Changes right away, also during a fight."
                                   : "Software renderers always draw 1x. Vulkan and Direct3D can draw bigger.");
        struct Smoothing
        {
            int value;
            const char *label;
        };
        constexpr Smoothing kSmoothing[] = {{0, "Off"}, {1, "FXAA"}, {4, "SMAA"}, {2, "SSAA"}};
        const bool pcsx2 = g_renderer.name != "builtin";
        const int smoothing = !pcsx2 || (!scales && g_antialiasing == 2) ? 0 : g_antialiasing; // what this renderer makes of it
        const char *smoothingName = kSmoothing[0].label;
        for (const Smoothing &kind : kSmoothing)
            if (kind.value == smoothing)
                smoothingName = kind.label;
        ImGui::BeginDisabled(!pcsx2);
        if (ImGui::BeginCombo("Anti-aliasing", smoothingName))
        {
            for (const Smoothing &kind : kSmoothing)
                if ((scales || kind.value != 2) && ImGui::Selectable(kind.label, kind.value == smoothing) && kind.value != smoothing)
                {
                    g_antialiasing = kind.value;
                    saveSettings();
                }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if (!pcsx2)
            ImGui::TextDisabled("PS2Recomp's own renderer has none.");
        else if (scales && g_antialiasing == 2 && 448 * upscale < 2 * GetScreenHeight())
            ImGui::TextDisabled("SSAA needs a resolution twice as high as the window: %dx or more here.",
                                (2 * GetScreenHeight() + 447) / 448);
        else
            ImGui::TextDisabled("FXAA is quick, SMAA is sharper, SSAA at a high resolution looks best.");
        if (ImGui::Checkbox("Widescreen (16:9)", &g_widescreen))
        {
            fitWindow();
            saveSettings();
        }
        ImGui::TextDisabled("Shows more of the stage. Life bars and menus get wider, movies stay 4:3.");
        ImGui::Spacing();
        if (ImGui::Checkbox("Run VU1 on its own thread (faster)", &g_vu1Thread))
        {
            ps2_vu_thread::setEnabled(g_vu1Thread);
            saveSettings();
        }
        ImGui::Spacing();

        const bool fullscreen = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
        if (ImGui::BeginCombo("Window (F11)", fullscreen ? "Windowed fullscreen" : "Windowed"))
        {
            if (ImGui::Selectable("Windowed", !fullscreen) && fullscreen)
                toggleFullscreen();
            if (ImGui::Selectable("Windowed fullscreen", fullscreen) && !fullscreen)
                toggleFullscreen();
            ImGui::EndCombo();
        }
        static int size[2] = {};
        static bool typing = false; // keep what is being typed
        if (!typing)
            size[0] = GetScreenWidth(), size[1] = GetScreenHeight();
        ImGui::BeginDisabled(fullscreen);
        ImGui::SetNextItemWidth(160.0f);
        ImGui::InputInt2("Window width and height", size);
        typing = ImGui::IsItemActive();
        if (ImGui::IsItemDeactivatedAfterEdit())
            SetWindowSize(std::clamp(size[0], 320, 7680), std::clamp(size[1], 240, 4320));
        ImGui::EndDisabled();
        if (ImGui::Checkbox("Only take input while the window is focused", &g_focusOnly))
            saveSettings();
        ImGui::TextDisabled("Off: the controller also works while you are in another window.");
        ImGui::BeginDisabled(!ps2_text_window::available());
        if (ImGui::Checkbox("Show the text window", &g_textWindow))
        {
            ps2_text_window::show(g_textWindow);
            saveSettings();
        }
        ImGui::EndDisabled();
        ImGui::TextDisabled("The black window with messages. Off: they go to game-log.txt.");
        if (!g_message.empty())
            ImGui::TextWrapped("%s", g_message.c_str());
        ImGui::Separator();
        if (ImGui::Button("Reset to default"))
        {
            g_showFps = g_focusOnly = g_vu1Thread = true;
            ps2_vu_thread::setEnabled(true);
            g_showVps = g_textWindow = false;
            ps2_text_window::show(false);
            g_vpsUnlocked = false;
            g_vpsLimit = kNoVpsLimit;
            applySpeed();
            g_renderer = kDefaultRenderer;
            g_antialiasing = 0;
            if (std::exchange(g_widescreen, false))
                fitWindow();
            if (fullscreen)
                toggleFullscreen();
            g_message = "The settings are back to the defaults.";
            applyRenderer();
        }
        ImGui::SameLine();
        ImGui::TextDisabled("Everything on this page.");
    }

    // Debug aids: BR3_OPEN_MENU=0 (controls), 1 (settings) or 2 (mods) opens the menu on that page; BR3_SWITCH="seconds:renderer,..." picks
    // renderers while running (or a speed: vps120, anti-aliasing: aa1, widescreen: wide1, text window: text1); BR3_MENU_SHOT=<file.png> keeps a picture of the window, menu and debugger included.
    int g_forcedPage = -1;

    void debugAids()
    {
        static const auto start = std::chrono::steady_clock::now();
        static std::string script = std::getenv("BR3_SWITCH") ? std::getenv("BR3_SWITCH") : "";
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (const size_t colon = script.find(':'); colon != std::string::npos && now >= std::atof(script.c_str()))
        {
            const size_t comma = script.find(',');
            const std::string wanted = script.substr(colon + 1, comma == std::string::npos ? comma : comma - colon - 1);
            script = comma == std::string::npos ? "" : script.substr(comma + 1);
            std::fprintf(stderr, "[br3:menu] switching to %s\n", wanted.c_str());
            if (wanted.rfind("vps", 0) == 0)
            {
                ps2_speed::setVps(std::atoi(wanted.c_str() + 3));
                return;
            }
            if (wanted.rfind("aa", 0) == 0 || wanted.rfind("wide", 0) == 0 || wanted.rfind("text", 0) == 0)
            {
                if (wanted[0] == 'a')
                    g_antialiasing = knownAntialiasing(std::atoi(wanted.c_str() + 2));
                else if (wanted[0] == 't')
                    ps2_text_window::show(g_textWindow = wanted == "text1");
                else
                    g_widescreen = wanted == "wide1", fitWindow();
                return;
            }
            g_renderer.name = wanted;
            gs_renderer::request(g_renderer);
        }
    }

    void menuShot()
    {
        static const char *path = std::getenv("BR3_MENU_SHOT");
        static int frame = 0;
        if (!path || ++frame % 120 != 0)
            return;
        Image image = LoadImageFromScreen();
        ExportImage(image, path);
        UnloadImage(image);
    }

    bool overlay()
    {
        applyLook();
        static bool fitted = false;
        if (!std::exchange(fitted, true) && g_widescreen)
            fitWindow();
        pollControllers();
        debugAids();
        measureSpeed();
        const bool capturing = g_capture.player >= 0;
        updateCapture();
        if (!capturing)
        {
            if (IsKeyPressed(kMenuKey) || IsKeyPressed(KEY_ESCAPE))
                g_open = !g_open;
            if (IsKeyPressed(kFullscreenKey))
                toggleFullscreen();
            if (g_open && IsKeyPressed(KEY_F1))
            {
                g_open = false;
                gs_renderer::openDebugger();
            }
        }
        updatePlayers();
        vibrate();
        if (!g_open)
        {
            g_capture.player = -1;
            g_message.clear();
            showSpeed();
            menuShot();
            return false;
        }

        rlImGuiBegin();
        br3_mods::drawOverlays();
        const ImVec2 screen(static_cast<float>(GetScreenWidth()), static_cast<float>(GetScreenHeight()));
        // In the middle when it opens, and again when the window got another size, so that it is never cut off.
        static ImVec2 room;
        const bool resized = room.x != screen.x || room.y != screen.y;
        room = screen;
        const ImGuiCond when = resized ? ImGuiCond_Always : ImGuiCond_Appearing;
        ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.5f), when, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(std::min(600.0f, screen.x - 20.0f), std::min(520.0f, screen.y - 20.0f)), when);
        if (ImGui::Begin("Menu (F2)", &g_open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
        {
            if (ImGui::BeginTabBar("menu-tabs"))
            {
                // A key is only waited for while its page is showing.
                if (ImGui::BeginTabItem("Controls", nullptr, g_forcedPage == 0 ? ImGuiTabItemFlags_SetSelected : 0))
                {
                    drawControls();
                    ImGui::EndTabItem();
                }
                else
                {
                    g_capture.player = -1;
                }
                if (ImGui::BeginTabItem("Settings", nullptr, g_forcedPage == 1 ? ImGuiTabItemFlags_SetSelected : 0))
                {
                    drawSettings();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Mods", nullptr, g_forcedPage == 2 ? ImGuiTabItemFlags_SetSelected : 0))
                {
                    br3_mods::drawTab();
                    ImGui::EndTabItem();
                }
                g_forcedPage = -1;
                ImGui::EndTabBar();
            }
        }
        ImGui::End();
        rlImGuiEnd();
        showImGuiOnPicture();
        menuShot();
        return g_open;
    }
}

namespace br3
{
    void startMenu(PS2Runtime &runtime)
    {
        g_runtime = &runtime;
        loadSettings();
        ps2_vu_thread::setEnabled(g_vu1Thread);
        ps2_text_window::show(g_textWindow);
        if (const char *forced = std::getenv("PS2X_GS"); forced && *forced)
        {
            g_rendererFromEnvironment = true;
            g_renderer.name = forced;
        }
        else
        {
            gs_renderer::request(g_renderer);
        }
        if (const char *page = std::getenv("BR3_OPEN_MENU"))
        {
            g_open = true;
            g_forcedPage = std::atoi(page);
        }
        SetWindowTitle("Bloody Roar 3");
        SetExitKey(KEY_NULL); // raylib closes the game on Esc otherwise
        gs_renderer::setOverlay(overlay);
    }

    PadState padState(int port)
    {
        const uint64_t state = port >= 0 && port < kPlayers ? g_state[port].load(std::memory_order_relaxed) : kNeutral;
        return {static_cast<uint16_t>(state), static_cast<uint8_t>(state >> 16), static_cast<uint8_t>(state >> 24),
                static_cast<uint8_t>(state >> 32), static_cast<uint8_t>(state >> 40)};
    }
}
