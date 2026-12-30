"""Bind the common P-38 exterior and pack the denser nose UVs before FBX export."""
import bpy
from pathlib import Path


def image(filename, data=False):
    path = Path(bpy.data.filepath).parent / filename
    im = bpy.data.images.load(str(path), check_existing=True)
    im.filepath = '//' + str(filename).replace('\\','/')
    if data:
        im.colorspace_settings.name = 'Non-Color'
    return im


def setup(scene):
    mats = {}
    for obj in scene.objects:
        if obj.type != 'MESH' or not obj.name.startswith('p38') or not obj.visible_get():
            continue
        for slot in {p.material_index for p in obj.data.polygons}:
            mat = obj.data.materials[slot]
            if not mat or not mat.node_tree:
                continue
            if any(n.type == 'TEX_IMAGE' and n.image and n.image.name == 'texture.png'
                   for n in mat.node_tree.nodes):
                mats[mat] = 'texture'
    pod = scene.objects['p38fuselage'].data
    assert len(pod.materials) == 1 and pod.materials[0] in mats
    nose = pod.materials[0].copy()
    nose.name = 'P38.Nose'
    pod.materials.append(nose)
    mats[nose] = 'Nose'
    # Use whole faces. No additional geometry, changed pivots or decal z-fighting.
    uv = pod.uv_layers.active.data
    count = [0, 0]
    for face in pod.polygons:
        coords = [(uv[i].uv.x*1024, (1-uv[i].uv.y)*1024) for i in face.loop_indices]
        side = int(coords[0][0] > 512)
        if max(1024-x if side else x for x,y in coords) >= 251:
            continue
        face.material_index = len(pod.materials)-1
        count[side] += len(coords)-2
        for i,(x,y) in zip(face.loop_indices, coords):
            assert 0 < x-side*768 < 256 and 0 < y < 160
            uv[i].uv = ((x-side*768)/256, 1-(y+160*side)/320)
    assert count == [639,637], count
    print('Exterior paint materials',len(mats),'forward triangles',count)
    for mat,stem in mats.items():
        tree = mat.node_tree
        shader = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
        tex = next(n for n in tree.nodes if n.type == 'TEX_IMAGE' and n.image and n.image.name == 'texture.png')
        tex.label = 'Livery'
        if mat == nose:
            tex.image = image('textures/Nose.png')
        normal = tree.nodes.new('ShaderNodeNormalMap')
        normal.location = (-470,-340)
        texture = tree.nodes.new('ShaderNodeTexImage')
        texture.location = (-810,-340)
        texture.image = image('textures/' + ('Nose' if mat == nose else 'Airframe') + '_normal.png',True)
        tree.links.new(texture.outputs[0], normal.inputs['Color'])
        tree.links.new(normal.outputs[0], shader.inputs['Normal'])
    return mats


def preview(mats, name):
    # Set up the selected livery after export. The simulator uses the original
    # base names and its own independent per-livery companion resolution.
    for mat,stem in mats.items():
        tree = mat.node_tree
        bs = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
        base = next(n for n in tree.nodes if n.type == 'TEX_IMAGE' and n.label == 'Livery')
        base.image = image(f'liveries/{name}/{stem}.png')
        orm = tree.nodes.new('ShaderNodeTexImage')
        orm.label = 'Paint finish'
        orm.location = (-810,40)
        orm.image = image(f'liveries/{name}/{stem}_orm.png',True)
        sep = tree.nodes.new('ShaderNodeSeparateColor')
        sep.location = (-475,40)
        tree.links.new(orm.outputs[0],sep.inputs[0])
        tree.links.new(sep.outputs[1],bs.inputs['Roughness'])
        tree.links.new(sep.outputs[2],bs.inputs['Metallic'])
        tree.nodes.active = base
