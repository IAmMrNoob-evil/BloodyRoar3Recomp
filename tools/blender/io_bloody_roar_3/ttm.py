"""Models of Bloody Roar 3 (.TTM): read, change, write. Plain Python, without Blender.

Matrices here are lists of 4 rows, and a point is multiplied from the left, like in the game. Lengths are centimeters, up is -Y."""
import math
import struct

SETTINGS = 0x28
# kind: (corners share one matrix and form a strip, has normals, has a picture, flat)
KINDS = {0x06: (0, 0, 0, 0), 0x07: (1, 0, 0, 0), 0x11: (0, 0, 1, 0), 0x12: (1, 0, 1, 0), 0x18: (0, 1, 0, 1), 0x1A: (0, 1, 0, 0),
         0x1B: (1, 1, 0, 0), 0x25: (0, 1, 1, 0), 0x26: (1, 1, 1, 0)}
MOST = {0x06: 23, 0x07: 34, 0x11: 23, 0x12: 32, 0x18: 23, 0x1A: 23, 0x1B: 30, 0x25: 23, 0x26: 47}  # the longest groups of the game
TEX0, TEX1 = 0x06, 0x14


class Corner:
    __slots__ = ('colour', 'normal', 'place', 'matrix', 'uv')

    def __init__(self, colour, normal, place, matrix, uv):
        self.colour, self.normal, self.place, self.matrix, self.uv = colour, normal, place, matrix, uv

    def key(self):
        return self.colour, self.normal, self.place, self.matrix, self.uv


class Group:
    """Settings (values = [(value, register)]), triangles (three corners each) or one strip."""

    def __init__(self, kind, corners=None, values=None):
        self.kind, self.corners, self.values = kind, corners or [], values or []


class Part:
    def __init__(self, groups, low=(0, 0, 0, 0), high=(0, 0, 0, 0), middle=(0, 0, 0, 0), matrix=None, flags=1):
        self.groups, self.low, self.high, self.middle, self.flags = groups, low, high, middle, flags
        self.matrix = matrix or identity()


class Bone:
    def __init__(self, parent, rest, end, name):
        self.parent, self.rest, self.end, self.name = parent, rest, end, name  # name is a number
        self.other = b''


class Mix:
    """A matrix between two or three bones."""

    def __init__(self, bones, weights, place, parents):
        self.bones, self.weights, self.place, self.parents = bones, weights, place, parents


def identity():
    return [[1.0, 0.0, 0.0, 0.0], [0.0, 1.0, 0.0, 0.0], [0.0, 0.0, 1.0, 0.0], [0.0, 0.0, 0.0, 1.0]]


def multiply(a, b):
    """First a, then b."""
    return [[sum(a[r][k] * b[k][c] for k in range(4)) for c in range(4)] for r in range(4)]


def point(p, m):
    return tuple(p[0] * m[0][c] + p[1] * m[1][c] + p[2] * m[2][c] + m[3][c] for c in range(3))


def way(p, m):
    return tuple(p[0] * m[0][c] + p[1] * m[1][c] + p[2] * m[2][c] for c in range(3))


def back(m):
    """The opposite of a matrix that only turns and moves."""
    out = [[m[c][r] for c in range(3)] + [0.0] for r in range(3)]
    t = m[3]
    return out + [[-sum(t[k] * out[k][c] for k in range(3)) for c in range(3)] + [1.0]]


def unit(v):
    n = math.sqrt(sum(x * x for x in v))
    return tuple(x / n for x in v) if n > 1e-12 else (0.0, 1.0, 0.0)


def to_turning(m):
    t = m[0][0] + m[1][1] + m[2][2]
    if t > 0:
        s = math.sqrt(t + 1) * 2
        return [(m[1][2] - m[2][1]) / s, (m[2][0] - m[0][2]) / s, (m[0][1] - m[1][0]) / s, s / 4]
    i = max(range(3), key=lambda k: m[k][k])
    j, k = (i + 1) % 3, (i + 2) % 3
    s = math.sqrt(max(m[i][i] - m[j][j] - m[k][k] + 1, 1e-12)) * 2
    q = [0.0] * 4
    q[i], q[j], q[k], q[3] = s / 4, (m[i][j] + m[j][i]) / s, (m[i][k] + m[k][i]) / s, (m[j][k] - m[k][j]) / s
    return q


