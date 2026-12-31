# How the game works

These pages explain what happens inside Bloody Roar 3. They are for anyone who wants to change the game or is curious.

| You want to know | Go to |
|---|---|
| How the game runs, picture by picture | [The basics](basics.md) |
| How the parts work together, from a button to a hit to the next fight | [How it all works together](together.md) |
| What the game's own script language can do | [Scripts](scripts.md) |
| How matches, rounds and game modes work | [Fights](fights.md) |
| What a fighter is, and how it chooses what to do | [Fighters](fighters.md) |
| Every value inside a fighter: life, place, attack, buttons, marks | [Values of a fighter](fighter-values.md) |
| How hits, damage, guarding and the beast gauge work | [Hits and damage](hits.md) |
| How a button press becomes a move | [Controllers and commands](controllers.md) |
| How the computer opponent thinks | [Computer opponent](computer.md) |
| How replays and the practice mode work | [Replay and practice](replay.md) |
| How models, animations, hair and clothes work | [Models and animations](models.md) |
| What stands where in `.TTM`, `.TI` and `.MOT` files | [Files of models and motions](model-files.md) |
| How stages, walls, floors and the camera work | [Stages and camera](stages.md) |
| How sparks, trails and other effects work | [Effects](effects.md) |
| How the picture is drawn, and how to write text on it | [Drawing](drawing.md) |
| How sound effects, music and movies are played | [Sound and movies](sound.md) |
| Where the game keeps its files, and what their names mean | [Files](files.md) |
| Menus, rankings, unlocking and the memory card | [Menus and saving](menus.md) |
| Which hidden menus and test programs are still in the game | [Developer leftovers](developers.md) |
| Where something is in the game's memory | [Places in memory](memory.md) |
| What all the files in the runner are, and how to read them | [The runner](runner.md) |

## Reading these pages

- **Version:** everything is for the US version, `SLUS_202.12`. Addresses are different in other versions.
- **`0x12C3B4`** is an address: either a function or a place in memory.
- **`+0x254`** is a distance from the start of something, for example of a fighter.
- **A picture** is one frame. The game runs at 60 pictures a second.
- **An angle** goes from 0 to 65536 for a full turn, nearly everywhere in the game. `0x4000` is a quarter.

## Finding a function

The recompiler turned each function of the game into a C++ file in `PS2Recomp/ps2xRuntime/src/runner`. The address is at the end of the
file's name, so `0x13AAB4` is in `FUN_0013aab4_0x13aab4.cpp`. Lines that begin with `//|` are our explanations.
If your runner has none yet, `python -I tools/br3/annotate.py` puts them in. Do it again after the runner was made again. Nothing has to be built for it.
[The runner](runner.md) says how to read such a file.

The same explanations are in [`tools/br3/runner_notes`](../../tools/br3/runner_notes/), one text file per topic, which is easier to search.
Change them there, not in the runner: the runner is made by a program, and `tools/br3/annotate.py` puts the notes back in.

## How sure is this?

All of this comes from **reading the code**, together with the texts and names that the developers left in it. [How it all works together](together.md) was
watched in the running game, and the main values of a match and a fighter were compared with it and tried out. Most of the rest was not. Pages say so where something is a guess.
