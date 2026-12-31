# Unrandomizer

Takes chance out of the game, so that the same buttons at the same time give the same fight. **It is not finished**, see [below](#what-is-not-finished).

Drop the folder onto `BuildMod.cmd`, start the game, and find it in **F2 > Mods**:

| Setting | |
|---|---|
| No chance | on or off, from the next round on |
| Number | 1 to 999. Another number is another course of things |
| Every round of a match the same | otherwise each round has its own course |

## What it does

The game gets its random numbers by counting on from a start number, and takes the first one from a clock.

| Function of the game | What the mod does there |
|---|---|
| `0x1EBC38` gives a random number | gives the number itself, with the game's own formula |
| `0x11F9C0` takes the start number from the clock | begins from the number in the settings |
| `0x12A2CC` mixes the order of the opponents | begins again |
| `0x136C78` gets a fighter ready for a round | begins again, with another number for each player and round |

The computer opponent has random numbers of its own (`0x1399BC`, `0x139A10`). It takes the start for them from `0x1EBC38` at every round, so they are covered too.

## What it can unrandomize

| | |
|---|---|
| Everything that asks `0x1EBC38`: effects, hair and clothes, pieces of walls, some moves, the voice, random pictures in menus | gives the same numbers again |
| The start number of the computer opponent | the same again |
| The order of the opponents in arcade and survival | should be the same again. **Not tested** |

**Tested:** the game was started twice and played the same row of computer fights. After 1,300 frames both had the same health, the same moves and the same places, in each fight.

## What is not finished

**The computer can act differently when another fight came before.** The same fight twice in a row, in one session, was the same for the first 480 frames (the intro). Then one computer began
with another move, and the fights went apart.

What is known about it:

- Both computers begin with the same start numbers in both fights.
- One of them asks for more random numbers from the second frame on. So it takes another way in its script, because of something that is left from the fight before.
- It is not the number of fights a player has had (`+0x44` of the player): with that set to 0 it stays the same.
- At the computer's first random number, the two fights differ in these values of the fighter, among others: `+0x1A0`, `+0x22C`, `+0x324`, `+0x33C` and `+0x36C` to `+0x374`. They may
  be left over from the fight before. Which of them matters, if any, is not known.

Where to go on: the script of the computer is `CHR/xxx/0010.SEQ` of its fighter, its commands are in `0x160098`, and what it does by itself is in `0x162118`. Compare the memory of both fights at the
first call of `0x1399BC` after `0x136C78`.

Two more things:

- **Your own hands.** Buttons that come one frame later are another fight. To really repeat one, a mod has to press them, see `events.controllerRead`.
- Other mods that change a fight change its course too.
