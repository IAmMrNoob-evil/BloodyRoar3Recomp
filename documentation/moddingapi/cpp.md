# Mods in C++

Everything in the game is an object. To change something, you set it:

```cpp
#include "br3.h"

void start()
{
    events.everyFrame([] {
        if (match.players[0].health < 20)
            match.players[0].health = 100;
    });
}
```

That is a whole mod. `start()` runs once, before the game begins. In it you say **what should happen when**, and the game runs those parts later.
`[] { ... }` is a function without a name.

It is all in one file, [`br3.h`](../../PS2Recomp/ps2xRuntime/src/lib/modding_framework/include/br3.h), which `BuildMod.cmd` finds by itself. Give your file a
name that ends in `.cpp`. If you know the C++ mods of Bloody Roar 4: the names are the same, as far as this game has the same things.

Start with the example [`easy_mod`](../moddingexamples/README.md). The other pages here show the same things in C, and more about what they do in the game.

## The objects

| Object | What it is | Example |
|---|---|---|
| [`events`](#events) | runs your code when something happens | `events.roundStart([] { ... });` |
| [`match`](#match) | the fight: round, timer, winner | `match.round` |
| [`match.players`](#player) | the two players, `[0]` and `[1]` | `match.players[0].health = 100;` |
| [`menus`](menus.md) | lines and pages in the game's menus | `menus.pause.add("HEAL", [] { ... });` |
| [`characterSelect`](additions.md#the-select-screen) | who can be chosen, where the cursor is | `characterSelect.lock(Fighter::Jenny);` |
| [`fighters`](#special-moves) | special moves of your own | `fighters.get(Fighter::Yugo)` |
| [`global`, `game`](#global-and-game) | screen, mode, files of the game | `if (global.mode == Mode::Arcade)` |
| [`stage`](#stage-and-picture) | walls, floor, light, fog, wind | `stage.walls.breakDown(0);` |
| [`picture`](#stage-and-picture) | fades and flashes | `picture.effects.flash();` |
| [`camera`](#camera) | distance, angle, a camera of your own | `camera.distance = 1.5f;` |
| [`hud`](#hud) | bars, names and timer | `hud.timer.hide();` |
| [`sound`](#sound-and-effects) | music and sound effects | `sound.music.play(3);` |
| [`effects`](#sound-and-effects) | sparks and flashes | `effects.spark({0, 1, 0}, 40);` |
| [`controllers`](#controllers) | what is pressed | `controllers.any.pressed(Button::Start)` |
| [`draw`, `ui`](#draw-and-ui) | text over the game, settings in F2 > Mods | `draw.text(20, 20, "Hello");` |
| [`hooks`, `memory`](#hooks-and-memory) | everything that has no object | `memory.read<int>(address)` |
| `print`, [`record`](#print-and-record) | writes to the log, or to a file | `print("round ", match.round);` |

Places are in meters and `y` goes up. Times are in frames, 60 a second.

## events

Use them in `start()`, as often as you like.

| Event | Runs |
|---|---|
| `everyFrame` | 60 times a second, everywhere in the game |
| `matchStart`, `matchLeft` | a fight has loaded, or is gone |
| `roundIntro`, `roundStart`, `roundEnd` | the round is announced, begins, is over |
| `matchEnd` | somebody has won the match |
| `paused`, `resumed` | in a fight |
| `screenChange` | another `global.screen` or `global.mode` |
| `draw` | for every picture of the window |
| `settings` | while your mod is open in F2 > Mods |
| `closing` | the game is closed normally |

These hand something to your function:

| Event | Your function | Runs |
|---|---|---|
| `hit` | `[](Player &attacker, Player &victim, int damage) { }` | a punch, kick or weapon hits. Not for throws |
| `guard` | `[](Player &attacker, Player &victim) { }` | it was guarded |
| `damage` | `[](Player &victim, int &damage) { }` | somebody is about to lose health, from whatever it is |
| `knockOut`, `beastChange` | `[](Player &player) { }` | knocked out; into the beast or back, see `player.isBeast` |
| `throwStart` | `[](Player &attacker, Player &victim) { }` | a throw begins |
| `attackStart` | `[](Player &player, int attack) { }` | an attack begins |
| `actionChange` | `[](Player &player, int animation) { }` | the fighter does something else |
| `specialMove` | `[](Player &player, int attack) { }` | one of the game's own special moves begins. The number also works with `startAttack` |
| `buttonPressed` | `[](Player &player, Button button) { }` | in a fight |
| `sound` | `[](int number) { }` | a sound effect or music begins |
| `wallHit` | `[](WallHit &hit) { }` | somebody hits a wall: `hit.wall`, `hit.damage` (**can be changed**), `hit.strong` |
| `wallBreak` | `[](int wall) { }` | a wall of the stage breaks |
| `fileLoaded` | `[](GameFile &file) { }` | the game has loaded a file |

Some of them let you change what happens:

```cpp
events.damage([](Player &victim, int &damage) { damage /= 2; });     // everybody takes half

events.hit([](Hit &hit) {                                            // instead of the three values
    if (hit.combo > 5)
        hit.damage = 0;
});

events.sound([](SoundCall &call) {
    if (call.kind == SoundKind::Music)
        call.skip = true;                                            // no music
});

events.cameraMove([](CameraPoint &point) { point.tilt = 5; });       // for every frame of a fight

events.controllerRead([](ControllerInput &input) {
    if (input.player == 2)
        input.block();                                               // player 2 cannot do anything
});
```

- `Hit` has `attacker`, `victim`, `damage`, `attack`, `combo` and `guarded`.
- At the end of a round the game shows it again and really fights it again. `hit`, `guard` and `damage` come again then, so that your changes are
  the same. The other events do not. `match.replay` tells you.
- The same attack twice in a row without a pause is one `attackStart`.

## match

| | |
|---|---|
| `running`, `fighting`, `paused`, `replay` | is there a fight, is the round on ... |
| `state` | `MatchState::` `None`, `Waiting`, `Fighting`, `RoundOver`, `MatchOver` |
| `round` | 1 for the first, 0 for the deciding one after a draw |
| `roundWinner`, `winner` | 1 or 2. 0 is nobody yet |
| `roundsToWin` | **can be changed**, 1 to 5 |
| `stage`, `address` | |
| `timer.seconds` | -1 without a limit |
| `timer.frames`, `timer.stopped` | **can be changed**. -1 takes the limit away |
| `comStrength` | **can be changed**: how strong the computer plays, 0 to 255. The game sets it again each round, so set it in `roundStart` |
| `speed.freeze(frames)` | the whole fight stands still for that long, as after a hard hit |
| `speed.slowMotion(0.5f, frames)`, `speed.stopSlowMotion()` | 0.5 is half as fast. Without `frames` it stays until you stop it or the match is left |
| `quit()` | leaves the match, back to the start of the game |
| `loadFight(4, Fighter::Gado, 1, Fighter::Uranus, 0)` | leaves this fight and begins another: stage, then fighter and costume of both |
| `loadFight(..., Control::Person, Control::Computer)` | the same, and who plays them. `Control::Normal` is as it was |
| `setControl(0, Control::Computer)` | the same for the next fight that is made: 0 is player 1, 1 is player 2 |
| `speed.frozen`, `speed.step(frames)` | **can be changed**. The fight stands still without a menu, and goes on for some frames |
| `showBoxes` | **can be changed**. Shows the balls that hit and can be hit, as the makers of the game saw them |
| `arcade.opponents`, `arcade.current` | who comes in arcade and survival. Each has a `fighter`, `stage` and `comStrength` that **can be changed** |

`loadFight` uses the way the game takes when a second player joins, so it says "New challenger!" for a moment. The mode stays the same.

`match.player(number)` is player 1 or 2, when you have the number in a variable.

## Player

| | |
|---|---|
| `health`, `maxHealth`, `beast` | **can be changed**. `beast` is the gauge, up to `maxBeast`. Too much is all of it, `health = 0` knocks out |
| `heal(n)`, `hurt(n)`, `addBeast(n)`, `knockOut()` | the same in other words |
| `id`, `fighter`, `name`, `costume`, `isComputer` | who it is. `id` is 1 or 2 |
| `isBeast`, `form`, `beastGone`, `beastBar` | `beastBar` is how much one full bar is |
| `knockedOut`, `roundsWon` | |
| `position`, `direction` | **can be changed**. `direction` is 0 to 65535 for once around. When he moves or attacks, the game turns him to the opponent again |
| `distance` | to the other one |
| `launch(up, forward)`, `fallSpeed` | throws him into the air, in meters per frame. `launch(0.12f, 0.02f)` is a good meter high. Below 0 `fallSpeed` goes up |
| `beastMode()`, `beastMode(false)` | into the beast as soon as he can, whatever his gauge is, or back to human. `beastMode(false, true)` goes back without the flash |
| `strength`, `defense` | **can be changed**. The damage he does and takes, times this / 256. A higher `defense` means he takes **more**. Each fighter has his own |
| `weight` | **can be changed**. Heavy ones fly less far |
| `lastDamage`, `comboCount`, `hitStun`, `guardStun` | what the last hit took; hits in a row he has landed (**can be changed**); how many frames a hit or a guarded one still holds him, on top of its motion |
| `getState()`, `getState(state)` | what it does, for example `player.getState(PlayerState::Attacking)` |
| `attack`, `rawState`, `address` | the game's own numbers |
| `startAttack(0x10)` | one of his attacks, as soon as he can. 0x00 is punch, 0x10 kick, 0x20 beast, and a direction is added: 1 forward, 2 back, 3 down, 4 down forward, 5 down back |
| `startAction(0x1E)` | anything else he can do, by its number: 0x1E and 0x1F are side steps. `actionChange` shows the numbers |
| `bone(6)` | where a part of his body is: 6 head, 10 and 14 hands. [All numbers](../game/model-files.md) |
| `looks.bigHead()`, `looks.bigHands()`, `looks.boneSize(bone, 1.5f)` | parts of his body get bigger or smaller, until the match is left. `bigHead(false)` or `looks.normal()` takes it back |
| `looks.opacity(100)` | see-through: 255 is solid, 0 is not there. His shadow stays |
| `animation.number`, `lastAction` | the game's number for what he does now, and did before |
| `animation.motion`, `time`, `length`, `loops`, `mirrored` | the motion that plays, and how far it is in seconds. `time` **can be changed** |
| `animation.speed`, `animation.paused` | **can be changed**. 2 is twice as fast. His moves wait for their motion, so they get faster too |
| `animation.play("motions.mot", 0)` | [a motion of your own](motions.md), `animation.stop()` ends it. A third value `true` repeats it |
| `animation.play(6)` | one of the game's own motions, by its number. A second value `true` repeats it |

`strength`, `defense` and `weight` belong to the form he is in: the game sets them again in a new round and when he changes into the beast or back. So set them in
`roundStart` and `beastChange`:

```cpp
static void strong(Player &player) { player.strength = player.strength * 2; }

void start()
{
    events.roundStart([] { strong(match.players[0]); });
    events.beastChange(strong);
}
```

Outside a fight all of it is 0 and changing it does nothing. To put a player into a variable, write `Player &me = match.players[0];` with the `&`.

## Special moves

```cpp
void start()
{
    fighters.get(Fighter::Yugo).addSpecialMove("236P", [](Player &player) {
        player.startAttack(0x10);       // one of his attacks, or a motion of your own, or anything else
        player.launch(0.1f, 0.05f);
    });

    auto move = fighters.get(Fighter::Yugo).addSpecialMove("66K", [](Player &player) { player.addBeast(100); });
    move.needsBeast = true;             // only as a beast
    move.frames = 30;                   // how long the whole input may take
}
```

The digits are directions like on a number pad, for a fighter who looks to the right: 6 forward, 4 back, 2 down, 8 up, 5 nothing. Then come `P` punch, `K` kick,
`B` beast or `G` guard, or several like `P+K`. If the game has a move with the same input, yours comes instead.

To change how strong a move is, look at `hit.attack` in `events.hit` and change `hit.damage`.

## global and game

| | |
|---|---|
| `global.screen`, `global.mode`, `global.extraMode` | `Screen::Title`, `Mode::Versus` ... |
| `global.modFolder`, `global.gameId` | |
| `game.frames` | counts up all the time |
| `game.replaceGFiles("chr/yug/0000.mot", "yugo.mot")` | a [file](files.md) of the game out of your mod's folder. Bytes work too |
| `game.random(1, 6)`, `game.randomSeed(number)` | a random number, both ends included. The same seed gives the same numbers again |
| `game.options` | the game's own options, **can be changed**: `difficulty` and `attackLevel` 1 to 8, `rounds` 1 to 5, `roundTime` 20, 40, 60, 90 or 0 for no limit (others become the nearest), `walls`, `musicVolume`, `effectVolume`, `stereo`, `vibration`, `autoSave` |
| `game.memory`, `game.freeMemory` | in MB. A PS2 has 32. `game.memory = 128` in `start()` gives the game more, see the example `more_memory` |
| `misc.playVideo(Video::Opening)` | also `Activision`, `Hudson` and `Ending`. It leaves the screen that is on, and the title screen comes after it |
| `game.restoreGFile(name)`, `game.readGFile(name)`, `game.hasGFile(name)` | the game's own one |

## stage and picture

| | |
|---|---|
| `stage.walls` | `count`, and with a number from 0: `broken(i)`, `breakDown(i)`, `weaken(i)` (falls at the next hit), `repair(i)` |
| `stage.walls[i]` | one wall: `health`, `damage` and `type` **can be changed**, `broken`. `type` is `WallType::Breakable`, `Glass` (breaks even if the option for walls says no) or `Untouchable` |
| `stage.parts` | the pieces the stage is made of: `count`, `hide(i)`, `show(i)`, `reset(i)`, `hidden(i)`. Every stage has others, so try which is which |
| `stage.crackFloor()` | the floor breaks as soon as both lie on it, if this stage has one that can |
| `stage.floorHeight` | in meters |
| `stage.light.color` | the light on the fighters is multiplied with it: white is normal, `{255, 60, 60}` red. `stage.light.reset()` |
| `stage.fog` | `color`, `start` and `full` in meters from the camera, `reset()` |
| `stage.wind` | moves hair and clothes, for example `{40, 0, 0}` |
| `picture.effects` | `fadeOut(frames)`, `fadeIn(frames)`, both also with `true` for white, and `flash(frames)` |

```cpp
events.roundStart([] {
    stage.fog.color = {40, 80, 255};
    stage.fog.start = 4;
    stage.fog.full = 20;
});
```

It stays until the match is left. The light of the stage itself is painted into its pictures, so `light.color` does not change that.

## camera

| | |
|---|---|
| `distance`, `height` | 1 is normal, 2 twice as far or high |
| `tilt`, `angle` | in degrees. `angle = 0` is the normal one |
| `shake(strength)` | |
| `look(point)`, `release()` | it stands there until `release` |
| `playPath(points, frames)` | it moves through these points in that time, then back to normal |
| `point`, `mode` | where it is now |

```cpp
events.roundEnd([] { camera.look({{0, 1, 6}, {0, 1, 0}}); }); // where it is, and what it looks at
events.roundIntro([] { camera.release(); });
events.matchEnd([] { camera.playPath({{{-4, 2, 5}, {0, 1, 0}}, {{0, 3, 6}, {0, 1, 0}}, {{4, 2, 5}, {0, 1, 0}}}, 180); });
```

What you set stays until the match is left. `distance`, `height`, `tilt` and `angle` do not count in throws and special moves, which have a camera of
their own.

## hud

`hud.timer`, `hud.roundCall`, and for each player `hud.player1.health`, `beast`, `name`, `rounds` and `text`. Each has `move(right, down)`, `hide()`, `show()`
and `reset()`. `hud`, `hud.player1` and `hud.player2` have `hide()` and `show()` for all of it.

## sound and effects

| | |
|---|---|
| `sound.music` | `play(number)`, `stop()`, `fade()`, `pause()`, `resume()` |
| `sound.effects` | `play(number)`, `stop(number)`. Without a number: all |
| `sound.music.volume`, `sound.effects.volume` | **can be changed**, 0 to 100. -1 is what the player has set in the options |
| `sound.echo` | `start(kind, strength)` with a kind from 0 to 9 and a strength up to 127, `stop()` |
| `effects` | `spark`, `hit`, `guard`, `guardBreak`, `blood` with a place and a strength up to 60, `beastFull(player)`, `play(number, place)`, `stop()` |

These are drawn by the framework, not by the game. Places and sizes are in meters:

| | |
|---|---|
| `effects.wave(place, color, size, frames)` | a round wave on the ground |
| `effects.lightning(from, to, color, frames, width)` | a flash between two places |
| `effects.trail(player, bone, color, frames, size)` | a glow that a hand or foot leaves behind. 10 and 14 are the hands, 17 and 20 the feet |
| `effects.particles(place, color, count, speed, frames, size)` | glowing dots that fly apart |

Everything after the place can be left out.

The voices of the fighters are sound effects in this game, so `sound.effects.volume` is for them too.

## controllers

`controllers.players[0]`, `[1]`, or `controllers.any` for both. Each has `held(button)`, `pressed(button)`, `released(button)`, `press(button)` and
`leftStickX`, `leftStickY`, `rightStickX`, `rightStickY` from -1 to 1.

- `repeated(button)` is like `pressed`, and comes again and again while the button is held, as in menus.
- `vibrate(frames, strength)` lets the controller shake, with a strength up to 255. It does nothing if vibration is off in the game's options.

## draw and ui

```cpp
static bool on = true;
static int percent = 100;

void start()
{
    events.draw([] {
        draw.box(20, draw.height - 60, 300, 40, colors.shade);
        draw.text(30, draw.height - 50, "My text", colors.yellow);
    });
    events.settings([] {
        ui.checkbox("Switched on", on);
        ui.slider("Damage, %", percent, 0, 300);
        if (ui.button("Back to normal"))
            percent = 100;
    });
}
```

`draw` also has `outline`, `line` and `width`, and `ui` has `text`, `textBox`, `sameLine()`, `dropdown(label, value, names)`, `tabs(id, open, names)` and `copy(text)` for the clipboard. They only work in these two events. `x` and `y` are pixels of the window. A
color is `Color{255, 120, 0}`, with a fourth number for how solid it is.

These two events run on the window's side, at the same time as the game. You can still set `match.players[0].health` in them: it is done at the game's next
frame.

`ui.panel` makes a small window over the game, in `events.draw`:

```cpp
events.draw([] {
    ui.panel("My window", 20, 200, [] {
        if (ui.button("Heal"))
            match.players[0].heal(100);
    });
});
```

`ui.mouse` is the mouse over the game's picture, in `events.draw`: `onPicture`, `left`, `right`, `middle`, `movedX`, `movedY` and `wheel`.

To draw inside the game's own picture, see [Drawing in the game](in-the-picture.md).

## saved

What the game keeps on the memory card. Changes count at once, and the game saves them like its own.

| | |
|---|---|
| `saved.record(Fighter::Yugo)` | `used`, `winsAgainstComputer`, `fightsAgainstComputer`, `winsAgainstPeople`, `fightsAgainstPeople`, `mostWinsInARow` |
| `saved.setRecord(fighter, record)` | |
| `saved.unlockFighters()`, `saved.isUnlocked(fighter)` | Kohryu and Uranus are hidden at first |
| `saved.exportTo("my.sav")`, `saved.importFrom("my.sav")` | all of it, into a file in your mod's folder and back |

## hooks and memory

```cpp
hooks.before(0x1C5128, [](Call &call) { // in start()
    if (call.arg1 == 0x300)
        call.skip();                    // no sound effects any more
});
```

`hooks.after` runs after the game's function. `Call` has `arg1` to `arg4`, `result`, `decimalArg(number)`, `decimalResult`, `firstArg(number)`, `skip()` and `address`.
`hooks.call(address, {1, 2}, [](int result) { })` runs a function of the game at its next safe moment. `memory` has `read<type>(address)`,
`write<type>(address, value)` and `text(address)`. More is on [Memory and hooks](memory-and-hooks.md).

## print and record

`print` writes a line to the log. With `record`, in `start()`, things go to a file too:

```cpp
record.log(global.modFolder + "log.txt");         // all that print writes
record.buttons(global.modFolder + "buttons.txt"); // frame, player and what is held, for each change
```

## What is different from Bloody Roar 4

- There are no `sound.voices`: here the voices are sound effects.
- The game never asks how hard a button is pressed, so there is no `pressure`.
- `isComputer`, `hitStun` and `guardStun` can only be read. Who is a computer is chosen when a fight is made: `match.loadFight(4, Fighter::Gado, 0, Fighter::Yugo, 0, Control::Person, Control::Computer)`.
- There is no partner, and no abilities: BR3 does not have them.
- The computer plays an added fighter like the one he is a copy of. Sounds and effects can be his own, see [additions](additions.md#sounds-and-effects-of-a-fighter).
- The light of a stage is painted into its pictures, so only the light on the fighters can change.
- The grid of the select screen cannot get more places, see [the select screen](additions.md#the-select-screen).
- Lines of the title screen's menus cannot move, because they are pictures.
- A HUD part cannot get another size, only another place.

## When something fails

The function does nothing, and most of them write a line to the log in F2 > Mods. An error in your code (`throw`) stops only your mod, and the log says which
one it was.
