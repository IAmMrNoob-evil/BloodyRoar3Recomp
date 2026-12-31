# Memory and hooks

For everything that has no function of its own. What is where: [Places in memory](../game/memory.md), and the list of all functions with
their addresses is in `tools/br3/runner_notes`.

## Memory

```c
int32_t speed = 0;
api->read(0x1F4212, &speed, 1);
api->write(0x1F4212, &speed, 1);
```

`read` and `write` check the address and give back 0 if it is wrong. `api->ram` is the whole memory for direct use: `api->ram[address & 0x1FFFFFF]`.

You can look a place up:

```
python -I tools/br3/values.py camera
```

## Hooks

A hook runs your code when the game runs one of its functions.

```c
static int before_sound(br3_call *call, void *user)
{
    if (api->get_reg(call, BR3_REG_A0) == 0x300) /* the first value: play an effect */
        return BR3_HOOK_SKIP;                    /* no sound effects any more */
    return BR3_HOOK_CONTINUE;
}

api->hook_before(0x1C5128, before_sound, 0); /* in br3_mod_init */
```

| Function | |
|---|---|
| `hook_before` | before the function. `BR3_HOOK_SKIP` means that it does not run at all |
| `hook_after` | after it. Not when it was skipped |
| `get_reg`, `set_reg` | values 1 to 4 of the function are registers 4 to 7, 5 to 8 are 8 to 11. What it gives back is register 2 |
| `get_float`, `set_float` | numbers with a point: values are in 12 to 19, the result in 0 |
| `call_arg` | value 0 to 7 as it was at the start, also in `hook_after` |
| `call_address` | which function it is, if you use one hook for several |

If you skip a function that gives something back, set register 2 first.

`hook_before` gives back 0 if there is no function at that address. Several mods can hook the same one.

## Calling a function of the game

```c
uint64_t values[] = {0x300, 0x12D, 0x7F00, 0};
api->call_game(0x1C5128, values, 4, 0, 0); /* plays the sound of a full beast gauge */
```

It runs at the game's next safe moment, not at once. If you need its result, give a function that gets it as the fourth value. Only on the game's
thread, and **not for functions that wait** for the disc or for the next picture.
