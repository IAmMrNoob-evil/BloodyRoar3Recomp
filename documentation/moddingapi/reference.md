# All functions

Out of [`br3_mod_api.h`](../../PS2Recomp/ps2xRuntime/src/lib/modding_framework/include/br3_mod_api.h). The number is the version it came with.

## Always there

| Name | What it is |
|---|---|
| `version` | version of the API in the running game |
| `size` | of the table |
| `game_id` | `"SLUS_202.12"` |
| `mod_dir` | the mod's folder, with a separator at the end |
| `ram`, `ram_size` | the PS2's memory. `ram_size` is 32 MB, or more if a mod has asked for it |

A mod exports `br3_mod_init`, and `br3_mod_shutdown` if it wants to know when the game is closed.

## Functions

| Function | | What it does | Page |
|---|---|---|---|
| `log` | 1 | writes a line into the log | [How mods run](how-mods-run.md) |
| `read`, `write` | 1 | the game's memory | [Memory](memory-and-hooks.md#memory) |
| `on_frame` | 1 | every picture of the game | [How mods run](how-mods-run.md#on_frame) |
| `hook_before`, `hook_after` | 1 | your code around a function of the game | [Hooks](memory-and-hooks.md#hooks) |
| `get_reg`, `set_reg`, `get_float`, `set_float` | 1 | values of a hooked call | [Hooks](memory-and-hooks.md#hooks) |
| `call_arg`, `call_address` | 1 | its values from the start, its address | [Hooks](memory-and-hooks.md#hooks) |
| `call_game` | 1 | runs a function of the game | [Calling](memory-and-hooks.md#calling-a-function-of-the-game) |
| `on_draw` | 1 | every picture of the window | [Drawing](drawing-and-settings.md#drawing) |
| `screen_size`, `draw_rect`, `draw_line`, `draw_text` | 1 | draws | [Drawing](drawing-and-settings.md#drawing) |
| `on_menu` | 1 | while the mod's settings are open in F2 | [Settings](drawing-and-settings.md#settings) |
| `ui_text`, `ui_button`, `ui_checkbox`, `ui_slider_int`, `ui_slider_float`, `ui_same_line` | 1 | settings | [Settings](drawing-and-settings.md#settings) |
| `get_screen`, `get_match`, `get_fighter` | 2 | what is going on | [Fights](fights.md#reading) |
| `fighter_set`, `match_set` | 2 | changes life, gauge, time, rounds | [Fights](fights.md#changing) |
| `on_screen`, `on_match`, `on_hit`, `on_damage` | 2 | something happens | [Fights](fights.md#when-something-happens) |
| `replace_file`, `replace_file_data` | 3 | puts something in the place of a file | [Files](files.md#with-code) |
| `read_file` | 3 | the game's own file | [Files](files.md#with-code) |
| `on_file` | 3 | the game has loaded a file | [Files](files.md#which-file-is-it) |
| `get_camera`, `on_camera`, `camera_shake` | 4 | the camera | [Camera](camera.md) |
| `play_sound`, `stop_sound` | 4 | sound effects | [Sound](sound.md) |
| `play_music`, `stop_music`, `hold_music` | 4 | music | [Sound](sound.md) |
| `on_sound` | 4 | a sound or music begins | [Sound](sound.md#listening-changing-silence) |
| `play_effect`, `stop_effects` | 4 | sparks and flashes | [Effects](effects.md) |
| `get_pad`, `on_pad` | 4 | controllers | [Controllers](controllers.md) |
| `hud_show`, `hud_move` | 4 | hides and moves the bars and texts | [Bars and texts](hud.md) |
| `play_motion`, `stop_motion` | 5 | motions of your own | [New motions](motions.md) |
| `ui_text_box`, `ui_panel` | 6 | a box to type in, a window of your own | [Settings](drawing-and-settings.md#settings) |
| `on_picture`, `picture_triangles`, `picture_text`, `picture_text_width`, `load_image` | 7 | draws inside the game | [In the picture](in-the-picture.md) |
| `model_add`, `model_set`, `model_remove` | 7 | models on fighters and in the stage | [In the picture](in-the-picture.md#a-model-on-a-fighter) |
| `pause_item`, `resume`, `main_item` | 7 | lines in the pause menu and the main menu | [In the picture](in-the-picture.md#the-pause-menu) |
| `option_item` | 7 | lines in the options | [In the picture](in-the-picture.md#the-options) |
| `load_sound`, `play_own_sound`, `stop_own_sound` | 7 | your own sounds | [Sound](sound.md#your-own-sounds) |
| `copy_files` | 7 | more names for the game's files | [Additions](additions.md) |
| `add_stage`, `add_costume`, `add_fighter`, `added_fighter` | 7 | new ones | [Additions](additions.md) |
| `ui_dropdown`, `ui_tabs`, `ui_copy`, `mouse` | 7 | lists, tabs, clipboard, mouse | [Settings](drawing-and-settings.md#settings) |
| `game_memory`, `free_memory` | 8 | how much memory the game has, how much is free | [Mods in C++](cpp.md#global-and-game) |
| `slot_add`, `fighter_health` | 8 | a fighter under another name, health in percent | [Additions](additions.md#slots-and-health) |
| `fighter_lock`, `get_cursor` | 8 | who can be chosen, who is looked at | [Additions](additions.md#the-select-screen) |
| `menu_add`, `item_add`, `item_value`, `item_find` | 8 | pages and lines | [Menus](menus.md) |
| `item_name`, `item_hide`, `item_opens`, `item_before`, `on_item` | 8 | changes a line, also of the game | [Menus](menus.md#lines) |
| `scene_triangles` | 8 | shapes in the stage | [In the picture](in-the-picture.md#shapes-in-the-stage) |
