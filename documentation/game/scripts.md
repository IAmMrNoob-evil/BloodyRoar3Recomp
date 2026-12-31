# Scripts

The developers wrote their own small language. Its files end in `.SEQ`, and there are 71 of them.

| File | What it runs |
|---|---|
| `CMN/001/0000.SEQ` | the course of a match |
| `CHR/xxx/0000.SEQ` | a fighter: loading, and what each move does |
| `CHR/xxx/0010.SEQ` | the computer opponent for that fighter |
| `CHR/xxx/1000.SEQ` | the fighter's own effects |
| `CHR/CMN/1000.SEQ` | effects that all fighters share |
| `STG/nnn/0000.SEQ`, `0100.SEQ` | a stage, and the moving things in it |
| `ISSHIKI/SELECT/SELECT.SEQ` | character and stage select |
| `ISSHIKI/TITLE/TITLE.SEQ` | the title |
| `ISSHIKI/ENDING/ENDING.SEQ` | the stories and endings |
| `ISSHIKI/EASYSEL/EASYSEL.SEQ` | the simple select screen |

## How they run

- `0x149CE0` starts a script from a file. It then runs as a [task](basics.md#tasks), with `0x14EECC` as its function.
- A script can have several **threads** that run at the same time, `0x60` bytes each.
- `0x14EFA0` runs a script for one picture: each thread goes on until it waits.
- A script can have a part for a message and a part for its end.

| Place in a thread | What it is |
|---|---|
| `+0x00` | how long it still waits, `0x100` is one picture |
| `+0x4C` | result of the last command |
| `+0x54` | answer of the last comparison |
| `+0x58` | where it is in the script, 0 when it has ended |
| `+0x5C` | its stack |

## A command

A command begins with 4 bytes:

| Byte | What it is |
|---|---|
| 0 | the group |
| 1 | the number inside the group |
| 2, 3 | which values it works with |

Longer commands have more data behind that. A value (`0x14A218`) can be:

| Value | Where it comes from |
|---|---|
| 0 to 0x17 | the thread |
| 0x18 to 0x2F | the whole script |
| 0x30 and up | the game itself, for example 0x32 the controllers, 0x3C the match and its fighters (`0x14A110`) |
| + 0x40, + 0x80 | what lies at that address, plus a distance |

After a comparison the answer is below 0, 0 or above 0. The jumps then look at it.

## The groups

The table at `0x1F64A0` says which function does which group.

| Group | Function | What it is for |
|---|---|---|
| 0x00 | `0x14A694` | end, print |
| 0x01 | `0x14A86C` | wait, threads, jumps, calls |
| 0x02 | `0x14AF04` | other scripts, tasks and messages |
| 0x03 | `0x14B31C` | copy values |
| 0x04 to 0x06 | `0x14B450`, `0x14BA18`, `0x14C068` | whole numbers of 32, 8 and 16 bits |
| 0x07 | `0x14C6B8` | numbers with a point |
| 0x08 | `0x14CC10` | addresses |
| 0x09 to 0x0B | `0x14D314`, `0x14D658`, `0x14E154` | four numbers together, places and directions, matrices |
| 0x0C | `0x14E6A8` | colours |
| 0x0D, 0x0E | `0x14F3C0`, `0x14F68C` | memory, files |
| 0x0F to 0x11 | `0x14FAF4`, `0x150168`, `0x150AE0` | model files and pictures, models, motions |
| 0x12 | `0x1511A0` | shapes that touch each other |
| 0x13 | `0x151E4C` | pause, and the short stop when a hit lands |
| 0x14 | `0x151F28` | sound and music |
| 0x15 | `0x1521A8` | print into a file |
| 0x16 | `0x1522FC` | drawing on the screen |
| 0x18, 0x19 | `0x1530E8`, `0x153B18` | light and fog, view |
| 0x1A | `0x153F18` | hair and clothes |
| 0x1B | `0x1547D4` | extra commands of a fight |
| 0x1C to 0x1E | `0x155288`, `0x1559C8`, `0x158600` | effects |
| 0x1F, 0x20 | `0x159078`, `0x1596C4` | pictures and text in menus, whole menus |
| 0x21 | `0x15A2A4` | life bars and beast gauges |
| 0x22 | `0x15A93C` | texts, numbers, movies, volumes |
| 0x23 to 0x25 | `0x15C218`, `0x15C41C`, `0x15C4F4` | match, players, rounds |
| 0x26, 0x27 | `0x15C75C`, `0x15CA48` | fighters, attacks |
| 0x28, 0x29 | `0x15D1C0`, `0x15D8D0` | camera, stage |
| 0x2A | `0x15DB50` | what a move does with the fighter |
| 0x2B | `0x15FE84` | replay |
| 0x2C | `0x160098` | computer opponent |

What each number inside a group does is written in the runner files, right above the place that does it, and in
[`scripts.txt`](../../tools/br3/runner_notes/scripts.txt).

## The commands that make a move

Groups `0x27` and `0x2A` are the ones to know for changing moves. In group `0x27`:

| Number | What it does | Name by the developers |
|---|---|---|
| 0 | starts an animation | |
| 4 | puts a hit ball on a bone | `anm_atktouch` |
| 5 | power of the attack | `anm_atkpow` |
| 6 | direction of the push | |
| 7 | from when, and for how long, it hits | `anm_atktime` |
| 8, 9 | changes into the beast, or back | |
| 12, 13, 14 | turns an attack back at the other one | |
| 18 | speed of the animations | |
| 19 | hit ball between two bones | |

The names in the last column come from the developers' move editor, see [Developer leftovers](developers.md).

[`tools/seq.py`](../../tools/seq.py) shows a `.SEQ` file as readable text: `python tools/seq.py FILE.seq`. Where text or numbers stand between the commands it guesses, and marks that with `??`.
There is no tool yet that turns the text back into a file.
