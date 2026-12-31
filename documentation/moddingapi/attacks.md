# Attacks and combos

`fighters.get(Fighter::Yugo)` is a fighter in all fights, no matter who plays him.

## An attack of your own

An `Attack` says which motion the fighter plays, when it hits, and what the hit does:

```cpp
Attack kick;
kick.animation = 160;              // number of a motion, players[0].animation.motion shows them
kick.recovery = 25;

AttackHit &hit = kick.addHit();
hit.windup = 12;
hit.active = 4;
hit.damage = 30;
hit.reaction = HitReaction::Launch;
hit.addHitBox(17, 0.3f);           // a foot

fighters.get(Fighter::Yugo).addSpecialMove("22K", [kick](Player &player) { player.startAttack(kick); });
```

First comes the **windup** (it can't hit yet), then it is **active**, then the **recovery** (he can't move yet). Without hits it is only a motion, like a taunt.

| `Attack` | If you don't set it | |
|---|---|---|
| `animation` | | always set it |
| `recovery` | 20 | frames after the last hit until he can move again |
| `addHit()` | | one more hit. Several come one after the other |

| `AttackHit` | If you don't set it | |
|---|---|---|
| `windup` | 10 | frames before it can hit. From the second hit on, counted from the end of the one before |
| `active` | 3 | frames in which it can hit |
| `damage`, `strength` | 10 | strength is how far it pushes, and how long the other one is stunned |
| `height` | `Middle` | `AttackHeight::High` misses who crouches, `Middle` who ducks, `Low` who jumps |
| `reaction` | `Normal` | `HitReaction::Down`, `Stagger`, `KnockAway` or `Launch` |
| `breaksGuard` | `false` | |
| `addHitBox(bone, size, offset)` | | **every hit needs one.** 10 and 14 are the hands, 17 and 20 the feet, 6 the head. Sizes are meters |

- It runs inside the normal punch, so for `events.attackStart` it is attack 0.
- It is for fighters who stand on the ground.
- The body has to reach the other one at that moment. `match.showBoxes = true` shows it.
- Somebody who stands still guards by himself. `match.players[1].canGuard = false` stops that while you try things.

## Changing the game's attacks

What you don't set stays like it is:

```cpp
AttackChange &punch = fighters.get(Fighter::Yugo).attack(0);
punch.hits[0].damage = 33;                       // hits[0] is the first hit
punch.hits[0].boxSize = 2;                       // twice as big

fighters.get(Fighter::Yugo).attack(0x10).remove();   // no button leads to it any more
```

The number is the one of `events.attackStart`. A hit has `windup`, `active`, `damage`, `strength`, `boxSize`, `height`, `reaction` and `breaksGuard`. `restore()` undoes it
all. When an attack is removed, the same button can lead to another one, for example the one for a short distance. Write the `&`, or it does not compile.

`player.hitNow` is the hit that he is in: `number` (-1 is none), `untilHit`, `hitting`, `damage`, `strength`, `height`, `reaction`, `breaksGuard` and `boxes`.

## Combos

Every press is its own attack, and it ends when you stop pressing:

```cpp
fighters.get(Fighter::Yugo).addCombo().add("P", 0).add("P", 1).add("K", kick);
```

An attack is a number of the game's or an `Attack` of yours. The next step can be pressed while the attack before it runs.

## The workshop

The example mod [`workshop`](../moddingexamples/workshop/workshop.cpp) does all of this while you watch, and copies the code for you. Build it, start a fight, and press **F8**.
