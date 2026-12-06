"""Blender: --background --python generate.py -- --base-diameter 79 --out DIR.
Dimensions in mm. 79 is a PROVISIONAL overall device envelope, not a measured base.
Only clamp a cylindrical FIXED enclosed base, never the rotating/pressable ring.
"""
import argparse, math, sys
from pathlib import Path
import bpy, bmesh
from mathutils import Vector
p=argparse.ArgumentParser();p.add_argument('--base-diameter',type=float,default=79);p.add_argument('--clearance',type=float,default=.6);p.add_argument('--grip-height',type=float,default=8);p.add_argument('--out',default=str(Path(__file__).parent));a=p.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
assert 45<=a.base_diameter<=120 and .2<=a.clearance<=2 and 5<=a.grip_height<=16
out=Path(a.out).resolve();out.mkdir(parents=True,exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
scene=bpy.context.scene;scene.unit_settings.system='METRIC';scene.unit_settings.scale_length=.001;scene.unit_settings.length_unit='MILLIMETERS'
r=(a.base_diameter+a.clearance)/2;wall=4;floor=4;h=a.grip_height;ear=r+12

def cyl(name,rad,depth,loc,axis=None,verts=128):
 bpy.ops.mesh.primitive_cylinder_add(vertices=verts,radius=rad,depth=depth,location=loc);o=bpy.context.object;o.name=name
 if axis:o.rotation_euler=Vector((0,0,1)).rotation_difference(Vector(axis)).to_euler()
 return o

def box(name,dimensions,loc):
 bpy.ops.mesh.primitive_cube_add(size=1,location=loc);o=bpy.context.object;o.name=name;o.dimensions=dimensions;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);return o

def boolean(o,cutter,kind='DIFFERENCE'):
 bpy.context.view_layer.objects.active=o;m=o.modifiers.new(kind,'BOOLEAN');m.operation=kind;m.solver='EXACT';m.object=cutter;bpy.ops.object.modifier_apply(modifier=m.name);bpy.data.objects.remove(cutter,do_unlink=True)

def check_export(o,name):
 bm=bmesh.new();bm.from_mesh(o.data);bad=sum(not e.is_manifold for e in bm.edges);volume=bm.calc_volume(signed=False);bm.free()
 assert bad==0 and volume>0,(name,bad,volume)
 bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
 bpy.ops.wm.stl_export(filepath=str(out/name),export_selected_objects=True,apply_modifiers=True)
 print('MESH_OK',name,'non_manifold_edges=',bad,'volume_mm3=',round(volume,1),flush=True)

body=cyl('Support mural — base fixe uniquement',r+wall,floor+h,(0,0,(floor+h)/2))
boolean(body,cyl('Cavite base',r,h+2,(0,0,floor+(h+2)/2)))
boolean(body,cyl('Ouverture arriere ventilation',r-9,floor+2,(0,0,floor/2)))
for side in [-1,1]:
 boolean(body,box('Liaison oreille',(18,16,floor),(side*(r+3),0,floor/2)),'UNION')
 boolean(body,cyl('Oreille vis murale',8,floor,(side*ear,0,floor/2)),'UNION')
 boolean(body,cyl('Passage vis murale',2.25,floor+2,(side*ear,0,floor/2)))
 bpy.ops.mesh.primitive_cone_add(vertices=64,radius1=2.25,radius2=4.5,depth=2.25,location=(side*ear,0,floor-1.125+.01));boolean(body,bpy.context.object)
# Cable notch at six o'clock, on the full depth; wall fasteners are at 3/9.
boolean(body,box('Sortie cables basse',(18,20,floor+h+2),(0,-r-3,(floor+h)/2)))
for angle in [0,120,240]:
 t=math.radians(angle);direction=(math.cos(t),math.sin(t),0)
 # 2.6 mm pilot, thread M3 into PETG or tap; no metal contact with electronics.
 boolean(body,cyl('Avant-trou radial M3',1.3,wall+4,((r+wall/2)*direction[0],(r+wall/2)*direction[1],floor+h/2),direction,64))
check_export(body,'support-mural-provisoire.stl')
# Cheap fit gauge, separate export; never presented as a verified mechanical fit.
gauge=cyl('Bague essai ajustement',r+wall,3,(0,0,1.5));boolean(gauge,cyl('Diametre essai',r,5,(0,0,1.5)));boolean(gauge,box('Encoche essai',(18,20,5),(0,-r-3,1.5)));check_export(gauge,'bague-essai.stl')
gauge.hide_render=True;gauge.hide_viewport=True
mat=bpy.data.materials.new('Bleu support');mat.diffuse_color=(.025,.22,.48,1);mat.use_nodes=True;mat.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value=(.025,.22,.48,1);mat.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value=.38;body.data.materials.append(mat)
# Presentation only: render is rotated by camera; STL remains flat, back on bed.
for name,loc,power,size in [('Key',(50,-50,120),1600,90),('Fill',(-70,30,80),1100,70)]:
 bpy.ops.object.light_add(type='AREA',location=loc);light=bpy.context.object;light.name=name;light.data.energy=power*100;light.data.shape='DISK';light.data.size=size
 light.rotation_euler=(Vector((0,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(105,-130,145));camera=bpy.context.object;camera.rotation_euler=(Vector((0,0,4))-camera.location).to_track_quat('-Z','Y').to_euler();camera.data.type='ORTHO';camera.data.ortho_scale=160;scene.camera=camera
scene.world.color=(.7,.7,.7);scene.render.engine='CYCLES';scene.cycles.samples=24;scene.cycles.device='CPU';scene.render.resolution_x=1200;scene.render.resolution_y=1000;scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX';scene.render.image_settings.file_format='PNG';scene.render.filepath=str(out/'apercu-support.png');scene.render.film_transparent=False
bpy.ops.object.select_all(action='DESELECT');body.select_set(True);bpy.context.view_layer.objects.active=body
bpy.ops.wm.save_as_mainfile(filepath=str(out/'support-mural.blend'));bpy.ops.render.render(write_still=True)
