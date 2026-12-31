# How it all works together

The other pages explain one part each. This one shows how the parts hand work to each other. Unlike most pages, it was **watched in the running
game**: a [tracer](#looking-for-yourself) noted every function during an arcade match, Yugo against Alice on stage 6. Things that this match did
not show, such as versus and practice, come from the code only.

## The short version

1. The **main program** runs one screen after the other.
2. A screen starts **scripts**. For a match that is one main script, and it starts all the others.
3. Each script is a **task** in one of 32 rows. The row decides when it has its turn.
4. Scripts use **functions** of the program for the hard work: hits, bones, drawing.
5. They talk to each other through **messages** and **shared places**, not by calling each other.

## From the title to the end of a match

| Step | Who does it | What happens |
|---|---|---|
| Start | `0x1BADE0` | loads the shared sounds, starts the two tasks of the match in rows 2 and 0x1E. They stay until the game is closed |
| Title | `ISSHIKI/TITLE/TITLE.SEQ` | runs until somebody presses START |
| Select | `ISSHIKI/SELECT/SELECT.SEQ` | loads its pictures, `CHR/CMN/0000.MOT` and the sound set `M12` |
| Story | `ISSHIKI/ENDING/ENDING.SEQ` | the pictures and texts before the first fight |
| Set-up | `0x12B964` | starts `CMN/001/0000.SEQ` and the scripts of both fighters, then shows the VS picture |
| Loading | `CMN/001/0000.SEQ` | about 170 files, all within one picture of the game: the program stands still until they are there |
| Rounds | `CMN/001/0000.SEQ` | the [steps of a round](#the-steps-of-a-round), until one has lost enough rounds |
| After it | `0x12CB04` | the next fight, the question about continue, the ending or the title |

Between two fights **everything is given back and loaded again**, also the fighter who stays and the effects that all fights share. So a file
that you change counts from the next fight on.

## What a fight loads

In this order:

1. the main script, and the scripts of both fighters
2. the camera, `CMN/001/0100.SEQ`
3. the effects for all fighters, `CHR/CMN/1000.SEQ` with about 80 models and pictures
4. the stage: its script, models and pictures, the moving things in it, its sounds
5. `CMN/001/0200.SEQ`, which looks after both fighters together
6. fighter 1: models as a human and as a beast, motions, computer opponent, his own effects, sounds
7. fighter 2: the same
8. the last effects for all fighters

The computer opponent is loaded **for both**, also for one who is played by a person.

## The rows in a fight

Tasks run from row 0 to row 31, and inside a row in the order in which they were started.

| Row | What | What it does in each picture |
|---|---|---|
| 0x01 | stage script | asks the stage for its state, draws a first part of it |
| 0x02 | `0x12C3B4` | the players: coins, joining, the next step of the match |
| 0x03 | `CMN/001/0000.SEQ` | the round: time, who has lost, what comes next |
| 0x0A | `CMN/001/0100.SEQ` | the camera |
| 0x0C | stage script, moving things | moves the stage and draws it |
| 0x0F | stage script | draws more of the stage |
| 0x11 | `CHR/xxx/0010.SEQ`, twice | the computer opponent of each fighter |
| 0x12 | `CMN/001/0200.SEQ` | **draws** both fighters and their shadows, then step 1 of both: distance, buttons, commands |
| 0x13 | `CHR/xxx/0000.SEQ`, twice | steps 2, 3 and 4 of each fighter: life, next animation, moving, bones, hair and clothes |
| 0x14 | `CMN/001/0200.SEQ` | step 5, both together: floor, hits, pushing apart, walls |
| 0x17, 0x18 | pictures | the letters and digits on the screen, partly |
| 0x19 | effects | sparks, trails, and the scripts that start them |
| 0x1A | stage script | draws the see-through parts of the stage |
| 0x1C to 0x1E | pictures, `0x146AE8` | names, time, life bars, beast gauges |
| 0x1E | `0x13F82C` | the replay makes a copy now and then |
| 0x1E | `0x12C568` | pause, fades |

The five steps of a fighter are explained on [Fighters](fighters.md#every-picture).

**Drawing comes before moving.** Row 0x12 draws the fighters with the bones that were worked out one picture earlier. Only after that do they
move and hit each other. The camera is even earlier, so it also looks at where they were in the picture before.

## From a button to the screen

| Picture | What happens |
|---|---|
| 1, at its end | `0x11F140` reads the controllers |
| 2 | row 0x12 `0x136E58` gives the buttons to the fighter and looks for commands |
| 2 | row 0x13 `0x1314F4` chooses the next animation, `0x136FE0` works out his bones |
| 2 | row 0x14 `0x137020` tests whether something hits |
| 3 | row 0x12 draws him in the new pose |
| 3, at its end | the drawing is sent. It is on the screen after that |

So about two pictures lie between reading a button and drawing the first pose that it causes. The computer opponent uses the same way: it
only presses buttons, in row 0x11, just before they are read.

## From a hit to its effects

All of this starts in row 0x14:

1. `0x13BC1C` moves the hit balls along with the bones and asks for both fighters: can it hit, from which side, does it touch?
2. If yes, `0x13AAB4` works out the damage and writes it to the one who was hit, in `+0x258`. The life does **not** change yet.
3. It decides how he reacts: falling, flying, rolling, being thrown down.
4. It lets the controller shake (`0x11F550`) and the camera (`0x142BBC`, message 0x400).
5. It asks for an effect (`0x1477F4`, or `0x147A24` for a guarded hit) with message 0x800. The script `CHR/CMN/1000.SEQ` in row 0x19 answers and
   starts the sparks. Row 0x19 comes later in the same picture, so the sparks begin at once.
6. In the **next** picture, step 2 (`0x13D86C`) takes the damage off the life and `0x1314F4` starts the animation of being hit.
7. In row 3 of the picture after that, the round sees that somebody is out.

Sounds are not played at once either. They wait in a row until the end of the picture (`0x1C5250`).

## The steps of a round

The main script changes the step at `+0x08` of the round. [Places in memory](memory.md) says where the round is.

| Step | What | How long it took, in pictures |
|---|---|---|
| 0 | loading, VS picture, the fighters come in | about 280 after loading |
| 1 | the announcement of the round | 91 |
| 2 | getting ready | 60 |
| 3 | the fight has begun, the time runs | 25 |
| 4 | the fight | until somebody is out |
| 5 | `0x130944` counts the round, then the replay of its end, if there is one | 165 to 210 |
| 6 | the winner | about 190 |
| 8 | to the next round, then step 1 again | 90 |
| 9 | the match is decided, to the next fight | about 340 |

Step 7 did not come up. Steps 3 and 4 are the only ones in which `0x130404` looks for a loser. After step 6 `0x130E30` decides between 8 and 9.

## Who tells what to whom

Messages in a fight, with the senders that were seen or that are in the code. Most have a number at `0x1F4228` that says what is meant.

| Message | Sent by | For |
|---|---|---|
| 0x100 | the scripts of the match, fighters (`0x1317B8`), the replay | the main script: "do this for me". The wish is at `+0x34` of the round |
| 0x200 | stage and main script several times per picture, walls (`0x13C43C`), moves | the stage. 1 somebody touches a wall, 6 weight on the floor |
| 0x400 | hits, the replay, breaking floors | the camera. 2 shakes it |
| 0x800 | hits, moves, the gauge, the main script | the effects. Which one is at `0x1F4220` |
| 0x1000 | the replay, the main script | what is shown on the screen during the round |
| 0x4000 | `0x12FCB4`, when a player joins, continues or gives up | the scripts of the match |
| 0x40000, 0x80000 | [choice fields](menus.md) | the menu that they belong to: cursor moved, chosen |

Wishes at `+0x34` of the round: 0x10 and 0x11 from a table editor of the developers, 0x12 and 0x13 around the replay, 0x14 and 0x15 from
[special moves](fighters.md) that need the main script.

## Shared places

Scripts cannot see the whole memory by name. They have twelve numbers for the places that they share with the program:

| Number | Place | What is there |
|---|---|---|
| 0x30 | `0x1F4300` | the picture: times, country, language |
| 0x31 | `0x1F4070` | scratch space for functions and messages |
| 0x32 | `0x1F4C30` | controllers |
| 0x33 | `0x1F4D30` | controllers, all together |
| 0x34, 0x35 | `0x1F4450`, `0x1F4500` | screen and view |
| 0x36 | `0x1F4650` | lights |
| 0x37 | `0x1F4820` | fog |
| 0x39 | `0x1F4BB0` | options of the player |
| 0x3A | `0x1F4B70` | settings of the developers |
| 0x3B, 0x3D | `0x1F4058` | pause |
| 0x3C | `0x1F5288` | the match, its players and fighters |

Because of 0x31, a value at `0x1F4070` only means something right after somebody has written it.

## Which part depends on which

| If you change | This also changes |
|---|---|
| speed of a fighter's animations | when his attacks hit: the hit times are counted in his animation |
| bones or size of a model | where he hits and is hit: the hit balls and body shapes hang on the bones |
| a motion | how far he walks and jumps: part of the movement is read from the model (`0x1376F8`) |
| life (`+0x254`) | who wins when the time is up, because that is counted in percent, and how the life bar fills |
| random numbers of the computer | replays, because they play the same buttons again and need the same course |
| anything while a replay is shown | nothing that lasts: afterwards the game goes back to a copy of the memory (`0x140ABC`) |

## Looking for yourself

The tracer is a [mod](../../tools/br3/trace_mod/trace_mod.c). It writes down which functions run in a picture, in which order and with which values, which files
are loaded, and copies the whole memory of the game. It is for research only: each copy takes 32 MB.
