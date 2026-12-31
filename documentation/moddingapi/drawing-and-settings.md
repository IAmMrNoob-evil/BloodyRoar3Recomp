# Drawing and settings

## Drawing

```c
static void draw(void *user)
{
    api->draw_rect(10, 10, 200, 24, BR3_RGBA(0, 0, 0, 160), 0);
    api->draw_text(16, 14, BR3_RGBA(255, 255, 255, 255), 0, "Hello");
}
```

Give it to `api->on_draw(draw, 0)` in `br3_mod_init`. It runs for every picture of the window and has to draw everything again each time.

| Function | |
|---|---|
| `screen_size` | size of the window in pixels |
| `draw_rect` | a box. Thickness 0 fills it |
| `draw_line` | |
| `draw_text` | size 0 is the normal one |

Places are pixels from the top left **of the window**, not of the game's picture. Use `screen_size` so that it also fits when somebody makes the window bigger.
Colours are red, green, blue and how solid it is, 0 to 255 each.

## Settings

```c
static int on = 1, percent = 100;

static void menu(void *user)
{
    api->ui_checkbox("Switched on", &on);
    api->ui_slider_int("Damage, %", &percent, 0, 300);
    if (api->ui_button("Back to normal"))
        percent = 100;
}
```

Give it to `api->on_menu(menu, 0)`. It shows in **F2, Mods** under the mod's name, when somebody opens **Settings** there.

| Function | Gives 1 when |
|---|---|
| `ui_text` | |
| `ui_button` | it was clicked |
| `ui_checkbox`, `ui_slider_int`, `ui_slider_float` | the value was changed |
| `ui_same_line` | puts the next one beside the last one |
| `ui_text_box` | a box to type in, with your text and its size in bytes |
| `ui_panel` | only in `on_draw`: a small window that the player can move. It runs your function, and all of these work in it |

The values are gone when the game closes. To keep them, write them to a file in `api->mod_dir`.

Drawing functions only work in `on_draw` and `on_menu`, the `ui_` ones only in `on_menu`. Elsewhere they do nothing.
