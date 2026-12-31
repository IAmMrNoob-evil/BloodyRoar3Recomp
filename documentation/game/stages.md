# Stages and camera

## Files of a stage

| File | What it is |
|---|---|
| `STG/nnn/0000.SEQ` | the script that builds the stage |
| `STG/nnn/0100.SEQ` | things that move in it |
| `STG/nnn/*.TTM`, `*.TI`, `*.MOT` | models, pictures, motions |
| `SE/STG/STGnn.CFG`, `.WFP` | sounds |

`0x1C0B78` makes these names. It takes any number, so a stage 10 would come from `STG/010`, and a fighter above 14 from `CHR/015` and so on. The game has none of them.

There are nine stages, 1 to 9. Stage 9 is the last one in arcade. We tried a stage 10, as a copy of stage 6: it works. Only the "VS" screen has no picture for it.

A fighter 15 stops while loading, because the tables for sounds, effects and the computer end at 14. It works when he keeps the number of another fighter and only the
names of his files change.

## A stage in memory

| Place | What it is |
|---|---|
| `+0x58`, `+0x5C` | how many walls, the walls (0x30 bytes each) |
| `+0x74` | weight the floor has taken |
| `+0x80` | height of the floor |
| `+0xD0` | eight lights, 0x40 bytes each |

`0x145E50` runs it every picture.

**Walls** have life. `0x145AB0` is called when somebody hits one. Below half of its life a wall looks cracked, at the end it breaks. The setting for walls decides
if they can break at all (`0x145498`).

**Floors** can break as well. Falls and hard steps add weight (`0x146278`). At 2,000 the floor cracks, and as soon as both fighters lie on it, it breaks.

**See-through parts:** `0x146304` makes the parts of the stage see-through that are between the camera and the fighters, for example the railing on stage 1.

## Light and fog

| Address | What it is |
|---|---|
| `0x1F4650`, `0x1F46A0` | three lights and their colours |
| `0x1F46D0` | light from all sides |
| `0x1F4828`, `0x1F482C`, `0x1F4830` | fog: start, end, colour |
| `0x1F4310` | colour behind everything |
| `0x1F4760` | the finished block that every model is drawn with: directions of the lights, fog at `+0x0C` and `+0x1C`, colours of the lights at `+0x40`. `0x101058` and `0x101150` send it |

## The camera

`0x142830` runs it every picture. It has four kinds:

| Kind | What it does | Function |
|---|---|---|
| 0 | moved with the controllers, for the developers | `0x140CF8` |
| 1 | nothing | `0x140D78` |
| 2 | moved by a script: throws, special moves, winning | `0x141064` |
| 3 | **follows the fight** | `0x141E34` |

Kind 3 looks between both fighters and stands to the side. The further apart they are, the further away it goes.

| Place in the camera | What it is |
|---|---|
| `+0x04` | kind |
| `+0x54` | how fast it follows |
| `+0x94` | angle of view |
| `+0xB0` | where it is |
| `+0xC0` | what it looks at |

`0x1429BC` puts the camera into the view. It also shakes it: `0x142BBC` asks for that. The angle of view that is used for drawing is at `0x1F41BC`.
