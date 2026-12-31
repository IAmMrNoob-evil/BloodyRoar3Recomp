# Drawing in the game, and models

`draw` paints over the window. This here becomes **a part of the game's own picture**: it is sharp or blurry like the game, and it is on pictures of the game too.

## Shapes in the stage

`scene_triangles` of the C API draws triangles between the fighters, for the picture that is being made. Waves, lightning, trails and dots in C++ are made with it, see
[`effects`](cpp.md#sound-and-effects).

## Shapes, pictures and letters

```cpp
static Image face;

void start()
{
    face = Image("face.png");                  // in your mod's folder, load it once
    events.drawInPicture([] {
        picture.box(20, 100, 200, 60, {0, 0, 0, 150});
        picture.image(face, 25, 105, 50, 50);
        picture.text(85, 118, "HELLO", {255, 255, 255}, 24);
    });
}
```

The picture always has 640 x 448 points, whatever the size of the window is.

| | |
|---|---|
| `box(x, y, wide, high, color)`, `line`, `triangle` | |
| `image(one, x, y, wide, high, color)` | bigger than 256 x 256 is made smaller |
| `text(x, y, text, color, size, shadow, align)` | with the game's own letters. `Align::Middle` and `Align::Right` too |
| `textWidth(text, size)` | |
| `tint(color)` | over everything. Give it an opacity |

## A model on a fighter

```cpp
events.matchStart([] {
    match.players[0].looks.attachModel("hat.obj", 6).move(0, 0.12f, 0);   // 6 is the head
});
```

The model is an `.obj` with its `.mtl` and `.png` files, for example from Blender. 1 is a meter, up is Y, and the front looks to Z. At most 4,000 triangles.

`move(right, up, forward)`, `turn(x, y, z)` in degrees, `size(times)`, `color`, `hide()`, `show()`, `onBeast(false)` and `remove()` change it at any time.

`stage.addModel("tree.obj", {2, 0, 1})` puts one into the stage. Models get the light and the fog of the game, and stand behind what is in front of them. They are gone when
the fight is left, so add them in `matchStart`.

## The pause menu

```cpp
pauseMenu.add("HEAL BOTH", [] {
    match.players[0].heal(100);
    match.players[1].heal(100);
    pauseMenu.close();
});
```

One more line in the pause menu of fights and practice, only in `start()`. All mods together have room for 6.

More about it, and pages of your own behind a line, is on [Menus](menus.md).

## The options

Your settings can stand in the game's own OPTIONS. As soon as one mod has some, there is a line **MOD OPTIONS** below EXIT, and it opens a page with those of all mods:

```cpp
static bool hats = true;
static int size = 5, color = 0;

void start()
{
    options.add("HATS", hats);                        // OFF, ON
    options.add("SIZE", size, 1, 10);
    options.add("COLOR", color, {"RED", "BLUE"});     // color is 0 or 1
    options.add("START AGAIN", [] { size = 5; });     // only something to press
}
```

Left and right change a line. The variables have the new value at once. What the player chose is kept in `options.txt` in the mod's folder, and is there again when the
game starts the next time. Only in `start()`.

## The main menu

```cpp
mainMenu.add("NO TIME LIMIT", [] { print("chosen"); });
```

The main menu is made of finished pictures, so there is no place for new lines in it. Instead **R2** opens a list with the lines of all mods. Only in `start()`.
