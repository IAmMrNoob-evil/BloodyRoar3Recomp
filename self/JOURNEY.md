# Bloody Roar 3 on PC: journey notes

What we did so far, from "it never gets past its own startup" to a game that everyone can make from their own disc and change with mods.

Times come from our saved chat, our notes and the file dates. Some are rounded, marked with ~.
All of it happened from December 26 to 31, 2026. It isn't finished yet, see [What nobody has tried yet](#what-nobody-has-tried-yet).

## Why it says "we"

This project is made by a person and an AI (Claude) together. The AI does most of the work: reading the game's code, programming and
writing. The person directs it: what to make, what to leave out, and trying things in the game. So "we" can mean either one or both.

## The short version

| | Start | Now |
|---|---|---|
| Boots to | stuck during startup, waiting for its own sound module | menus, arcade fights and fights for two |
| Movies | 2 to 15 fps | 60 fps |
| Fights | about 2 fps, then a freeze | 60 fps in our test fight, about 120 to 125 with the limit off |
| Drawing | processor only | Vulkan, Direct3D 11, Direct3D 12 or a fast software renderer, switchable while playing |
| Sound | none | movies, effects and music |
| Controllers | not usable | remappable, with separate controls for player 2 |
| Picture | 4:3, as on the PS2 | also widescreen, up to 8 times the resolution, anti-aliasing |
| Mods | none | about 100 functions for them, an easy way in C++, 14 examples and a Blender plugin |
| The game's code | unknown | 1,791 of 1,791 functions explained, without Sony's libraries |
| Installing | by hand, step by step | drop the disc copy onto `Install.cmd` |
| Automatic tests | 550 | 558, all passing |

## What helped

We had already done Bloody Roar 4 this way, a few days earlier. Several things here come from it or were compared with it: the translator
for the 3D chip, running that chip on its own thread, the F2 menu's layout and the speed setting. The games are different enough that nothing
could just be copied over. Each piece had to be checked against this game first.

## December 26: getting it to run

### Afternoon: first boot
- **~14:08** Before anything else: a script that takes the files out of a `.cue` and `.bin` disc copy. All 36 files matched the ones
  another program had taken out.
- **15:42** PS2Recomp downloaded, and its walkthrough followed from the top.
- **~15:50** 270 of the game's functions recognized as Sony's own library code. Three functions the translation had missed were added.
- **~16:02** First full build, in 142 seconds.
- **~16:03** First start: it waited forever for its sound module to say it was ready.
  - The sound module calls back into the game for its data, and PS2Recomp couldn't do calls in that direction. We skipped sound for the moment.
- **~16:12** Next stop: the game ran out of room for its callbacks and closed itself.
- **16:39** **First picture:** the Activision logo, in the wrong half of the screen, dropping to about 2 fps.

### Evening: renderers, menus and sound
- **~17:16** Decided to use PCSX2's graphics code for drawing.
- **~17:49** Vulkan, Direct3D 11, Direct3D 12 and PCSX2's software renderer all drew our test picture. They live in a separate file, `recomp_gs.dll`.
- **~17:54** Past the logos. The game had never noticed that a movie was over, so it stayed on the first one.
  - A controller was also "pressing" buttons nobody touched. It was sending data the game misread.
- **18:07** **Title screen, main menu and character select reached.** Menu text was still black bars.
- **By 19:41:**
  - Menu text, black bars and streaks fixed.
  - Calls from the sound module into the game work, so movies and menus have sound. The movie sound was loud static at first.
  - Controllers go through SDL3, with a menu to change the buttons.
  - The renderer can be switched while the game runs.
  - **First real fight loaded:** Yugo vs Alice, at about 2 fps.

## December 27: from 2 fps to 60 and beyond

### Night: making fights playable
- The PS2's 3D chip (VU1) was imitated one instruction at a time, and that took nearly all the time.
- **~01:34** That part made almost 5x faster, with the same results on every recorded piece of fight work.
- **~02:07** The faster version showed a freeze a few seconds into every fight.
  - Cause: when a function called itself and got interrupted, PS2Recomp could take the interrupted call for a finished one. The game then
    went around in a loop that could never end.
- **02:13** **Freeze fixed, first fight played,** at about 6 fps.
- **~02:39** The 3D chip's programs are now translated to PC code while the game runs: 16 to 28 fps.
- **~02:52** F2 menu in the style of the Bloody Roar 4 one. F1 opens the debugger.
- **~03:26** **Fights at 55 to 60 fps on Vulkan.**
  - The old renderer had been drawing every frame in the background, even with Vulkan on.
  - The F2 menu used to slow the game down. Now only its shapes are sent to the renderer, not a whole picture.
  - An FPS and VPS counter sits in the corner.
- **~04:19** The 3D chip got its own thread. The game's main thread went from 91% to 59% busy, so there is room for heavy moments.
  - Copied the way Bloody Roar 4 does it, it gained almost nothing, because this game asks the chip for its status after every transfer.
    The answer never depends on the chip's work, so the game no longer waits for it.
- **~04:43** Grey see-through boxes over the fighters explained. **Not a bug:** it's the stage's wooden railing, which the game fades out when
  it stands between the camera and the fighters.

### Morning: fullscreen, music and speed
- **~07:22** Fullscreen (F11) no longer stays on an old picture after changing the renderer.
- **~07:22** **Found out there was no music at all** in menus and fights, and fixed it.
  - The game told the sound chip where the music is on the disc, but PS2Recomp counted the disc's positions differently there.
  - We only noticed by comparing recordings with the music files on the disc.
