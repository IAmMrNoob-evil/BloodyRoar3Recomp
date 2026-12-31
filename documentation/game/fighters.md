# Fighters

`0x136B78` makes a fighter: it starts the script `CHR/xxx/0000.SEQ` and fills in the first values. The addresses of the two fighters of a match
are at `0x1F54F8` and `0x1F54FC`.

## The most important values

[Values of a fighter](fighter-values.md) has all of them.

| Place | What it is |
|---|---|
| `+0x0E`, `+0x10` | fighter, costume |
| `+0x12` | form: the low half is 0 human or 1 beast, 0x30 in the high half is the super beast |
| `+0x14` | rounds lost |
| `+0x24` | the opponent |
| `+0x128` | [what he does](fighter-values.md#0x128-what-he-does) |
| `+0x180` | place on the stage |
| `+0x220`, `+0x234` | animation, attack |
| `+0x244`, `+0x254` | damage taken so far, life |
| `+0x264` | beast gauge |
| `+0x36E`, `+0x370` | buttons held, buttons just pressed |

**Life counts up, not down:** he has lost when `+0x244` is bigger than `+0x254`.

## Every picture

The script calls five steps for each fighter, one after the other:

1. `0x136E58` distance to the opponent, buttons, commands
2. `0x136EE8` throws, life, turning, falling out of the ring, the next animation
3. `0x136F74` counters, gauge, walking and jumping
4. `0x136FE0` model and body shapes
5. `0x137020` both together: floor, hits, pushing apart, walls

## What he does next

`0x1364FC` decides it, in this order: throws, being hit, guarding, flying, lying, jumping, stepping, dashing, crouching, standing, attacks.
Each has a function of its own. The answer is the number of an animation:

| Animation | What it is |
|---|---|
| 1, 2, 3 | stands, walks forward, walks back |
| 4, 7 | dashes forward, dashes back |
| 0x0B | crouches |
| 0x11 | ducks |
| 0x13 | jumps |
| 0x1E, 0x1F | steps to the side |
| 0x24, 0x25 | escapes, on the ground and in the air |
| 0x30 to 0x34 | guards |
| 0x36 to 0x38 | strong guard |
| 0x3D, 0x3E | catches himself in the air |
| 0x40 to 0x6A | was hit |
| 0x6B, 0x6C | his guard was broken, he lost |
| 0x71 to 0x7C | gets up |
| 0x90 and up | attacks: number of the attack + 0x90 |

### Attack numbers

| Attack | Button |
|---|---|
| 0x00 to 0x0F | punch |
| 0x10 to 0x1F | kick |
| 0x20 to 0x2F | beast |

The second digit is the direction: 0 none, 1 forward, 2 back, 3 down, 4 down forward, 5 down back, 6 in a dash, 0xA while ducking.
0x30 to 0x32 are against somebody on the floor. Higher numbers are combos and special moves, see [Controllers and commands](controllers.md).

## Forms

A fighter has values for four forms, 0x38 bytes each: human at `+0x2C`, and three for the beast at `+0x64`, `+0x9C` and `+0xD4`. The last one is the super beast.

| Place | What it is |
|---|---|
| `+0x00` | what he can do in this form: 0x10 `RAVE`, 0x20 `GRDCAN`, 0x40 `NDMGCAN`, 0x80 `SDMGCAN` |
| `+0x08` to `+0x20` | his model, motion and body shapes in this form |
| `+0x24` | after about how many pictures one point of life comes back |
| `+0x28` | weight |
| `+0x2C` | speed |
| `+0x30` | power |
| `+0x34` | how much damage he takes |

256 is 100 percent for the last three. `0x1338F0` changes the form, with model, motions and sounds.

**Beast:** needs one full bar. **Super beast:** needs two full bars, with guard held and punch or kick pressed (`0x1337F0`).

## Guarding

A person normally **guards by himself** as long as forward is not held. Holding back or the guard button makes it the strong guard, which guard breakers do not open
(`0x133F2C`).

**Escape** is forward and guard just before the attack arrives. Five values set how that works, with the developers' names:

| Address | Name | Now | What it is |
|---|---|---|---|
| `0x1F4BA6` | `ESCAPE KEY` | 13 | how many pictures have to pass since the last try |
| `0x1F4BA8` | `ESCAPE TIME` | 10 | how many pictures before the attack arrives it works |
| `0x1F4BAA` | `ESCAPE AUTO` | 12 | for how many pictures nothing can hit him then |
| `0x1F4BAC` | `ESCAPE CANCEL` | 8 | after how many pictures he can do something else |
| `0x1F4BAE` | `HYPER CANCEL` | 10 | at which picture a form with `NDMGCAN` or `SDMGCAN` breaks out of being hit |

## Throws

`0x138FF8` checks distance, side and what the opponent does. Who just got up cannot be thrown, and if both try at once, nobody is thrown. The thrown one
can get out for a short time with punch and kick together, punch and guard together, or by pressing often (`0x139438`).
