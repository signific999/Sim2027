"""Export only the detached P-38 wheel from the original aircraft blend."""
from pathlib import Path
from math import radians
import bpy
from mathutils import Matrix

source=Path(bpy.data.filepath)
if not bpy.app.background or source.name!='p-38-1.blend':
    raise RuntimeError('Run Blender --background vehicles/P38/p-38-1.blend --python tools/vehicles/p38/wheel.py')

wheel=bpy.data.objects['P38Wheel']
# Blender uses a Y axle. The legacy aircraft importer expects an X axle,
# rotates -90 degrees about Z and then scales diameter and width independently.
if not wheel.dimensions.y < min(wheel.dimensions.x,wheel.dimensions.z):
    raise ValueError('Expected a Y-axis wheel in the source blend')
bpy.ops.object.select_all(action='DESELECT')
wheel.hide_set(False)
wheel.select_set(True)
wheel.data=wheel.data.copy()
wheel.data.transform(Matrix.Rotation(radians(90),4,'Z') @ wheel.matrix_world)
wheel.matrix_world=Matrix.Identity(4)
wheel.data.update()
bpy.context.view_layer.update()
assert wheel.dimensions.x < min(wheel.dimensions.y,wheel.dimensions.z)
bpy.ops.export_scene.fbx(filepath=str(source.with_name('P38Wheel.fbx')),use_selection=True,
                         apply_unit_scale=False,apply_scale_options='FBX_SCALE_UNITS',
                         bake_anim=False,add_leaf_bones=False,path_mode='RELATIVE')
