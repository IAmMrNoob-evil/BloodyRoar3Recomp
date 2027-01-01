# Controllers

```c
br3_pad pad;
api->get_pad(0, &pad, sizeof pad);
if (pad.pressed & BR3_PAD_SELECT)
    api->log("select");
```

Players are 0 and 1. The keyboard counts as a controller too, with the keys from F2, Controls.

| Value | |
|---|---|
| `held` | the buttons that are down |
| `pressed`, `released` | since this picture |
| `left_x`, `left_y`, `right_x`, `right_y` | sticks, -1 to 1. Right and down are above 0 |

The buttons are `BR3_PAD_UP`, `BR3_PAD_CROSS`, `BR3_PAD_L1` and so on.

**Ask in `on_frame`.** `pressed` is only there for one picture of the game, and `on_draw` can miss it.

## Pressing for the player

```c
static void on_pad(int player, br3_pad *pad, void *user)
{
    if (player == 0 && (pad->held & BR3_PAD_L2))
        pad->held |= BR3_PAD_TRIANGLE | BR3_PAD_CROSS; /* L2 presses two buttons */
}
```

`on_pad` comes right after the game has read a controller. Change `held` and the sticks, and the game takes that. `pressed` and `released` follow by themselves.

That is at the level of buttons: left is left on the screen, not "back". What a fighter makes of it is on
[Controllers and commands](../game/controllers.md).

Controllers vibrate when the game wants it and vibration is on in its options. To do it from a mod, use `vibrate` in [C++](cpp.md).