def from_turning(q):
    x, y, z, w = q
    return [[1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 0.0],
            [2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w), 0.0],
            [2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y), 0.0], [0.0, 0.0, 0.0, 1.0]]


def between(t, one, two):
    """t of one, the rest of two."""
    d = sum(a * b for a, b in zip(one, two))
    if d < 0:
        two, d = [-x for x in two], -d
    if 1 - d > 1e-6:
        a = math.acos(min(d, 1.0))
        s = math.sin(a)
        f, g = math.sin(t * a) / s, math.sin((1 - t) * a) / s
    else:
        f, g = t, 1 - t
    return [x * f + y * g for x, y in zip(one, two)]


class Model:
    def __init__(self):
        self.parts, self.bones, self.mixes, self.names = [], [], [], []
        self.gap = 0

    @property
    def body(self):
        return bool(self.bones)

    # ---- matrices ----
    def bone_matrices(self):
        out = []
        for i, bone in enumerate(self.bones):
            out.append(bone.rest if bone.parent == i else multiply(bone.rest, out[bone.parent]))
        return out

    def mix_matrix(self, mix, world):
        turn = [to_turning(world[b]) for b in mix.bones]
        w = mix.weights
        if len(mix.bones) == 2:
            q = between(w[0], turn[0], turn[1])
        else:
            q = between(w[0] + w[1], between(w[0] / (w[0] + w[1]), turn[0], turn[1]), turn[2])
        m = from_turning(q)
        use = [i for i in range(len(mix.bones)) if (mix.place or 1) >> i & 1]
        total = sum(w[i] for i in use)
        for c in range(3):
            m[3][c] = sum(world[mix.bones[i]][3][c] * w[i] for i in use) / total if len(use) > 1 else world[mix.bones[use[0]]][3][c]
        return m

    def matrices(self):
        """All that a corner can name: first the bones, then the mixes. In the pose without a motion."""
        world = self.bone_matrices()
        return world + [self.mix_matrix(m, world) for m in self.mixes]

    def weights(self, matrix):
        if matrix < len(self.bones):
            return ((matrix, 1.0),)
        mix = self.mixes[matrix - len(self.bones)]
        total = sum(mix.weights[:len(mix.bones)])
        return tuple((b, w / total) for b, w in zip(mix.bones, mix.weights))

    def set_boxes(self):
        all_matrices = self.matrices()
        for part in self.parts:
            places = [point(c.place, all_matrices[c.matrix]) if self.body else c.place for g in part.groups for c in g.corners]
            if places:
                part.low = tuple(min(p[k] for p in places) for k in range(3)) + (0.0,)
                part.high = tuple(max(p[k] for p in places) for k in range(3)) + (0.0,)
                part.middle = tuple((a + b) / 2 for a, b in zip(part.low, part.high))


