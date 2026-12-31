# The basics

## The screens

The main program (`0x1BADE0`) starts everything and then runs one screen after the other. The number of the screen is at `0x1F4218`:

| Number | Screen |
|---|---|
| 0 | start of the debug version, goes on to 1 |
| 1 | memory card, the movies ACT and HUDSONCI, legal text |
| 2 | opening movie BR |
| 3 | title |
| 4 | demo fight |
| 5 | the developers' menus for settings, memory card, sound and movies |
| 6 | the game: character select, fights, ending, ranking |
| 7, 8 | two computer fighters |
| 9 | the developers' viewers, `0x1F4219` says which one |
| 10 | end |

Normally it goes 1, 2, 3, 4, 2, 3 and so on. When somebody presses START it goes to 6, and then back to the title.

## One picture

Each screen is a loop that does two things, 60 times a second:

1. `0x124C04` runs all **tasks** once.
2. `0x11E788` ends the picture: it plays waiting sounds, sends the drawing, waits for the TV, swaps the two pictures and reads the controllers.

`0x11E788` runs exactly once per picture, whatever is on the screen. That makes it a good place for "do this every picture".

## Tasks

Nearly everything that lives for more than one picture is a task: a fighter's script, a menu, a spark, a life bar.

- There are 32 rows of tasks, from `0x1F4E90` on. Row 0 runs first, row 31 last.
- `0x1248AC` starts a task: which row, which function, and how much memory it needs.
- Each picture, the task's function is called with **message 0**, "do your work".
- `0x1251A0` ends one, `0x1251F0` finds one by its function.

### Messages

Tasks talk to each other with messages. `0x124D98` asks all tasks until enough of them have answered. `0x124D2C` tells all of them.

| Message | Meaning |
|---|---|
| 0 | do the work of this picture |
| 1 | end yourself |
| 2 | next step of the match, see [Fights](fights.md) |
| 0x100 | asks the main script of a match for something |
| 0x200 | walls and floor, see [Stages](stages.md) |
| 0x400 | camera |
| 0x800 | effects, see [Effects](effects.md) |
| 0x1000 | what the screen shows during a round |
| 0x4000 | tells the scripts of a match what happened |
| 0x8000 | the practice menu was closed |
| 0x40000, 0x80000 | a choice in a menu |

[How it all works together](together.md#who-tells-what-to-whom) says who sends them.

What the message is about lies in a shared place, mostly from `0x1F4070` and `0x1F421C` on. So a sender fills in these places first, and then
tells the message.

## Memory

The game takes about 29 MB at the start (`0x11C04C`) and hands it out itself:

- `0x123544` gets a piece, `0x123424` gives it back. The store is always `0x1F4E78`.
- `0x12381C` tells how big the biggest free piece is.

If nothing is left, the result is 0. Many places in the game do not check for that, so running out of memory usually ends in a crash.

## Scripts

A large part of the game is not in the program at all, but in script files that end in `.SEQ`: the course of a match, every move of every
fighter, the menus and the computer opponent. The program only has the words for them. See [Scripts](scripts.md).

**This matters for changing the game:** to change one attack of one fighter, look into its script first. To change a rule for
everybody, look into the program.

## Chance

`0x1EBC38` gives a random number. The computer opponent has its own row of random numbers (`0x1399BC`), and takes the start number for it from the first one at every round (`0x1398B0`). `0x11F9C0` sets the first start number, from a clock of the console. In the recompiled game the
program itself gives these numbers (`rand` in `LibC.cpp`).
