# Modding API

A mod is a folder in `mods`. It can replace files of the game, run your own code, or both.

**New here?** Without code, start with [Files](files.md). With code, start with [Mods in C++](cpp.md), the easy way. In plain C it is [Your first mod](first-mod.md).

## What a mod can do

| Page | What it is about |
|---|---|
| [Mods in C++](cpp.md) | **The easy way**: `match.players[0].health = 100;` |
| [Your first mod](first-mod.md) | From an empty folder to a text on the screen, in C |
| [Files](files.md) | Your own models, pictures, moves and sounds in the place of the game's, also without code |
| [Fights](fights.md) | Life, gauge, time, rounds, hits, damage |
| [Models, pictures and motions with Blender](blender.md) | Changing fighters and stages, their pictures and animations |
| [New motions](motions.md) | Your own animations, started by your mod |
| [Camera](camera.md) | Distance, angle, your own camera |
| [Sound](sound.md) | Effects and music, also to change or silence them |
| [Effects](effects.md) | Sparks and flashes at a place |
| [Controllers](controllers.md) | What is pressed, and pressing for the player |
| [Bars and texts of a fight](hud.md) | Hide or move the timer, bars and names |
| [Attacks and combos](attacks.md) | Attacks of your own, changing the game's |
| [Menus](menus.md) | Lines and pages in the pause menu, the options and the main menu, and changing the game's own |
| [New stages, costumes and fighters](additions.md) | Added to the game's own ones, also without code |
| [Drawing in the game, and models](in-the-picture.md) | Hats, things in the stage, pictures, the pause menu |
| [Drawing and settings](drawing-and-settings.md) | Text and shapes over the game, your own settings in F2 |
| [Memory and hooks](memory-and-hooks.md) | Everything that has no function of its own yet |
| [How mods run](how-mods-run.md) | Order, threads, what happens when one crashes |
| [When something goes wrong](problems.md) | What the messages in F2, Mods mean |
| [All functions](reference.md) | One list of everything |

The API is one file in plain C: [`br3_mod_api.h`](../../PS2Recomp/ps2xRuntime/src/lib/modding_framework/include/br3_mod_api.h).
For C++ there is [`br3.h`](../../PS2Recomp/ps2xRuntime/src/lib/modding_framework/include/br3.h) on top of it, with objects in the place of functions. How the game itself works is in [documentation/game](../game/README.md).

## Versions

| Version | New |
|---|---|
| 1 | log, memory, hooks, calling the game, drawing, settings |
| 2 | fights |
| 3 | files |
| 4 | camera, sound, effects, controllers, bars and texts of a fight |
| 5 | new motions |
| 6 | text boxes and windows |
| 7 | drawing inside the game, models, pause menu, new stages, costumes and fighters, lists, tabs, mouse |
| 8 | more memory, slots, locks and health of fighters, pages and lines in menus, shapes in the stage |

New functions are only added at the end, so an old mod keeps working. A mod asks for what it needs:

```c
if (api->version < 3)
    return 0; /* the mod does not start */
```
