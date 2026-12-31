"""From the game's files into Blender."""
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix

from . import bones as bone_parts
from . import convert, mot, ti, ttm

PART = 'br3_part'  # on every face: number of the part + 1
COLOUR = 'Colour'


def pictures_for(path):
    """NAME.ti, and 0001.ttm has its pictures in 0000.ti."""
    for stem in (path.stem, path.stem[:-1] + '0'):
        for end in ('.ti', '.TI'):
            if path.with_name(stem + end).exists():
                return path.with_name(stem + end)
    return None


def load_images(path):
    pictures, images = ti.Pictures(path.read_bytes()), []
    for i in range(pictures.count):
        w, h = pictures.size(i)
        image = bpy.data.images.new('%s_%s_%02d' % (path.parent.name, path.stem, i), w, h, alpha=True)
        image.alpha_mode = 'CHANNEL_PACKED'
        rows = np.frombuffer(pictures.read(i), np.uint8).reshape(h, w, 4)[::-1]
        image.pixels.foreach_set((rows.astype(np.float32) / 255).ravel())
        image.update()
        image.pack()
        image['br3_picture'] = i
        images.append(image)
    return pictures, images


def material_for(name, state, lit, picture, pictures, images):
    """state: the settings of the drawing part, {register: value}"""
    m = bpy.data.materials.new(name)
    m['br3_lit'] = bool(lit)
    m['br3_tex1'] = '%X' % state.get(ttm.TEX1, 0x360)
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    shader = next(n for n in nodes if n.type == 'BSDF_PRINCIPLED')
    shader.inputs['Roughness'].default_value = 0.8
    number = -1
    if picture:
        value = state.get(ttm.TEX0, 0)
        m['br3_tex0'] = '%X' % value
        number = pictures.number_at(value & 0x3FFF) if pictures else -1
        if number >= 0:
            node = nodes.new('ShaderNodeTexImage')
            node.image, node.location = images[number], (-400, 300)
            links.new(node.outputs['Color'], shader.inputs['Base Color'])
            nodes.active = node  # what the Solid view shows
            if pictures.alpha(number) and value >> 34 & 1:
                links.new(node.outputs['Alpha'], shader.inputs['Alpha'])
                if pictures.alpha(number) != ti.HOLES:
                    m.surface_render_method = 'BLENDED'
    else:
        node = nodes.new('ShaderNodeVertexColor')
        node.layer_name, node.location = COLOUR, (-400, 300)
        links.new(node.outputs['Color'], shader.inputs['Base Color'])
    m['br3_picture'] = number
    return m


def load_model(context, path, separate=True):
    """separate: every part of the game becomes an object. Gives the owner and its objects."""
    path = Path(path)
    model = ttm.read(path.read_bytes())
    ti_path = pictures_for(path)
    pictures, images = load_images(ti_path) if ti_path else (None, [])
    name = '%s %s' % (path.parent.name, path.stem)
    collection = context.collection
    fighter = convert.is_fighter(model)
    if model.body:
        armature = bpy.data.armatures.new(name)
        owner = bpy.data.objects.new(name, armature)
        collection.objects.link(owner)
        make_bones(context, owner, model, fighter)
    else:
        owner = bpy.data.objects.new(name, None)
        collection.objects.link(owner)
    owner['br3_model'], owner['br3_pictures'] = str(path), str(ti_path or '')
    triangles, materials, things = {}, {}, []
    for one in triangles_of(model):
        triangles.setdefault(one[0] if separate else None, []).append(one)
    for number, some in triangles.items():
        mesh, matrices = make_mesh(name, model, pictures, images, some, materials)
        label = 'mesh'
        if number is not None:
            label = 'part %02d' % number + (' ' + main_bone(owner, model, matrices) if model.body and matrices else '')
        thing = bpy.data.objects.new('%s %s' % (name, label), mesh)
        mesh.name = thing.name
        collection.objects.link(thing)
        thing.parent = owner
        if model.body:
            give_weights(thing, owner, model, matrices)
        things.append(thing)
    for o in context.selected_objects:
        o.select_set(False)
    owner.select_set(True)
    context.view_layer.objects.active = owner
    return owner, things


def main_bone(owner, model, matrices):
    """The bone that moves the most of it, for a name that says what it is."""
    sums = {}
    for m in matrices:
        for bone, weight in model.weights(m):
            sums[bone] = sums.get(bone, 0) + weight
    bone = owner.data.bones[max(sums, key=sums.get)]
    while bone.parent and bone.name.startswith(('bone_', 'help_')):  # hair, chains: name them after what they hang on
        bone = bone.parent
    return bone.name


def give_weights(thing, owner, model, matrices):
    members = {}
    for v, m in enumerate(matrices):
        for bone, weight in model.weights(m):
            members.setdefault((bone, round(weight, 6)), []).append(v)
    groups = {bone: thing.vertex_groups.new(name=owner.data.bones[bone].name) for bone in sorted({b for b, _ in members})}
    for (bone, weight), some in members.items():
        groups[bone].add(some, weight, 'REPLACE')
    modifier = thing.modifiers.new('Armature', 'ARMATURE')
    modifier.object, modifier.use_deform_preserve_volume = owner, True


