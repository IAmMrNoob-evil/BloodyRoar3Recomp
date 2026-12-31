# Example mods

Each folder is a whole mod. **Drop one onto `BuildMod.cmd`** and it is in `mods`, for the next start of the game. How it all works is on the pages of the
[modding API](../moddingapi/README.md).

| Example | Shows how to | Code |
|---|---|---|
| [`template_files`](template_files/mod.ini) | replace files of the game. A folder to copy | none |
| [`easy_mod`](easy_mod/easy_mod.cpp) | do most things in C++, with [`br3.h`](../moddingapi/cpp.md). **Start here** | short |
| [`workshop`](workshop/workshop.cpp) | **A tool**: watch motions and attacks frame by frame, change them, copy the result as code. F8 in a fight | long |
| [`memory_recorder`](memory_recorder/memory_recorder.cpp) | **A tool**: finds out why the game froze. It writes down what the game loads and saves the memory when it stands still | long |
| [`game_mcp`](game_mcp/game_mcp.cpp) | **A tool**: lets an AI like Claude see and play the running game, see [below](#the-game-for-an-ai) | long |
| [`more_memory`](more_memory/more_memory.cpp) | give the game more than the 32 MB of a PS2, for big models and stages | short |
| [`unrandomizer`](unrandomizer/unrandomizer.cpp) | take chance out of the game: the same buttons at the same time give the same fight. Not finished, see [its page](unrandomizer/README.md) | short |
| [`top_hat`](top_hat/top_hat.cpp) | hang a model on a fighter and write inside the game's picture | short |
| [`hello_mod`](hello_mod/hello_mod.c) | draw a text, hook a function, have a setting in F2, in C | short |
| [`fight_helper`](fight_helper/fight_helper.c) | read and change life, gauge, damage and time | medium |
| [`fight_look`](fight_look/fight_look.c) | change the camera, hide the bars, play music, read the controller | medium |
| [`motion_numbers`](motion_numbers/motion_numbers.c) | show which motion each fighter plays, for changing it in Blender | medium |
| [`own_motion`](own_motion/own_motion.c) | start a new motion, made in Blender: the fighter waves with L3 | short |
| [`outfit_swap`](outfit_swap/outfit_swap.c) | read files of the game and put them in the place of others | short |

## The game for an AI

`game_mcp` lets an AI program such as Claude Code take pictures, press buttons, stop the game and go on frame by frame, use most of the modding API, and read what happened. It is handy for
trying out mods.

It speaks MCP over HTTP at `http://127.0.0.1:8796/mcp`. Only programs on your own PC reach it, and it is off until you switch it on. **While it is on, any program on your PC can use it**, and it can
change the game's memory. Switch it off when you are done.

1. Drop the folder onto `BuildMod.cmd`.
2. Start the game, open **F2 > Mods > Game MCP** and switch it on. It stays on for the next start.
3. Tell your AI program the address. For Claude Code, in the folder you work in: `claude mcp add --transport http bloody-roar-3 http://127.0.0.1:8796/mcp`
4. Start the AI program **after** the game.

| Tool | |
|---|---|
| `game_info` | screen, mode, match, both fighters, stage, camera, cursors |
| `screenshot` | the window now, not while it is minimized |
| `press_buttons` | buttons of a controller, one step after the other |
| `wait` | some frames, or until a screen or a state of the match |
| `freeze` | stands the game still, or runs a number of frames |
| `events` | hits, moves, rounds and screens since the last call |
| `do` | uses the API: `player.heal`, `camera.distance`, `stage.parts.hide` ... The tool lists them all |
| `read_memory`, `write_memory`, `call_function` | for the game's insides |
