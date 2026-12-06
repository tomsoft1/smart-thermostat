"""Generate a rear M3 carrier with OpenCascade; all dimensions are millimetres.
Install requirements.txt in a separate venv. See README for the official STEP datum.
"""
import argparse,json,math,struct
from collections import Counter
from pathlib import Path
from OCP.TopExp import TopExp_Explorer
from OCP.TopAbs import TopAbs_SOLID
from OCP.BRepPrimAPI import BRepPrimAPI_MakeCylinder,BRepPrimAPI_MakeBox
from OCP.BRepAlgoAPI import BRepAlgoAPI_Fuse,BRepAlgoAPI_Cut
from OCP.BRepBuilderAPI import BRepBuilderAPI_Transform
from OCP.BRepCheck import BRepCheck_Analyzer
from OCP.BRepMesh import BRepMesh_IncrementalMesh
from OCP.BRepGProp import BRepGProp
from OCP.GProp import GProp_GProps
from OCP.BRepBndLib import BRepBndLib
from OCP.Bnd import Bnd_Box
from OCP.gp import gp_Pnt,gp_Dir,gp_Ax1,gp_Ax2,gp_Trsf
from OCP.StlAPI import StlAPI_Writer
from OCP.STEPControl import STEPControl_Writer,STEPControl_AsIs
from OCP.IFSelect import IFSelect_RetDone
p=argparse.ArgumentParser();p.add_argument('--standoff',type=float,default=8);p.add_argument('--skirt-height',type=float,default=20);p.add_argument('--out',default=str(Path(__file__).parent));a=p.parse_args();assert 5<=a.standoff<=20;assert 20<=a.skirt_height<=24;assert a.standoff+17.9-a.skirt_height>=1.5, 'Skirt too close to rotating ring'
out=Path(a.out).resolve();out.mkdir(parents=True,exist_ok=True)
# Rear projection of the three M3X parts in the manufacturer's assembled STEP:
# carrier X=-STEP X, Y=STEP Z, front direction=+STEP Y. Rear datum STEP Y=-19.5.
holes=[(-5.152851152517,-2.975),(5.152851152517,-2.975),(0,5.95)]
floor=5.;top=floor+a.standoff;shoulder=3.;recess=top-shoulder
skirt_inner=40.1;skirt_outer=43.1;skirt_top=floor+a.skirt_height

def cyl(radius,height,x=0,y=0,z=0):return BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,y,z),gp_Dir(0,0,1)),radius,height).Shape()
def box(x,y,z,dx,dy,dz):return BRepPrimAPI_MakeBox(gp_Pnt(x,y,z),dx,dy,dz).Shape()
def combine(s,t,cut=False):
 op=(BRepAlgoAPI_Cut if cut else BRepAlgoAPI_Fuse)(s,t);op.SimplifyResult();return op.Shape()
def rotate(s,angle):
 tr=gp_Trsf();tr.SetRotation(gp_Ax1(gp_Pnt(0,0,0),gp_Dir(0,0,1)),math.radians(angle));return BRepBuilderAPI_Transform(s,tr,True).Shape()

body=combine(cyl(skirt_outer,floor),cyl(30,floor+2,z=-1),True)
skirt=combine(cyl(skirt_outer,a.skirt_height,z=floor),cyl(skirt_inner,a.skirt_height+2,z=floor-1),True)
body=combine(body,skirt)
body=combine(body,cyl(12,floor))
body=combine(body,box(-50,-6,0,100,12,floor))
for ang in [120,240]:body=combine(body,rotate(box(0,-4,0,35,8,floor),ang))
for x in [-50,50]:body=combine(body,cyl(8,floor,x))
for x,y in holes:body=combine(body,cyl(4.6,a.standoff,x,y,floor))
for x,y in holes:
 body=combine(body,cyl(1.7,top+2,x,y,-1),True)
 # Deep rear counterbore puts the screw head 3 mm below the contact face.
 # M3x6 socket screw => nominal 3 mm engagement, independent of standoff height.
 body=combine(body,cyl(3.2,recess+1,x,y,-1),True)
