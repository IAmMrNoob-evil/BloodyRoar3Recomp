# The runner

The runner is the game's own program as C++. It is in `PS2Recomp/ps2xRuntime/src/runner` and has about 20,770 files. This page says what all of them are, how to
read one, and where to find which part of the game.

## The files

| File | How many | What it is |
|---|---|---|
| `FUN_...` | 2,340 | **one whole function of the game, or of its libraries.** These are the ones to read |
| `entry_...` | 15,458 | a piece of a function, from some place in its middle on |
| `caseD_...` | 2,752 | the piece for one case of a `switch`. `caseD_3` is case 3 |
| `ps2_default_...` | 134 | the piece for all other cases of a `switch` |
| names like `SleepThread_...`, `sceDmaSync_...` | about 80 | functions of Sony's libraries whose real name is known |
| `register_functions.cpp` | 1 | the list that says which address belongs to which function |
| `ps2_recompiled_functions.h`, `ps2_recompiled_stubs.h` | 2 | names of all functions |
| `zz_bloody_roar_3.cpp` | 1 | written by us: fixes for this game |
| `br3_menu.cpp`, `br3_menu.h` | 2 | written by us: the F2 menu, its settings and the controllers |

**Why there are so many pieces:** the game can jump into the middle of a function, and each place where that may happen has a file. Nearly all pieces repeat code
that is also in a `FUN_` file. So look into the `FUN_` file first. About 1,200 pieces are not inside any `FUN_` file. The very first function, `entry_0x100008.cpp`, is one of them.

**315 files are very short.** They do not have the PS2's code, but call a function of PS2Recomp that does the same on a PC, such as `ps2_stubs::sceGsResetGraph`.

## The name of a file

`FUN_0013d6b0_0x13d6b0.cpp` is the function at address `0x13D6B0`. The address at the end is the one to search for. All addresses in this documentation work this way.

## Reading a function

This is the beginning of `0x13D6B0`, a very small one, a little shortened:

```cpp
//| Beast gauge: is there something left?
// Function: FUN_0013d6b0
// Address: 0x13d6b0 - 0x13d6c0
void FUN_0013d6b0_0x13d6b0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
    // 0x13d6b0: 0x8c820264  lw          $v0, 0x264($a0)
    ctx->pc = 0x13d6b0u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 612)));
    // 0x13d6b4: 0x28420000  slti        $v0, $v0, 0x0
    ctx->pc = 0x13d6b4u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 2) < (int64_t)(int32_t)0) ? 1 : 0);
```

| Part | What it is |
|---|---|
| `//\|` | our explanation |
| `// Address:` | where the function begins and ends |
| `// 0x13d6b0: ... lw ...` | the command of the PS2 that the next lines stand for |
| `rdram` | the memory of the PS2 |
| `ctx` | the registers of its processor |
| `runtime` | PS2Recomp itself |
| `ctx->pc` | the address where the game is now |

