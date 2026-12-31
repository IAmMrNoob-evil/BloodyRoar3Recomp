#pragma once
// The one door between the loader and what is known about the game. Another game would bring its own version of this.
#include <string>

struct br3_mod_api;
namespace br3_mods { struct Mod; }

namespace br3_mods::game
{
    bool isRightGame(const std::string &elfName);
    void fill(br3_mod_api &api); // the functions of the API that know the game
    size_t addFolder(Mod &mod); // the files in the mod's folder "files" replace those of the game. Gives how many
    void install(); // sets the hooks that the framework itself needs
}
