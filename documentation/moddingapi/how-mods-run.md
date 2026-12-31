# How mods run

## The folder

```
mods/
    mods.ini       which ones are on, F2 changes it
    mods.log       what they have written
    my_mod/
        mod.ini    name, version, author, description, dll
        my_mod.dll
        files/     if it replaces files
```

Everything is started once, in the order of the folder names, before the game begins. A mod with a `.dll` that is switched on or off in F2 changes at the
next start of the game. One with only files changes right away, see [Files](files.md).

## Threads

The game and the window run at the same time, each in its own thread.

| Thread | Your functions there |
|---|---|
| game | `on_frame`, hooks, answers of `call_game`, `on_hit`, `on_damage`, `on_match`, `on_screen`, `on_file`, `on_camera`, `on_sound`, `on_pad` |
| window | `on_draw`, `on_menu`, `br3_mod_shutdown` |

What this means for you:

- A plain number that one side writes and the other only shows is fine.
- For more than that, use a lock, or keep it on one side.
- Your code on the game's thread holds the game up. Do not load big files there while a fight runs.

`on_...` and `hook_...` can only be asked for in `br3_mod_init`.

| Works | |
|---|---|
| everywhere | `log`, `read`, `write`, `ram`, `read_file`, `get_screen`, `get_match`, `get_fighter`, `get_camera`, `get_pad`, `hud_show`, `hud_move` |
| on both threads, not in `br3_mod_init` | `fighter_set`, `match_set`, `play_...`, `stop_...`, `hold_music`, `camera_shake` |
| game's thread and `br3_mod_init` | `replace_file`, `replace_file_data` |
| only on the game's thread | `call_game` |
| only in `on_draw`, `on_menu` | `screen_size`, `draw_...` |
| only in `on_menu` | `ui_...` |

## Several mods

They run one after the other. For damage, each gets what the one before has made of it. If two write to the same place, the last one wins.

## When a mod crashes

Only that mod is stopped, and F2 says where it happened. The game goes on. That does not help if a mod writes nonsense into the game's memory: then the game itself can
crash.

## `on_frame`

Once for every picture of the game, also in menus and while it loads. When the speed limit is off, there are more than 60 a second. So count in pictures and not in
time, then your mod keeps in step with the game.
