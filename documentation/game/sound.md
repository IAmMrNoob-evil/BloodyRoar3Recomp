# Sound and movies

## One way for everything

The game puts every sound into a row with `0x1C5128`. The row does **one command per picture** (`0x1C5250`) and has room for 64.

| First value | What it does |
|---|---|
| 0x100 | starts music |
| 0x101, 0x102 | holds it, goes on |
| 0x103, 0x104 | stops it, stops it slowly |
| 0x300 | plays a sound effect |
| 0x303 | stops a sound effect, or all |

The second value is the number of the music or effect.

## Sound effects

The number of an effect is **place x 0x100 + its number in the set**. So `0x204` is number 4 of player 1's fighter.

| Place | What is loaded there |
|---|---|
| 0 | common sounds |
| 1 | sounds of fights |
| 2, 3 | the fighters of player 1 and 2 |
| 4 | the stage, or the select screen |

A set is two files: `SE/.../NAME.CFG` says what is in it, `NAME.WFP` has the sounds. `0x1C467C` loads one. The most that fits is 0x19000 bytes for the CFG and
0xFA000 for the WFP.

The disc has a second set for many of them, with names that end in 10. The Japanese version uses those. The country at `0x1F430E` decides (0 Japan, 1 USA).

The developers' sound menu (`0x1BF170`) plays single effects, which is a good way to find a number.

## Music

Music is in `STR/Mnn.PCM`. The numbers 0 to 10 are M01 to M11, 12 to 16 are M13 to M17, 21 is M22 and 22 is M12. The numbers 11 and 17 to 20 are not files: they are two
sound effects that play together, for left and right (`0x1C49D4`).

The disc can only be read at one place, so the music from the disc stops whenever a file is loaded.

## Volume

`0x1C4754` music, `0x1C47BC` effects, in percent. `0x1C4808` stereo or mono.

## Movies

`0x1C9D8C` plays a movie. Its values: the name, if it plays again and again, and how it can be left (3 is not at all). It needs about 13 MB, so it only fits between
two parts of the game.

| Movie | When |
|---|---|
| `STR/ACT.PSS`, `STR/HUDSONCI.PSS` | at the start |
| `STR/BR.PSS` | opening |
| `STR/END.PSS` | at the end |

The developers' movie menu also names OP, IPLOGO and DMLOGO. They are not on this disc.
