# Replay and practice

## Replay

The game does not record a film. It keeps **copies** of both fighters and the stage, and the **buttons** of both. To show something again,
it goes back to a copy and plays the same buttons.

| What | How much |
|---|---|
| buttons (`0x1406FC`) | up to 1,800 pictures, 30 seconds |
| copies that take turns (`0x140618`) | 3, one every 20 pictures |
| more copies | one of the start of the round, one of the present |

The state is at `0x20EF68`: 0 off, 1 records, 3 plays, 4 at the end.

This only works because the same buttons always give the same result. **A change to a fight that is not in the copies can make a replay go differently.**

## Practice

The practice menu is `0x148B48`. When it closes, it tells everybody with message 0x8000 what was chosen:

| Place | What it is |
|---|---|
| `0x1F422C` | what the opponent does, + 0x11 |
| `0x1F4230` | switches: guard, counter hit, beast, getting out of throws, recovery |

ACTION in the menu: 0 stands, 1 crouches, 2 jumps, 3 escapes, 4 to 8 computer level 1 to 5, 9 guards after being hit, 10 throws, 11 defends,
12 records and repeats buttons, 13 is controlled by a person.
