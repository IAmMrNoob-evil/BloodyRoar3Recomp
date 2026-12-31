# When something goes wrong

**F2, Mods** shows every mod with its state, and the log below. The same log is in `mods/mods.log`.

| It says | What it means |
|---|---|
| there is no .dll and no file for the game in its folder | the mod was not built, or its files are not in a folder `files` |
| could not load my_mod.dll, Windows error 126 | another `.dll` that it needs is missing |
| could not load my_mod.dll, Windows error 193 | it was built for 32 bits |
| its .dll has no br3_mod_init | `BR3_MOD_EXPORT` is missing, or in C++ `extern "C"` before it |
| chose not to start | `br3_mod_init` gave back 0, for example because the game is older than the mod |
| error in ... | in C++: an exception, and what it says |
| ... does nothing in start() | in C++: it needs the running game, put it into an event |
| stopped: crashed in ... | a mistake in the mod, and in which part. The game goes on without it |
| starts with the next start of the game | it was just switched on |
| ... is not replaced, the file is too big | see [Limits](files.md#limits) |

## Nothing happens

- **A hook:** did `hook_before` give back 1? There may be no function at that address.
- **`on_...`:** only in `br3_mod_init`, elsewhere it gives back 0.
- **A file:** the log says `replaced chr/yug/0100.ti` when it was used. If not, the game has not loaded it since. Is it the right outfit?
- **`BuildMod.cmd` cannot write:** the game is still open.

## The game freezes

Drop [`memory_recorder`](../moddingexamples/memory_recorder/memory_recorder.cpp) onto `BuildMod.cmd` and leave it on. When the game stands still for 10 seconds, its
folder `freezes` gets a folder with the time as its name:

| File | |
|---|---|
| `report.txt` | the last 600 things that the game loaded or asked memory for, and how much memory was free |
| `memory now.bin` | all of the PS2's memory |
| `memory before 1.bin` to `3` | the same, 3 to 9 seconds earlier |

It keeps the last 3 freezes, 128 MB each. `now.txt` is written all the time, so it is also there after a crash; `before.txt` is the one of the time before.
The memory has parts of the game in it, so do not put it on the internet.

## The game crashes

Take the mods out one by one, or write `=0` behind them in `mods/mods.ini`. If you have changed a file, try the game's own one first.
