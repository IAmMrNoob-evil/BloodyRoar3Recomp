# Bloody Roar 3 on PC

Bloody Roar 3 (PS2, US version) as a normal Windows program, with support for mods.

The game's code is translated from PS2 code to PC code instead of being emulated. That is done with
[PS2Recomp](https://github.com/ran-j/PS2Recomp), and the picture is drawn by the graphics code of
[PCSX2](https://github.com/PCSX2/pcsx2).

**You need your own copy of the game.** Nothing of it is in here: no game files, and no code made from them either.
The installer makes the game on your PC, from your disc.

1. [Download this folder](https://github.com/IAmMrNoob-evil/BloodyRoar3Recomp/archive/refs/heads/main.zip) and unpack it to a short path, such as `C:\BR3`.
2. Drop your `.cue`, `.bin` or `.iso` onto **`Install.cmd`** and wait.
3. Start the game with **`Play.cmd`**. **F2** opens the settings.

> **Tested on one PC so far**, and not all of the game was played. [What is not tested](#what-is-not-tested) has the list. If something does not work
> for you, please say so.

**This recomp was made with AI.** The changes to PS2Recomp, the mod support, the example mods, the installer and the documentation were written with
Claude, an AI by Anthropic, with a person deciding what to make and trying it in the game.

## Contents

- [What you need](#what-you-need)
- [Installing](#installing)
- [Playing](#playing)
- [Mods](#mods)
- [What is not tested](#what-is-not-tested)
- [What is in this folder](#what-is-in-this-folder)
- [License and credits](#license-and-credits)

## What you need

- 64-bit Windows 10 or 11, and a graphics card with Vulkan or Direct3D 11/12.
- Your own copy of Bloody Roar 3, **US version (SLUS-20212)**: a `.cue` with its `.bin`, a `.bin` alone, or an `.iso`. Other versions do not work,
  because the translation and the mods are made for exactly this one. The installer checks it.
- About 6 GB of free space, and several GB more on drive C if you do not have the compiler yet.
- Microsoft's free **C++ compiler**. If it is missing, `Install.cmd` offers to download and install it.
- [Git](https://git-scm.com/download/win), only for [updating](#updating) with `Update.cmd`.

### Getting the compiler

**The easy way: let `Install.cmd` do it.** Type `Y` when it asks, allow it when Windows wants permission, and wait for Microsoft's installer. Then it goes
on by itself. By saying yes you accept [Microsoft's license terms](https://visualstudio.microsoft.com/license-terms/). If it says that Windows has to
restart, restart the PC and run `Install.cmd` again.

<details>
<summary><b>Installing it yourself</b></summary>

1. [Download the Build Tools](https://aka.ms/vs/stable/vs_buildtools.exe) and start it. If you have Visual Studio already, open **Visual Studio
   Installer** from the Start menu and click **Modify** instead.
2. Tick **Desktop development with C++**.
3. On the right, check that these are ticked:
   - **MSVC ... C++ x64/x86 build tools** (the compiler)
   - **Windows 11 SDK** (any version)
   - **C++ CMake tools for Windows**
4. Click **Install** or **Modify**, wait until it is done, and restart the PC.

It has to be version 2022 or newer. Only 2026 was tested.

</details>

## Installing

1. **Get this folder.** On GitHub, click **Code > Download ZIP**, then unpack it. Put it somewhere with a short path and no special letters, such as
   `C:\BR3`. The installer stops if the path is longer than 90 characters.
2. **Drop your `.cue`, `.bin` or `.iso` onto `Install.cmd`.** You can also put it into this folder and double-click `Install.cmd`, which finds it there
   or lets you choose it. A `.cue` needs its `.bin` next to it. If Windows shows a blue warning, that is because the file comes from the internet:
   **More info > Run anyway**.
3. **Wait.** It took 15 minutes on a PC with 16 threads and 32 GB of memory that had the compiler already. Slower PCs, or ones with less memory, need
   longer. The PC is busy during that time. Only downloading the compiler needs the internet.
4. **When it says "Ready"**, start the game with **`Play.cmd`**. The disc image is not needed anymore.

### What Install.cmd does

| It says | What happens |
|---|---|
| `Programs needed` | Looks for the C++ compiler and CMake, which comes with it |
| `Your copy of the game` | Checks that it is the right version, then copies the disc's files into `game`. Your disc image is not changed |
| `Recompiler` | Builds PS2Recomp, the program that translates PS2 code |
| `Translating the game to C++` | Turns the game's program into about 20,770 files of C++ code, on your PC, from your copy |
| `Building the renderer` | Builds PCSX2's graphics code |
| `Building the game (the long part)` | Compiles all of it into one program. It counts the files it has done |

**Do not share the finished program or the `game` folder**: they have the game's own code and files in them.

### If something goes wrong

After fixing the cause, run `Install.cmd` again. It skips what is done already.

| It says | Do this |
|---|---|
| `... program(s) missing` | Run it again and say yes to the download, or [install the compiler yourself](#getting-the-compiler) |
| `Windows has to restart first` | Restart the PC, run it again |
| `the download did not work` | Check the internet connection and run it again |
| `Microsoft's installer did not finish` | Check the free space on drive C, restart the PC, run it again |
| `this is not the US version` or `is not the original one` | You need an unchanged US disc, SLUS-20212 |
| `the path of this folder is too long` or `special letters` | Move the folder to a place like `C:\BR3` |
| `the game is running` | Close the game first |
| `... did not work` | The file in `logs` that it names has the details |

If the PC gets too slow or runs out of memory while it builds, let it compile fewer files at once, 4 for example:

    powershell -ExecutionPolicy Bypass -File tools\install.ps1 -Jobs 4

### Updating

**Double-click `Update.cmd`.** It gets the newest version from GitHub and builds only what the changed files are used in. A small update takes a few
minutes. When it changes something that all of the game's code uses, it takes about as long as the first time, and the window says so.

- It needs [Git](https://git-scm.com/download/win), installed with its normal settings.
- It works for a folder from a ZIP too. The first time, it connects the folder to GitHub.
- Your saves, settings, own mods and the game's files stay. If you changed one of our files and the update changes it too, nothing is updated, and it says
  which file it is.

**Moved the folder?** The game still starts. The next `Install.cmd` or `Update.cmd` that builds something builds everything again.

**To remove it**, delete the folder. Saves are in `game\mc0` and `game\mc1`, so copy those first if you want to keep them.

## Playing

| PS2 | Player 1 | Player 2 |
|---|---|---|
| D-pad | arrow keys | I, K, J, L |
| Left stick | WASD | |
| Cross, circle, square, triangle | X, C, Z, V | M, comma, N, full stop |
| L1, R1, L2, R2 | Q, E, left Shift, right Shift | U, O, Y, P |
| Start, select | Enter, Tab | Backspace, backslash |

Controllers work as well, for both players. To feel hits, turn vibration on in the game itself, under **OPTIONS > GAME SETTINGS**.

**Saving:** the game does not save by itself at first. Turn **AUTO SAVE** on under **OPTIONS > SAVE OPTIONS**, or choose SAVE there. A save is loaded by
itself when the game starts.

| Key | |
|---|---|
| **F2** or Esc | opens the menu: controls, settings and mods |
| **F11** | fullscreen on or off. It is a window without a border, so Alt+Tab works as usual |
| **F1**, with the menu open | a debugger that shows what the game does inside |

### Settings

They are in **F2 > Settings** and change right away, also in a fight.

| Setting | What it does |
|---|---|
| Renderer | Vulkan is the normal one. Direct3D 11 and 12 look the same. The software ones draw on the processor and are slower |
| Resolution | draws the game up to 8 times as wide and high. For Vulkan and Direct3D |
| Anti-aliasing | FXAA is quick, SMAA is sharper, SSAA looks best but needs a high resolution. Off at first |
| Widescreen (16:9) | shows more of the stage at the sides. Life bars and menus get wider too, movies stay 4:3. Off at first |
| Unlock VPS | how fast the whole game runs, with its sound. 60 is normal, 999 is as fast as your PC can |
| Show FPS, Show VPS | counters in the corner |
| Run VU1 on its own thread | faster. Leave it on |
| Window, width and height | windowed or fullscreen, and how big |
| Only take input while the window is focused | off: the controller also works while you are in another window |
| Show the text window | the game's messages, for finding problems. While it is hidden they go to `game\game-log.txt` |

## Mods

> [!CAUTION]
> **Only use mods from people you trust.** A mod with a `.dll` is a real program: it can do **anything** on your PC that you can, such as read, change or
> delete your files. The game does not check mods and cannot stop them.

**To add a mod**, put its folder into `mods` and start the game again. It is on right away; **F2 > Mods** switches it off, and has its settings.

### The example mods

They are in [`documentation/moddingexamples`](documentation/moddingexamples/README.md), with their code. **Drop the folder of one onto `BuildMod.cmd` there**: that builds it and
puts it into `mods`. Some are useful for playing and for making mods:

| Mod | What it does |
|---|---|
| `workshop` | watch motions and attacks frame by frame, change them, and copy the result as code. F8 in a fight |
| `more_memory` | gives the game more than the 32 MB of a PS2, for big models and stages |
| `unrandomizer` | takes chance out of the game, so that the same buttons give the same fight. Not finished, see [its page](documentation/moddingexamples/unrandomizer/README.md) |
| `memory_recorder` | saves a report when the game freezes, to find out why. **The report has pieces of the game in it, so do not post it publicly** |
| `game_mcp` | lets an AI see and control the running game. Off until you switch it on |
| `easy_mod` | the one to start from when you make your own |

### Making one

Everything in the game is an object that a mod can read and change. This is a whole mod:

```cpp
#include "br3.h"

void start()
{
    events.everyFrame([] {
        if (match.players[0].health < 20)
            match.players[0].health = 100;
    });
}
```

| You want to | Go to |
|---|---|
| change models, pictures, moves or sounds without code | [Files](documentation/moddingapi/files.md) |
| write a mod in C++, or in plain C | [Mods in C++](documentation/moddingapi/cpp.md), [Your first mod](documentation/moddingapi/first-mod.md) |
| change fighters, stages and animations in Blender | [The Blender plugin](documentation/moddingapi/blender.md), `tools/blender/io_bloody_roar_3.zip` |
| add stages, costumes and fighters | [Additions](documentation/moddingapi/additions.md). They are in a list that R2 opens on the select screen |
| see everything a mod can do | [The modding API](documentation/moddingapi/README.md) |
| know how the game works inside | [How the game works](documentation/game/README.md) |

The scripts in `tools` take files, pictures and sounds out of the game and put them back. They need [Python](https://www.python.org/downloads/). **What you take
out of the game is only for you**: do not share it, also not changed.

## What is not tested

- **Any PC but one.** That one has an AMD graphics card.
- **Downloading the compiler** with `Install.cmd`. The PC had it already.
- **All of the game.** Fights, arcade mode and two players were played, but not every fighter, nor the endings and all the other modes.

**Known problem:** very rarely the game froze or its window stopped reacting. The cause is not known yet. If that happens to you, the `memory_recorder` mod
helps to find it.

## What is in this folder

| | |
|---|---|
| `Install.cmd`, `Play.cmd`, `Update.cmd` | make the game, start the game, get the newest version |
| `mods` | where mods go |
| `documentation` | how to make mods, example mods, and how the game works inside |
| `tools` | the installer, the Blender plugin and scripts for the game's files |
| `recomp` | the settings for translating the game, our fixes for it and the F2 menu |
| `PS2Recomp` | PS2Recomp with our changes for this game and the mod support |
| `third_party` | the parts of PCSX2 and other projects that are used, with their licenses |
| `self` | [how this project went](self/JOURNEY.md) |

It is based on PS2Recomp [`d21b8ac`](https://github.com/ran-j/PS2Recomp/commit/d21b8ac) and PCSX2 [`a860926`](https://github.com/PCSX2/pcsx2/commit/a860926).
PS2Recomp's parts for Android and PS Vita, its Studio, its analyzer and its tests are left out; get them from its own repository if you want them.

The installer adds `game`, `logs`, `recomp\work`, `PS2Recomp\out`, `PS2Recomp\ps2xRuntime\src\runner` and `third_party\pcsx2\build`.

## License and credits

GPL-3.0, like PS2Recomp and PCSX2; see [LICENSE](LICENSE). The parts of other projects keep their own licenses, see [third_party](third_party/README.md).

- [PS2Recomp](https://github.com/ran-j/PS2Recomp) by ran-j and contributors: the recompiler and the runtime
- [PCSX2](https://github.com/PCSX2/pcsx2) by the PCSX2 team: the graphics code
- [PCSX2's patches](https://github.com/PCSX2/pcsx2_patches): the number for widescreen
- [SMAA](https://github.com/iryoku/smaa) by Jorge Jimenez and others, and FXAA by Timothy Lottes: anti-aliasing
- raylib, Dear ImGui, SDL, FFmpeg, shaderc and the other libraries in [third_party](third_party/README.md)

Bloody Roar 3 was made by Eighting and published by Hudson Soft and Activision. This project has nothing to do with them.
