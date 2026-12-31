"""Bones that were moved or added in Blender, back into a model of the game."""
import struct

from mathutils import Matrix

from . import convert, ttm

FIRST_NEW = 240  # numbers of new bones of a fighter. The game goes up to 206, and a motion moves the same number on every outfit


class Wrong(ValueError):
    pass


def world_of(bone):
    """Where a Blender bone rests, as a matrix of the game."""
    m = bone.matrix_local
    turn = (convert.WORLD.transposed() @ m.to_3x3().normalized() @ convert.BONE).transposed()
    return [[*turn[r], 0.0] for r in range(3)] + [[*convert.place_back(m.translation), 1.0]]


def moved(a, b):
    return max(abs(a[3][k] - b[3][k]) for k in range(3)) > 0.01 or max(abs(a[r][k] - b[r][k]) for r in range(3) for k in range(3)) > 0.001


def sort_out(owner, model):
    """Which Blender bone is which of the original. The others are new, and get a number."""
    world, found, new = model.bone_matrices(), {}, []
    for b in owner.data.bones:
        index = b.get('br3_index', -1)
        if 0 <= index < len(model.bones):
            found.setdefault(index, []).append(b)
        else:
            new.append(b)
    for index, some in found.items():  # a copied bone brings the number of the first one with it
        at = convert.place(world[index][3][:3])
        some.sort(key=lambda b: (round((b.matrix_local.translation - at).length, 4), len(b.name)))
        new += some[1:]
        found[index] = some[0]
    names = {b.name for b in new}
    ordered = [b for b in owner.data.bones if b.name in names]  # Blender keeps parents before their children
    used = set()
    first = max(FIRST_NEW, len(model.names)) if convert.is_fighter(model) else len(model.names)
    for i, b in enumerate(ordered):
        number = b.get('br3_number', -1)
        if number < first or number in used:
            number = next(n for n in range(first, first + 1000) if n not in used and
                          all(o.get('br3_number', -1) != n for o in ordered[i + 1:]))
        used.add(number)
        b['br3_index'], b['br3_number'] = len(model.bones) + i, number
    return found, ordered


def take(owner, model):
    """Changes the bones of the model. Gives how many were moved and added."""
    found, new = sort_out(owner, model)
    old = model.bone_matrices()
    world, count, fighter = list(old), 0, convert.is_fighter(model)
    index_of = {b.name: i for i, b in found.items()}
    changed = set()
    for i, b in found.items():
        parent = model.bones[i].parent
        if b.parent and b.parent.name not in index_of or parent in found and parent != i and (
                not b.parent or index_of[b.parent.name] != parent):
            raise Wrong('Bone %s has to stay on %s' % (b.name, found[parent].name if parent in found else 'its old one'))
        now = world_of(b)
        if moved(now, old[i]):
            world[i] = now
            changed.add(i)
            count += 1
        length = convert.length_of(model.bones[i], fighter)
        if abs(b.length - length) > 0.001:
            x, _, z = model.bones[i].end
            model.bones[i].end = (x, -b.length / convert.SCALE, z)
    for i, bone in enumerate(model.bones):
        if i in changed or bone.parent in changed:
            bone.rest = ttm.multiply(world[i], ttm.back(world[bone.parent])) if bone.parent != i else world[i]
    for b in new:
        if not b.parent:
            raise Wrong('Bone %s has to hang on another one' % b.name)
        now = world_of(b)
        parent = index_of[b.parent.name]
        bone = ttm.Bone(parent, ttm.multiply(now, ttm.back(world[parent])), (0.0, -b.length / convert.SCALE, 0.0), b['br3_number'])
        big = 3.4028234663852886e+38
        bone.other = struct.pack('<3I2h', 0, len(model.bones), parent, b['br3_number'], -1) + bytes(0x50) + struct.pack(
            '<12f', big, big, big, 0, -big, -big, -big, 0, 0, 0, 0, 0)
        index_of[b.name] = len(model.bones)
        model.names += [-1] * (bone.name + 1 - len(model.names))
        model.names[bone.name] = len(model.bones)
        model.bones.append(bone)
        world.append(now)
    return count, len(new)
