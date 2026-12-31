# Fights

```c
br3_fighter fighter;
if (api->get_fighter(0, &fighter, sizeof fighter) && fighter.life < 20)
    api->fighter_set(0, BR3_VALUE_LIFE, 100);
```

Players are 0 and 1. All functions want the size of your struct, so that older mods still work when it grows.

## Reading

| Function | Gives |
|---|---|
| `get_match` | round, time, stage, who has won |
| `get_fighter` | who he is, life, gauge, form, place, what he is doing |
| `get_screen` | which screen the game is on, the kind of game, if a pause menu is open, the extra mode |

`get_match` and `get_fighter` give back 0 when there is no fight.

**The state of a match** (`match.state`):

| | |
|---|---|
| `BR3_MATCH_NONE` | no fight |
| `BR3_MATCH_WAITING` | the fighters are there, but the round is not running |
| `BR3_MATCH_FIGHTING` | the round is running |
| `BR3_MATCH_ROUND_OVER` | somebody has won it, or it was a draw |

**Life:** a fighter has `life_max`, normally 200, and `life` is what is left. With 0 he can still stand. `out` is 1 when he was really knocked out.

**Gauge:** `BR3_GAUGE_BAR` is one full bar, `BR3_GAUGE_MAX` two.

**Time** is counted in pictures, 60 are a second. -1 means that there is no limit.

`fighter.address` and `match.address` are the places in the game's memory, for everything that is not in the struct. See
[Values of a fighter](../game/fighter-values.md) and [The round](../game/fights.md#the-round).

## Changing

```c
api->fighter_set(1, BR3_VALUE_LIFE, 0);                /* knocks out player 2 */
api->match_set(BR3_MATCH_TIME_LEFT, 30 * 60);          /* 30 seconds */
```

| What | |
|---|---|
| `BR3_VALUE_LIFE` | 1 up to `life_max`; more is all of it. 0 knocks him out, only while the round is running |
| `BR3_VALUE_LIFE_MAX` | normal again in the next match |
| `BR3_VALUE_GAUGE` | 0 to `BR3_GAUGE_MAX` |
| `BR3_MATCH_TIME_LEFT` | 0 to 5999 pictures. -1 takes the limit away |
| `BR3_MATCH_ROUNDS_TO_WIN` | 1 to 5. The options count again with the next game |

They give back 0 if it was not possible. On the window's thread (`on_draw`, `on_menu`) the change is made at the next picture of the game.

## When something happens

| Function | Is called when |
|---|---|
| `on_match` | the state, the round, the replay or the winner of the match changes |
| `on_hit` | an attack hits or is guarded. **Not for throws** |
| `on_damage` | somebody is about to lose life: by hits, throws and everything else |
| `on_screen` | another screen, a pause menu, another kind of game |

`on_hit` and `on_damage` come before the life is taken, and you may change the damage:

```c
static void on_damage(br3_damage *damage, void *user)
{
    if (damage->player == 0)
        damage->damage /= 2; /* player 1 only takes half */
}
```

A hit comes to `on_hit` first and to `on_damage` in the next picture. If you want to change all damage, use only `on_damage`. The power of a hit also
fills the beast gauge, and changing the damage does not change that.

## Replays

The game shows the end of a round again by **really fighting it again** with the same buttons. So `on_hit` and `on_damage` come again too, with
`match.replay` = 1. Two rules:

- Change the damage in the same way as the first time, otherwise the replay goes differently.
- If you count something, do not count while `match.replay` is 1.

## Good to know

- `match.stage` is already the next one when the match is decided.
- In a deciding round after a draw, `match.round` is 0.
- [`fight_helper`](../moddingexamples/README.md) uses nearly all of this.
