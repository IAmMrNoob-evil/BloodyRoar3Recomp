# Places in memory

The most useful places on one page. All for the US version, `SLUS_202.12`.

**The full list** is [`tools/br3/values.txt`](../../tools/br3/values.txt). It covers every place that changes while the game runs, and the more important fixed tables.
Ask it with [`values.py`](../../tools/br3/values.py), by address or by word:

```
python -I tools/br3/values.py 1F5294
python -I tools/br3/values.py fog
```

What is inside a fighter is on [Values of a fighter](fighter-values.md).

## Where the game keeps what

| From | What lies there |
|---|---|
| `0x100000` | the program |
| `0x1F3980` | drawing in 3D, letters |
| `0x1F4058` | pause, scratch places, picture, messages, camera, light, settings |
| `0x1F4C00` | text, controllers, the pen |
| `0x1F4E78` | memory store, tasks |
| `0x1F5150` | the match, the players |
| `0x1F5578` | everything that goes onto the memory card |
| `0x1F5D20` | fixed tables and texts |
| `0x20BF00` | fixed numbers with a point |
| `0x20C400` | smaller values of all parts |
| `0x20E080` | files, replay, loaded models and motions, sound |
| above | free memory. The fighters, scripts and files are here, at another place each time |

So a fighter, a round or a script has **no fixed address**. Always begin at a fixed place that holds its address, for example `0x1F54F8`.

## The program

