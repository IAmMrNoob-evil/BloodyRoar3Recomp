# Models and animations

## Files

| Ending | What it is |
|---|---|
| `.TTM` | model |
| `.TI` | its pictures (textures), with the same name as the model |
| `.MOT` | many motions (animations) in one file |

How they are built inside is on [Files of models and motions](model-files.md). To open and change them there is a
[plugin for Blender](../moddingapi/blender.md).

`0x17298C` loads a model with its pictures, `0x179BE0` loads motions. What is loaded already is not loaded again.

A `.TTM` begins with a list of distances inside the file:

| Place | What it is |
|---|---|
| `+0x08`, `+0x0C` | its parts, 0x80 bytes each, and how many |
| `+0x10` | points |
| `+0x18`, `+0x1C` | bones, and how many (0 for a stiff model) |
| `+0x24` | parts between bones |
| `+0x28`, `+0x2C` | name numbers of the bones, and how many |

## A model in memory

`0x16DF58` makes one:

| Place | What it is |
|---|---|
| `+0x10` | the loaded file |
| `+0x14` | the pose, 0xB0 bytes for each bone |
| `+0x18` | hair and clothes, 0x70 bytes for each bone |
| `+0x1C` | finished matrices, 0x40 bytes for each bone |
| `+0x20` | those of the last picture |

`0x16EB68` works out all bones, `0x170688` draws the model. `0x1056B0` makes it see-through: 0 is not there, 0x80 is solid.

**Bones have name numbers.** Every model uses the same number for the same bone, so one motion fits several models. `0x16E40C` finds the bone for a number.
-1 means the model does not have it.

## Playing a motion

A player (`0x177378`) plays motions on a model:

| Place | What it is |
|---|---|
| `+0x00` | switches: 1 stands still, 2 has ended, 4 left and right exchanged, 8 begins again at the end |
| `+0x10` | time in seconds |
| `+0x14` | how much is added each picture, normally 1/60. **Change this for faster or slower** |
| `+0x18` | until when it blends from the pose before |
| `+0x20`, `+0x24` | the motion, its number |
| `+0x3C`, `+0x40` | the files it looks in, one after the other, and how many. For a fighter first his own, then `chr/cmn` |

A fighter has three: at `+0x40` for the body and right behind it two for the hands.

`0x177510` starts a motion by its number, `0x178E3C` goes on for one picture.

`CHR/CMN/0000.MOT` has motions for all fighters, `CHR/xxx/0000.MOT` those of one.

## Hair and clothes

The developers called this part "Hira". Each swinging bone has a pull downwards, a stiffness, a weight against the wind and so on, set by the script of the fighter with
command group `0x1A`:

| Function | What it does |
|---|---|
| `0x18A8D0` | makes a bone swing |
| `0x18A214` | sets one of its seven numbers: pull down, slowing down, stiffness, wind, one that is not clear yet, length, roll |
| `0x18A2A4` | sets one of its sixteen whole numbers, among them how far it may turn |
| `0x18A124` | sets where it rests, or its speed |
| `0x18E13C` | works out all of them, every picture |

The wind is at `0x1F6FA0`. Each fighter gets four winds of his own from it.

## Shapes that touch

Fighters, walls and hair test each other with simple shapes: balls, thick lines and boxes. The lists start at `0x1F5090`, `0x126FD8` tests one shape
against a list. The program also knows planes, surfaces and cylinders, but never tests them.
