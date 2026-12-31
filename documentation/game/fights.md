# Fights

Words used here: a **match** is one fight against one opponent, a **round** is a part of it. A **player** is a person or place at the game
(coins, wins), a **fighter** is the figure on the stage.

## Kinds of game

At `0x1F5294`:

| Number | Kind |
|---|---|
| 0 | none |
| 1 | title and demo |
| 2 | arcade |
| 3 | versus |
| 4 | practice |
| 5 | survival |
| 6 | two computer fighters |

What is going on right now is at `0x1F5292`: 0 nothing, 1 the question about continue, 2 game over, 3 a fight, 4 and 6 select screen, 7 ending.

## Fighter numbers

| Number | Fighter | Folder | | Number | Fighter | Folder |
|---|---|---|---|---|---|---|
| 1 | Alice | `ALI` | | 8 | Shenlong | `RON` |
| 2 | Bakuryu | `BAK` | | 9 | Xion | `SHU` |
| 3 | Busuzima | `BUS` | | 10 | Stun | `STU` |
| 4 | Gado | `GAD` | | 11 | Uriko | `ULI` |
| 5 | Jenny | `JEN` | | 12 | Yugo | `YUG` |
| 6 | Long | `LON` | | 13 | Kohryu | `MBA` |
| 7 | Shina | `MAR` | | 14 | Uranus | `URA` |

## From one fight to the next

A task (`0x12C3B4`) looks at the players every picture. When a step was asked for, `0x12CB04` does it: the next fight, the ending, the ranking
or back to the title.

**Arcade** has 9 fights. `0x12A2CC` mixes the opponents and the stages at the start. The last fight is always Xion on stage 9, the
one before it is on stage 8.

Two hidden fights, both only when no more than one coin was used:

| Opponent | When |
|---|---|
| Kohryu | as the 5th opponent, if the first 4 fights were won without losing a round |
| Uranus | on a special stage after the last fight, if the player has won every stage |

**Survival** goes on for up to 1,000 fights. The damage stays for the next fight, less a bit for the time that was left. The computer gets
12 points stronger with each win.

## Rounds

[The steps of a round](together.md#the-steps-of-a-round) shows its course, picture by picture.

`0x12FD00` runs a round. `0x130404` finds out if it is over: somebody is down, or the time is up. When the time is up, the one with more life
**in percent** wins. The time stands still while somebody is in the super beast form.

A draw costs both a round. If both then have enough, a deciding round follows, which only one of them can lose:

- the person, against the computer
- the challenger, against the champion
- by chance, between two computers

Fighter `+0x14` counts the rounds it has **lost**. The match ends when that reaches the rounds needed at `0x1F52C2`.

After a throw, a special attack or a hit in the beast form, the game may show the end of the round again (`0x12FEE8`). That is not a film: it goes
back to a copy of the fight and plays the same buttons again.

## Settings

| Setting | Values |
|---|---|
| Time limit | 20, 40, 60, 90 seconds or none. Survival always has 60 |
| Attack level | changes the **life** of the fighters: 125, 115, 105, 100, 95, 90, 85 or 80 percent |
| Walls | 0, 4 and 5 cannot be broken, 1 normal, 2 break at the first hit, 3 none |

`0x12AA48` puts them into effect. The strength of the computer is explained on [its own page](computer.md).

## Extra modes

The number at `0x20D5F0` changes the rules of a fight:

| Number | Mode | What changes |
|---|---|---|
| 1 | sudden death | the first hit decides |
| 2 | no guard | nobody can guard |
| 3 | highest difficulty | the computer has the full strength of 255 |
| 4 | knock down | every hit counts as one that sends him flying, and does double damage |
| 5 | high speed | the speed of each form is doubled, damage is x 0.6 |
| 6 | low speed | the speed of each form is halved, damage is doubled |
| 7 | hyper beast | both start as super beasts, and the gauge does not run out |
| 8 | sumo wrestling | hits take no life, but who lies on the floor has lost |

How they are unlocked is on [Menus and saving](menus.md#unlocking).

## The round

Its data is at the address in `0x1F54F4`. The main script of the match keeps it, and `0x12FD00` works on it in every picture.

| Place | What it is |
|---|---|
| `+0x00` | marks, see below |
| `+0x08` | [step](together.md#the-steps-of-a-round) |
| `+0x10` | time that is left, in pictures. -1: no time limit |
| `+0x14` | number of the fight, from 0 |
| `+0x18` | number of the round, from 0. Below 0: a deciding round |
| `+0x1C` | strength of the computer, 0 to 255 |
| `+0x20` | walls |
| `+0x24` | 2 goes to the next round, 3 a deciding round comes |
| `+0x2C`, `+0x30` | data of the stage script and of the camera script |
| `+0x34` | [what is asked of the main script](together.md#who-tells-what-to-whom) |
| `+0x38` | who it is about, or a table |

| Mark | Meaning |
|---|---|
| 0x20, 0x40 | player 1, player 2 is a person |
| 0x10000, 0x20000 | only player 1, only player 2 is a person |
| 0x40000, 0x80000 | both, nobody |
| 0x80 | draw |
| 0x100 | both are out |
| 0x200, 0x400 | player 1, player 2 won the round |
| 0x800 | the time is up |
| 0x1000 | the winner is a beast |
| 0x2000 | won without a scratch |
| 0x4000, 0x8000 | player 1, player 2 won the fight |
| 0x100000 | last possible round |

## A player

Four of them from `0x1F5394` on, `0x58` bytes each. Only the first two are ever used.

| Place | What it is |
|---|---|
| `+0x00` | 1: there is a controller for him |
| `+0x04` | number, from 0 |
| `+0x06` | 0 not playing, 1 joins, 2 plays, 3 question about continue, 4 game over |
| `+0x0A` | fighter |
| `+0x0C` | costume |
| `+0x10` | coins used |
| `+0x14` | how long he plays, in pictures |
| `+0x18` | counts down at the question about continue |
| `+0x1C` | mode, goes to `+0x124` of the fighter |
| `+0x2C` | life in percent |
| `+0x2E` | damage from the last fight, only in survival |
| `+0x34` | most wins in a row |
| `+0x38` | wins in a row against people |
| `+0x40` | stages won against the computer |
| `+0x44` | fights |
| `+0x48` | wins without losing a round |
| `+0x4C` | continues |
| `+0x50` | time for the ranking |
| `+0x54` | time of this fight. The special stage takes it off again |
