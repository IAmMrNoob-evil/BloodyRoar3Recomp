#if defined(_WIN32)
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "runtime/ps2_text_window.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>

namespace
{
    std::filesystem::path g_log;
    bool g_available = false, g_shown = false;

    bool goesElsewhere()
    {
        if (GetConsoleWindow())
            return true;
        for (const DWORD which : {STD_OUTPUT_HANDLE, STD_ERROR_HANDLE})
        {
            const HANDLE handle = GetStdHandle(which);
            const DWORD type = handle && handle != INVALID_HANDLE_VALUE ? GetFileType(handle) : FILE_TYPE_UNKNOWN;
            if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE)
                return true;
        }
        return false;
    }

    // Both streams add to the end, so that neither writes over the other.
    void sendTo(const std::filesystem::path &target)
    {
        // Not _wfreopen_s: that one locks the file, and the second stream could not open it. A stream must never stay closed,
        // as the next message would end the game.
        for (FILE *stream : {stdout, stderr})
            if (!_wfreopen(target.c_str(), L"a", stream))
                (void)_wfreopen(L"NUL", L"a", stream);
        std::setvbuf(stderr, nullptr, _IONBF, 0);
        std::cout.clear();
        std::cerr.clear();
    }

    std::string endOfLog()
    {
        constexpr std::streamoff kMost = 64 * 1024;
        std::ifstream file(g_log, std::ios::binary | std::ios::ate);
        if (!file)
            return {};
        const std::streamoff size = file.tellg();
        file.seekg(size > kMost ? size - kMost : 0);
        return {std::istreambuf_iterator<char>(file), {}};
    }
}

namespace ps2_text_window
{
    void start(const std::filesystem::path &logFile)
    {
        if (goesElsewhere())
            return;
        g_available = true;
        g_log = logFile;
        std::ofstream(g_log, std::ios::trunc);
        sendTo(g_log);
    }

    bool available() { return g_available; }

    void show(bool on)
    {
        if (!g_available || on == g_shown)
            return;
        if (on)
        {
            if (!AllocConsole())
                return;
            SetConsoleTitleW(L"Messages - closing this window closes the game");
            SetConsoleOutputCP(CP_UTF8);
            // Without this, a click into the window would hold the game until a key is pressed.
            const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
            if (DWORD mode = 0; GetConsoleMode(input, &mode))
                SetConsoleMode(input, (mode | ENABLE_EXTENDED_FLAGS) & ~static_cast<DWORD>(ENABLE_QUICK_EDIT_MODE));
            std::fflush(stdout);
            const std::string before = endOfLog();
            sendTo(L"CONOUT$");
            std::fwrite(before.data(), 1, before.size(), stderr);
        }
        else
        {
            sendTo(g_log);
            FreeConsole();
        }
        g_shown = on;
    }

    void failed(const std::string &why)
    {
        if (g_available || !goesElsewhere())
            MessageBoxA(nullptr, why.c_str(), "The game could not start", MB_OK | MB_ICONERROR);
    }
}
#else
#include "runtime/ps2_text_window.h"

namespace ps2_text_window
{
    void start(const std::filesystem::path &) {}
    bool available() { return false; }
    void show(bool) {}
    void failed(const std::string &) {}
}
#endif
