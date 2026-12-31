# Developer leftovers

The developers' own menus and tools are still in the program. Most of them can only be reached by changing `0x1F4218`, the number of the [screen](basics.md#the-screens).

## Menus

| Menu | Function | What it can do |
|---|---|---|
| start menu | `0x1BB358` | chooses screen, test program, country, language. Nothing opens it any more |
| debug pause | `0x1BBB70` | opens the menus below during a fight |
| display | `0x1BC0B0` | switches parts of the picture off, shows hit balls and body shapes, shows numbers of a fighter |
| camera | `0x1BE644` | debug, fixed, move or automatic |
| light | `0x1BD28C` | lights, fog, background |
| sound | `0x1BF170` | plays any sound or music |
| movies | `0x1BFE18` | plays the movies |
| settings | `0x1C2E48` | all options, more than the player sees |
| memory card | `0x1C8450` | loads, saves, deletes, formats |

Screen 5 opens settings, memory card, sound and movies, one after the other.

## Viewers

Screen 9, with the viewer at `0x1F4219`:

| Number | Viewer | Function |
|---|---|---|
| 0 | the game with any fighters and stage | `0x16C070` |
| 5 | models | `0x1C1F78` |
| 6 | motions | `0x1C21EC` |
| 7 | textures | `0x1C2C0C` |

## Numbers of a fighter

`0x1F4B7C` (player 1) and `0x1F4B7E` (player 2) choose what is printed about a fighter. Number 14 shows the times of the last attacks (`0x1328E4`): pictures until it
hits, while it hits and after it, and its power. That is what players call frame data.

The bits at `0x1F4B80` and `0x1F4B82` show the hit balls, and the body shapes for hits and for pushing.

## Test programs

| Program | Function | What it is |
|---|---|---|
| move editor | `0x165EAC` | changes the numbers of a move while the fight stands still. It wrote text files to the developers' computer |
| SHIBA | `0x180460` | fighter test, face editor, editor for the values of the beast forms |
| SAHO | `0x18E700` | shows all fighters by script |

Nothing in the game starts these any more. Tools that save to the developers' computer cannot save in the finished game.

## The hidden mark in a save

If a save begins with a certain mark, the game switches its debug setting (`0x1F4B70`) on when it loads it (`0x12D30C`). SAVE in the developers' memory card menu writes that mark.
