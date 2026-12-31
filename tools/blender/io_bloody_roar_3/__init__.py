"""Bloody Roar 3 for Blender: models, pictures and motions, in and out."""
import struct
from pathlib import Path

import bpy
from bpy.props import BoolProperty, CollectionProperty, EnumProperty, IntProperty, StringProperty
from bpy_extras.io_utils import ExportHelper, ImportHelper

from . import convert, load, mot, save


def tell(operator, lines):
    for line in lines:
        operator.report({'INFO'}, line)


class Safe:
    """Shows what went wrong instead of a page of code."""

    def execute(self, context):
        try:
            if context.object and context.object.mode != 'OBJECT':
                bpy.ops.object.mode_set(mode='OBJECT')
            return self.work(context) or {'FINISHED'}
        except (save.Problem, ValueError, OSError) as e:
            self.report({'ERROR'}, str(e))
            return {'CANCELLED'}

    def owner(self, context):
        owner = convert.armature_of(context)
        if not owner:
            raise save.Problem('Click on the model first')
        return owner


class BR3_OT_import_model(Safe, bpy.types.Operator, ImportHelper):
    """Fighters, weapons, stages and effects. The pictures come along. Choose more than one file for a whole stage"""
    bl_idname, bl_label, bl_options = 'import_scene.br3_ttm', 'Import model', {'UNDO'}
    filter_glob: StringProperty(default='*.ttm;*.TTM', options={'HIDDEN'})
    files: CollectionProperty(type=bpy.types.OperatorFileListElement, options={'HIDDEN', 'SKIP_SAVE'})
    directory: StringProperty(subtype='DIR_PATH', options={'HIDDEN', 'SKIP_SAVE'})
    separate: BoolProperty(name='Separate parts', default=True, description='Every part of the game becomes an object of its own. Off: all in one mesh. The export takes both')

    def work(self, context):
        paths = [Path(self.directory) / f.name for f in self.files if f.name] if self.directory else []
        paths = paths or [Path(self.filepath)]
        for path in paths:
            try:
                owner, things = load.load_model(context, path, self.separate)
            except (ValueError, OSError, struct.error) as e:
                if len(paths) == 1:
                    raise ValueError(str(e))
                self.report({'WARNING'}, '%s was left out: %s' % (path.name, e))
                continue
            tell(self, ['%s: %d triangles, %d objects' % (owner.name, sum(len(t.data.polygons) for t in things), len(things))])
        for area in context.screen.areas if context.screen else []:
            if area.type == 'VIEW_3D' and area.spaces.active.shading.color_type == 'MATERIAL':
                area.spaces.active.shading.color_type = 'TEXTURE'  # pictures in the Solid view too


class BR3_OT_import_motions(Safe, bpy.types.Operator, ImportHelper):
    """Every motion becomes an action. Click on the fighter first"""
    bl_idname, bl_label, bl_options = 'import_scene.br3_mot', 'Import motions', {'UNDO'}
    filter_glob: StringProperty(default='*.mot;*.MOT', options={'HIDDEN'})
    numbers: StringProperty(name='Numbers', default='all', description='all, or numbers like 0, 23-30')

    def work(self, context):
        owner = self.owner(context)
        if owner.type != 'ARMATURE':
            raise save.Problem('This model has no bones')
        actions = load.load_motions(context, owner, self.filepath, self.numbers)
        if not actions:
            raise save.Problem('There is no motion with this number')
        tell(self, ['%d motions. Choose one in the tab BR3' % len(actions)])


def motions_of(owner):
    """The actions that belong to this model: those that move one of its bones."""
    bones = {b.name for b in owner.data.bones} if owner and owner.type == 'ARMATURE' else set()
    folder = Path(owner['br3_model']).parent.name if bones else ''
    return sorted((a for a in bpy.data.actions if 'br3_file' in a and Path(a['br3_file']).parent.name in (folder, 'cmn')), key=lambda a: a.name) if bones else []


_choices = []  # Blender needs the texts to stay somewhere


