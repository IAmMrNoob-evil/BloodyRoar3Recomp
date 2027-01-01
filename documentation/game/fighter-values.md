# Values of a fighter

Everything here is counted from the start of a fighter. The addresses of the two fighters are at `0x1F54F8` and `0x1F54FC`; they change with every fight.

- **Times** are counted in 256 for one picture: 2560 is ten pictures. At another speed (`+0x21C`) they run faster or slower too.
- **Angles** go from 0 to 65536 for a full turn.
- Words in `CAPITALS` are the developers' own names, out of the test prints that are still in the game.

## Who he is

| Place | Size | What it is |
|---|---|---|
| `+0x00` | 4 | 1 is there, 2 the buttons are not his player's, 8 the fight is over, 0x10 has lost |
| `+0x04` | 2 | player, 0 or 1 |
| `+0x0A` | 2 | 0 a person plays him, 0x10 and up the computer |
| `+0x0E`, `+0x10` | 2 | fighter, costume |
| `+0x12` | 2 | form: the low half is 0 human or 1 beast, the high half says which one, 0x30 is the super beast |
| `+0x14` | 2 | rounds lost |
| `+0x16` | 2 | life in percent, from the options |
| `+0x18` | 4 | his [player](fights.md#a-player). 0 for the computer |
| `+0x1C` | 4 | the task of his script |
| `+0x20` | 4 | the task of the opponent's script |
| `+0x24` | 4 | the opponent |
| `+0x28` | 4 | data of the [computer opponent](computer.md). 0 for a person |
| `+0x2C` | | four [forms](fighters.md#forms), 0x38 bytes each |
| `+0x10C` | 4 | the form of now |
| `+0x110`, `+0x114` | 4 | his model, his motion |
| `+0x124` | 4 | mode: 1 guards by himself, 2 loses no life, 4 is pushed less |
| `+0x150` | 4 | hit balls of his attacks |
| `+0x154`, `+0x158` | 4 | shapes of his body: for being hit, for pushing |
| `+0x818` | 4 | low digit: his next or present form, 1 human, 2 and 4 beast, 8 super beast. High digit: what [this form](fighters.md#forms) can do |

## Life and gauge

| Place | Name | What it is |
|---|---|---|
| `+0x254` | `MAX` | life |
| `+0x244` | `TOTAL` | damage taken so far. He has lost when it is bigger than `MAX` |
| `+0x248` | `REC` | damage that stays: 60 percent of each hit. As a beast, `TOTAL` can come back down to this |
| `+0x240` | `REMAIN` | runs after `REC`, 1 each picture. Only the developers' print shows it |
| `+0x24C` | | how fast it comes back, in 256ths each picture |
| `+0x258` | `DMG` | damage of this picture. It is taken off in the next one |
| `+0x260` | `LAST` | the last damage |
| `+0x264` | `BEAST` | beast gauge: 7680 is one bar, 15359 is two. -1 and -2: nothing can fill it any more |
| `+0x268` | | what is added to the gauge or taken away in the next picture |

The life bar shows `TOTAL` and `REC`: the blue part in it can still come back.

To hurt somebody, add to `+0x258`. The game does the rest in the next picture. To heal him, make `+0x244` and `+0x248` smaller.

## Place and direction

| Place | Name | What it is |
|---|---|---|
| `+0x15C` | | height of the floor below him |
| `+0x180` | `POS` | place: x, height, z |
| `+0x190` | `DIR` | where his body looks |
| `+0x194` | `ROT` | where he looks |
| `+0x198`, `+0x19C` | `CDIR` | where the middle of the stage is, and how far |
| `+0x1A0`, `+0x1A4` | `TDIR` | where the opponent is: to the side, up or down. 0 is straight ahead |
| `+0x1A8`, `+0x1AC` | `DIST` | how far the opponent is: along the floor, and in height |

The game works out the place from the model again in every picture (`0x1376F8`). To move a fighter, use the speeds below.

## Movement

All five are added together in each picture. `0x137598` sets everything to 0.

| Direction | Speed | Change | Name | What it is |
|---|---|---|---|---|
| `+0x1B4` | `+0x1B8` | `+0x1BC` | `M` | walking |
| `+0x1D4` | `+0x1D8` | `+0x1DC` | `D` | being pushed. Here the change is a factor: what is left of the speed in each picture |
| `+0x1C8` | `+0x1CC` | `+0x1D0` | `J` | jumping or flying forward |
| up | `+0x1C0` | `+0x1C4` | `Y` | jumping or flying up. The change is the weight that pulls him down |
| `+0x1E0` | `+0x1E4` | `+0x1EC` | `R` | turning. The last one is the time that is left |

`+0x1F0` is what comes out of it for this picture, `+0x210` how far he turns.

## Animation

| Place | Name | What it is |
|---|---|---|
| `+0x21C` | `RATE` | speed, 256 is normal. Attacks take the speed of his form at `+0x820`, everything else is 256 (`0x13196C`) |
| `+0x220` | `NO` | [animation](fighters.md#what-he-does-next) |
| `+0x224` | `O` | the last one |
| `+0x228` | `N` | the next one, if it is already sure |
| `+0x230` | `T` | animation of a throw |
| `+0x23C` | `ACT` | how long this animation runs |

## Attack

| Place | Name | What it is |
|---|---|---|
| `+0x234`, `+0x238` | `ATK` | number of the attack |
| `+0x134` | `FLAG` | [marks of the attack](hits.md#marks-of-an-attack) |
| `+0x26C` | `CNT` | how long the attack runs |
| `+0x274` | `DELAY` | time until it hits |
| `+0x270` | `TIME` | time while it hits |
| `+0x278` | `END` | time since it was over |
| `+0x144` | `ATK` | -1: his attack cannot hit now |
| `+0x27C` | `DIR` | in which direction it pushes |
| `+0x280` | `POW` | [damage](hits.md#damage) |
| `+0x284` | `ANG` | how steep |
| `+0x288` | `DMG` | [weight](hits.md#how-hard-it-is): how far it pushes, how long it stuns |
| `+0x14C` | `HIT` | hits in a row that he has landed on the opponent, guarded ones too |
| `+0x81C` | | weight of his form |
| `+0x820`, `+0x824`, `+0x828` | | speed, power and weakness of his form. 256 is 100 percent |
| `+0x7F4` to `+0x800` | | trail of the attack: which arms and legs, and when |
| `+0x804`, `+0x808` | | sound of the move, and the time until it comes |

## After a hit

| Place | Name | What it is |
|---|---|---|
| `+0x148` | `DMG` | -1: he cannot be hit now |
| `+0x294` | `GURD` | how long the guarded attack holds him, in pictures |
| `+0x298` | `DOWN` | how long he still lies |
| `+0x29C` | `DMG` | how long the hit holds him, in pictures |
| `+0x2A0` | `UKEMI` | time until he can fall well (that is what *ukemi* means) |
| `+0x2A4` | `CAN` | he cannot act |
| `+0x2A8` | `GET` | he cannot be hit, after getting up |
| `+0x2AC` | `LEV` | staggers. Buttons and directions make it shorter |
| `+0x2B0` | `THROW` | time in which he can get out of a throw |

## Buttons

Two bytes each, [actions](controllers.md#actions-of-a-fighter), not buttons of the controller.

| Place | What it is |
|---|---|
| `+0x36E` | held |
| `+0x370` | just pressed |
| `+0x372` | just let go |
| `+0x374` | pressed in the last 5 pictures |
| `+0x376` | pressed twice, quickly |
| `+0x378` | held for 3 pictures or longer |
| `+0x2BC`, `+0x2FC` | for each of 16 actions: how long it is held, how long ago it was pressed. 4 bytes each, in pictures |
| `+0x33C` | how long nothing was pressed |
| `+0x340` | how long ago he tried to escape |
| `+0x344` | the last 16 directions and buttons |

## Recognised commands

| Place | What it is |
|---|---|
| `+0x4FC`, `+0x500` | list of his special moves. The one that was recognised: marks, attack, how long it still waits |
| `+0x788`, `+0x790` | list of his combos. Damage of the combo so far |
| `+0x792`, `+0x7D2`, `+0x7D4` | attacks of the combo, which one runs, how many are recognised |
| `+0x7D8`, `+0x7DC`, `+0x7E0` | recognised throw: marks, number, distance |
| `+0x7E8`, `+0x7EC`, `+0x7F0` | recognised jump attack: marks, attack, height |

## Marks

Six words with 32 marks each. The names are the developers' own (`0x13266C` prints them). The meanings come from the code, a test in the game and the names. Where nothing is written, we do not know. A "?" is a guess.
The one at `+0x134` belongs to the attack and is on [Hits and damage](hits.md#marks-of-an-attack).

### `+0x128`: What he does

| Bit | Name | Meaning | Bit | Name | Meaning |
|---|---|---|---|---|---|
| 0x1 | `STAND` | stands or is on his feet | 0x10000 | `DOWNU` | lies face down |
| 0x2 | `FORWARD` | moves forward | 0x20000 | `DOWNO` | lies face up |
| 0x4 | `BACK` | moves back | 0x40000 | `GETUP` | gets up |
| 0x8 | `DASH` |  | 0x80000 | `TURN` |  |
| 0x10 | `SIT` | crouches | 0x100000 | `TDOWN` | is thrown |
| 0x20 | `FUSE` | ducks | 0x200000 | `CANTACT` |  |
| 0x40 | `UKEMI` |  | 0x400000 | `SANKAKU` |  |
| 0x80 | `KIRI` | escapes a throw or hit by a roll? | 0x800000 | `BDEF` |  |
| 0x100 | `SPMDMG` | lies about after a special hit | 0x1000000 | `BEAST` | changes form |
| 0x200 | `SLANT` | steps aside or escapes | 0x2000000 | `UKI` | flies up after a hit |
| 0x400 | `QUICK` | dashes | 0x4000000 | `BUTT` | flies far away |
| 0x800 | `FLOAT` | is in the air | 0x8000000 | `NDOWN` |  |
| 0x1000 | `JUMP` | jumps | 0x10000000 | `DEF` | guards |
| 0x2000 | `FALL` | falls | 0x20000000 | `TFAIL` | his throw failed |
| 0x4000 | `SMALL` | a small jump, or the start of one | 0x40000000 | `THROW` | throws |
| 0x8000 | `DAMAGE` | is being hit | 0x80000000 | `ATTACK` | attacks |

### `+0x12C`: What is true for him now

| Bit | Name | Meaning | Bit | Name | Meaning |
|---|---|---|---|---|---|
| 0x1 | `DEFOK` |  | 0x10000 | `NECKTURN` |  |
| 0x2 | `BDEFOK` |  | 0x20000 | `ABSTURN` | turns by a fixed amount |
| 0x4 | `BGUARD` |  | 0x40000 | `AIR` | is above the floor |
| 0x8 | `HIT` | his attack hit | 0x80000 | `RINGOUT` | has fallen out of the ring |
| 0x10 | `REVERSAL` | his animation has to last as long as another one, after an escape | 0x100000 | `TURN` | turned away, has to turn around |
| 0x20 | `GHIT` | his attack was guarded | 0x200000 | `ZOMBIE` | knocked out |
| 0x40 | `COMBO` | is in a combo | 0x400000 | `BACK` | the opponent is behind him |
| 0x80 | `FLOAT` |  | 0x800000 | `BODY` | touches the body of the opponent |
| 0x100 | `FALL` |  | 0x1000000 | `M_KABE` | touches a wall |
| 0x200 | `ENEDMG` | the opponent is being hit | 0x2000000 | `GUARD` | guards an attack right now |
| 0x400 | `DIRNOGRD` | the opponent is too far to the side to guard | 0x4000000 | `DAMAGE` | is hit right now |
| 0x800 | `ENEDWN` | the opponent lies | 0x8000000 | `ABSTURNR` |  |
| 0x1000 | `ENEATK` | the opponent attacks | 0x10000000 | `NORMAL` | may do something new |
| 0x2000 | `BDEF` |  | 0x20000000 | `DMG` |  |
| 0x4000 | `THROWOK` | he can be thrown | 0x40000000 | `DEF` |  |
| 0x8000 | `BTNOMOVE` |  | 0x80000000 | `OUT` |  |

### `+0x130`: What his animation allows

| Bit | Name | Meaning | Bit | Name | Meaning |
|---|---|---|---|---|---|
| 0x1 | `KAMAE` | is shown in his normal stance | 0x10000 | `ATTACK` | may not attack |
| 0x2 | `DISP` |  | 0x20000 | `BUTTON` |  |
| 0x4 | `TDMG` | cannot be hit during a throw | 0x40000 | `COMBO` | may not chain attacks |
| 0x8 | no name |  | 0x80000 | no name |  |
| 0x10 | `LEVERDIR` | left and right are taken from his direction | 0x100000 | no name |  |
| 0x20 | `GETUP` |  | 0x200000 | `BODYTOUCH` |  |
| 0x40 | `HITEFT` | no sparks when hit | 0x400000 | `AGUARD` | guards by himself |
| 0x80 | no name |  | 0x800000 | `DAMAGE` | cannot take damage? |
| 0x100 | no name |  | 0x1000000 | `GUARD` | may not guard |
| 0x200 | no name |  | 0x2000000 | `AUTODIR` | turns by himself |
| 0x400 | no name |  | 0x4000000 | `ENEAUTO` |  |
| 0x800 | `JUMP` |  | 0x8000000 | `NJPTURN` |  |
| 0x1000 | `FALL` |  | 0x10000000 | `RINGOUT` |  |
| 0x2000 | `JSPD` |  | 0x20000000 | `KABE` |  |
| 0x4000 | no name |  | 0x40000000 | `TDOWN` | cannot be thrown |
| 0x8000 | `MOVE` | may not move | 0x80000000 | `LEVER` | takes no buttons |

### `+0x138`: The last hit he took

| Bit | Name | Meaning | Bit | Name | Meaning |
|---|---|---|---|---|---|
| 0x1 | `F` | came from the front | 0x10000 | `KORO` | lets him roll |
| 0x2 | `B` | came from behind | 0x20000 | no name |  |
| 0x4 | `R` | came from the right | 0x40000 | `TATA` | throws him on the floor |
| 0x8 | `L` | came from the left | 0x80000 | `NODIS` |  |
| 0x10 | `UP` | upwards | 0x100000 | `A_LOW` | was a low attack |
| 0x20 | `LOW` | downwards | 0x200000 | `A_MIDDLE` | was a middle attack |
| 0x40 | `W` | weak | 0x400000 | `A_HIGH` | was a high attack |
| 0x80 | no name |  | 0x800000 | `BREAK` | broke his guard |
| 0x100 | `M` | middle | 0x1000000 | `NBREAK` |  |
| 0x200 | `S` | strong | 0x2000000 | `OIUCHI` | can hit somebody on the floor |
| 0x400 | `SPECIAL` | by a special attack | 0x4000000 | no name |  |
| 0x800 | `DOWN` | puts him on the floor | 0x8000000 | `COUNTER` | hit him while he attacked |
| 0x1000 | `YORO` | staggers him | 0x10000000 | no name |  |
| 0x2000 | `BUTT` | lets him fly far away | 0x20000000 | no name |  |
| 0x4000 | `UKI` | lets him fly up | 0x40000000 | no name |  |
| 0x8000 | `FURI` |  | 0x80000000 | no name |  |

### `+0x13C`: Marks for the next step

| Bit | Name | Meaning | Bit | Name | Meaning |
|---|---|---|---|---|---|
| 0x1 | `KABE` | touches a wall | 0x10000 | `HOPUP` |  |
| 0x2 | `KABEN` | touches a wall with his back | 0x20000 | `WARP` |  |
| 0x4 | `KABEC` | touches a wall in the corner? | 0x40000 | `FIX` |  |
| 0x8 | `ESCAPE` | has just escaped | 0x80000 | `TAKEON` |  |
| 0x10 | `COMNUKE` | got out of a combo | 0x100000 | `RINGOUT` |  |
| 0x20 | no name |  | 0x200000 | `TFAIL` | his throw failed |
| 0x40 | no name |  | 0x400000 | `THROW` | throws |
| 0x80 | `WARPHIP` |  | 0x800000 | `TDOWN` | is thrown |
| 0x100 | `EASYCMD` | the attack was entered the easy way | 0x1000000 | `COMBO0` | the combo goes on |
| 0x200 | `DISP` |  | 0x2000000 | `COMBO1` | a button for the combo may be pressed now |
| 0x400 | `BKOUT` |  | 0x4000000 | `TESCAPE` | gets out of a throw |
| 0x800 | `ATK` | his attack has begun | 0x8000000 | `TIGER` |  |
| 0x1000 | `SPOSE` |  | 0x10000000 | `FLAG0` |  |
| 0x2000 | `LEVERREV` | left and right are exchanged | 0x20000000 | `FLAG1` |  |
| 0x4000 | `ATKCAN` |  | 0x40000000 | `FLAG2` |  |
| 0x8000 | `OFFBEAST` | has just lost his beast form | 0x80000000 | `FLAG3` |  |
## Printed by the game itself

The developers could show all of this on the screen, and it still works (we tried it). The setting is `MESS`: write a number to `0x1F4B7C` for fighter 1 or `0x1F4B7E` for fighter 2.

| Number | Shows |
|---|---|
| 2 | `POS` place and direction |
| 3 | `PAD` buttons |
| 4 | `MOVE` movement |
| 5 | `SPATK` recognised special move, jump attack, throw |
| 6 | `COMBO` chained attacks |
| 7 | `FLAG` the marks, as names |
| 8 | `ACT` animation, and the times after a hit |
| 9 | `ATK` attack |
| 10 | `LIFE` life and gauge |
| 11 | `HIT` hits in a row |
| 13 | `MOT` motion |
| 14 | `ATK2` pictures of the last attacks |

`0x1F4B80` and `0x1F4B82` show the shapes in the same way: 1 the hit balls of an attack, 2 the body for being hit, 4 the body for pushing.
