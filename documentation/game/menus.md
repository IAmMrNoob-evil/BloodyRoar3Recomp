# Menus and saving

## What a menu is made of

The big menus are scripts, for example `ISSHIKI/SELECT/SELECT.SEQ`. The program gives them the pieces:

| Piece | Function | |
|---|---|---|
| menu picture | `0x1AE69C` | nearly every picture. It runs a small list of commands to move, blink and fade (`0x1ACC78`) |
| choice field | `0x1AB138` | a grid with a cursor |
| text | `0x1AE8E0` | |
| life bar, beast gauge | `0x146AE8` | |

## Which screen is where

| Screen | Function |
|---|---|
| pause in a fight | `0x14858C` |
| practice menu | `0x148B48` |
| controller settings | `0x1AC000` |
| simple select screen | `0x1B881C` |
| VS screen | `0x1AF68C` |
| loading screen | `0x1B8084` |
| ranking | `0x1B0410` |
| name entry | `0x1B55A4` |
| company logo | `0x1B8274` |

## Options

At `0x1F4BB0`:

| Place | What it is |
|---|---|
| `+0x04` | difficulty |
| `+0x06` | stereo |
| `+0x08` to `+0x0C` | volumes |
| `+0x1C` | saves by itself |
| `+0x30` | attack level |
| `+0x32` | rounds |
| `+0x34` | time |
| `+0x38` | walls |
| `+0x3A` | blood |
| `+0x46` | vibration |

The page itself is the script `ISSHIKI/TITLE/TITLE.SEQ` with a choice field of 9 lines. The empty line above EXIT is EXTRA MODES, until it is unlocked.

## Unlocking

`0x1B7378` checks this when the name entry begins, one mode at a time. What is unlocked is kept in bits at `0x20D5F4`:

| Bit | Mode | How to get it |
|---|---|---|
| 0x04 | sudden death | 9 or more in survival |
| 0x08 | no guard | first place in arcade |
| 0x10 | highest difficulty | arcade without a continue |
| 0x20 | knock down | first place in survival, after sudden death |
| 0x40 | high speed | survival, with 100 fights of this fighter against the computer |
| 0x80 | low speed | arcade, after every fighter was used |
| 0x100 | hyper beast | arcade, this fighter used 10 times |
| 0x200 | sumo wrestling | survival, this fighter used 20 times |

The hidden fighters are the bits 1 and 2 at `0x1F4BD4`. Beating Kohryu in arcade unlocks him. Beating Uranus unlocks Uranus, if Kohryu is unlocked already (`0x130C00`).
When they appear is on [Fights](fights.md#from-one-fight-to-the-next).

## Text menus

The pause menus are drawn from text. `0x124138` starts one, and the menu looks like this:

| Place | What it is |
|---|---|
| `+0x02` | above 1 while it does not listen |
| `+0x06` | how many lines |
| `+0x07` | the chosen line, from 1 |
| `+0x08` | the function that is asked for each line |
| `+0x18` | its step, 1 is open |
| `+0x24` | the controller |

`0x14858C` is the one of a fight with 3 lines (its lines: `0x148914`), `0x148B48` the one of practice with 13 (`0x149238`). `0x114EB8` draws the dark box.
`0x1F405A` is above 0 while one is open.

The other menus are choice fields, made of finished pictures: `0x1AB528` moves the cursor. `+0x20` is how many columns, `+0x24` how many rows, `+0x30` and `+0x34` the
cursor.

## Rankings and play data

| Address | What it is |
|---|---|
| `0x1F5628`, `0x1F5740`, `0x1F5858` | rankings for arcade, versus, survival. 10 entries of 0x1C bytes: name, time, wins, stages, fighter |
| `0x1F5970` | one record of 0x2C bytes for each fighter: used, wins, fights, most wins in a row, wins against each other fighter |
| `0x1F5C24`, `0x1F5C28` | time since the start, time played |

## The memory card

A save is 0x710 bytes, from `0x1F5578` on: options, rankings and play data. `0x12D1A8` packs it, `0x12D3E8` unpacks it. The folder is `BASLUS-20212`.

`0x1C77EC` is the task that finds the card, asks and then loads or saves. The check after loading (`0x12D1A0`) always says that everything is fine.
