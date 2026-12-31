"""Run with background Blender on the existing Bavaria_Sport.blend after the exterior cook."""
import bpy
import numpy as np
from pathlib import Path
assert bpy.app.background
root=Path(bpy.data.filepath).parent
tex=root/'textures'
# Pack the existing alpha masks with black surrounds. The native alpha-emissive
# path uses RGB for the face and alpha as light strength.
atlas=np.zeros((1024,1024,4),dtype=np.float32)
colors=[(.025,1,.18),(.04,.27,1),(.05,1,.41),(.02,1,.14),(1,.02,.01),
        (1,.02,.01),(.02,1,.14),(1,.015,.008),(1,.42,.005),(1,.42,.005)]
files='Low_Beam High_Beam Fog_Light Turn_indicator Hazard_Warning Seatbelt Turn_indicator Parking_Brake Fuel_Low Check_Engine'.split()
bindings=[]
for i,key in enumerate(files):
    o=bpy.data.objects['Dashboard_Icon_#'+str(i+1)]
    m=o.data
    assert len(m.vertices)==4 and len(m.materials)==1
    a=bpy.data.images.load(str(tex/(key+'_Icon.png')),check_existing=False)
    a.scale(244,244)
    mask=np.array(a.pixels[:],dtype=np.float32).reshape((244,244,4))[:,:,3]
    assert mask.max()>.9 and mask.min()<.1
    x,y=i%4*256+6,i//4*256+6
    atlas[y:y+244,x:x+244,:3]=mask[:,:,None]*colors[i]
    atlas[y:y+244,x:x+244,3]=mask
    for l,uv in zip(m.loops,m.uv_layers.active.data):
        v=o.matrix_world@m.vertices[l.vertex_index].co
        right=v.y<o.matrix_world.translation.y
        if i==6:right=not right
        uv.uv=((x+244*right)/1024,(y+244*(v.z>o.matrix_world.translation.z))/1024)
    bindings.append(m.materials[0])
    bpy.data.images.remove(a)
def bind(name,pixels,materials):
    im=bpy.data.images.new(name,width=len(pixels),height=len(pixels),alpha=True)
    im.alpha_mode='CHANNEL_PACKED'
    im.pixels.foreach_set(pixels.ravel())
    im.filepath_raw='//textures/'+name+'.png'
    im.file_format='PNG'
    im.save()
    for mat in materials:
        mat.use_nodes=True
        tree=mat.node_tree
        tree.nodes.clear()
        src=tree.nodes.new('ShaderNodeTexImage')
        src.image=im
        bs=tree.nodes.new('ShaderNodeBsdfPrincipled')
        bs.inputs['Roughness'].default_value=.75
        tree.links.new(src.outputs['Color'],bs.inputs['Base Color'])
        tree.links.new(bs.outputs[0],tree.nodes.new('ShaderNodeOutputMaterial').inputs[0])
bind('ClusterSymbols',atlas,bindings)
bind('ClusterRed',np.tile(np.array([.86,.012,.005,.93],dtype=np.float32),(8,8,1)),[bpy.data.materials['Needle_Color_#1']])
bpy.ops.export_scene.fbx(filepath=str(root/'Bavaria_Sport.fbx'),use_visible=True,global_scale=.01,
    axis_forward='-Y',axis_up='Z',add_leaf_bones=False,bake_anim=False,
    object_types={'EMPTY','MESH'},use_mesh_modifiers=True,mesh_smooth_type='OFF',path_mode='RELATIVE')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Bavaria_Sport.blend'))
