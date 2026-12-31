"""From Blender into the game's files. Every file starts from the original, so what is not in Blender stays as it was."""
import math
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

from . import bones, convert, load, mot, ti, ttm


class Problem(Exception):
    pass


def original(owner, what):
    path = Path(owner[what]) if owner.get(what) else None
    if path and not path.exists():
        raise Problem('The original file %s is not there any more. The export needs it' % path)
    return path


def inside_game(path):
    """chr/yug/0000.ttm out of a longer path"""
    parts = [p.lower() for p in Path(path).parts]
    for top in ('chr', 'stg', 'cmn', 'se', 'isshiki'):
        if top in parts[:-1]:
            return '/'.join(parts[len(parts) - 1 - parts[::-1].index(top):] if top != 'cmn' or 'chr' not in parts else parts[parts.index('chr'):])
    raise Problem('%s is not in a folder like chr/yug. Keep the folders that unpack.py makes' % path)


def own_file(mod):
    return mod / 'motions.mot'


def mod_folder(text):
    mod = Path(bpy.path.abspath(text))
    if not text or not mod.is_dir():
        raise Problem('Choose the folder of your mod first')
    ini = mod / 'mod.ini'
    if not ini.exists():
        ini.write_text('name=%s\nversion=1.0\n' % mod.name)
    return mod


def mod_place(text, path):
    mod = mod_folder(text)
    out = mod / 'files' / inside_game(path)
    out.parent.mkdir(parents=True, exist_ok=True)
    return out


# ---- models ----
def save_model(context, owner, out):
    """Gives a few lines to show."""
    source = original(owner, 'br3_model')
    model = ttm.read(source.read_bytes())
    if out.exists() and out.resolve() == source.resolve():
        raise Problem('This is the original. Choose another place')
    things = [o for o in context.scene.objects if o.type == 'MESH' and (o.parent == owner or any(
        m.type == 'ARMATURE' and m.object == owner for m in o.modifiers)) and not o.hide_viewport]
    hidden = [o for o in things if o.hide_get()]  # the eye is only for looking: they come along
    if not things:
        raise Problem('There is no visible mesh on %s' % owner.name)
    ti_path = original(owner, 'br3_pictures')
    pictures = ti.Pictures(ti_path.read_bytes()) if ti_path else None
    moved, added = bones.take(owner, model) if model.body else (0, 0)
    builder = Builder(model, pictures, owner)
    old = sum(len(g.corners) for p in model.parts for g in p.groups)
    pose = owner.data.pose_position if model.body else None
    try:
        for o in hidden:
            o.hide_set(False)
        if pose:
            owner.data.pose_position = 'REST'
        context.view_layer.update()
        for o in things:
            builder.add(context, o)
    finally:
        for o in hidden:
            o.hide_set(True)
        if pose:
            owner.data.pose_position = pose
    builder.finish()
    lines = []
    changed = write_pictures(pictures, builder.images) if pictures else []
    data = ttm.write(model)
    out.write_bytes(data)
    new = sum(len(g.corners) for p in model.parts for g in p.groups)
    lines.append('%s: %d triangles, %d corners (before %d)' % (out, builder.count, new, old))
    if hidden:
        lines.append('%d hidden objects came along. Delete a part to leave it out' % len(hidden))
    if moved or added:
        lines.append('Bones: %d moved, %d new' % (moved, added))
    if changed:
        place = out.with_name(ti_path.name.lower() if ti_path.stem.lower() != source.stem.lower() else out.stem + '.ti')
        place.write_bytes(pictures.data)
        lines.append('%s: changed pictures %s' % (place, ', '.join(map(str, changed))))
    if new > old * 1.5:
        lines.append('That is much more than before. The game may run out of memory or get slow')
    return lines


def write_pictures(pictures, images):
    changed = []
    for number, image in sorted(images.items()):
        w, h = pictures.size(number)
        copy = None
        if tuple(image.size) != (w, h):
            if not image.size[0]:
                raise Problem('The picture %s could not be loaded' % image.name)
            copy = image.copy()
            copy.scale(w, h)
        some = copy or image
        rows = np.empty(w * h * 4, np.float32)
        some.pixels.foreach_get(rows)
        if copy:
            bpy.data.images.remove(copy)
        flat = (np.clip(rows, 0, 1) * 255 + 0.5).astype(np.uint8).reshape(h, w, 4)[::-1].tobytes()
        if pictures.write(number, flat):
            changed.append(number)
    return changed


