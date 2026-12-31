# Drawing

## From the game to the picture

1. While the tasks run, everything that shall be drawn goes into **lists**.
2. `0x11E788` sends the lists to the graphics chip at the end of the picture.
3. It then swaps the two pictures: one is shown while the other is drawn.

In this PC version, PS2Recomp or PCSX2's renderer take the place of the graphics chip. The lists stay the same.

## The size of the picture

`0x11DCE4` sets it. The fight uses 640 points across. Width and height are at `0x1F41B0` and `0x1F41B2`.

`0x11E1B8` sets the angle of view. `0x1F4458` keeps things from looking too wide or too narrow.

## Widescreen

`0x1F4454` says how wide the scene is drawn: 1 is the usual 4:3, 0.75 fits a 16:9 picture. The number comes from [PCSX2's patch for this game](https://github.com/PCSX2/pcsx2_patches/blob/main/patches/SLUS-20212_AA4E5A35.pnach). `0x11E1B8` has to run afterwards, because it works the view out again.

Flat pictures in the scene, like sparks and smoke, don't look at that number. `0x117F38`, `0x118688`, `0x119510` and `0x17FB84` draw them. The runner makes them narrower too, so a round spark stays round.

Life bars, texts and menus are drawn straight onto the picture, so they get wider with it.

**Widescreen (16:9)** in the F2 menu does all of this. Movies stay 4:3.

## Anti-aliasing

The PS2 draws hard edges. The F2 menu can smooth the finished picture, with PCSX2's renderers only:

| Setting | What it does |
|---|---|
| FXAA | finds edges and softens them. Quick, but it also softens small details |
| SMAA | works out the shape of each edge first, so details stay sharper |
| SSAA | draws the picture bigger and shrinks it. Needs a **Resolution** about twice as high as the window |

FXAA and SSAA are PCSX2's own. SMAA is [by Jorge Jimenez and others](https://github.com/iryoku/smaa), and we added it: `third_party/pcsx2/recomp-gs/Smaa.cpp`, `smaa.fx` next to
PCSX2's shaders, and a function `DoSMAA` in each renderer. Our changes in PCSX2's files are marked with `LOCAL`.

## Speed

`0x11CDF8` says after how many TV pictures the game goes on: 1 is 60 a second, 2 is 30. `0x11CF54` stops the fight for a few pictures. Every hit uses it.

## Writing text

| Function | What it does | Needs |
|---|---|---|
| `0x10FEB0` | writes small letters on the screen, like `printf` in C | nothing |
| `0x1112F0` | writes big or small letters | `0x110F78` to load them first |
| `0x1AE8E0` | writes with the letters of the menus | `0x1AE7F0` to load them first |

The first one works everywhere, which makes it the handiest for trying things out.

## Shapes

The "pen" draws flat things. Set how it draws first, and then draw:

| Function | What it sets |
|---|---|
| `0x111738` | fog, see-through, smooth edges |
| `0x11176C` | how see-through things mix with the picture |
| `0x111E68` | what hides what |
| `0x112F24` | if it hides things that are drawn later |

Numbers for `0x11176C`: 0 not at all, 1 and 3 add light, 2 and 4 take light away, 5 is the usual way, 7 makes brighter and 8 darker what is behind.

## Free video memory

In fights nothing uses the pages 0x180 to 0x1BA of the video memory (blocks 0x3000 to 0x373F). We looked on all nine stages. The runner puts the pictures of mods there.

## Models as lines

`0x100EA8` says how the next models are drawn. With 1 as its first value they are drawn as lines only.
