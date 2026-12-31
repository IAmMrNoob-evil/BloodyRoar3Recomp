# Effects

```c
br3_fighter fighter;
br3_effect effect = {0};
api->get_fighter(1, &fighter, sizeof fighter);
effect.number = BR3_EFFECT_SPARKS;
effect.player = 1;
effect.x = fighter.x;
effect.y = -120;         /* up is below 0 */
effect.z = fighter.z;
effect.strength = 30;
api->play_effect(&effect, sizeof effect);
```

| Value | |
|---|---|
| `number` | which one, see below |
| `player` | the fighter it belongs to. Some effects are fixed to him |
| `x`, `y`, `z` | where |
| `dir_x`, `dir_y`, `dir_z` | where it goes to. Nothing at all means up |
| `strength` | 0 to 60, for hits |

| Number | |
|---|---|
| `BR3_EFFECT_HIT` | flash of a hit |
| `BR3_EFFECT_SPARKS` | sparks of a hit |
| `BR3_EFFECT_BLOOD` | only if blood is on in the options |
| `BR3_EFFECT_GUARD` | a guarded hit |
| `BR3_EFFECT_BREAK` | a broken guard |
| `BR3_EFFECT_GAUGE` | the beast gauge is full, at the fighter |

There are more. Each is a script that waits for its number, see [Effects of the game](../game/effects.md). Other numbers can need values that this
function does not set.

`stop_effects` ends all that are running. Both only work while there is a fight.