def choices(self, context):
    _choices[:] = [(a.name, a.name, '') for a in motions_of(convert.armature_of(context))]
    return _choices


class BR3_OT_choose_motion(Safe, bpy.types.Operator):
    """Shows one of the imported motions on the model"""
    bl_idname, bl_label, bl_options, bl_property = 'br3.choose_motion', 'Choose a motion', {'UNDO'}, 'motion'
    motion: EnumProperty(name='Motion', items=choices)

    def invoke(self, context, event):
        context.window_manager.invoke_search_popup(self)
        return {'RUNNING_MODAL'}

    def work(self, context):
        load.show_motion(context, self.owner(context), bpy.data.actions[self.motion])


class BR3_OT_next_motion(Safe, bpy.types.Operator):
    """Goes to the next or the last motion of the model"""
    bl_idname, bl_label, bl_options = 'br3.next_motion', 'Next motion', {'UNDO'}
    step: IntProperty(default=1, options={'HIDDEN'})

    def work(self, context):
        owner = self.owner(context)
        all_of_them = motions_of(owner)
        if not all_of_them:
            raise save.Problem('Import motions first')
        now = owner.animation_data.action if owner.animation_data else None
        at = all_of_them.index(now) + self.step if now in all_of_them else 0
        load.show_motion(context, owner, all_of_them[at % len(all_of_them)])


class BR3_OT_export_model(Safe, bpy.types.Operator, ExportHelper):
    """Writes the model, and its pictures if they have changed"""
    bl_idname, bl_label = 'export_scene.br3_ttm', 'Export model'
    filename_ext = '.ttm'
    filter_glob: StringProperty(default='*.ttm', options={'HIDDEN'})

    def work(self, context):
        tell(self, save.save_model(context, self.owner(context), Path(self.filepath)))


class BR3_OT_model_to_mod(Safe, bpy.types.Operator):
    """Writes the model into the folder of your mod, with the right name"""
    bl_idname, bl_label = 'br3.model_to_mod', 'Model into the mod'

    def work(self, context):
        owner = self.owner(context)
        tell(self, save.save_model(context, owner, save.mod_place(context.scene.br3_mod, owner['br3_model'])))


class BR3_OT_motion_to_mod(Safe, bpy.types.Operator):
    """Writes the action of now into the motion file of your mod"""
    bl_idname, bl_label = 'br3.motion_to_mod', 'Motion into the mod'
    number: IntProperty(name='Number', min=0, description='Which motion of the file it replaces')

    def invoke(self, context, event):
        owner = convert.armature_of(context)
        action = owner.animation_data.action if owner and owner.animation_data else None
        self.number = action.get('br3_number', 0) if action else 0
        return context.window_manager.invoke_props_dialog(self)

    def work(self, context):
        owner = self.owner(context)
        action = owner.animation_data.action if owner.animation_data else None
        if not action:
            raise save.Problem('This model has no action')
        source = action.get('br3_file') or str(Path(owner['br3_model']).with_name('0000.mot'))
        if not Path(source).exists():
            raise save.Problem('The original file %s is not there any more. The export needs it' % source)
        out = save.mod_place(context.scene.br3_mod, source)
        base = out if out.exists() else Path(source)  # motions from before stay
        tell(self, save.save_motion(owner, action, self.number, out, base))


class BR3_OT_new_motion(Safe, bpy.types.Operator):
    """Writes the action of now into motions.mot of your mod, next to the game's motions. The mod starts it with play_motion"""
    bl_idname, bl_label = 'br3.new_motion', 'As a new motion'
    number: IntProperty(name='Number', min=0, max=9999, description='Your own number for it, for play_motion')

    def invoke(self, context, event):
        try:
            file = save.own_file(save.mod_folder(context.scene.br3_mod))
            numbers = mot.Motions(file.read_bytes()).numbers() if file.exists() else []
        except (save.Problem, ValueError, OSError) as e:
            self.report({'ERROR'}, str(e))
            return {'CANCELLED'}
        owner = convert.armature_of(context)
        action = owner.animation_data.action if owner and owner.animation_data else None
        self.number = action.get('br3_own_number', max(numbers, default=-1) + 1) if action else 0
        return context.window_manager.invoke_props_dialog(self)

    def work(self, context):
        owner = self.owner(context)
        action = owner.animation_data.action if owner.animation_data else None
        if not action:
            raise save.Problem('This model has no action')
        out = save.own_file(save.mod_folder(context.scene.br3_mod))
        tell(self, save.save_motion(owner, action, self.number, out, out if out.exists() else None))
        action['br3_own_number'] = self.number


