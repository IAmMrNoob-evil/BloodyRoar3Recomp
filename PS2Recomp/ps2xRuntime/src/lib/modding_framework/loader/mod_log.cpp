// The log of the mods: the last lines for F2, and all of them in mods/mods.log and on the console.
#include "internal.h"

#include <cstdio>
#include <deque>
#include <fstream>
#include <mutex>

namespace br3_mods
{
    namespace
    {
        std::mutex g_lock;
        std::deque<std::string> g_lines;
        std::ofstream g_file;
        constexpr size_t kKeep = 300;
        constexpr size_t kLongest = 1000;
        size_t g_written = 0;
        constexpr size_t kMostInFile = 200000; // lines: a mod that logs every picture must not fill the disk
    }

    void addLog(const std::string &text)
    {
        const std::string line = text.size() > kLongest ? text.substr(0, kLongest) + "..." : text;
        std::lock_guard lock(g_lock);
        g_lines.push_back(line);
        if (g_lines.size() > kKeep)
            g_lines.pop_front();
        std::fprintf(stderr, "%s\n", line.c_str());
        if (g_file && g_written++ < kMostInFile)
            g_file << line << std::endl;
    }

    std::vector<std::string> logLines()
    {
        std::lock_guard lock(g_lock);
        return {g_lines.begin(), g_lines.end()};
    }

    void openLogFile(const std::filesystem::path &file)
    {
        std::lock_guard lock(g_lock);
        g_file.open(file, std::ios::trunc);
    }
}
