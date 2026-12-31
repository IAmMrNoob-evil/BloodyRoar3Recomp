# Models, pictures and motions with Blender

The plugin in `tools/blender` opens fighters, stages, weapons and effects with their pictures, bones and motions, and writes them back into the
game's files. It needs Blender 4.4 or newer and was tested with 5.3.

## Install

1. In Blender: Edit > Preferences > Add-ons, the arrow at the top right, **Install from Disk**.
2. Choose `tools/blender/io_bloody_roar_3.zip`.

Everything is in the tab **BR3** at the side of the 3D view (press N), and in File > Import and Export > **Bloody Roar 3**.

The game's files have to be [unpacked](files.md#getting-the-games-files) first. Leave them where they are and never save over them:
**every export starts from the original.**

## Changing a fighter

1. **Import model**, for example `game/unpacked/chr/yug/0100.ttm`. That is Yugo in his second outfit, see
   [the outfits](files.md#the-outfits-of-a-fighter).
2. Change the mesh, or paint on the pictures.
3. Choose the folder of your **Mod**, for example `mods/my_yugo`. An empty folder is enough.
4. **Model into the mod**. The model, and the pictures if they have changed, get the right place and name.
5. Start a fight. A fight that is already running keeps the old model.

| You want to | How |
|---|---|
| move points, cut, delete, smooth | as always in Edit Mode |
| add something | model it, give it a material of the fighter, give it weights, join it with a part (Ctrl J) |
| a new picture | open yours in the picture node of a material. It is made as big as the old one |
| change what a bone moves | Weight Paint. At most three bones for each point, the strongest count |
| leave a part out | delete its object, or its faces. Hiding it with the eye is only for looking: it still goes into the mod |

What does not work:

- Bones cannot be taken out, and the game's own ones stay on the bone they hang on. [Adding and moving](#new-and-moved-bones) works.
- A picture keeps its size, and most have 256 colours. If yours has more, the closest ones are taken.
- Only pictures with alpha before can have holes. Look for the ones where you see through already.
- Do not make it much heavier than before. A fighter has about 5,500 triangles. The plugin says when it is a lot more.

**Parts.** The game's models are made of parts, and each one is an object here, like `ura 0000 part 07 hand.L`: the model, the number of the part, and what it
hangs on. They all hang on one skeleton, and **Model into the mod** always writes all of them. Leave the parts on the skeleton. If you would rather have one mesh,
switch off **Separate parts** at the right of the import window. The export takes both.

`br3_part` on the faces says to which part they belong, so joined parts still find their places. The game can hide some parts. New faces get a part of their own.

**Fists** are in a second file: `0101.ttm` belongs to `0100.ttm`. The game shows them instead of the open hands, so to change a hand, change both.

## Stages

They are in `stg`, a folder for each stage. In **Import model** choose more than one file with Ctrl or Shift:

| File | |
|---|---|
| `0000` | everything around, with the sky |
| `0001` | more of that, only in some stages |
| `0100` | the floor |
| `0200` | the walls or railings, whole and broken pieces |
| `0300` and higher | things that the game places itself, like pieces that fly off. In Blender they lie in the middle |

`0000`, `0100` and `0200` together are the stage. Each one goes into the mod by itself: click on it, then **Model into the mod**.

## New and moved bones

A tail, wings, a weapon, longer arms: change the bones in Edit Mode of the skeleton, and the mesh with them. **Model into the mod** writes both.

**New bones** have to hang on another one, for example a tail on `hips`. Give the mesh weights on them. All motions still work: a new bone just goes along
with the one it hangs on. To move it, change a motion (see below) and set keys for the new bones too. Do that for each motion in which it should move.

**Moved bones** keep all motions as well, but these were made for the old lengths. A little longer or shorter is fine. With big changes hands and feet miss their
place, and you have to correct the motions.

- When you move a joint, also select the bones behind it and its helpers (`help_...`). Blender does not take them along by itself in Edit Mode.
- A bone counts only for the model that you change. The beast form and the other outfits are models of their own.
- **Save your .blend file.** The mod only has what the game needs, not your work.

Tested in a fight: Yugo with a tail of four bones that swings in his stance, and with arms 20 cm longer. He hits, gets hit, falls and turns into the beast.

## Changing a motion

1. Import the model, click on it, then **Import motions**: `chr/yug/0000.mot` has Yugo's own, `chr/cmn/0000.mot` those of all fighters. `all`, or numbers
   like `0, 23-30`.
2. Each one is an action now. In the tab BR3, the arrows go through them, and the name between them opens a list to search in. **Play** plays it. 60 pictures are
   one second. The timeline shows keys only while the **skeleton** is selected, not the mesh.
3. Change it. Bones turn in the mode Quaternion.
4. **Motion into the mod**, with the number that it shall replace. Do that for each motion. The ones from before stay in the mod's file.

**Which number is it?** The example mod [`motion_numbers`](../moddingexamples/README.md) shows during a fight what both fighters are playing. Yugo's stance is
`own file 0`. If both files have a number, the fighter's own one counts.

A motion may get longer or shorter. When a hit counts does not change with that, because it is in the [moves](../game/fighters.md).

**A motion that the game does not have:** **As a new motion** puts the action into `motions.mot` of your mod, and your mod starts it. See
[New motions](motions.md).

## Only the pictures, without Blender

```
python -I tools/pictures.py game/unpacked/chr/yug/0100.ti yugo
python -I tools/pictures.py --back game/unpacked/chr/yug/0100.ti yugo mods/my_yugo/files/chr/yug/0100.ti
```

The first line makes a folder `yugo` with PNG files, the second one makes a new picture file out of it.

## When something is wrong

| | |
|---|---|
| Bone ... has to stay on ... | the game's own bones cannot hang on another one. Make a new bone for that |
| Bone ... has to hang on another one | give your new bone a parent |
| Point ... has no bone | give it a weight. Every point needs one |
| its picture is not one of this model | take a material of the model and exchange the picture in it |
| the model is grey | in the Solid view: the arrow at the top right of the 3D view, Colour, **Texture**. Or use Material Preview |
| the timeline is empty | click on the skeleton, not on the mesh. In Pose Mode select bones, with A all of them |
| nothing changes in the game | F2, Mods: is it on? `mods/mods.log` says which files were replaced. Is it the right outfit? |
| it looks see-through | its picture has alpha there, or its colour (`Colour`) does |

In `chr`, the models from `1200` on are for effects. `stg/004/0600.ttm` is broken in the game itself and does not open.

How the files are built is on [Files of models and motions](../game/model-files.md).
