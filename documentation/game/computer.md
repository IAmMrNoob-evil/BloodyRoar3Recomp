# Computer opponent

What the computer does comes from two places:

- **The script** `CHR/xxx/0010.SEQ`, one for each fighter (`0x1398B0` loads it). It uses command group `0x2C` (`0x160098`), with words like "hold these
  buttons", "wait until he lands", "how far away is he".
- **The program**, `0x162118`. It looks at both fighters every picture, guards, escapes, and chooses which script comes next.

Either way the result is **buttons**. They go the same way as those of a person, see [Controllers and commands](controllers.md).

## Strength

One number from 0 to 255, at `0x1F52BE` when a fight begins. In arcade it comes from the difficulty and the number of the fight. It goes up by 10 or 15 when the
person wins a round, down by 10 when the person loses one, and down by 20 after a continue. In survival it is the number of the fight x 12. In the extra mode "highest difficulty" it is 255.

Strength / 16 gives one of 16 steps. Each of these tables has one chance for each step, from 0 (never) to 255 (always):

| Table | Chance that he |
|---|---|
| `0x1F6698` | notices an attack |
| `0x1F66A8` | guards |
| `0x1F66B8` | uses the strong guard against guard breakers |
| `0x1F66C8` | falls well |
| `0x1F66D8`, `0x1F66E8` | escapes |
| `0x1F66F8` | gets out of staggering |
| `0x1F6708` | gets out of throws |
| `0x1F6718` | attacks after falling well |

`0x161F00` looks into them. `0x1F6658` says how long he waits before he acts: 25 to 60 pictures for the weakest, 1 to 3 for the strongest.

**To make the computer stronger or weaker, these tables are the easiest place.** They count for every fighter without a table of its own.

## What he is doing

| State | Name by the developers | |
|---|---|---|
| 0, 1 | `WAIT_I`, `WAIT` | waits |
| 2 | `NOACTI` | does nothing |
| 3 | `GUARD` | guards |
| 4, 5 | `ACTI` | plays a script |
| 6 | `DOWN` | lies |
| 7 | `YORO` | staggers |
| 8 | `FLOAT` | flies |

Which script he plays depends on the situation (was hit, opponent is behind him, opponent attacks, waited long enough, ...) and on the distance: short up to 150,
middle up to 250, long up to 350 (`0x1F6648`).

`0x16367C` can show all of this on the screen. It was made for the developers.

## Recorded buttons

The computer can also play back button presses that were recorded before (`0x17CDD0`), or copy those of a player (`0x17CFA4`).
