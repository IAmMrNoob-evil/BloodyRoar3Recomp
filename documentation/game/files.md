# Files

## IMAGE00

Nearly all files of the game are in one big file, `IMAGE00.DAT`, one after the other. `IMAGE00.TBL` says where each of them is. Music and movies are outside, in the
folder `STR`.

| Place in the TBL | What it is |
|---|---|
| `+0x04` | how many files (2 bytes): 1,007 |
| `+0x08` | where the list begins: 24 |

Each entry of the list is 12 bytes: where its name is, where the file begins in the DAT, its size. The last entry is empty, so there are 1,006 real files.

| Ending | How many | What it is |
|---|---|---|
| `.TTM` | 438 | [models](models.md) |
| `.TI` | 382 | pictures |
| `.SEQ` | 71 | [scripts](scripts.md) |
| `.CFG`, `.WFP` | 45 each | [sound sets](sound.md) |
| `.MOT` | 20 | [motions](models.md#playing-a-motion) |
| `.ICO` | 3 | pictures of the save on the memory card |
| `.GF` | 2 | letters |

## Names

`0x1C0B78` makes the names of files for fighters and stages, like `CHR/ALI/0110.TTM`:

| Part | What it is |
|---|---|
| `CHR`, `STG`, `CMN`, `ISSHIKI` | fighters, stages, for everything, menus |
| `ALI` | the fighter, see [Fighter numbers](fights.md#fighter-numbers) |
| `0110` | which one |

Every fighter has these:

| File | What it is |
|---|---|
| `0000.SEQ`, `0010.SEQ`, `1000.SEQ` | moves, computer opponent, effects |
| `0000.MOT` | motions |
| `0000`, `0100`, `0200` | models: three outfits as a human |
| `0010`, `0110`, `0210` | the same three as a beast |
| `0001`, `0011` and so on | a second model that belongs to the one before. It has no pictures of its own |
| `1200` and up | models for effects |

The first two digits are the outfit and the third is the form: in a fight with the second outfit the game loads `0100`, `0101`, `0110` and `0111`.

`tools/br3/unpack.py` takes the files out.

## Loading

`0x11A09C` gets memory for a file and loads it. The result is where it is, or 0 if it did not work.

The game takes over the whole list at the start (`0x11AFA0`) and keeps it at `0x20E4E8`. **A file that is not in this list is not found**, even if it is on
the disc. There is room for 0x500 files and 0x5000 letters for their names, so about 250 more files fit before the program has to be changed
(in `0x1BADE0`).

A mod does not need the list: [the modding API](../moddingapi/files.md) gives the game replaced and new files by name.

Big and small letters make no difference in names.
