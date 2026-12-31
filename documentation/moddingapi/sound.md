# Sound

```c
api->play_sound(0x12F);  /* one of the sounds of a fight */
api->play_music(3);
```

| Function | |
|---|---|
| `play_sound` | a sound effect |
| `stop_sound` | stops it, -1 stops all |
| `play_music` | 0 to 22 |
| `stop_music` | 1 lets it get quieter first |
| `hold_music` | 1 holds it, 0 goes on |
| `on_sound` | is called when the game or a mod wants a sound or music |

Which number is which: [Sound of the game](../game/sound.md). The number of an effect is its place x 0x100 + its number in the set, and only sets that are loaded can be
heard: 0 is always there, 1 in a fight, 2 and 3 are the two fighters.

## Listening, changing, silence

```c
static void on_sound(br3_sound *sound, void *user)
{
    if (sound->what == BR3_SOUND_MUSIC)
        sound->number = 3;  /* always the same music */
    if (sound->what == BR3_SOUND_EFFECT && sound->number == 0x130)
        sound->skip = 1;    /* this one never */
}
```

To find out the number of a sound, write `sound->number` into the log and play.

## Your own sounds

A `.wav`, `.ogg`, `.mp3` or `.flac` in the mod's folder plays beside the game's sounds, as loud as EFFECTS is in the options:

```cpp
static OwnSound laugh;

void start()
{
    laugh = sound.load("laugh.wav");
    events.roundStart([] { laugh.play(); });    // laugh.play(0.5f) is quieter
}
```

`laugh.play(1.0f, true)` plays it again and again until `laugh.stop()`. That way it can also be your own music: stop the game's with `sound.music.stop()`.
The same sound can play up to 4 times at once. In C these are `load_sound`, `play_own_sound` and `stop_own_sound`.

## Changing the game's sounds

A fighter's voice is a set of two files, for example `se/chr/yug00.cfg` and `yug00.wfp`. `tools/sounds.py` turns it into `.wav` files and back:

```powershell
python tools/br3/unpack.py game/IMAGE00.DAT se/chr/yug -o game/unpacked
python tools/sounds.py out game/unpacked/se/chr/yug00.cfg my_sounds
python tools/sounds.py in game/unpacked/se/chr/yug00.cfg my_sounds yug00.cfg
```

Between the second and the third line, put your own files over `00.wav`, `01.wav` and so on. The third writes `yug00.cfg` and `yug00.wfp`. Put both into the mod's
folder `files/se/chr`, see [Files](files.md). All sounds of a fighter together may have 396 kB; the tool says when it is too much. What you did not change is still the
game's own sound, so do not give such files to others.
