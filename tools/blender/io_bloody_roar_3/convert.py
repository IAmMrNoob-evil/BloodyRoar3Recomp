"""Between the game and Blender. The game counts in centimeters with up = -Y, Blender in meters with up = Z. A bone of the game points
along its own -Y, one of Blender along its +Y, so every bone is turned half around its Z axis."""
from mathutils import Matrix, Vector


SCALE = 0.01
WORLD = Matrix(((1, 0, 0), (0, 0, 1), (0, -1, 0)))
BONE = Matrix(((-1, 0, 0), (0, -1, 0), (0, 0, 1)))

_sides = {7: 'shoulder.R', 8: 'upper_arm.R', 9: 'forearm.R', 10: 'hand.R', 11: 'shoulder.L', 12: 'upper_arm.L', 13: 'forearm.L', 14: 'hand.L',
          15: 'thigh.R', 16: 'shin.R', 17: 'foot.R', 18: 'thigh.L', 19: 'shin.L', 20: 'foot.L', 45: 'toes.R', 51: 'toes.L'}
NAMES = {0: 'root', 1: 'hips_place', 2: 'hips_turn', 3: 'hips', 4: 'spine', 5: 'chest', 6: 'head', 21: 'neck', **_sides}
for _k, _finger in enumerate(('thumb', 'index', 'middle', 'ring', 'little')):
    for _j in range(3):
        NAMES[60 + 3 * _k + _j] = '%s_%d.R' % (_finger, _j + 1)
        NAMES[75 + 3 * _k + _j] = '%s_%d.L' % (_finger, _j + 1)
for _k, _name in {30: 'shoulder', 31: 'upper_arm_a', 32: 'upper_arm_b', 33: 'forearm_a', 34: 'forearm_b'}.items():
    NAMES[_k], NAMES[_k + 5] = 'help_%s.R' % _name, 'help_%s.L' % _name
for _k, _name in {40: 'thigh_a', 41: 'thigh_b', 42: 'thigh_c', 43: 'shin_a', 44: 'shin_b'}.items():
    NAMES[_k], NAMES[_k + 6] = 'help_%s.R' % _name, 'help_%s.L' % _name


def bone_name(number, fighter):
    return NAMES.get(number, 'bone_%03d' % number) if fighter else 'bone_%03d' % number


def is_fighter(model):
    """The bones of all fighters have the same numbers. Other models count in their own way."""
    return len(model.bones) > 90 and len(model.names) > 102 and model.names[0] == 0


def length_of(bone, fighter):
    if fighter and bone.name in (0, 1, 2):  # these begin at the floor and would hide the others
        return 0.1
    return max(abs(bone.end[1]) * SCALE, 0.02)


def place(p):
    return WORLD @ Vector(p) * SCALE


def place_back(p):
    return tuple(WORLD.transposed() @ Vector(p) / SCALE)


def rest_of(m):
    """A matrix of the game (rows) as the place of a Blender bone."""
    turn = Matrix([r[:3] for r in m[:3]]).transposed()
    return Matrix.LocRotScale(place(m[3][:3]), (WORLD @ turn @ BONE).to_quaternion(), None)


def turn_to(m):
    return (BONE @ Matrix(m).transposed() @ BONE).to_quaternion()


def turn_back(q):
    return [list(r) for r in (BONE @ q.to_matrix() @ BONE).transposed()]


def move_to(v):
    return BONE @ Vector(v[:3]) * SCALE


def move_back(v):
    return tuple(BONE @ Vector(v) / SCALE)


def armature_of(context):
    """The one that belongs to the selected object, or the only one in the scene."""
    o = context.object
    while o:
        if 'br3_model' in o:
            return o
        for m in o.modifiers:
            if m.type == 'ARMATURE' and m.object and 'br3_model' in m.object:
                return m.object
        o = o.parent
    some = [x for x in context.scene.objects if 'br3_model' in x]
    return some[0] if len(some) == 1 else None
