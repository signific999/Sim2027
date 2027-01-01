"""Bake the CC0 Poly Haven Island Tree 01 scan in a disposable Blender batch process."""
from pathlib import Path
import bpy
from mathutils import Vector

if not bpy.app.background:
    raise RuntimeError("Run in a fresh Blender background process only")
folder = Path("build/plant-maps").resolve()
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(folder / "island_tree_01_1k.gltf"))
scene = bpy.context.scene
mesh = next(o for o in scene.objects if o.type == "MESH")
leaf = mesh.data.materials[1].node_tree
mask = leaf.nodes.new("ShaderNodeTexImage")
mask.image = bpy.data.images.load(str(folder / "leaf_alpha.png"))
mask.image.colorspace_settings.name = "Non-Color"
bsdf = next(n for n in leaf.nodes if n.type == "BSDF_PRINCIPLED")
leaf.links.new(mask.outputs[0], bsdf.inputs["Alpha"])
bounds = [mesh.matrix_world @ Vector(p) for p in mesh.bound_box]
center = sum(bounds, Vector()) / 8
bpy.ops.object.camera_add(location=center + Vector((0, -100, 0)))
camera = scene.camera = bpy.context.object
camera.rotation_euler = (center - camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.clip_end = 500
camera.data.type = "ORTHO"
camera.data.ortho_scale = max(mesh.dimensions) * 1.05
world = scene.world = bpy.data.worlds.new("Skylight")
world.color = (.68, .68, .68)
bpy.ops.object.light_add(type="SUN", rotation=(.7, -.45, 0))
bpy.context.object.data.energy = 1.9
scene.render.engine = "CYCLES"
scene.cycles.samples = 10
scene.view_settings.exposure = 2.7
scene.cycles.max_bounces = 1
scene.cycles.transparent_max_bounces = 24
scene.cycles.use_denoising = False
scene.render.resolution_x = scene.render.resolution_y = 768
scene.render.resolution_percentage = 100
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.render.filepath = str(folder / "broadleaf.png")
bpy.ops.render.render(write_still=True)
