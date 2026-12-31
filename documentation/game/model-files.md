# Files of models and motions

What stands where in `.TTM`, `.TI` and `.MOT`. Worked out from the functions that read them, and checked with all files of the game. The programs for it are
`ttm.py`, `ti.py` and `mot.py` in `tools/blender/io_bloody_roar_3`. They are plain Python.

Numbers are little endian. Lengths are centimeters, up is -Y, and fighters look to -Z. A matrix has 4 rows with 4 floats, the place is in the last one.

## `.TTM`: model

`0x100BA4` reads it.

| Place | |
|---|---|
| `+0x00` | 0x20 |
| `+0x04` | 0. In memory: distances have become addresses |
| `+0x08`, `+0x0C` | where the parts are, how many |
| `+0x10`, `+0x14` | where the points are, how many blocks of 16 bytes |
| `+0x18`, `+0x1C` | where the bones are, how many. 0 for a stiff model |
| `+0x20`, `+0x24` | where the mixed matrices are, how many |
| `+0x28`, `+0x2C` | which bone each name number belongs to (2 bytes each, -1 none), how many |

**Part**, 0x80 bytes: `+0x00` switches (2 bytes; 1 always, 2 hidden, 8 test whether it can be seen), `+0x02` how many groups, `+0x04` where they begin,
`+0x10` matrix (only for stiff models), `+0x50`, `+0x60`, `+0x70` smallest corner, biggest corner and middle of its box.

**Point**, 0x20 bytes: direction for the light (4 floats), place (4 floats, the last one is 1). In a body, both count from the bone or mixed matrix that the corner names.

**Bone**, 0x90 bytes: `+0x04` its own number, `+0x08` the bone it hangs on (the first one names itself), `+0x0C` name number (2 bytes), `+0x0E` its drawn part
or -1, `+0x10` matrix from the bone it hangs on, `+0x50` where it ends.

**Mixed matrix**, 0x20 bytes, for joints: `+0x04` 2 or 3 bones, `+0x06` which of them give the place (1, 2, 4 together), `+0x08` the bones, `+0x0E` the bones they hang
on, `+0x14` weights (3 floats). The corners name them after the bones: with 95 bones, 95 is the first mixed one. So a point does not have weights of its own, it picks a
matrix that has them.

### Groups

Each begins with 16 bytes: kind, how many, 0, 1 (0 for settings). Then as many entries:

| Kind | What | Entry in a body | in a stiff model |
|---|---|---|---|
| 0x25 | triangles, picture, light | 0x30 | - |
| 0x26 | strip, picture, light | 0x18 | - |
| 0x11, 0x12 | the same without light | 0x38, 0x18 | 0x30, 0x10 |
| 0x1A, 0x1B | without a picture, with light | 0x18, 0x10 | - |
| 0x18 | the same, flat | 0x18 | - |
| 0x06, 0x07 | without a picture, without light | 0x20, 0x10 | 0x18, 8 |
| 0x28 | settings for the drawing part | 0x10 | 0x10 |

An entry has these, one after the other: colour (4 bytes; three of them for triangles without light), distance of the point (4 bytes, three for a triangle),
matrix (2 bytes, filled up to 8 bytes for each entry, only in a body), place in the picture (2 floats, three times for a triangle).

- **All triangles of a group have the same three matrices, a strip has only one.** The drawing part gets them once for each group.
- A group has at most 23 triangles, or 47 corners in a lit strip. The game's files never go higher.
- A setting is a value and a register: 0x06 is the picture (TEX0), 0x14 how it is smoothed (TEX1). They stay until the next ones.
- The picture is named by its place in the video memory, the lowest 14 bits of TEX0. In the `.TI` it stands at the beginning of the picture's entry.
- Which side of a triangle is in front does not matter. Both are drawn.

## `.TI`: pictures

`0x10EF3C` reads it. `+0x00` is 0x10, `+0x04` how many colour tables, `+0x06` how many pictures (2 bytes each), `+0x08` where the data begins.

Then 16 bytes for each colour table and after them for each picture:

| Place | |
|---|---|
| `+0x00` | place in the video memory |
| `+0x02`, `+0x04` | width, height. 0 for colour tables |
| `+0x06` | lowest three bits: 0 16 colours, 1 256 colours, 2 16 bits, 3 24 bits, 4 32 bits. 8 packed (no file uses it). 0x10 has holes, 0x20 and 0x30 see-through |
| `+0x08` | where its data is |
| `+0x0C` | its colour table, -1 none |

Colours are red, green, blue, alpha. **Alpha 0x80 is solid.** In a table with 256 colours, 8 to 15 and 16 to 23 of every 32 have changed places.

## `.MOT`: motions

`0x179C78` reads it. `+0x04` number of the first motion, `+0x06` how many places (2 bytes each), `+0x08` 16, `+0x0C` size of the file. At `+0x10` is where each motion begins,
0 for none. All distances inside a motion count from its beginning.

**Motion**: `+0x02` how many tracks (2 bytes), `+0x04` 16, `+0x08` how long it blends from the pose before, `+0x0C` length. Times are floats in seconds.

**Track**, 0x20 bytes: `+0x00` kind, `+0x04` name number of the bone, `+0x06` how many keys (2 bytes each), `+0x08` last time, `+0x10` where the times are, `+0x14` where the values are.

| Kind | Values of a key |
|---|---|
| 0x2000021 | place: x, y, z, 0. From the bone's normal place |
| 0x2000022 | size: x, y, z, 0 |
| 0x2000028 | direction: where the bone's Y axis goes (x, y, z), and roll around it in degrees |
| 0x40 | no values. Its times are the poses that the [scripts](scripts.md) can ask for by number |

Between two keys it goes straight. The program also knows curves (0x4000000, five times four floats for each key), but no file has any. A bone without a track goes back to
its normal pose. `0x16EA48` makes the matrix out of direction and roll.

## Name numbers of a fighter's bones

They are the same for all fighters, as a human and as a beast.

| Number | | Number | |
|---|---|---|---|
| 0, 1, 2, 3 | root, place, turning, hips | 6, 21 | head, neck |
| 4, 5 | spine, chest | 15, 16, 17, 45 | right thigh, shin, foot, toes |
| 7, 8, 9, 10 | right shoulder, upper arm, forearm, hand | 18, 19, 20, 51 | left thigh, shin, foot, toes |
| 11, 12, 13, 14 | left shoulder, upper arm, forearm, hand | 30 to 50 | helpers for joints |
| 60 to 74 | right fingers, thumb first, three each | 90 to 102 | face |
| 75 to 89 | left fingers | 110 to 206 | hair and clothes, different for each one |

The plugin gives new bones numbers from 240 on. The game takes a skeleton of any size: it gets its memory after the counts in the file.
