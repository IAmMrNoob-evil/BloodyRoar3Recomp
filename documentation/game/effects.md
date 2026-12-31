# Effects

Sparks, flashes, trails, lightning and dust. Most of them are small scripts of their own, in `CHR/CMN/1000.SEQ` and `CHR/xxx/1000.SEQ`.

## How an effect starts

Somebody tells all tasks **message 0x800**, with the number of the effect at `0x1F4220`. The script that knows this number begins.

| Number | Effect | Function that asks for it |
|---|---|---|
| 0x06 | hit with blood | `0x1477F4` |
| 0x0B | guarded hit | `0x147A24` |
| 0x0A, 0x13 | hit | `0x1477F4` |
| 0x15 | guard breaker against the strong guard | `0x1476E0` |
| 0x16 | the beast gauge has reached a full bar | `0x13D6C0` |
| 0x19 | turns back into a human | `0x1476A8` |
| 0x1000 | ends all effects | `0x147678` |

## How an effect runs

`0x18FEA0` starts one that is made of models, `0x1901B8` one of small pictures. `0x190AA8` then runs its script every picture. It has its own command groups, table `0x1F7510`:

| Group | What it is for |
|---|---|
| 0 | wait, loop, jump, end, start other effects |
| 1 | sounds and tests |
| 2, 3, 4, 5 | places, whole numbers, numbers with a point, numbers anywhere in memory |
| 6 | how it is drawn |
| 7, 8 | models and their bones |
| 9 | small pictures |
| 10, 11 | moves models and small pictures by itself |
| 12 | messages |
| 13 | does it touch the floor, a wall or a fighter |
| 14, 15 | ready-made ones |

## Bands and trails

| Function | What it is |
|---|---|
| `0x1A9978` | light trail behind arms and legs, keeps the last 8 places |
| `0x147B90` | starts it. The colour of each fighter is in the table `0x1F63F0` |
| `0x1903F0` | a band behind anything that moves |
| `0x1A891C` | a zigzag line, for lightning and cracks |
