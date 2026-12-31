"""Refresh the two existing F-16 authoring files after f16_interior.py, preserving all other objects."""
from pathlib import Path
import sys
import bpy
from mathutils import Matrix
sys.path.insert(0,str(Path(__file__).resolve().parent))
import f16_gauges as g
assert bpy.app.background
bpy.context.preferences.filepaths.save_version=0
review=str(g.work/'F16-Review.blend')
bpy.ops.wm.open_mainfile(filepath=review,load_ui=False)
world={o.name:o.matrix_world.copy() for o in bpy.context.scene.objects}
for file in ('f-16-resaved6.blend','F16-CockpitDetail.blend'):
    bpy.ops.wm.open_mainfile(filepath=str(g.folder/file),load_ui=False)
    collection=bpy.context.scene.objects
    main=file.startswith('f-16-')
    if main:
        names={n:n for n in [*g.mounts,*g.caps,'rwrbkg']}
    else:
        names={'AltCover':'altimetermount lens','ASICover':'asiASI_mount lens'}
    originals={name:collection[name] for name in names}
    with bpy.data.libraries.load(review,link=False) as (source,target):
        target.objects=list(names.values())
    bpy.context.view_layer.update()
    for (name,obj),donor in zip(originals.items(),target.objects,strict=True):
        assert donor is not None,name
        mesh=donor.data.copy()
        if main:
            # Authoring FBX unit scale is 1 m. The simulator definition uses 0.999037 m.
            m=Matrix.Scale(1/(3.2776804*.3048),4)
            matrix=obj.matrix_world.inverted()@m@world[names[name]]
        else:
            matrix=obj.matrix_world.inverted()@world[names[name]]
        mesh.transform(matrix)
        old=[obj.matrix_world@v.co for v in obj.data.vertices]
        new=[obj.matrix_world@v.co for v in mesh.vertices]
        def centre(points):
            return sum(points,points[0]*0)/len(points)
        error=(centre(new)-centre(old)).length
        print('Centre discrepancy',name,round(error*1000,2))
        assert error<.018,name
        obj.data=mesh
    for donor in target.objects:
        bpy.data.objects.remove(donor,do_unlink=True)
    if not main:
        for o in list(collection):
            if o.name.startswith(('ASIRim','AltRim')):
                bpy.data.objects.remove(o,do_unlink=True)
    if '--write' in sys.argv:
        bpy.ops.wm.save_as_mainfile(filepath=str(g.folder/file))