- **~09:19** The PS2's hardware registers are kept in a table instead of a searchable list. The busiest thread does about 6% less work.
- **~09:41** **Unlock VPS** setting: takes off the 60 limit. Our test fight then runs at about 120 to 125 on every renderer.
  - The renderers are all about equally fast here because drawing isn't the slow part. The game's own code is.

### Late morning: getting ready to share
- Decided to release it like Bloody Roar 4: nobody gets the game from us. Everyone's PC makes it from their own disc.
- PCSX2 cut down to its graphics part: 2,811 files and 129 MB became about 420 files and 15 MB. PCSX2's own files were unchanged then; a few have
  small marked changes since SMAA. We only leave out what isn't used, and fill the gaps with one small file of our own.
  - The first try closed the game at startup, and the second froze it when the renderer was switched. Both were our mistakes in the cut-down
    version, not PCSX2's.
- The game's files moved out of PS2Recomp's folder, to right next to it.

### Afternoon: reading the whole game
- **~12:09** The game's 2,391 functions sorted into 30 parts. 29 are the makers' own, from about 108 source files. The last one is Sony's libraries.
- **~13:27** All 1,791 functions of the makers explained, in notes that a script writes into the translated code as comments. Sony's 600 are left
  out on purpose. This came from reading the code, without trying it in the game.
- **~13:36** The first 17 pages about how the game works.

## December 28: the first mods, and a picture that stood still

- **~03:23** **Mods work.** A mod is a folder with a small program in it. The game finds it, starts it and lists it in F2. If one crashes, only
  that one is stopped.
  - We looked at how Bloody Roar 4 does it first. The design is the same, but here the part that knows the game is kept apart from the part
    that runs mods.
- **~03:23** The picture was blurry and moved up and down a little. Both were our mistakes, not PCSX2's:
  - The code that fills PCSX2's gaps asked for full blur.
  - It left out a value the console normally sets, so PCSX2 never knew that it had to join the odd and even lines.
  - On the way we "fixed" the order of the lines too. That was wrong, made comb-like edges, and was taken out again.
- **~03:58** Pages about how everything works together and about the places in the game's memory. This time some of it was compared with a real fight,
  which showed that our notes had the state of a round in the wrong place.

## December 30: making the game changeable

- **~07:26** Mods can read and change fights: life, gauge, time, rounds and the damage of a hit.
- **~08:06** Mods can put their own files in the place of the game's, also without any code. The game's files are never changed.
- **~08:59** **The Blender plugin.** It opens fighters, stages and effects with pictures, bones and motions, and writes changes into a mod.
  Mods can also use the camera, sound, effects, controllers and the bars of a fight.
- **~09:18** New bones: Yugo got a tail and arms that were 20 cm longer, and fought with them.
- **~09:52** Mods can bring their own motions.
- **~19:41** **An easy way in C++**, with the same names as in our Bloody Roar 4 one: `match.players[0].health = 100;`
- **~22:58** Own attacks, combos, menus, stages, costumes and fighters, and drawing inside the game's picture. The workshop, a tool to watch and change
  moves, is a mod of its own.
- **~22:58** **The game froze once** while it loaded a fight. It hung in its own function for getting memory. Six more runs of the same fight were fine, so
  we do not know why.
- **~23:28** So we made a mod that watches the memory and saves a report when the game stands still.

## December 31: extras, and getting it ready to share

- **~07:29** More for mods: submenus, slots for fighters, stage parts, more than 32 MB of memory, and a mod that lets an AI see and control the game.
- **~07:29** **The unrandomizer** takes chance out of the game. Two starts of the game gave the same fights. It is not finished: a fight can still go
  differently when another one came before it.
- **The select screen stays as it is.** We wanted new places on it for added fighters. But its grid is a few finished pictures and not put together by the
  game, as it is in Bloody Roar 4. Added fighters are in a list that R2 opens.
- **~10:31** The person played it, went through the F2 menu, tried two players and used the plugin in Blender. Everything seemed fine.
  - Blender models come in as separate parts since then, because one big mesh was no fun to work with.
- **~11:03** Widescreen and anti-aliasing. The number for widescreen is from PCSX2's own collection of patches. Sparks and smoke were still too wide with it, so we
  corrected those as well.
- **~12:25** SMAA, a sharper kind of anti-aliasing that PCSX2 does not have. We added it to its Vulkan, Direct3D 11 and Direct3D 12 code.
- **~15:16** The list of anti-aliasing had grown to six choices. Too much, so it is Off, FXAA, SMAA and SSAA now.
- **~15:47** The black window with messages is hidden, unless you want it.
- **By 18:13** **The installer.** It reads the `.cue` and `.bin` by itself, and made a working game from nothing but the disc copy in 15 minutes. Trying it
  from zero found things we would never have noticed on a PC where everything is set up:
  - New installs started with the slowest renderer.
  - The updater told people with a ZIP that they had the newest version when they did not.
- **~18:20** Documentation, example mods and the Blender plugin added to the release, and everything searched for files of the game and private things.

- **By 21:20** **On GitHub.** The download and the updater work for everyone, also without a sign-in.
- **~21:30** **Saving and loading tried for the first time, and it works.** Settings and a won fight were still there after closing and starting the game
  again, saved by hand and by AUTO SAVE. An empty memory card gets the right message.

## What nobody has tried yet

- Finishing arcade mode, the endings and most of the other game modes.
- Every fighter. All nine stages were at least started.
- Controller vibration with a real controller in the hand.
- Any PC other than ours, and letting the installer download the compiler.
- What makes the game freeze, very rarely. We have not found it.