| Address | Size | What it is |
|---|---|---|
| `0x1F4218` | 1 | which [screen](basics.md#the-screens) is running |
| `0x1F4219` | 1 | which viewer |
| `0x1F421A` | 1 | step of the screen: 1 runs, 0xF0 and up ends |
| `0x1F4204` | 4 | counts the pictures |
| `0x1F4212` | 1 | speed: 1 is 60 steps a second, 2 is 30 |
| `0x1F4058` | 2 | not 0: the game stands still |
| `0x1F405E` | 2 | the fight stands still for this many pictures |
| `0x1F430E`, `0x1F430F` | 1 | country, language |
| `0x1F4E90` | | the 32 rows of tasks |
| `0x1F4E78` | | the memory store |
| `0x20E4E8` | 4 | address of the list of all files |
| `0x20C4D4` | 4 | address of the table for sine and cosine |

## A match

| Address | Size | What it is |
|---|---|---|
| `0x1F5294` | 2 | [kind of game](fights.md#kinds-of-game) |
| `0x1F5292` | 2 | what is going on |
| `0x1F5288` | 4 | marks: 1 START does nothing, 4 or 8 a second player may join, 0x20 pause is allowed |
| `0x20D5F0` | 4 | [extra mode](fights.md#extra-modes) |
| `0x20D5F4` | 4 | unlocked extra modes |
| `0x1F4BD4` | 4 | new fighters: 1 Kohryu, 2 Uranus |
| `0x1F52C4` | 2 | time limit: 0 20 seconds, 1 40, 2 60, 3 90, 4 none, 5 1 second |
| `0x1F52C2` | 2 | rounds needed to win |
| `0x1F52B4` | 2 | life in percent |
| `0x1F52B6` | 2 | how many fights the arcade mode has |
| `0x1F52B8` | 2 | stage |
| `0x1F52BA` | 2 | number of the fight |
| `0x1F52AE`, `0x1F52B0` | 2 | fighter and costume of the opponent |
| `0x1F52BE` | 2 | strength of the computer |
| `0x1F52D4` | | order of the opponents, 0xC bytes each |
| `0x1F54F4` | 4 | address of [the round](fights.md#the-round) |
| `0x1F5394` | | [players](fights.md#a-player), 0x58 bytes each |
| `0x1F54F8`, `0x1F54FC` | 4 | addresses of the two [fighters](fighter-values.md) |

## Settings

| Address | What it is |
|---|---|
| `0x1F4BB0` | [options](menus.md#options) of the player |
| `0x1F4B70` | settings of the developers |
| `0x1F4B7C`, `0x1F4B7E` | which numbers are printed for fighter 1 and 2, see [Values of a fighter](fighter-values.md#printed-by-the-game-itself) |
| `0x1F4BA6` to `0x1F4BAE` | the times for [escaping](fighters.md#guarding) |
| `0x1F4C30` | [controllers](controllers.md#a-controller), 0x40 bytes each |
| `0x1F5C48` | button settings, 0x10 bytes for each player |
| `0x1F5628`, `0x1F5740`, `0x1F5858` | rankings: arcade, versus, survival |
| `0x1F5970` | records of the fighters, 0x2C bytes each |

## Messages

Filled in before a [message](basics.md#messages) is told. They only mean something right after that.

| Address | What it is |
|---|---|
| `0x1F4070` | a place or direction: x, y, z, 1 |
| `0x1F4080` | a second one |
| `0x1F421C` | how many have answered |
| `0x1F4220` | which effect |
| `0x1F4228` | what is meant |
| `0x1F422C`, `0x1F4230`, `0x1F4234` | three values for it |
| `0x1F4240` | which fighter |

## Picture and sound

| Address | What it is |
|---|---|
| `0x1F41B0`, `0x1F41B2` | width and height of the picture, 2 bytes each |
| `0x1F4304`, `0x1F4306` | moves the picture on the TV |
| `0x1F4310` | colour behind everything: red, green, blue, 2 bytes each |
| `0x1F41BC` | angle of view |
| `0x1F4458` | keeps things from looking too wide |
| `0x1F4520`, `0x1F4530` | place of the camera, and the place it looks at |
| `0x1F4650`, `0x1F46A0`, `0x1F46D0` | lights: directions, colours, light from everywhere |
| `0x1F4820` | fog: how fast it gets thicker, where it begins, thinnest, thickest, then its colour at `0x1F4830` |
| `0x1F4268` | effects over the picture: 1 a picture over everything, 2 grey behind the fighters, 4 white flash |
| `0x1F4270` | a fade runs |
| `0x1F6FA0` | wind |
| `0x20C474` | vibration on |
| `0x20E000` | sound: 4 music on, 0x20 effects on |

Camera, light and fog are filled in by scripts in every picture. A value that is changed there is gone one picture later, unless it is changed again.

## Fixed numbers worth trying

Nobody writes to these, so a change stays.

| Address | Now | What it does |
|---|---|---|
| `0x20BFC8` | 0.6 | damage in the extra mode high speed |
| `0x20BFB0` | 0.001 | how hard flying into a wall is |
| `0x20BFB4`, `0x20BFB8` | 0.2 | how much of his speed stays after a wall |
| `0x20BFDC` to `0x20BFF0` | | how the camera of the fight follows |
| `0x1F5188` | | strength of each opponent, for each difficulty |
| `0x1F6648` to `0x1F6718` | | what the [computer opponent](computer.md) can do at which strength |

## Functions to know

| Address | What it does |
|---|---|
| `0x11E788` | end of every picture |
| `0x124C04` | runs all tasks |
| `0x124D98` | tells a message |
| `0x123544`, `0x123424` | gets memory, gives it back |
| `0x11A09C` | loads a file |
| `0x149CE0` | starts a script |
| `0x136B78` | makes a fighter |
| `0x1364FC` | what a fighter does next |
| `0x13AAB4` | does everything of a hit |
| `0x13D86C` | life and beast gauge |
| `0x141E34` | camera of the fight |
| `0x1C5128` | plays sound and music |
| `0x10FEB0` | writes on the screen |

## How sure is this?

The values of a match, a round and a fighter were compared with 23 copies of the memory from a real match, and some were changed in the running game to
see what happens: damage, gauge, speed of the game, standing still, time, staggering, speed of an attack, and the prints of the developers. The mod that does it is
[`value_check`](../../tools/br3/test_mods/value_check/value_check.c). The others come from reading the code. A "?" in the full list is a guess.