def read(data):
    h = struct.unpack_from('<12I', data)
    if h[0] != 0x20 or h[1] != 0 or h[2] != 0x30:
        raise ValueError('This is not a model of Bloody Roar 3')
    model = Model()
    body, points = h[7] != 0, h[4]
    known = {}

    def at(offset, normal):
        got = known.get((offset, normal))
        if got is None:
            v = struct.unpack_from('<8f', data, points + offset)
            got = known[offset, normal] = (v[:3] if normal else None, v[4:7])
        return got

    for i in range(h[3]):
        o = h[2] + i * 0x80
        flags, count, q = struct.unpack_from('<HHI', data, o)
        f = struct.unpack_from('<28f', data, o + 0x10)
        groups = []
        for _ in range(count):
            kind, n = data[q], data[q + 1]
            q += 16
            if kind == SETTINGS:
                groups.append(Group(kind, values=[struct.unpack_from('<2Q', data, q + 16 * j) for j in range(n)]))
                q += 16 * n
                continue
            if kind not in KINDS:
                raise ValueError('Unknown kind of triangles: 0x%X' % kind)
            strip, lit, picture, flat = KINDS[kind]
            corners = []
            for _ in range(n):
                if strip:
                    colour, where, matrix = struct.unpack_from('<4sIH', data, q)
                    q += (16 if body else 8)
                    uv = struct.unpack_from('<2f', data, q if body else q) if picture else None
                    q += 8 if picture else 0
                    corners.append(Corner(tuple(colour), *at(where, bool(lit)), matrix if body else 0, uv))
                    continue
                one = lit  # one colour for all three corners
                colours = [tuple(data[q + 4 * k:q + 4 * k + 4]) for k in range(1 if one else 3)] * (3 if one else 1)
                q += 4 if one else 12
                where = struct.unpack_from('<3I', data, q)
                q += 12
                matrix = (0, 0, 0)
                if body:
                    matrix = struct.unpack_from('<3H', data, q)
                    q += 8
                uvs = [None] * 3
                if picture:
                    uvs = [struct.unpack_from('<2f', data, q + 8 * k) for k in range(3)]
                    q += 24
                for k in range(3):
                    normal, place = at(where[k], bool(lit))
                    if flat:
                        normal = at(where[0], True)[0]
                    corners.append(Corner(colours[k], normal, place, matrix[k], uvs[k]))
            groups.append(Group(kind, corners))
        model.parts.append(Part(groups, f[16:20], f[20:24], f[24:28], [list(f[r * 4:r * 4 + 4]) for r in range(4)], flags))
    for i in range(h[7]):
        o = h[6] + i * 0x90
        flags, own, parent, name, last = struct.unpack_from('<3I2h', data, o)
        rest = [list(struct.unpack_from('<4f', data, o + 0x10 + 16 * r)) for r in range(4)]
        rest[3][3] = 1.0
        bone = Bone(parent, rest, struct.unpack_from('<3f', data, o + 0x50), name)
        bone.other = data[o:o + 0x90]
        model.bones.append(bone)
    for i in range(h[9]):
        v = struct.unpack_from('<I8h4x3f', data, h[8] + i * 0x20) if 0 else struct.unpack_from('<IHH3h3h3f', data, h[8] + i * 0x20)
        n = v[1]
        mix = Mix(list(v[3:3 + n]), list(v[9:9 + n]), v[2], list(v[6:9]))
        mix.other = data[h[8] + i * 0x20:h[8] + i * 0x20 + 0x20]
        model.mixes.append(mix)
    model.names = list(struct.unpack_from('<%dh' % h[11], data, h[10]))
    return model


def write(model):
    body = model.body
    model.set_boxes()
    points, known = bytearray(), {}

    def at(normal, place):
        key = (normal, place)
        got = known.get(key)
        if got is None:
            got = known[key] = len(points)
            points.extend(struct.pack('<8f', *(normal or (1.0, 0.0, 0.0)), 0.0, *place, 1.0))
        return got

    heads, data = bytearray(), bytearray()
    first = 0x30 + 0x80 * len(model.parts)
    for part in model.parts:
        heads += struct.pack('<HHI8x', part.flags, len(part.groups), first + len(data))
        for row in part.matrix:
            heads += struct.pack('<4f', *row)
        heads += struct.pack('<12f', *part.low, *part.high, *part.middle)
        for group in part.groups:
            if group.kind == SETTINGS:
                data += struct.pack('<BB14x', SETTINGS, len(group.values))
                for value in group.values:
                    data += struct.pack('<2Q', *value)
                continue
            strip, lit, picture, flat = KINDS[group.kind]
            count = len(group.corners) if strip else len(group.corners) // 3
            if not 0 < count < 256:
                raise ValueError('A group has %d entries' % count)
            data += struct.pack('<BBBB12x', group.kind, count, 0, 1)
            c = group.corners
            if strip:
                for one in c:
                    data += bytes(one.colour) + struct.pack('<I', at(one.normal, one.place))
                    if body:
                        data += struct.pack('<H6x', one.matrix)
                    if picture:
                        data += struct.pack('<2f', *one.uv)
                continue
            for i in range(0, len(c), 3):
                three = c[i:i + 3]
                for one in three[:1 if lit else 3]:
                    data += bytes(one.colour)
                data += struct.pack('<3I', *(at(one.normal, one.place) for one in three))
                if body:
                    data += struct.pack('<3H2x', *(one.matrix for one in three))
                if picture:
                    for one in three:
                        data += struct.pack('<2f', *one.uv)
    data += bytes(-(first + len(data)) % 16)
    at_points = first + len(data)
    at_mixes = at_points + len(points)
    mixes = b''.join(struct.pack('<IHH3h3h3f', 0, len(m.bones), m.place, *(m.bones + [-1])[:3], *(m.parents + [-1, -1])[:3],
                                 *(list(m.weights) + [0.0])[:3]) for m in model.mixes)
    at_bones = at_mixes + len(mixes)
    bones = b''
    for bone in model.bones:
        bones += bone.other[:0x10] + b''.join(struct.pack('<4f', *row) for row in bone.rest) + struct.pack('<3f', *bone.end) + bone.other[0x5C:]
    at_names = at_bones + len(bones)
    head = struct.pack('<12I', 0x20, 0, 0x30, len(model.parts), at_points, len(points) // 16, at_bones, len(model.bones), at_mixes,
                       len(model.mixes), at_names, len(model.names))
    return head + bytes(heads) + bytes(data) + bytes(points) + mixes + bones + struct.pack('<%dh' % len(model.names), *model.names)


