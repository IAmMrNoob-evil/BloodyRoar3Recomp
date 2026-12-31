# Files

A mod can put its own file in the place of nearly every file of the game: models, pictures, moves, animations, scripts and sounds.
Nothing is written into the game's files. When the mod is off, everything is as before.

## Without code

Make a folder `files` in your mod. A file in it takes the place of the game's file with the same path:

```
mods/my_files/
    mod.ini                      only needs a name
    files/
        chr/yug/0100.ti          the pictures on Yugo's second outfit
        chr/yug/0000.seq         his moves
        se/chr/yug00.wfp         his sounds
```

[`template_files`](../moddingexamples/README.md) is such a folder to copy. Text files (`.txt`) in it are ignored.

You can switch such a mod on and off in F2, Mods while the game runs. It counts **from the next time the game loads the file**. For fighters and
stages that is the next fight.

## Getting the game's files

In a terminal in the folder of the recomp:

```
python tools/br3/unpack.py game/IMAGE00.DAT -o game/unpacked             all of them (126 MB)
python tools/br3/unpack.py game/IMAGE00.DAT chr/yug -o game/unpacked     only Yugo's
```

The script works from anywhere: give it your `IMAGE00.DAT`, or the folder it is in, with `IMAGE00.TBL` next to it. Without `-o` the files go into
a folder `unpacked` where you are. The examples on these pages use `game/unpacked`.

What is in them is on [Files of the game](../game/files.md). Models, pictures and motions can be opened
and changed with [Blender](blender.md). For the others there is only exchanging them with each other, a hex editor or a program of your own.

## The outfits of a fighter

`chr/yug/0110.ttm` means: Yugo, outfit 01, beast form (1), model 0.

| File | What it is |
|---|---|
| `0000`, `0100`, `0200` | first, second, third outfit as a human |
| `0010`, `0110`, `0210` | the same as a beast |
| `.ttm`, `.ti` | the model, the pictures on it. **They belong together**, so replace both |

## With code

```c
api->replace_file("chr/yug/0100.ti", "red.ti");          /* red.ti is in the mod's folder */
api->replace_file("chr/yug/0100.ti", 0);                 /* the game's own again */
```

Without having a file of the game in your mod, you can read one, change it and give it back:

```c
uint32_t size = api->read_file("chr/yug/0100.ti", 0, 0); /* only asks how big it is */
char *data = malloc(size);
api->read_file("chr/yug/0100.ti", data, size);
/* change something */
api->replace_file_data("chr/yug/0100.ti", data, size);   /* the game keeps a copy */
free(data);
```

[`outfit_swap`](../moddingexamples/README.md) does that for all fighters. **This is the way to go for a mod that you want to share.**

| Function | |
|---|---|
| `replace_file` | with a file of the mod's folder |
| `replace_file_data` | with data out of the memory |
| `read_file` | the game's own file, always as it is on the disc, never one of a mod |
| `on_file` | is called after each file that the game loads |

`replace_file` and `replace_file_data` only work in `br3_mod_init` and on the game's thread, see [How mods run](how-mods-run.md#threads).

## Which file is it?

`on_file` tells the name of every file at the moment it is loaded. Play, and watch the names go by:

```c
static void on_file(const br3_file *file, void *user)
{
    api->log(file->name);
}
```

The log is in F2, Mods and in `mods/mods.log`. `file->address` is where the file is in the game's memory. You can still change it there.

## New files

A name that the game does not have works too. The game's own functions find it then, for example `0x11A09C`, which loads a file.

## Limits

- **Music and movies** are played from the disc and cannot be replaced yet.
- A **sound set** has a fixed place: at most 102,400 bytes for a `.cfg`, 1,024,000 for a `.wfp`. A bigger one is refused, and the log says so.
- Everything else has to fit into the 32 MB of the PS2 together with the rest. A much bigger model can be too much.
- If several mods replace the same file, the last one wins. They come in the order of their folder names.
- What a mod changes in a file is not checked. A broken file can crash the game.
