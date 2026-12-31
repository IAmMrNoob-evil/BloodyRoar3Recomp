# Menus

Lines of your own in the game's menus, menus behind them, and changes of the lines that are there. Everything that is new is added in `start()`.

```cpp
menus.pause.add("REFILL HEALTH", [] {
    match.players[0].health = match.players[0].maxHealth;
    return After::Close;
});
```

| Menu | |
|---|---|
| `menus.pause` | the pause menu, of fights and of practice. Room for 6 lines of all mods together |
| `menus.main` | the title screen's menu. New lines are in a list that **R2** opens |
| `menus.options` | the game's options. New lines are on its page MOD OPTIONS |

## What happens after your function

| It returns | |
|---|---|
| nothing, or `After::Default` | your line: the menu stays open. A line of the game: the game does what it always does |
| `After::Stay` | the menu stays open, and the game does nothing more |
| `After::Close` | the pause menu closes. On the title screen all pages of mods close |

## Submenus

```cpp
Menu extras = menus.pause.addSubmenu("EXTRAS");
extras.add("HIDE BARS", [] { hud.hide(); });
extras.add("SHOW BARS", [] { hud.show(); });
```

A submenu is a page of its own, and can have submenus too. Triangle goes back.

## Lines

`add` and `find` give an `Item`. `find` takes the name that the line had first, also of a line of the game or of another mod:

```cpp
menus.pause.find("QUIT").rename("GIVE UP");
menus.pause.find("CONTROLLER CONFIG").hide();
refill.moveBefore(menus.pause.find("QUIT"));
```

| | |
|---|---|
| `rename(name)` | |
| `hide()`, `show()` | |
| `moveBefore(item)`, `moveToEnd()` | |
| `onSelect(function)` | runs before the game does something. With `After::Stay` the game does nothing. Only in `start()` |
| `opens(menu)` | the line opens a page |

A function can take its own line: `[](Item item) { item.rename("SHOW BARS"); }`. If there is no line with that name, the item is empty: `if (item)`.

The game's lines:

| Menu | Names |
|---|---|
| pause, in fights | RESUME, CONTROLLER CONFIG, QUIT |
| pause, in practice | also ACTION, LEVER RECOVERY, DAMAGE RECOVERY, COUNTER HIT, BEASTORIZE, THROW ESCAPE, GUARD, ALL DISPLAY, KEY DISPLAY, CHARACTER SELECT |
| main | ARCADE, VS BATTLE, SURVIVAL, PRACTICE, OPTIONS |
| options | GAME SETTINGS, CONTROLLER CONFIG, SOUND OPTIONS, PLAY DATA, CPU BATTLE MODE, PICTURES, SAVE OPTIONS, EXTRA MODES (empty until it is unlocked), EXIT |

**The menus of the title screen are finished pictures.** A line there can be hidden, do something else or get another name, but it cannot move, and a hidden one
leaves a gap.

## Settings that are kept

Left and right change them, and they are there again the next time. See [the options](in-the-picture.md#the-options).
