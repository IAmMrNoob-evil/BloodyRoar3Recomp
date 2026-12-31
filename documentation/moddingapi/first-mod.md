# Your first mod

This page is for C. In C++ it is shorter, see [Mods in C++](cpp.md).

You need Visual Studio or its Build Tools with C++, the same as for building the game.

## 1. A folder

Make a folder with two files, for example `my_mod`.

`mod.ini`:

```ini
name=My mod
version=1.0
author=me
description=Shows the life of both fighters.
dll=my_mod.dll
```

`my_mod.c`:

```c
#include "br3_mod_api.h"
#include <stdio.h>

static const br3_mod_api *api;

static void draw(void *user)
{
    br3_fighter one, two;
    char line[64];
    if (!api->get_fighter(0, &one, sizeof one) || !api->get_fighter(1, &two, sizeof two))
        return; /* there is no fight */
    snprintf(line, sizeof line, "%d : %d", one.life, two.life);
    api->draw_text(300, 80, BR3_RGBA(255, 255, 0, 255), 0, line);
}

BR3_MOD_EXPORT int br3_mod_init(const br3_mod_api *table)
{
    api = table;
    if (api->version < 2)
        return 0;
    api->on_draw(draw, 0);
    return 1;
}
```

`br3_mod_init` runs once, before the game begins. Here a mod says what it wants to be called for. It gives back 1 if it wants to run.

## 2. Build it

Drop the folder onto `BuildMod.cmd` in [`documentation/moddingexamples`](../moddingexamples/README.md). It builds the mod and puts it into `mods`.
The game has to be closed for that.

## 3. Try it

Start the game. **F2, Mods** shows if your mod is running, and what went wrong if it is not. The numbers appear in the first fight.

## And then

- [`hello_mod`](../moddingexamples/README.md) shows a hook and a setting in F2.
- [`fight_helper`](../moddingexamples/README.md) reads and changes a fight.
- To give your mod to others, send them its folder from `mods`. They need no compiler. No files of the game may be in it.
