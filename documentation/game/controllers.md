# Controllers and commands

## From the button to the move

1. `0x11F140` reads both controllers once per picture.
2. `0x13DF38` turns buttons into actions, by the player's button settings.
3. `0x13E51C` turns left and right around, so that "forward" is always towards the opponent. The computer opponent and the replay come in here too.
4. `0x138994` looks for combos, `0x13EABC` for special moves.
5. `0x135B38` chooses the attack, see [Fighters](fighters.md#what-he-does-next).

## A controller

`0x40` bytes each, from `0x1F4C30` on. The fifth one, at `0x1F4D30`, holds all controllers together.

| Place | What it is |
|---|---|
| `+0x0A` | buttons held |
| `+0x0C` | buttons just pressed |
| `+0x0E` | buttons just let go |
| `+0x10` | just pressed, and again while held: after 16 pictures, then every 2 |
| `+0x14`, `+0x16` | left stick |
| `+0x18`, `+0x1A` | right stick |
| `+0x28` | how hard each of 12 buttons is pressed |

| Button | Bit | Button | Bit |
|---|---|---|---|
| L2 | 0x0001 | SELECT | 0x0100 |
| R2 | 0x0002 | L3 | 0x0200 |
| L1 | 0x0004 | R3 | 0x0400 |
| R1 | 0x0008 | START | 0x0800 |
| triangle | 0x0010 | up | 0x1000 |
| circle | 0x0020 | right | 0x2000 |
| cross | 0x0040 | down | 0x4000 |
| square | 0x0080 | left | 0x8000 |

## Actions of a fighter

At fighter `+0x36E` (held) and `+0x370` (just pressed):

| Bit | Action |
|---|---|
| 0x0001, 0x0002 | side steps |
| 0x0018 | guard |
| 0x0020 | beast |
| 0x0040 | kick |
| 0x0080 | punch |
| 0x1000 | up |
| 0x2000 | **forward** |
| 0x4000 | down |
| 0x8000 | **back** |

## Combos

Each fighter has a list of up to 64 commands (`+0x788`). A command says: after which attack, which buttons, which attack follows and when.
`0x138994` explains how it is stored.

## Special moves

Another list, at `+0x4FC`, with up to 48 commands of `0x14` bytes:

| Place | What it is |
|---|---|
| `+0x00` | marks, see below |
| `+0x04` | number of the attack |
| `+0x06` | how long it may wait before it is used |
| `+0x08` | longest time for everything |
| `+0x0C` | distance or height |
| `+0x10` | its steps |

A step is 10 bytes: for how many pictures, longest wait, where the buttons come from, which buttons count, which have to be pressed.

| Mark | Meaning |
|---|---|
| 0x40 | needs the beast form or a full gauge |
| 0x80, 0x100 | throw on the ground, in the air |
| 0x1000, 0x2000 | from the front, from behind |
| 0x10000 | jump attack |
| 0x80000 | only as a beast |
| 0x100000 | not in the Japanese version |

## Vibration

`0x11F550` lets one motor run, `0x11F58C` both. The first value is the player.

For each controller, from `0x1F4C30` on and `0x40` bytes apart: `+0x1C` strength of the small motor, `+0x1D` of the big one, `+0x34` and `+0x36` how many
pictures they still run. `0x20C474` is 1 when vibration is on in the options. The F2 menu's code (`br3_menu.cpp`) reads the strengths and gives them to
the real controller.

There is also room for how hard the buttons are pressed (`+0x28`, 12 bytes), but the game never switches that on.