for x in [-50,50]:
 body=combine(body,cyl(2.25,floor+2,x,0,-1),True)
 # Cylindrical head recess for M4 button/pan head; no unverified cone angle.
 body=combine(body,cyl(4.5,2.6,x,0,floor-2.5),True)
# Full-depth lower cable exit and four narrow vents; keep the skirt covered.
body=combine(body,box(-9,-48,-1,18,20,skirt_top+2),True)
for ang in [45,135,225,315]:body=combine(body,rotate(box(38,-1.5,12,8,3,8),ang),True)
gauge=cyl(11,2)
for x,y in holes:gauge=combine(gauge,cyl(1.7,4,x,y,-1),True)
report={'mount_centers_mm':holes,'pairwise_spacing_mm':[math.dist(holes[i],holes[j]) for i,j in [(0,1),(1,2),(2,0)]],'standoff_mm':a.standoff,'skirt_height_mm':a.skirt_height,'skirt_inner_diameter_mm':2*skirt_inner,'skirt_outer_diameter_mm':2*skirt_outer,'rotating_ring_axial_gap_mm':a.standoff+17.9-a.skirt_height,'screw_shoulder_mm':shoulder,'screw_engagement_m3x6_mm':3,'physical_fit_verified':False,'parts':{}}
for name,s in [('support-arriere-m3',body),('gabarit-fixations-m3',gauge)]:
 assert BRepCheck_Analyzer(s).IsValid(),name
 explorer=TopExp_Explorer(s,TopAbs_SOLID);solid_count=0
 while explorer.More():solid_count+=1;explorer.Next()
 assert solid_count==1,(name,solid_count)
 props=GProp_GProps();BRepGProp.VolumeProperties_s(s,props);assert props.Mass()>0
 b=Bnd_Box();BRepBndLib.Add_s(s,b);lo=b.CornerMin();hi=b.CornerMax()
 BRepMesh_IncrementalMesh(s,.035,False,.15,True)
 w=StlAPI_Writer();w.ASCIIMode=False;assert w.Write(s,str(out/(name+'.stl')))
 sw=STEPControl_Writer();assert sw.Transfer(s,STEPControl_AsIs)==IFSelect_RetDone;assert sw.Write(str(out/(name+'.step')))==IFSelect_RetDone
 step=out/(name+'.step');step.write_text('\n'.join(line.rstrip() for line in step.read_text().splitlines())+'\n')
 data=(out/(name+'.stl')).read_bytes();triangles=struct.unpack_from('<I',data,80)[0];assert len(data)==84+50*triangles;edges=Counter();volumes=[]
 for i in range(triangles):
  t=struct.unpack_from('<12fH',data,84+50*i);v1,v2,v3=[tuple(t[k:k+3]) for k in (3,6,9)]
  for v,w in [(v1,v2),(v2,v3),(v3,v1)]:edges[tuple(sorted((v,w)))]+=1
  volumes.append((v1[0]*(v2[1]*v3[2]-v2[2]*v3[1])+v1[1]*(v2[2]*v3[0]-v2[0]*v3[2])+v1[2]*(v2[0]*v3[1]-v2[1]*v3[0]))/6)
 assert all(count==2 for count in edges.values()),name
 mesh_volume=math.fsum(volumes);assert mesh_volume>0 and abs(mesh_volume-props.Mass())/props.Mass()<.01
 report['parts'][name]={'brep_valid':True,'connected_solids':solid_count,'volume_mm3':props.Mass(),'dimensions_mm':[hi.X()-lo.X(),hi.Y()-lo.Y(),hi.Z()-lo.Z()],'stl_closed':True,'stl_triangles':triangles,'stl_volume_mm3':mesh_volume};print(name,report['parts'][name],flush=True)
(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