So the first command reads the place `+0x264` (612) of the thing in register 4. That is the [beast gauge](hits.md#beast-gauge) of a fighter.
The second one asks if it is below 0. The rest turns the answer around: 1 means there is something left.

### Registers

| Number | PS2 name | What is in it |
|---|---|---|
| 0 | `$zero` | always 0 |
| 2 | `$v0` | what a function gives back |
| 4 to 7 | `$a0` to `$a3` | the first four values that a function gets |
| 8 to 11 | `$t0` to `$t3` | values 5 to 8 |
| 16 to 23 | `$s0` to `$s7` | things a function wants to keep, often the fighter or the task |
| 28 | `$gp` | always `0x213EF0`. Small values of the game are read as a distance from it |
| 29 | `$sp` | the stack |
| 31 | `$ra` | where to go on when the function is done |

Numbers with a point have registers of their own: `$f0` gives one back, and from `$f12` on they are handed over.

### Words you see often

| Word | What it does |
|---|---|
| `GPR_U32(ctx, 4)` | reads register 4 |
| `SET_GPR_S32(ctx, 2, ...)` | sets register 2 |
| `READ32`, `READ16`, `READ8` | reads 4, 2 or 1 bytes from memory |
| `WRITE32`, `WRITE16`, `WRITE8` | writes them |
| `FPU_...` | calculates with numbers with a point |
| `PS2_V...` | calculates with four numbers at once |
| `label_13d77c:` | a place inside the function that can be jumped to |
| `// ... (Delay Slot)` | the PS2 does the command after a jump **before** it jumps |
| `runtime->eeCheckpointDue()` | lets other threads run, in long loops |

### Calling another function

```cpp
if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1C5128u, 0x13D774u, 0x13D77Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
    return;
}
```

The first address is the function that is called, here `0x1C5128`, which plays a sound. The second is where the call stands, the third where it goes on afterwards.
The values for the call were put into registers 4 and up in the lines before.

Every such call looks into the list of `register_functions.cpp`. If another function is put into the list, all these calls go to that one. `zz_bloody_roar_3.cpp` works this way.

The `switch (ctx->pc)` at the top of many functions is for coming back into the middle of them.

## What is where

The game's own functions lie in memory in groups that belong together. So the address tells you what a file is about:

| Addresses | What is there | Page |
|---|---|---|
| `100008` to `10F9D8` | models and pictures, sent to the graphics chip | [Drawing](drawing.md) |
| `10FC88` to `11085C` | text on the screen for the developers | [Drawing](drawing.md#writing-text) |
| `110B68` to `119B38` | letters, pen, shapes | [Drawing](drawing.md) |
| `119B48` to `11BE2C` | files and disc | [Files](files.md) |
| `11BFE8` to `11EA38` | the picture and its size, speed, pause | [Drawing](drawing.md) |
| `11EA78` to `11F4AC` | controllers | [Controllers](controllers.md) |
| `11F550` to `120698` | vibration, printing, errors | |
| `120950` to `122D20` | angles and directions | |
| `122E30` to `125A40` | tasks and memory | [The basics](basics.md) |
| `125B68` to `12A1D8` | shapes that touch | [Models](models.md#shapes-that-touch) |
| `12A1F8` to `12CCFC` | match, order of the opponents | [Fights](fights.md) |
| `12CD88` to `12E884` | rankings and play data | [Menus and saving](menus.md#rankings-and-play-data) |
| `12E8A8` to `130FC0` | players and rounds | [Fights](fights.md#rounds) |
| `1310D8` to `13875C` | fighters and what they do | [Fighters](fighters.md) |
| `138928` to `13DE0C` | combos, throws, hits, life, gauge | [Hits and damage](hits.md) |
| `13DE80` to `13F0C4` | buttons and special moves | [Controllers and commands](controllers.md) |
| `13F0F8` to `140B74` | replay | [Replay](replay.md) |
| `140BB8` to `142C78` | camera | [Stages and camera](stages.md#the-camera) |
| `143260` to `146998` | stages, walls, floor | [Stages and camera](stages.md) |
| `146AE8` to `1475BC` | life bars and beast gauges | [Menus and saving](menus.md) |
| `147678` to `147B80` | effects of hits | [Effects](effects.md) |
| `147B90` to `149238` | pause and practice menu | [Practice](replay.md#practice) |
| `149BD8` to `15FE84` | the words of the scripts | [Scripts](scripts.md) |
| `160098` to `165B48` | computer opponent | [Computer opponent](computer.md) |
| `165E40` to `169B58` | the developers' move editor | [Developer leftovers](developers.md) |
| `16A258` to `16DA0C` | screens: start, title, demo, game | [The basics](basics.md#the-screens) |
| `16DAF8` to `170C80` | models and bones | [Models](models.md) |
| `170DC0` to `172110` | view | [Stages and camera](stages.md) |
| `172260` to `17446C` | loading models | [Models](models.md) |
| `1747C8` to `175DF0` | particle and hair tests | [Effects](effects.md) |
| `1763C8` to `179FC4` | motions | [Models](models.md#playing-a-motion) |
| `17A040` to `17FB84` | background, calculations, recorded buttons, more drawing | |
| `1801B4` to `1843B8` | test programs of SHIBA | [Developer leftovers](developers.md#test-programs) |
| `184630` to `18E630` | hair and clothes | [Models](models.md#hair-and-clothes) |
| `18E700` to `18FD44` | test programs of SAHO | [Developer leftovers](developers.md#test-programs) |
| `18FEA0` to `1AAEA8` | effects and trails, with the watch mode at `1A93C0` | [Effects](effects.md) |
| `1AB138` to `1BADA8` | menus and screens | [Menus and saving](menus.md) |
| `1BADE0` to `1BB310` | main program and options | [The basics](basics.md) |
| `1BB358` to `1C39D4` | the developers' menus and viewers | [Developer leftovers](developers.md) |
| `1C3EC0` to `1C5368` | sound | [Sound](sound.md) |
| `1C5370` to `1C8698` | memory card | [Menus and saving](menus.md#the-memory-card) |
| `1C8938` to `1C9BB0` | sound, commands to the second processor | [Sound](sound.md) |
| `1C9BCC` to `1CE300` | movies | [Sound and movies](sound.md#movies) |
| `1CE410` to `1F17F0` | libraries of Sony and of C. They have no explanations | |

How many functions each part has is in [the list of all parts](../PARTS.md).

## Our own files

`zz_bloody_roar_3.cpp` puts a few functions of its own in place of the game's:

| Address | Why |
|---|---|
| `0x1D6ED8` | gives the main thread the right priority. Without it, movies hang |
| `0x1CA370` | movies wait the right time between two threads |
| `0x1DD3B8`, `0x1DD3C8` | a movie knows when it has ended |
| `0x1DC428` | no loud noise in movies when their sound buffer is full |
| `0x1DB4D8` | controllers come from the F2 menu's settings |
| `0x1C9720`, `0x1D2000` | the thread for the answers of the sound program gets started |

`br3_menu.cpp` is the F2 menu. It reads and writes `game/br3-settings.ini`. It also lets the controllers vibrate when the game wants it.

The black window with the runner's messages is hidden. **Show the text window** in the F2 menu opens it. While it is hidden, the messages go to `game/game-log.txt`, which starts
empty each time (`ps2_text_window.cpp`).

## Good to know

- **Do not change the generated files by hand.** If the runner is made again, such changes are gone. Changes belong into `zz_bloody_roar_3.cpp`, explanations into `tools/br3/runner_notes`.
- Our own files are in `recomp`. Change them there: `Install.cmd` copies them into the runner.
