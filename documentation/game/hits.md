# Hits and damage

## Does it hit?

Once per picture `0x13BC1C` tests both fighters against each other:

1. `0x13A5F4` moves the **hit balls** with the bones they are on. They remember their last place, so a fast attack does not jump over somebody.
2. `0x13A130` asks if this attack can hit him at all: high attacks miss who crouches or ducks, middle ones miss who ducks, low ones miss who jumps off.
3. `0x13A8A4` tests if the balls touch his body.
4. `0x13AAB4` does everything else: guarded or not, damage, push, stun and animation.

When both hit at once, the stronger attack wins. If they are equal, both are hit.

## Damage

`0x13AAB4` starts with the power of the attack (`+0x280`) and changes it in this order:

| Step | Damage |
|---|---|
| normal hit | x 1 |
| into an attack of the opponent | x 1.2 |
| a low hit against somebody who ducks | x 2 |
| hits in a row | 100, 90, 80, 70, 60, 50, 40, 30, 20, then 10 percent |
| power of the attacker's form | x power / 256 |
| weakness of the other one's form | x weakness / 256 |
| the other one lies on the floor | x 3/4 |

At least 3 points are always taken. The first two factors come from `0x13A044`.

A **guarded** hit does no damage, unless the **attacker** is in the beast form: then a tenth gets through.

A **guard breaker** against the strong guard gets through with half its damage.

## How hard it is

Next to its power, an attack has a **weight** (`+0x288`). It decides how far he is pushed, which animation he shows, how long he is stunned and how much
the camera shakes. It gets smaller with hits in a row, like the damage.

A guarded hit holds the defender for:

| Guard | Pictures |
|---|---|
| normal | half the weight + 5, from 10 to 24 |
| strong | three quarters of the weight + 6, from 13 to 120 |

These are the numbers at `+0x294` before the game takes 2 (normal) or 12 (strong) off again.

## Life that comes back

60 percent of the damage stays (`+0x248`). A beast slowly gets the rest back, at the speed of its form.

## Beast gauge

7,680 is one full bar, 15,359 is the most. A round begins with one full bar, practice with two.

| What happens | Gauge |
|---|---|
| every picture, as a human | + 1 |
| every picture, as a super beast | - 21 |
| the attacker hits | + half the power x 60 |
| a human is hit | + a third of the damage x 60 |
| a beast is hit | - damage x 120 |
| a human guards | + an eighth of the power x 60 |
| a beast guards | - an eighth of the power x 60 |
| more than 80 percent of the life is gone | fills three times as fast |

When a super beast has used it up, the gauge stays empty for the rest of the fight. `0x13D6C0` fills the gauge, `0x13D820` takes something away.

## Times of an attack

| Place | What it is |
|---|---|
| `+0x274` | pictures until it hits |
| `+0x270` | pictures while it hits |
| `+0x278` | pictures since it was over |

`0x1328E4` can show these numbers on the screen, see [Developer leftovers](developers.md#numbers-of-a-fighter).

## Marks of an attack

At `+0x134`, with the names the developers gave them:

| Bit | Name | Bit | Name | Bit | Name | Bit | Name |
|---|---|---|---|---|---|---|---|
| 0 | `REPLAY` | 8 | `HIGH` | 16 | `COUNTER` | 24 | `KORO` |
| 1 | `BDRIVE` | 9 | `PUNCH` | 17 | `BREAK` | 25 | `REACH_L` |
| 2 | no name | 10 | `KICK` | 18 | `COMBO` | 26 | `TATA` |
| 3 | `POW_W` | 11 | `THROW` | 19 | `DOWN` | 27 | `HENSIN` |
| 4 | `POW_M` | 12 | `OIUCHI` | 20 | `YORO` | 28 | `BEAST` |
| 5 | `POW_S` | 13 | `SPECIAL` | 21 | `BUTT` | 29 | `FREEZE` |
| 6 | `LOW` | 14 | `NOGUARD` | 22 | `UKI` | 30 | `CANCEL` |
| 7 | `MIDDLE` | 15 | `TDOWN` | 23 | `FURI` | 31 | `ATKCAN` |

What a few of them mean:

- `BREAK` breaks the normal guard.
- `OIUCHI` can hit somebody on the floor.
- `BUTT` lets him fly far away, `UKI` lets him fly up.
- `KORO` lets him roll, `TATA` throws him on the floor.
- `HENSIN` is Japanese for changing form.
