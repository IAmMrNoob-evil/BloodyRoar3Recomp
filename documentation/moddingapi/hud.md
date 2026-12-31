# Bars and texts of a fight

```c
api->hud_show(BR3_HUD_TEXT, -1, 0);        /* no texts at the top, for both players */
api->hud_move(BR3_HUD_TIMER, -1, 0, 340);  /* the timer at the bottom */
```

| Part | |
|---|---|
| `BR3_HUD_LIFE` | life bar, with the plate for the name |
| `BR3_HUD_NAME` | the name on it |
| `BR3_HUD_ROUNDS` | lamps for won rounds |
| `BR3_HUD_GAUGE` | beast gauge and what is written at it |
| `BR3_HUD_TEXT` | the line at the top: stage and time on the left, PRESS START BUTTON on the right |
| `BR3_HUD_TIMER` | belongs to nobody |
| `BR3_HUD_CALL` | ROUND 1, FIGHT, K.O. Belongs to nobody |

The second value is the player, -1 for both. `hud_move` counts from the normal place, in a picture of 640 x 448. 0, 0 puts the part back.

Both work everywhere, also in `br3_mod_init`, and stay until you change them. If several mods move a part, that adds up, and a part is hidden as long as one
mod hides it. When a mod stops, its changes are gone.

To draw bars of your own, hide the game's and use [Drawing](drawing-and-settings.md) with the numbers from [`get_fighter`](fights.md#reading).
The parts cannot be made bigger or smaller yet.