class Builder:
    def __init__(self, model, pictures, owner):
        self.model, self.pictures, self.images, self.count = model, pictures, {}, 0
        self.index = {b.name: b['br3_index'] for b in owner.data.bones if 'br3_index' in b} if model.body else {}
        self.world = model.bone_matrices() if model.body else []
        self.inverse, self.mixes = {}, {}
        for i, m in enumerate(model.mixes):
            weights = dict(model.weights(len(model.bones) + i))
            self.mixes.setdefault(frozenset(weights), []).append((weights, len(model.bones) + i))
        self.parts = {}  # number: {material: [triangles]}
        self.new_part = len(model.parts)
        self.owner = owner

    def add(self, context, thing):
        off = [m for m in thing.modifiers if m.type == 'ARMATURE' and m.show_viewport]
        for m in off:
            m.show_viewport = False
        try:
            context.view_layer.update()
            seen = thing.evaluated_get(context.evaluated_depsgraph_get())
            mesh = seen.to_mesh()
            self.add_mesh(thing, mesh)
            seen.to_mesh_clear()
        finally:
            for m in off:
                m.show_viewport = True

    def add_mesh(self, thing, mesh):
        to_game = self.owner.matrix_world.inverted() @ thing.matrix_world
        turn = to_game.to_3x3().inverted_safe().transposed()
        flip = to_game.determinant() < 0
        mesh.calc_loop_triangles()
        part_of = mesh.attributes.get(load.PART)
        if part_of and (part_of.domain != 'FACE' or part_of.data_type != 'INT'):
            part_of = None
        uv = mesh.uv_layers.active
        colour = mesh.color_attributes.get(load.COLOUR)
        by_corner = colour and colour.domain == 'CORNER'
        materials = [self.settings(thing, m) for m in (thing.material_slots and [s.material for s in thing.material_slots] or [None])]
        used = {t.material_index for t in mesh.loop_triangles}
        for i in used:
            if isinstance(materials[min(i, len(materials) - 1)], str):
                raise Problem(materials[min(i, len(materials) - 1)])
        places = [convert.place_back(to_game @ v.co) for v in mesh.vertices]
        matrices = [self.matrix_for(thing, v) for v in mesh.vertices] if self.model.body else None
        known, corner_normals = {}, mesh.corner_normals
        for t in mesh.loop_triangles:
            settings = materials[min(t.material_index, len(materials) - 1)]
            lit, tex0, tex1, size = settings
            number = part_of.data[t.polygon_index].value - 1 if part_of else -1
            if not 0 <= number < len(self.model.parts):
                number = self.new_part
            three = []
            for loop, v in zip(t.loops, t.vertices):
                matrix = matrices[v] if matrices else 0
                normal = None
                if lit:
                    n = turn @ corner_normals[loop].vector
                    normal = tuple(round(x, 5) for x in self.local(matrix, convert.WORLD.transposed() @ n, True))
                    normal = ttm.unit(normal)
                if (matrix, v) not in known:
                    known[matrix, v] = self.local(matrix, places[v], False)
                c = tuple(round(x * 255) for x in colour.data[loop if by_corner else v].color_srgb) if colour else (0, 0, 0, 0)
                if number == self.new_part and c == (0, 0, 0, 0):  # Blender's filling for faces that came from another object
                    c = (255, 255, 255, 128) if lit else (128, 128, 128, 128)
                st = None
                if tex0 is not None:
                    a = uv.data[loop].uv if uv else (0, 0)
                    st = (a[0] / size[0], (1 - a[1]) / size[1])
                three.append(ttm.Corner(c, normal, known[matrix, v], matrix, st))
            if flip:
                three = [three[0], three[2], three[1]]
            self.parts.setdefault(number, {}).setdefault((lit, tex0, tex1), []).append(three)
            self.count += 1

    def settings(self, thing, material):
        """light, TEX0, TEX1, size of the picture. A text says what is wrong."""
        if not material:
            return '%s has faces without a material' % thing.name
        image = None
        if material.node_tree:
            found = [n.image for n in material.node_tree.nodes if n.type == 'TEX_IMAGE' and n.image]
            image = found[0] if found else None
        lit = bool(material.get('br3_lit', True))
        tex1 = int(str(material.get('br3_tex1', '360')), 16)
        number = material.get('br3_picture', -1)
        tex0 = material.get('br3_tex0')
        if tex0 is None and image:  # a new material with one of the game's pictures
            number = image.get('br3_picture', -1)
            like = next((m for m in bpy.data.materials if m.get('br3_picture', -1) == number and 'br3_tex0' in m and number >= 0), None)
            if not like or not self.pictures:
                return 'Material "%s": its picture is not one of this model. Take a material of the model and exchange the picture in it' % material.name
            tex0 = like['br3_tex0']
        if tex0 is None:
            return lit, None, None, None
        tex0 = int(str(tex0), 16)
        if image and number >= 0 and self.pictures:
            other = self.images.setdefault(number, image)
            if other != image:
                return 'Picture %d has two different images: "%s" and "%s"' % (number, other.name, image.name)
        size = (1.0, 1.0)
        if number >= 0 and self.pictures:
            w, h = self.pictures.size(number)
            size = ((1 << (tex0 >> 26 & 15)) / w, (1 << (tex0 >> 30 & 15)) / h)
        return lit, tex0, tex1, size

    def local(self, matrix, p, way):
        if not self.model.body:
            return tuple(p)
        if matrix not in self.inverse:
            n = len(self.model.bones)
            m = self.world[matrix] if matrix < n else self.model.mix_matrix(self.model.mixes[matrix - n], self.world)
            self.inverse[matrix] = ttm.back(m)
        return (ttm.way if way else ttm.point)(p, self.inverse[matrix])

    def matrix_for(self, thing, v):
        weights = {}
        for g in v.groups:
            if g.group < len(thing.vertex_groups):
                bone = self.index.get(thing.vertex_groups[g.group].name)
                if bone is not None and g.weight > 0.01:
                    weights[bone] = weights.get(bone, 0) + g.weight
        if not weights:
            raise Problem('%s: point %d has no bone. Give it a weight (Weight Paint)' % (thing.name, v.index))
        best = sorted(weights.items(), key=lambda x: -x[1])[:3]
        total = sum(w for _, w in best)
        best = [(b, w / total) for b, w in best if w / total > 0.03]
        if len(best) == 1:
            return best[0][0]
        total = sum(w for _, w in best)
        want = {b: w / total for b, w in best}
        some = self.mixes.setdefault(frozenset(want), [])
        near = min(some, key=lambda x: max(abs(x[0][b] - want[b]) for b in want), default=None)
        if near and max(abs(near[0][b] - want[b]) for b in want) < 0.03:
            return near[1]
        return self.new_mix(want, some)

    def new_mix(self, want, some):
        order = sorted(want)
        parents = [self.model.bones[b].parent for b in order]
        weights = [max(1, round(want[b] * 20)) / 20 for b in order]
        total = sum(weights)
        weights = [w / total for w in weights]
        # Where two bones meet: at the beginning of the one that hangs on the other. If none does, between all.
        place = sum(1 << i for i, p in enumerate(parents) if p in order)
        if bin(place).count('1') != 1:
            place = (1 << len(order)) - 1
        self.model.mixes.append(ttm.Mix(order, weights, place, parents))
        number = len(self.model.bones) + len(self.model.mixes) - 1
        some.append((dict(zip(order, weights)), number))
        return number

    def finish(self):
        for i in range(len(self.model.parts) + (self.new_part in self.parts)):
            if i == len(self.model.parts):
                self.model.parts.append(ttm.Part([]))
            groups = []
            for (lit, tex0, tex1), triangles in self.parts.get(i, {}).items():
                if tex0 is not None:
                    groups.append(ttm.Group(ttm.SETTINGS, values=[(tex0, ttm.TEX0), (tex1, ttm.TEX1)]))
                groups += ttm.groups_of(triangles, lit, tex0 is not None)
            part = self.model.parts[i]
            part.groups = groups
            if not self.model.body and part.matrix != ttm.identity():
                m = Matrix(part.matrix).transposed().inverted()
                for g in groups:
                    for c in g.corners:
                        c.place = tuple((m @ Vector(c.place).to_4d()).to_3d())


