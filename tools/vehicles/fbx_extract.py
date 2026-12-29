"""Run in Blender 3.4 background mode via import_vehicle.py."""
import bpy
import json
import sys
import numpy as np
from pathlib import Path
from io_scene_fbx import import_fbx

folder, stage = map(Path, sys.argv[sys.argv.index("--")+1:])
assets = json.loads((stage/"assets.json").read_text())
# Keep source geometry in raw units. Disable the importer's cm conversion,
# regardless of the scale metadata that the exporting DCC chose to write.
original = import_fbx.elem_props_get_number
def raw_units(props, key, *args, **kwargs):
    if key in (b'UnitScaleFactor', b'OriginalUnitScaleFactor'):
        return 100.
    return original(props, key, *args, **kwargs)
import_fbx.elem_props_get_number = raw_units

for index, name in enumerate(assets):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    path = folder/name
    bpy.ops.import_scene.fbx(filepath=str(path.resolve()), use_image_search=False, use_anim=False)
    bpy.context.view_layer.update()
    objects = []
    materials = []
    for mat in bpy.data.materials:
        images = [n.image for n in mat.node_tree.nodes if n.type=='TEX_IMAGE' and n.image] if mat.use_nodes else []
        materials.append(dict(name=mat.name, color=list(mat.diffuse_color),
                              image=bpy.path.basename(images[0].filepath) if images else ""))
    def depth(o):
        return 0 if not o.parent else 1+depth(o.parent)
    with (stage/f"{index}.bin").open("wb") as out:
        for o in sorted(bpy.context.scene.objects,key=depth):
            m = o.matrix_world
            node = dict(name=o.name,parent=o.parent.name if o.parent else "",
                        matrix=[list(row) for row in m],start=out.tell()//36,count=0)
            objects.append(node)
            if o.type!='MESH' or not o.data.polygons: continue
            mesh=o.data.copy()
            mesh.transform(m)
            mesh.calc_loop_triangles()
            mesh.calc_normals_split()
            uv=mesh.uv_layers.active
            indices=np.array([bpy.data.materials.find(mat.name) if mat else -1 for mat in mesh.materials] or [-1])
            def array(items,key,n,dtype=np.float32):
                a=np.empty(len(items)*n,dtype=dtype)
                items.foreach_get(key,a)
                return a.reshape(-1,n)
            tri=mesh.loop_triangles
            loops=array(tri,'loops',3,np.int32).reshape(-1)
            ids=array(tri,'vertices',3,np.int32).reshape(-1)
            data=np.zeros((len(ids),9),dtype=np.float32)
            data[:,:3]=array(mesh.vertices,'co',3)[ids]
            data[:,3:6]=array(mesh.loops,'normal',3)[loops]
            if uv: data[:,6:8]=array(uv.data,'uv',2)[loops]
            data[:,8]=indices[array(tri,'material_index',1,np.int32).reshape(-1)].repeat(3)
            data.tofile(out)
            node.update(count=len(data),bounds=[data[:,:3].min(0).tolist(),data[:,:3].max(0).tolist()])
            bpy.data.meshes.remove(mesh)
    (stage/f"{index}.json").write_text(json.dumps([objects,materials]))
    print("Extracted",name,len(objects),"nodes")
