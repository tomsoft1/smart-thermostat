"""Render exported STL: Blender --background --python render.py"""
from pathlib import Path
import bpy
from mathutils import Vector
root=Path(__file__).parent
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.ops.wm.stl_import(filepath=str(root/'support-arriere-m3.stl'));body=bpy.context.object;body.name='Platine arrière — trois fixations M3'
scene=bpy.context.scene;scene.unit_settings.system='METRIC';scene.unit_settings.scale_length=.001;scene.unit_settings.length_unit='MILLIMETERS'
mat=bpy.data.materials.new('Support bleu');mat.use_nodes=True;mat.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value=(.025,.22,.48,1);mat.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value=.38;body.data.materials.append(mat)
for loc,power,size in [((50,-50,120),160000,90),((-70,30,80),110000,70)]:
 bpy.ops.object.light_add(type='AREA',location=loc);l=bpy.context.object;l.data.energy=power;l.data.shape='DISK';l.data.size=size;l.rotation_euler=(Vector((0,0,4))-l.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(100,-125,145));c=bpy.context.object;c.rotation_euler=(Vector((0,0,5))-c.location).to_track_quat('-Z','Y').to_euler();c.data.type='ORTHO';c.data.ortho_scale=145;scene.camera=c
scene.world.color=(.7,.7,.7);scene.render.engine='CYCLES';scene.cycles.samples=24;scene.cycles.device='CPU';scene.render.resolution_x=1200;scene.render.resolution_y=1000;scene.render.resolution_percentage=100;scene.view_settings.view_transform='AgX';scene.render.image_settings.file_format='PNG';scene.render.filepath=str(root/'apercu-support.png')
bpy.ops.object.select_all(action='DESELECT');body.select_set(True);bpy.context.view_layer.objects.active=body;bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(root/'support-mural.blend'));bpy.ops.render.render(write_still=True)
