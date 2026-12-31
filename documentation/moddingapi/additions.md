# New stages, costumes and fighters

A mod can add stages, costumes and fighters. Each is a **copy of one that the game has**, and you replace the files that are different. The game's own ones all stay.

Everybody finds them on the select screen: **R2** opens a list, up and down move in it, and cross takes one.

## Without code

Make a folder in your mod with an `.ini` in it, and put only the files beside it that are different:

```
my_mod/
  mod.ini
  stages/Red temple/stage.ini        0000.ti ...
  costumes/Green/costume.ini         00.ttm  00.ti  10.ttm  10.ti
  fighters/Hugo/fighter.ini          0000.ttm  0000.ti ...
```

| File | What is in it |
|---|---|
| `stage.ini` | `name=Red temple` and `base=6`: the stage it is a copy of, 1 to 9 |
| `costume.ini` | `name=Green`, `fighter=Yugo` and `base=0`: his costume that it is a copy of, 0 to 2 |
| `fighter.ini` | `name=Hugo` and `base=Yugo`: the fighter he is a copy of |

The files have the same names as in the game's folders, see [Files](files.md). For a costume they are shorter: `00.ttm` and `00.ti` are the human, `10.ttm` and `10.ti` the
beast. Make them with [Blender](blender.md).

## With code

```cpp
void start()
{
    Addition temple = stages.add("Red temple", 6);
    temple.file("0000.ti", "red.ti");               // the stage's file, and yours

    Addition green = costumes.add("Green", Fighter::Yugo, 0);
    green.file("00.ti", "green.ti");

    Addition hugo = fighters.add("Hugo", Fighter::Yugo);
    hugo.file("0000.ti", "hugo.ti");
}
```

They only work in `start()`. `temple.number` is what [`match.loadFight`](cpp.md#match) takes.

## Sounds and effects of a fighter

His sounds are the two files `00.cfg` and `00.wfp`, made with [`tools/sounds.py`](sound.md#changing-the-games-sounds). His effects are models like the others:
`1750.ttm` with its pictures `1750.ti`, up to `1755`, depending on the fighter. Some fighters have others, see the folder of the original. Put them beside
`fighter.ini`, or with code:

```cpp
hugo.sounds("hugo.cfg", "hugo.wfp");
hugo.file("1750.ttm", "claw.ttm").file("1750.ti", "claw.ti");
```

## The select screen

**There are no new places in the grid.** Its frame and the small portraits are not separate things that the game puts together: they are painted in a few big pictures. And the part that moves the
cursor ends at 20 places, 18 of which are used. That is why added fighters are in the list that R2 opens.

| | |
|---|---|
| `characterSelect.lock(Fighter::Jenny)` | he cannot be chosen, the cursor goes past him. His portrait stays, it is part of the picture |
| `characterSelect.unlock(Fighter::Uranus)` | can be chosen, whatever the save says |
| `characterSelect.resetLock(fighter)` | as the save says |
| `characterSelect.cursor(0)` | the fighter that player 1 is looking at, empty if he is not choosing |

They count from the next select screen on. The save stays as it is.

## Slots and health

A slot is one of the game's fighters under another name, with a costume and health of its own. It is on no list, so your mod has to start the fight:

```cpp
static Slot boss;

void start()
{
    boss = fighters.addSlot("BIG YUGO", Fighter::Yugo, 1);   // his costume 1
    boss.health(250);                                        // percent
    menus.pause.add("FIGHT THE BOSS", [] { match.loadFight(3, Fighter::Gado, 0, boss, 1); });
}
```

`match.loadFight` only works while there is a fight. `fighters.get(Fighter::Stun).health(50)` does the same for a fighter of the game, and `health=250` in a `fighter.ini` for an added one.

## Good to know

- An added fighter fights like the one he is a copy of. His model, pictures, motions, moves, sounds and effects can be your own files. What you do not bring is the
  original's.
- **The way the computer plays him** stays that of the original. The game keeps that in tables that end at fighter 14.
- In a fight `players[0].fighter` is the original too.
- There is room for 7 more costumes of each fighter.
- A name on the bar at the top has room for 9 letters.
- In arcade and survival the computer does not choose added ones.
