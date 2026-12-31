#pragma once

#include <filesystem>
#include <string>

// The console window with the runner's messages. It is hidden unless show(true) is called; until then the messages go to a file.
// Windows only, and only when the runner has no other place for them: started with its output sent to a file, or built with
// PS2X_SHOW_WINDOWS_CONSOLE, everything stays as it is and available() is false.
namespace ps2_text_window
{
    void start(const std::filesystem::path &logFile);
    bool available();
    void show(bool on);
    // The game could not start: says why in a message box, as nobody sees the messages.
    void failed(const std::string &why);
}
