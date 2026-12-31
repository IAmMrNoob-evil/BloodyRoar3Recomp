# New motions

A mod can bring motions that the game does not have, and start them on a fighter during a fight. They are in a small file of your own, so the
game's file stays as it is and nothing of the game is passed on.

To *change* one of the game's motions you need no code, see [Changing a motion](blender.md#changing-a-motion).

## 1. Make it in Blender

1. Import the model of the fighter, and choose or make an action for its skeleton. 60 pictures are one second.
2. Choose the folder of your **Mod** in the tab BR3.
3. **As a new motion**, and give it a number of your own, for example 0.

It is in `motions.mot` in the folder of your mod now. More motions go into the same file under other numbers.

Only bones with keys are written. The others stand as in the model itself, with the arms out. The easy way: import a motion of the game, for example
the stance, and start from that.

## 2. Start it

```c
api->play_motion(0, "motions.mot", 0, 0.15f, 0);
```

| Value | |
|---|---|
| player | 0 or 1 |
| file | from the folder of your mod |
| number | the one that you gave it |
| blend | seconds in which he goes over from the pose before. 0 takes what the motion itself says |
| loop | 0 once, 1 again and again |

It gives 1 if it will start, and 0 if there is no fight or the file does not have this motion. `stop_motion(0)` ends it. It only ends motions
that `play_motion` has started.

The example [`own_motion`](../moddingexamples/README.md) does it with a button.

## What happens then

- Played once, he goes back to what he did before.
- **As soon as he does something else, it is over**: a step, an attack, guarding, being hit. That is so with `loop` too.
- It is only the picture. A new motion does not hit and does not hold him still. What an attack does is in the [moves](../game/fighters.md).
- Started in the middle of an attack, it takes the place of the attack's motion. Ask `get_fighter` first what he is doing, as the example does.
- A file may have 1 MB. It takes room in the game's memory during the fight, so keep it small.
- Motions fit the bones of the model that they were made with. The beast has other sizes, so make one of its own for it.