# ---- putting triangles into groups ----
def groups_of(triangles, lit, picture):
    """triangles: lists of three corners with the same settings. Gives strips where that saves room, and triangles for the rest."""
    strip_kind = {(1, 1): 0x26, (0, 1): 0x12, (1, 0): 0x1B, (0, 0): 0x07}[bool(lit), bool(picture)]
    kind = {(1, 1): 0x25, (0, 1): 0x11, (1, 0): 0x1A, (0, 0): 0x06}[bool(lit), bool(picture)]
    out, rest, by_matrix = [], {}, {}
    for t in triangles:
        if t[0].matrix == t[1].matrix == t[2].matrix:
            by_matrix.setdefault(t[0].matrix, []).append(t)
        else:
            rest.setdefault(None, []).append(t)
    for some in by_matrix.values():
        strips, single = strips_of(some, MOST[strip_kind])
        out += [Group(strip_kind, s) for s in strips]
        rest.setdefault(None, []).extend(single)
    by_three = {}
    for t in rest.get(None, []):
        if lit and len({c.colour for c in t}) > 1:  # one colour for all three corners
            colour = tuple(sum(c.colour[k] for c in t) // 3 for k in range(4))
            t = [Corner(colour, c.normal, c.place, c.matrix, c.uv) for c in t]
        turned = min(range(3), key=lambda k: [t[(k + j) % 3].matrix for j in range(3)])
        t = [t[(turned + j) % 3] for j in range(3)]
        by_three.setdefault(tuple(c.matrix for c in t), []).append(t)
    most = MOST[kind]
    for some in by_three.values():
        for i in range(0, len(some), most):
            out.append(Group(kind, [c for t in some[i:i + most] for c in t]))
    return out


def strips_of(triangles, most):
    keys = [[c.key() for c in t] for t in triangles]
    edges = {}
    for i, k in enumerate(keys):
        for j in range(3):
            edges.setdefault(frozenset((k[j], k[(j + 1) % 3])), []).append(i)
    free, strips, single = set(range(len(keys))), [], []
    corner = {k: c for t, ks in zip(triangles, keys) for k, c in zip(ks, t)}
    if any(len(set(k)) < 3 for k in keys):
        free = {i for i in free if len(set(keys[i])) == 3}

    def follow(line, used):
        while len(line) < most:
            for i in edges[frozenset(line[-2:])]:
                if i in free and i not in used:
                    new = [k for k in keys[i] if k not in line[-2:]]
                    if len(new) == 1:
                        line.append(new[0])
                        used.add(i)
                        break
            else:
                break
        return line, used

    order = sorted(free, key=lambda i: sum(len(edges[frozenset((keys[i][j], keys[i][(j + 1) % 3]))]) for j in range(3)))
    for i in order:
        if i not in free:
            continue
        best = max((follow([keys[i][(j + s) % 3] for s in range(3)], {i}) for j in range(3)), key=lambda x: len(x[0]))
        free -= best[1]
        if len(best[0]) > 3:
            strips.append([corner[k] for k in best[0]])
        else:
            single.append(triangles[i])
    return strips, single