def make_bones(context, owner, model, fighter):
    context.view_layer.objects.active = owner
    bpy.ops.object.mode_set(mode='EDIT')
    bones, world = [], model.bone_matrices()
    for i, bone in enumerate(model.bones):
        b = owner.data.edit_bones.new(convert.bone_name(bone.name, fighter))
        b.head, b.tail = (0, 0, 0), (0, convert.length_of(bone, fighter), 0)
        b.matrix = convert.rest_of(world[i])
        if bone.parent != i:
            b.parent = bones[bone.parent]
        b['br3_index'], b['br3_number'] = i, bone.name
        bones.append(b)
    bpy.ops.object.mode_set(mode='OBJECT')
    owner.show_in_front = True
    owner.data.display_type = 'STICK'
    for b in owner.pose.bones:
        b.rotation_mode = 'QUATERNION'


def triangles_of(model):
    """part, kind of drawing, settings, three corners"""
    state = {}
    for number, part in enumerate(model.parts):
        for group in part.groups:
            if group.kind == ttm.SETTINGS:
                for value, register in group.values:
                    state = {**state, register: value}
                continue
            strip, lit, picture, _ = ttm.KINDS[group.kind]
            c = group.corners
            for i in range(len(c) - 2) if strip else range(0, len(c), 3):
                three = [c[i], c[i + 1], c[i + 2]]
                if strip and i & 1:
                    three = [three[1], three[0], three[2]]
                yield number, lit, picture, state, three


def make_mesh(name, model, pictures, images, triangles, all_materials):
    """all_materials: those that the other parts of this model have made already"""
    matrices = [Matrix(m).transposed() for m in model.matrices()] if model.body else [Matrix()]
    mesh = bpy.data.meshes.new(name)
    points, matrix_of, known, faces, seen, corners = [], [], {}, [], set(), []
    materials, slots, parts, material_of = {}, [], [], []
    for number, lit, picture, state, three in triangles:
        def index(c, extra=None):
            key = (number, c.matrix, c.place, extra)
            if key not in known:
                known[key] = len(points)
                m = matrices[c.matrix] if model.body else Matrix(model.parts[number].matrix).transposed()
                points.append(convert.place((m @ convert.Vector(c.place).to_4d()).to_3d()))
                matrix_of.append(c.matrix)
            return known[key]
        face = [index(c) for c in three]
        if len({p for p in ((c.matrix, c.place) for c in three)}) < 3:
            continue  # only there to join two strips
        if frozenset(face) in seen:  # Blender does not allow the same face twice
            face = [index(c, len(faces)) for c in three]
        seen.add(frozenset(face))
        if lit:  # the same side as its normals
            a, b, c = (points[i] for i in face)
            turn = [matrices[x.matrix].to_3x3() @ convert.Vector(x.normal) for x in three]
            if (b - a).cross(c - a).dot(convert.WORLD @ (turn[0] + turn[1] + turn[2])) < 0:
                face, three = [face[0], face[2], face[1]], [three[0], three[2], three[1]]
        key = (bool(lit), state.get(ttm.TEX0) if picture else None, state.get(ttm.TEX1) if picture else None)
        if key not in materials:
            at = pictures.number_at(key[1] & 0x3FFF) if picture and pictures and key[1] is not None else -1
            label = '%s picture %02d' % (name, at) if picture else name + ' colour'
            if key not in all_materials:
                all_materials[key] = material_for(label, state, lit, picture, pictures, images)
            materials[key] = len(slots)
            slots.append(all_materials[key])
        faces.append(face)
        parts.append(number + 1)
        material_of.append(materials[key])
        size = (1.0, 1.0)
        if picture and slots[materials[key]]['br3_picture'] >= 0:
            w, h = pictures.size(slots[materials[key]]['br3_picture'])
            size = ((1 << (key[1] >> 26 & 15)) / w, (1 << (key[1] >> 30 & 15)) / h)
        for c in three:
            normal = convert.WORLD @ (matrices[c.matrix].to_3x3() @ convert.Vector(c.normal)) if lit else (0, 0, 0)
            corners.append((c.uv and (c.uv[0] * size[0], 1 - c.uv[1] * size[1]) or (0, 0), normal, c.colour))
    mesh.from_pydata(points, [], faces)
    for m in slots:
        mesh.materials.append(m)
    mesh.polygons.foreach_set('material_index', material_of)
    mesh.attributes.new(PART, 'INT', 'FACE').data.foreach_set('value', parts)
    uv = mesh.uv_layers.new(name='UVMap')  # Blender's own name, so that joined objects keep theirs
    uv.data.foreach_set('uv', np.array([c[0] for c in corners], np.float32).ravel())
    colour = mesh.color_attributes.new(COLOUR, 'BYTE_COLOR', 'CORNER')
    colour.data.foreach_set('color_srgb', (np.array([c[2] for c in corners], np.float32) / 255).ravel())
    lit_faces = [any(corners[3 * i][1]) for i in range(len(faces))]
    mesh.polygons.foreach_set('use_smooth', lit_faces)
    if not all(lit_faces):  # nothing in the file says where these look to, so at least neighbours should agree
        b = bmesh.new()
        b.from_mesh(mesh)
        b.faces.ensure_lookup_table()
        bmesh.ops.recalc_face_normals(b, faces=[f for f, lit in zip(b.faces, lit_faces) if not lit])
        b.to_mesh(mesh)
        b.free()
    if any(any(c[1]) for c in corners):
        mesh.normals_split_custom_set([tuple(c[1]) for c in corners])
    mesh.update()
    return mesh, matrix_of