# ---- motions ----
def save_motion(owner, action, number, out, base):
    """base: the file that the others come from. Without one it is a file of the mod's own"""
    bones.sort_out(owner, ttm.read(original(owner, 'br3_model').read_bytes()))  # new bones need their numbers
    motions = mot.Motions(base.read_bytes()) if base else mot.empty()
    if base is None or base == own_file(out.parent):
        motions.grow(number)
    old = motions.get(number) if motions.has(number) else None
    motions.set(number, motion_of(owner, action, old))
    out.write_bytes(motions.write())
    m = motions.get(number)
    return ['%s: motion %d, %d pictures long, %d tracks' % (out, number, round(m.length * 60), len(m.tracks) - 1)]


def curves_of(action, owner):
    slot = owner.animation_data.action_slot if owner.animation_data and owner.animation_data.action == action else None
    slot = slot or (action.slots[0] if action.slots else None)
    for layer in action.layers:
        for strip in layer.strips:
            bag = strip.channelbag(slot) if slot else None
            if bag:
                return bag.fcurves
    return []


def motion_of(owner, action, old):
    found = {}
    for c in curves_of(action, owner):
        for b in owner.data.bones:
            if c.data_path.startswith('pose.bones["%s"].' % b.name):
                found.setdefault((b.name, c.data_path.rsplit('.', 1)[1]), {})[c.array_index] = c
    if not found:
        raise Problem('The action "%s" does not move any bone of %s' % (action.name, owner.name))
    points = [k.co.x for cs in found.values() for c in cs.values() for k in c.keyframe_points]
    last = max(1, round(max(points)))
    length = last / 60
    tracks = []
    for (name, what), cs in found.items():
        bone = owner.data.bones[name]
        number = bone.get('br3_number', -1)
        if number < 0:
            continue
        frames = [k.co.x for c in cs.values() for k in c.keyframe_points]
        first, end = max(0, round(min(frames))), max(1, round(max(frames)))
        times = list(range(max(1, first), end + 1))

        def at(frame, k, normal):
            return cs[k].evaluate(frame) if k in cs else normal
        if what == 'location':
            kind = mot.PLACE
            values = [(*convert.move_back([at(f, k, 0.0) for k in range(3)]), 0.0) for f in times]
            allowed = (0.02, 0.02, 0.02)
        elif what == 'scale':
            kind = mot.SIZE
            values = [(*(at(f, k, 1.0) for k in range(3)), 0.0) for f in times]
            allowed = (0.002, 0.002, 0.002)
        elif what in ('rotation_quaternion', 'rotation_euler', 'rotation_axis_angle'):
            if what != 'rotation_quaternion':
                raise Problem('Bone %s: set its rotation mode to Quaternion' % name)
            kind, values, near = mot.DIRECTION, [], None
            for f in times:
                q = Quaternion([at(f, k, float(k == 0)) for k in range(4)])
                if q.magnitude < 1e-6:
                    q = Quaternion()
                v = mot.direction_from(convert.turn_back(q.normalized()), near)
                near = v[3]
                values.append(v)
            allowed = 0.4
        else:
            continue
        keep = needed(times, values, allowed)
        tracks.append(mot.Track(mot.KIND[kind], number, [times[i] / 60 for i in keep], [values[i] for i in keep]))
    tracks.sort(key=lambda t: (t.bone, t.flags))
    poses = next((t for t in old.tracks if t.what == mot.TIMES), None) if old else None
    if poses and poses.times:  # the scripts of the fighter count these
        times = [max(1, round(t / poses.times[-1] * last)) / 60 for t in poses.times]
    else:
        times = sorted({1 / 60, length})
    tracks.insert(0, mot.Track(mot.TIMES, -1, times))
    return mot.Motion(length, tracks, old.flags if old else 0)


def needed(times, values, allowed):
    """The fewest keys with which the straight way between them stays close enough. allowed: three numbers, or degrees for a direction."""
    turns = None if isinstance(allowed, tuple) else [mot.turn_from(v) for v in values]

    def error(v, i):
        if turns:
            return apart(mot.turn_from(v), turns[i]) / allowed
        return max(abs(x - y) / c for x, y, c in zip(v, values[i], allowed))
    if len(times) == 1 or all(error(values[0], i) <= 1 for i in range(len(times))):
        return [0]
    keep, work = {0, len(times) - 1}, [(0, len(times) - 1)]
    while work:
        a, b = work.pop()
        worst, where = 1.0, None
        for i in range(a + 1, b):
            f = (times[i] - times[a]) / (times[b] - times[a])
            e = error([x * (1 - f) + y * f for x, y in zip(values[a], values[b])], i)
            if e > worst:
                worst, where = e, i
        if where is not None:
            keep.add(where)
            work += [(a, where), (where, b)]
    return sorted(keep)


def apart(a, b):
    """Degrees between two turnings."""
    c = (sum(a[i][k] * b[i][k] for i in range(3) for k in range(3)) - 1) / 2
    return math.degrees(math.acos(max(-1.0, min(1.0, c))))
