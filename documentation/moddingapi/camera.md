# Camera

```c
static void camera(br3_camera *c, void *user)
{
    /* twice as far away */
    c->x = c->to_x + (c->x - c->to_x) * 2;
    c->y = c->to_y + (c->y - c->to_y) * 2;
    c->z = c->to_z + (c->z - c->to_z) * 2;
}
```

Give it to `api->on_camera(camera, 0)` in `br3_mod_init`. It is called for every picture of a fight with the camera that the game wants. What you change,
you see. The game itself does not notice: next time you get its own camera again, so changes do not add up.

| Value | |
|---|---|
| `x`, `y`, `z` | where the camera is |
| `to_x`, `to_y`, `to_z` | what it looks at |
| `angle` | how much you see, in degrees. A normal fight has about 79 |
| `tilt` | leans the picture to one side, in degrees |
| `jump` | 1 goes there at once. Otherwise the camera moves there softly |
| `kind` | 2 while a script moves it, for throws, special moves and winning. 3 follows the fight |

**The game counts in centimeters, and up is below 0.** The floor is at 0, and a head is at about -170.

| Function | |
|---|---|
| `on_camera` | changes it |
| `get_camera` | how it is on the screen now |
| `camera_shake` | shakes it, a normal hit has 10 to 40 |

To leave the camera of throws alone, stop when `c->kind != 3`.

The stage only looks right from where the makers wanted you to see it. From far away or from above there are holes.