# ---- motions ----
def numbers_of(text, motions):
    """'all' or '0, 23-30'"""
    if text.strip().lower() in ('', 'all'):
        return motions.numbers()
    out = []
    for one in text.replace(';', ',').split(','):
        a, _, b = one.strip().partition('-')
        out += range(int(a), int(b or a) + 1)
    return [n for n in out if motions.has(n)]


def load_motions(context, owner, path, text):
    path = Path(path)
    motions = mot.Motions(path.read_bytes())
    model = ttm.read(Path(owner['br3_model']).read_bytes())
    bone_parts.sort_out(owner, model)
    names = list(model.names)
    bones = {b['br3_index']: b.name for b in owner.data.bones}
    for b in owner.data.bones:  # new ones are not in the original
        if b['br3_index'] >= len(model.bones):
            names += [-1] * (b['br3_number'] + 1 - len(names))
            names[b['br3_number']] = b['br3_index']
    actions = []
    for number in numbers_of(text, motions):
        action = bpy.data.actions.new('%s %s %03d' % (path.parent.name, path.stem, number))
        action['br3_file'], action['br3_number'] = str(path), number
        action.use_fake_user = True
        fill_action(action, motions.get(number), names, bones)
        actions.append(action)
    if actions:
        show_motion(context, owner, actions[0])
    return actions


def show_motion(context, owner, action):
    """Puts it on the model, from its first to its last picture. Its keys show in the timeline."""
    owner.animation_data_create()
    owner.animation_data.action = action
    slots = [s for s in action.slots if s.target_id_type in ('OBJECT', 'UNSPECIFIED')]
    if slots:
        owner.animation_data.action_slot = slots[0]
    scene = context.scene
    scene.render.fps, scene.render.fps_base = 60, 1.0
    scene.frame_start, scene.frame_end = 1, max(1, round(action.frame_range[1]))
    scene.frame_set(1)
    for o in context.selected_objects:
        o.select_set(False)
    owner.select_set(True)
    context.view_layer.objects.active = owner
    for bone in owner.pose.bones:  # the timeline only shows what is selected
        (bone if hasattr(bone, 'select') else bone.bone).select = True


def fill_action(action, motion, names, bones):
    slot = action.slots.new(id_type='OBJECT', name='Motion')
    strip = action.layers.new('Motion').strips.new(type='KEYFRAME')
    bag = strip.channelbag(slot, ensure=True)
    for track in motion.tracks:
        index = names[track.bone] if 0 <= track.bone < len(names) else -1
        if track.what == mot.TIMES or index not in bones or not track.times:
            continue
        base = 'pose.bones["%s"].' % bones[index]
        frames = [t * 60 for t in track.times]
        if track.what == mot.DIRECTION:
            keys = turning_keys(track)
            curves(bag, base + 'rotation_quaternion', bones[index], keys)
        elif track.what == mot.PLACE:
            curves(bag, base + 'location', bones[index], [(f, convert.move_to(v)) for f, v in zip(frames, track.values)])
        else:
            curves(bag, base + 'scale', bones[index], [(f, v[:3]) for f, v in zip(frames, track.values)])


def turning_keys(track):
    """The game goes straight from one direction and roll to the next. Where Blender's way would differ, there are keys in between."""
    keys, last = [], None

    def add(time):
        nonlocal last
        q = convert.turn_to(mot.turn_from(mot.value_at(track, time)))
        if last is not None and q.dot(last) < 0:
            q.negate()
        last = q
        keys.append((time * 60, q))
    for a, b in zip(track.times, track.times[1:]):
        add(a)
        def real(f):
            return convert.turn_to(mot.turn_from(mot.value_at(track, a + (b - a) * f)))
        one, two = real(0), real(1)
        if one.dot(two) < 0:
            two.negate()
        if abs(mot.value_at(track, b)[3] - mot.value_at(track, a)[3]) > 170 or any(
                abs((one * (1 - f) + two * f).normalized().dot(real(f))) < 0.99999 for f in (0.2, 0.5, 0.8)):  # half a degree
            first, end = round(a * 60) + 1, round(b * 60)
            for f in range(first, end):
                add(f / 60)
    add(track.times[-1])
    return keys


def curves(bag, path, group, keys):
    for k in range(len(keys[0][1])):
        curve = bag.fcurves.new(path, index=k, group_name=group)
        curve.keyframe_points.add(len(keys))
        curve.keyframe_points.foreach_set('co', [x for f, v in keys for x in (f, v[k])])
        curve.keyframe_points.foreach_set('interpolation', [1] * len(keys))  # straight
        curve.update()