class BR3_PT_panel(bpy.types.Panel):
    bl_label, bl_idname, bl_space_type, bl_region_type, bl_category = 'Bloody Roar 3', 'BR3_PT_panel', 'VIEW_3D', 'UI', 'BR3'

    def draw(self, context):
        layout = self.layout
        owner = convert.armature_of(context)
        layout.label(text=owner.name if owner else 'No model', icon='ARMATURE_DATA')
        layout.operator(BR3_OT_import_model.bl_idname, icon='IMPORT')
        row = layout.row()
        row.enabled = bool(owner)
        row.operator(BR3_OT_import_motions.bl_idname, icon='ACTION')
        if motions_of(owner):
            now = owner.animation_data.action if owner.animation_data else None
            row = layout.row(align=True)
            row.operator(BR3_OT_next_motion.bl_idname, text='', icon='TRIA_LEFT').step = -1
            row.operator(BR3_OT_choose_motion.bl_idname, text=now.name if now else 'Choose a motion')
            row.operator(BR3_OT_next_motion.bl_idname, text='', icon='TRIA_RIGHT').step = 1
            layout.operator('screen.animation_play', text='Stop' if context.screen.is_animation_playing else 'Play', icon='PAUSE' if context.screen.is_animation_playing else 'PLAY')
        layout.separator()
        layout.prop(context.scene, 'br3_mod')
        column = layout.column()
        column.enabled = bool(owner and context.scene.br3_mod)
        column.operator(BR3_OT_model_to_mod.bl_idname, icon='EXPORT')
        column.operator(BR3_OT_motion_to_mod.bl_idname, icon='EXPORT')
        column.operator(BR3_OT_new_motion.bl_idname, icon='ADD')


class BR3_MT_import(bpy.types.Menu):
    bl_label = 'Bloody Roar 3'

    def draw(self, context):
        self.layout.operator_context = 'INVOKE_DEFAULT'
        self.layout.operator(BR3_OT_import_model.bl_idname, text='Model or stage (.ttm)')
        self.layout.operator(BR3_OT_import_motions.bl_idname, text='Motions (.mot)')


class BR3_MT_export(bpy.types.Menu):
    bl_label = 'Bloody Roar 3'

    def draw(self, context):
        self.layout.operator_context = 'INVOKE_DEFAULT'
        self.layout.operator(BR3_OT_export_model.bl_idname, text='Model or stage (.ttm)')


CLASSES = (BR3_OT_import_model, BR3_OT_import_motions, BR3_OT_choose_motion, BR3_OT_next_motion, BR3_MT_import, BR3_MT_export, BR3_OT_export_model, BR3_OT_model_to_mod, BR3_OT_motion_to_mod, BR3_OT_new_motion, BR3_PT_panel)


def import_menu(self, context):
    self.layout.menu(BR3_MT_import.__name__)


def export_menu(self, context):
    self.layout.menu(BR3_MT_export.__name__)


def register():
    for c in CLASSES:
        bpy.utils.register_class(c)
    bpy.types.Scene.br3_mod = StringProperty(name='Mod', subtype='DIR_PATH', description='Folder of your mod, for example mods/my_fighter')
    bpy.types.TOPBAR_MT_file_import.append(import_menu)
    bpy.types.TOPBAR_MT_file_export.append(export_menu)


def unregister():
    bpy.types.TOPBAR_MT_file_import.remove(import_menu)
    bpy.types.TOPBAR_MT_file_export.remove(export_menu)
    del bpy.types.Scene.br3_mod
    for c in reversed(CLASSES):
        bpy.utils.unregister_class(c)
