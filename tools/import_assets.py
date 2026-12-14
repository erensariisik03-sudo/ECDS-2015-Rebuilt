"""Extract the connected world/car from the supplied Unity APK into engine-neutral geometry.

Only asset data is read. No Unity native library or managed DLL is shipped.
"""
from pathlib import Path
import argparse, collections, hashlib, json, re, struct, tempfile, zipfile
import numpy as np
import UnityPy
from UnityPy.helpers.MeshHelper import MeshHandler

ROOT = Path(__file__).resolve().parents[1]
REFLECT = np.diag([1., 1., -1., 1.])

def vec(v): return np.array([v.x, v.y, v.z], dtype=float)

def transform(t):
    x,y,z,w = t.m_LocalRotation.x,t.m_LocalRotation.y,t.m_LocalRotation.z,t.m_LocalRotation.w
    r=np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],
                [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],
                [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
    m=np.eye(4);m[:3,:3]=r@np.diag(vec(t.m_LocalScale));m[:3,3]=vec(t.m_LocalPosition)
    return m

def key(o): return (o.assets_file.name,o.path_id)
def ptr(p): return p.deref() if p and p.m_PathID else None
def sbytes(s):
    b=s.encode('utf-8');return struct.pack('<I',len(b))+b

class Importer:
    def __init__(self, data, output):
        self.env=UnityPy.load(str(data));self.out=output
        self.objects={key(o):o for o in self.env.objects}
        self.cache={};self.meshes={};self.worlds={};self.materials=[];self.mat_ids={};self.terrains=[]
        self.go_transforms={}
        for o in self.env.objects:
            if o.type.name=='Transform':
                t=self.read(o);self.go_transforms[key(ptr(t.m_GameObject))]=o
        self.origin=np.zeros(3);self.errors=[]

    def read(self,o):
        k=key(o)
        if k not in self.cache:self.cache[k]=o.read(check_read=False)
        return self.cache[k]

    def world(self,o):
        k=key(o)
        if k not in self.worlds:
            t=self.read(o);m=transform(t);p=ptr(t.m_Father)
            self.worlds[k]=self.world(p)@m if p else m
        return self.worlds[k]

    def go_world(self,go): return self.world(self.go_transforms[key(go)])

    def mesh(self,o):
        k=key(o)
        if k not in self.meshes:
            d=self.read(o);h=MeshHandler(d);h.process()
            v=np.asarray(h.m_Vertices,dtype=np.float32)[:,:3]
            n=np.asarray(h.m_Normals,dtype=np.float32)[:,:3] if h.m_Normals else np.tile([0.,1.,0.],(len(v),1))
            uv=np.asarray(h.m_UV0,dtype=np.float32)[:,:2] if h.m_UV0 else np.zeros((len(v),2))
            self.meshes[k]=(v,n,uv,[np.array(t,dtype=np.uint32).reshape(-1,3) for t in h.get_triangles()])
        return self.meshes[k]

    def material(self,o):
        k=key(o)
        if k in self.mat_ids:return self.mat_ids[k]
        t=o.read_typetree();props=t['m_SavedProperties']
        colors={n['name']:v for n,v in props.get('m_Colors',[])}
        floats={n['name']:v for n,v in props.get('m_Floats',[])}
        texenv={n['name']:v for n,v in props.get('m_TexEnvs',[])}
        c=colors.get('_Color',{'r':1.,'g':1.,'b':1.,'a':1.})
        color=[float(c.get(x,1.)) for x in ['r','g','b','a']]
        try:shader_name=self.read(o).m_Shader.read().m_Name.lower()
        except Exception:shader_name=''
        if shader_name in ['mobile-diffuse','mobile/diffuse'] or 'daynight' in shader_name:color=[1.,1.,1.,1.]
        # In legacy opaque shaders texture alpha often stores gloss rather than
        # opacity. Treating every texture as alpha-tested erases building walls.
        cutout=any(x in shader_name for x in ['cutout','alphatest','alpha test'])
        glass=any(x in shader_name for x in ['transparent','glass','particle-alpha']) and not cutout
        if 'vidrio' in t['m_Name'].lower():glass=True
        if not glass:color[3]=1.
        cutoff=max(.03,min(.8,float(floats.get('_Cutoff',.5)))) if cutout else (-1. if glass else 0.)
        # Legacy reflective materials commonly use a dark tint; compensate for
        # the missing legacy shader rather than exporting a black body.
        if max(color[:3])<.08:color[:3]=[.65,.68,.72]
        info=texenv.get('_MainTex') or texenv.get('_Diffuse')
        texture='';uv=[1.,1.,0.,0.]
        if info:
            p=info['m_Texture'];uv=[info['m_Scale']['x'],info['m_Scale']['y'],info['m_Offset']['x'],info['m_Offset']['y']]
            if p['m_PathID']:
                texreader=self.read(o).m_SavedProperties.m_TexEnvs
                for pair in texreader:
                    if getattr(pair[0],'name',pair[0]) in ['_MainTex','_Diffuse'] and pair[1].m_Texture.m_PathID:
                        td=pair[1].m_Texture.read();ident=hashlib.sha256((td.object_reader.assets_file.name+str(td.object_reader.path_id)).encode()).hexdigest()[:12]
                        texture='textures/'+ident+'.png';path=self.out/texture
                        if not path.exists():
                            path.parent.mkdir(exist_ok=True);im=td.image.convert('RGBA')
                            if max(im.size)>1024:im.thumbnail((1024,1024))
                            im.save(path)
                        break
        if '_Texture1' in texenv:
            layers=[]
            for wanted in ['_Texture1','_Texture2','_Texture3','_Texture4']:
                info=next(p for n,p in self.read(o).m_SavedProperties.m_TexEnvs if getattr(n,'name',n)==wanted)
                td=info.m_Texture.read();ident=hashlib.sha256((td.object_reader.assets_file.name+str(td.object_reader.path_id)).encode()).hexdigest()[:12]
                path='textures/'+ident+'.png';target=self.out/path
                if not target.exists():td.image.convert('RGBA').save(target)
                layers.append(path)
            self.terrains.append({'name':t['m_Name'],'layers':layers})
        mid=len(self.materials);self.mat_ids[k]=mid
        self.materials.append({'name':t['m_Name'],'texture':texture,'color':color,'uv':uv,'cutoff':cutoff})
        return mid

    def hierarchy(self,go):
        names=[];tr=self.go_transforms.get(key(go))
        while tr:
            t=self.read(tr);names.append(self.read(ptr(t.m_GameObject)).m_Name);tr=ptr(t.m_Father)
        return names

    def include_world(self,go,scene):
        names=self.hierarchy(go)
        if scene=='level1':return any(n.startswith('2Game_Tunnel_') for n in names)
        return not any(n.startswith(('Flash_','Coin_','MiniBaylon','MiniHomer','MiniLimpeza')) for n in names)

    def scene(self,name,kind=0):
        objects=[o for o in self.env.objects if o.assets_file.name==name]
        filters={key(ptr(self.read(o).m_GameObject)):o for o in objects if o.type.name=='MeshFilter'}
        excluded=set();highest=set()
        for o in objects:
            if o.type.name=='LODGroup':
                lod=self.read(o)
                for item in (lod.m_LODs or [])[:1]:
                    for r in item.renderers:
                        rr=ptr(r.renderer)
                        if rr:highest.add(key(rr))
                for item in (lod.m_LODs or [])[1:]:
                    for r in item.renderers:
                        rr=ptr(r.renderer)
                        if rr:excluded.add(key(rr))
        excluded-=highest
        carroot=None
        if kind:
            for o in objects:
                if o.type.name=='MonoBehaviour':
                    d=self.read(o)
                    try:
                        if d.m_Script.read().m_ClassName=='CarControl':carroot=self.go_world(ptr(d.m_GameObject));break
                    except Exception:pass
            if carroot is None:raise ValueError('CarControl root missing')
        rootinv=np.linalg.inv(carroot) if kind else np.eye(4)
        batches=collections.defaultdict(list);rendered=0
        for o in objects:
            if o.type.name!='MeshRenderer' or key(o) in excluded:continue
            d=self.read(o)
            if not d.m_Enabled:continue
            go=ptr(d.m_GameObject);g=self.read(go);goname=g.m_Name
            if not kind and not self.include_world(go,name):continue
            # Physics helper geometry is not part of the visible road.
            if not kind and ('_Collider' in goname or 'Solo para Sombras' in self.hierarchy(go)):continue
            name_for_log=goname
            # Omit camera overlays, projector quads and billboard lights on cars.
            if kind and not any(x in goname for x in ['Body','Wheel_','Brake_','Details','Interior','Underbody','SteeringWheel']):continue
            filt=filters.get(key(go))
            if not filt:continue
            mesh_o=ptr(self.read(filt).m_Mesh)
            if not mesh_o:continue
            try:v,n,uv,sub=self.mesh(mesh_o)
            except Exception as e:self.errors.append((name_for_log,str(e)));continue
            subset=getattr(d,'m_SubsetIndices',None)
            combined=bool(subset) and 'Combined Mesh' in self.read(mesh_o).m_Name
            wm=np.eye(4) if combined else self.go_world(go)
            m=REFLECT@rootinv@wm
            vv=np.c_[v,np.ones(len(v))]@m.T
            vv=vv[:,:3]-self.origin if not kind else vv[:,:3]
            nn=n@np.linalg.inv(m[:3,:3]);nn/=np.maximum(np.linalg.norm(nn,axis=1,keepdims=True),1.e-8)
            pivot=(REFLECT@rootinv@self.go_world(go))[:3,3] if kind else np.zeros(3)
            part=(4 if g.m_Layer==17 else 1) if kind else 0
            if kind and part!=4 and 'Wheel_' in goname and 'SteeringWheel' not in goname:part=2 if '_F' in goname else 3
            for j,mp in enumerate(d.m_Materials):
                mi=subset[j] if subset and j<len(subset) else j
                if mi>=len(sub) or not len(sub[mi]):continue
                mat_o=ptr(mp)
                if not mat_o:continue
                try:shader=self.read(mat_o).m_Shader.read().m_Name.lower()
                except Exception:shader=''
                if 'flare' in self.read(mat_o).m_Name.lower() or 'additive' in shader or 'particle-add' in shader:continue
                mid=self.material(mat_o)
                tri=sub[mi][:,[0,2,1]]
                used,inv=np.unique(tri,return_inverse=True)
                verts=np.c_[vv[used],nn[used],uv[used]].astype('<f4')
                batchkey=(part,mid,tuple(np.round(pivot,5)) if part in [2,3] else (0,0,0))
                batches[batchkey].append((verts,inv.reshape(-1).astype('<u4')))
            rendered+=1
        merged=[]
        for (part,mid,pivot),pieces in batches.items():
            vertices=[];indices=[];offset=0
            for v,i in pieces:vertices.append(v);indices.append(i+offset);offset+=len(v)
            vertices=np.concatenate(vertices);indices=np.concatenate(indices)
            merged.append({'part':part,'material':mid,'pivot':np.array(pivot), 'vertices':vertices,'indices':indices})
        if kind:
            allv=np.concatenate([m['vertices'][:,:3] for m in merged]);center=(allv.min(axis=0)+allv.max(axis=0))/2
            shift=np.array([center[0],allv[:,1].min(),center[2]]);self.car_shift=shift.copy()
            for m in merged:m['vertices'][:,:3]-=shift;m['pivot']=m['pivot']-shift if m['part'] in [2,3] else np.zeros(3)
        print(name,('car' if kind else 'world'),len(merged),'batches',rendered,'renderers',flush=True)
        return merged

    def collision(self,name):
        triangles=[]
        for o in self.env.objects:
            if o.assets_file.name!=name or o.type.name not in ['MeshCollider','BoxCollider','SphereCollider','CapsuleCollider']:continue
            d=self.read(o)
            if not d.m_Enabled or d.m_IsTrigger:continue
            go=ptr(d.m_GameObject)
            if not self.include_world(go,name):continue
            wm=self.go_world(go);m=REFLECT@wm
            if o.type.name=='MeshCollider':
                mo=ptr(d.m_Mesh)
                if not mo:continue
                try:v,_,_,sub=self.mesh(mo)
                except (IndexError,ValueError) as e:
                    self.errors.append((name,self.read(go).m_Name,"empty/unreadable collision mesh: "+str(e)));continue
                if not sub:continue
                tri=np.concatenate(sub)
                if 'Combined Mesh' in self.read(mo).m_Name:m=REFLECT
            elif o.type.name=='BoxCollider':
                c=vec(d.m_Center);s=vec(d.m_Size)*.5
                v=np.array([c+s*[x,y,z] for x,y,z in [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]])
                tri=np.array([[0,2,1],[0,3,2],[4,5,6],[4,6,7],[0,1,5],[0,5,4],[3,7,6],[3,6,2],[0,4,7],[0,7,3],[1,2,6],[1,6,5]])
            else:
                radius=d.m_Radius;c=vec(d.m_Center);axis=int(getattr(d,'m_Direction',1));height=float(getattr(d,'m_Height',radius*2));half=max(0.,height*.5-radius)
                vv=[];tt=[];rings=8;sides=12
                for ring in range(rings+1):
                    angle=np.pi*ring/rings;y=np.cos(angle)*radius+(half if ring<rings/2 else -half)
                    for side in range(sides):
                        a=side*2*np.pi/sides;point=np.array([np.sin(angle)*radius*np.cos(a),y,np.sin(angle)*radius*np.sin(a)])
                        if axis==0:point=point[[1,0,2]]
                        elif axis==2:point=point[[0,2,1]]
                        vv.append(c+point)
                for ring in range(rings):
                    for side in range(sides):
                        a=ring*sides+side;b=ring*sides+(side+1)%sides;tt.extend([[a,b,a+sides],[b,b+sides,a+sides]])
                v=np.array(vv);tri=np.array(tt)
            v=(np.c_[v,np.ones(len(v))]@m.T)[:,:3]-self.origin
            triangles.append(v[tri[:,[0,2,1]]].astype('<f4'))
        return np.concatenate(triangles) if triangles else np.empty((0,3,3),dtype='<f4')

    def paths(self,name):
        groups=collections.defaultdict(list)
        for o in self.env.objects:
            if o.assets_file.name!=name or o.type.name!='MonoBehaviour':continue
            try:
                d=self.read(o)
                if d.m_Script.read().m_ClassName!='TrafficWaypoint':continue
                go=ptr(d.m_GameObject);tr=self.go_transforms[key(go)];td=self.read(tr)
                parent=ptr(td.m_Father)
                g=self.read(go);num=int(g.m_Name) if g.m_Name.isdigit() else o.path_id
                pos=(REFLECT@self.world(tr))[:3,3]
                groups[key(parent) if parent else key(tr)].append((num,pos))
            except Exception as e:self.errors.append(('waypoint',str(e)))
        routes=[]
        for k,rows in groups.items():
            rows.sort(key=lambda r:r[0])
            if len(rows)>=3:routes.append(np.array([r[1] for r in rows]))
        routes.sort(key=lambda r:len(r),reverse=True)
        return routes

    def export_environment(self,car):
        from UnityPy.export.Texture2DConverter import parse_image_data
        sky=None;paint=None
        for o in self.env.objects:
            if o.type.name=='RenderSettings' and o.assets_file.name=='level1':
                mat=self.read(o).m_SkyboxMaterial.read()
                sky=next(p.m_Texture.read() for n,p in mat.m_SavedProperties.m_TexEnvs if getattr(n,'name',n)=='_Cube1')
            if o.type.name=='MeshRenderer' and o.assets_file.name==car:
                for mp in self.read(o).m_Materials:
                    if not mp.m_PathID:continue
                    mat=mp.read()
                    if mat.m_Name=='Reventin_Original_Body':paint=next(p.m_Texture.read() for n,p in mat.m_SavedProperties.m_TexEnvs if getattr(n,'name',n)=='_Cubemap')
        for name,cube in [('sky',sky),('paint',paint)]:
            if not cube:raise ValueError('Missing original cubemap '+name)
            data=cube.get_image_data();chunk=len(data)//6;out=self.out/name;out.mkdir(exist_ok=True)
            for i in range(6):
                image=parse_image_data(data[i*chunk:(i+1)*chunk],cube.m_Width,cube.m_Height,cube.m_TextureFormat,cube.object_reader.version,cube.object_reader.platform,None,True)
                if name=='sky':
                    from PIL import Image
                    image=image.resize((1024,1024),Image.Resampling.LANCZOS)
                image.save(out/(str(i)+'.png'))

    def export_tuning(self,car):
        def behaviour(cls,scene):
            for o in self.env.objects:
                if o.assets_file.name==scene and o.type.name=='MonoBehaviour':
                    d=self.read(o)
                    if d.m_Script.read().m_ClassName==cls:return o
            raise ValueError('Missing '+cls)
        class Raw:
            def __init__(self,o):self.o=o;self.b=o.get_raw_data();self.at=24
            def read(self,fmt):
                v=struct.unpack_from('<'+fmt,self.b,self.at);self.at+=struct.calcsize('<'+fmt);return v[0] if len(v)==1 else list(v)
            def pptr(self):
                file,path=self.read('ii')
                if not path:return None
                from UnityPy.classes import PPtr
                return ptr(PPtr(m_FileID=file,m_PathID=path,assetsfile=self.o.assets_file))
        o=behaviour('CarControl',car);r=Raw(o);refs=[r.pptr() for _ in range(7)]
        tuning={'source_vehicle':car,'source_component_path_id':o.path_id,'forward_curve':r.read('4f'),'sideways_curve':r.read('4f')}
        for n in ['optimized','readUserInput','reverseRequiresStop']:tuning[n]=bool(r.read('I'))
        for n in ['steerInput','motorInput','brakeInput','handbrakeInput']:tuning[n]=r.read('f')
        tuning['gearInput']=r.read('i')
        for n in ['steerMax','motorMax','brakeMax','autoSteerLevel']:tuning[n]=r.read('f')
        for n in ['autoMotorMax','autoBrakeMax']:tuning[n]=bool(r.read('I'))
        for n in ['antiRollLevel','motorPerformancePeak','motorForceFactor','motorBalance','brakeForceFactor','brakeBalance','sidewaysDriftFriction','staticFrictionMax','frontSidewaysGrip','rearSidewaysGrip']:tuning[n]=r.read('f')
        tuning['serviceMode']=bool(r.read('I'))
        for n in ['airDrag','frictionDrag','rollingFrictionSlip']:tuning[n]=r.read('f')
        tuning['tractionV3']=bool(r.read('I'));tuning['maxSpeed']=r.read('f')
        assert r.at==len(r.b),(r.at,len(r.b))
        root=ptr(self.read(o).m_GameObject);rootinv=np.linalg.inv(self.go_world(root))
        tuning['wheels']=[]
        for component in refs[:4]:
            go=ptr(self.read(component).m_GameObject)
            wc=next(x for x in go.assets_file.objects.values() if x.type.name=='WheelCollider' and key(ptr(self.read(x).m_GameObject))==key(go))
            t=wc.read_typetree();t['local_position']=(REFLECT@rootinv@self.go_world(go))[:3,3].tolist();tuning['wheels'].append(t)
        tuning['mass']=next(self.read(x).m_Mass for x in o.assets_file.objects.values() if x.type.name=='Rigidbody' and key(ptr(self.read(x).m_GameObject))==key(root))
        cam=behaviour('CarCameras',car);r=Raw(cam);r.read('II');cams=[r.pptr() for _ in range(r.read('I'))]
        for _ in range(3):r.pptr()
        look=r.pptr();driver=r.pptr()
        tuning['camera']={n:r.read('f') for n in ['distance','height','damping','min_distance','min_height']}
        tuning['camera']['look_local']=(REFLECT@rootinv@self.world(look))[:3,3].tolist()
        tuning['camera']['fixed']=[]
        for c in cams:
            if not c:tuning['camera']['fixed'].append(None);continue
            d=self.read(c);matrix=REFLECT@rootinv@self.go_world(ptr(d.m_GameObject))@REFLECT
            tuning['camera']['fixed'].append({'fov':d.field_of_view if hasattr(d,'field_of_view') else c.read_typetree()['field of view'],'matrix':matrix.tolist()})
        r=Raw(behaviour('CarSteeringWheel','level1'));r.pptr();tuning['wheel_angle_max']=r.read('f');tuning['wheel_return_speed']=r.read('f')
        smooth=Raw(behaviour('CamSmoothFollow','level1'));smooth.pptr()
        tuning['camera']['smooth_serialized']={n:smooth.read('f') for n in ['distance','height','target_height_ratio','height_damping','rotation_damping']}
        tuning['camera']['follow_velocity']=bool(smooth.read('I'));tuning['camera']['velocity_damping']=smooth.read('f')
        sound=Raw(behaviour('CarSound',car));sound.pptr();sound.pptr()
        tuning['sound']={n:sound.read('f') for n in ['engineIdleRPM','engineGearDownRPM','engineGearUpRPM','engineMaxRPM']}
        tuning['sound']['gearCount']=sound.read('i')
        for n in ['transmissionRatio','engineGearUpSpeed','engineGearDownSpeed','engineAudioIdlePitch','engineAudioMaxPitch','engineAudioIdleVolume','engineAudioMaxVolume']:tuning['sound'][n]=sound.read('f')
        damage=Raw(behaviour('CarDamage',car));tuning['damage']={n:damage.read('f') for n in ['minForce','multiplier','deformRadius','deformNoise','deformNodeRadius','maxDeform','maxNodeRotationStep','maxNodeRotation','bounceSpeed','bounceThreshold']}
        tuning['visual_shift']=getattr(self,'car_shift',np.zeros(3)).tolist()
        # COM point and visual normalization are distinct in this asset.
        tuning['com_local']=(REFLECT@rootinv@self.world(refs[6]))[:3,3].tolist()
        tuning['zones']=[]
        for zone in ['level1']:
            for obj in self.env.objects:
                if obj.assets_file.name!=zone or obj.type.name!='MonoBehaviour':continue
                d=self.read(obj)
                if d.m_Script.read().m_ClassName!='LevelZone':continue
                rr=Raw(obj);rr.pptr();big=rr.read('I');count=rr.read('I');name=rr.b[rr.at:rr.at+count].decode();rr.at=(rr.at+count+3)//4*4
                for _ in range(rr.read('I')):
                    count=rr.read('I');rr.at=(rr.at+count+3)//4*4
                spawn=rr.pptr()
                if big and spawn:tuning['zones'].append({'name':name,'spawn':((REFLECT@self.world(spawn))[:3,3]-self.origin).tolist(),'forward':(REFLECT@self.world(spawn))[:3,2].tolist()})
        (self.out/'original_tuning.json').write_text(json.dumps(tuning,indent=2))
        # Native compilation consumes the same exported data; JSON remains the audit record.
        h=['// Generated from original serialized CarControl/CarCameras. Do not hand tune.','#pragma once','namespace extreme::original {']
        for n in ['steerMax','motorMax','brakeMax','autoSteerLevel','motorPerformancePeak','motorForceFactor','motorBalance','brakeForceFactor','brakeBalance','sidewaysDriftFriction','frontSidewaysGrip','rearSidewaysGrip','airDrag','frictionDrag','rollingFrictionSlip','maxSpeed','mass','wheel_angle_max','wheel_return_speed']:
            h.append('inline constexpr float '+n+'='+repr(float(tuning[n]))+'f;')
        for n in ['forward_curve','sideways_curve','com_local']:
            h.append('inline constexpr float '+n+'[]={'+','.join(repr(float(x))+'f' for x in tuning[n])+'};')
        wh=tuning['wheels'];track=abs(wh[0]['local_position'][0]-wh[1]['local_position'][0]);base=abs(wh[1]['local_position'][2]-wh[3]['local_position'][2])
        h+=['inline constexpr float track='+str(track)+'f,wheelbase='+str(base)+'f,wheel_radius='+str(wh[0]['m_Radius'])+'f;']
        for n in ['distance','height','velocity_damping']:
            h.append('inline constexpr float camera_'+n+'='+repr(tuning['camera'][n])+'f;')
        h.append('inline constexpr float camera_look[]={'+','.join(repr(float(x))+'f' for x in tuning['camera']['look_local'])+'};')
        for idx,c in enumerate(tuning['camera']['fixed']):
            if c:h.append('inline constexpr float camera_fixed_'+str(idx)+'[]={'+','.join(str(float(x))+'f' for x in np.array(c['matrix']).T.reshape(-1))+'};')
        h.append('inline constexpr float zone_spawns[][4]={'+','.join('{'+','.join(str(float(x))+'f' for x in z['spawn'])+','+str(float(np.arctan2(z['forward'][0],-z['forward'][2])))+'f}' for z in tuning['zones'])+'};')
        for n,v in tuning['sound'].items():h.append('inline constexpr float '+n+'='+str(float(v))+'f;')
        h.append('inline constexpr float visual_shift[]={'+','.join(str(float(v))+'f' for v in tuning['visual_shift'])+'};')
        h.append('inline constexpr float wheel_mounts[][7]={'+','.join('{'+','.join(str(float(v))+'f' for v in wh['local_position']+[wh['m_Radius'],wh['m_SuspensionDistance'],wh['m_SuspensionSpring']['spring'],wh['m_SuspensionSpring']['damper']])+'}' for wh in tuning['wheels'])+'};')
        for n,v in tuning['damage'].items():h.append('inline constexpr float damage_'+n+'='+str(float(v))+'f;')
        h.append('}');(self.out.parent/'src/original_tuning.hpp').write_text('\n'.join(h)+'\n')

    def write(self,scene,car):
        scenes=scene.split(',')
        routes=self.paths('level8' if 'level8' in scenes else scenes[0])
        if not routes:raise RuntimeError('No traffic routes recovered')
        route=routes[0];self.origin=route[len(route)//2].copy()
        routes=[r-self.origin for r in routes]
        heading=routes[0][min(len(route)//2+1,len(route)-1)]-routes[0][len(route)//2]
        yaw=float(np.arctan2(heading[0],-heading[2]))
        world=[];collisions=[];scene_report=[]
        for name in scenes:
            meshes=self.scene(name);triangles=self.collision(name)
            scene_report.append({'file':name,'batches':len(meshes),'collision_triangles':len(triangles)})
            world+=meshes;collisions.append(triangles)
        vehicle=self.scene(car,1);coll=np.concatenate(collisions)
        # Spatial batches retain original positions, permit useful distance culling.
        tiled=[]
        for mesh in world:
            verts=mesh['vertices'];tris=mesh['indices'].reshape(-1,3)
            centers=verts[tris,:3].mean(axis=1);cells=np.floor(centers[:,[0,2]]/100).astype(int)
            unique,inverse=np.unique(cells,axis=0,return_inverse=True)
            for idx in range(len(unique)):
                tri=tris[inverse==idx];used,remap=np.unique(tri,return_inverse=True)
                tiled.append(dict(mesh,vertices=verts[used],indices=remap.reshape(-1).astype('<u4')))
        world=tiled
        self.export_tuning(car)
        self.export_environment(car)
        from export_audio import export_engine,export_music
        self.audio_report=export_engine(self,car,self.out)
        self.music_report=export_music(self,self.out)

        with (self.out/'world.bin').open('wb') as f:
            f.write(b'EXNAT001')
            f.write(struct.pack('<4I4f',len(self.materials),len(world)+len(vehicle),len(coll),len(routes),0.,.15,0.,yaw))
            for mat in self.materials:
                f.write(sbytes(mat['name'])+sbytes(mat['texture'])+struct.pack('<9f',*mat['color'],*mat['uv'],mat['cutoff']))
            for mesh in world+vehicle:
                v,i=mesh['vertices'],mesh['indices'];lo=v[:,:3].min(axis=0);hi=v[:,:3].max(axis=0);center=(lo+hi)/2;radius=float(np.linalg.norm(hi-lo)/2)
                f.write(struct.pack('<4I7f',mesh['part'],mesh['material'],len(v),len(i),*center,radius,*mesh['pivot']))
                f.write(v.astype('<f4').tobytes());f.write(i.astype('<u4').tobytes())
            f.write(coll.tobytes())
            for r in routes:f.write(struct.pack('<I',len(r))+r.astype('<f4').tobytes())
        th=['#pragma once','namespace extreme::original {','struct TerrainMaterial {const char*name;const char*layers[4];};','inline constexpr TerrainMaterial terrains[]={']
        for terrain in self.terrains:th.append('{'+json.dumps(terrain['name'])+',{'+','.join(json.dumps(p) for p in terrain['layers'])+'}},')
        th+=['};','}'];(self.out.parent/'src/terrain_tuning.hpp').write_text('\n'.join(th)+'\n')
        used={m['texture'] for m in self.materials if m['texture']}
        for t in self.terrains:used.update(t['layers'])
        for path in (self.out/'textures').glob('*.png'):
            if 'textures/'+path.name not in used:path.unlink()
        report={'sky_filter':{'original_face_size':256,'output_face_size':1024,'resize':'Lanczos','sampling':'linear + mipmaps','note':'Source upscaled; no new high resolution detail'},'music':self.music_report,'engine_audio':self.audio_report,'source_scenes':scene_report,'source_vehicle':car,'unity_version':'4.7.2f1','world_render_batches':len(world),'vehicle_render_batches':len(vehicle),'vertices':sum(len(m['vertices']) for m in world+vehicle),'triangles':sum(len(m['indices'])//3 for m in world+vehicle),'collision_triangles':len(coll),'traffic_routes':len(routes),'traffic_waypoints':sum(len(r) for r in routes),'textures':len(list((self.out/'textures').glob('*.png'))),'origin_unity_reflected':self.origin.tolist(),'warnings':self.errors}
        (self.out/'asset_manifest.json').write_text(json.dumps(report,indent=2))
        print(json.dumps(report,indent=2))

def extract(apk,out):
    with zipfile.ZipFile(apk) as z:
        groups=collections.defaultdict(dict)
        for name in z.namelist():
            if not name.startswith('assets/bin/Data/') or '/Managed/' in name or name.endswith('/'):continue
            short=name[len('assets/bin/Data/'):]
            if '/' in short:continue
            match=re.fullmatch(r'(.+)\.split(\d+)',short)
            if match:groups[match[1]][int(match[2])]=z.read(name)
            else:(out/short).write_bytes(z.read(name))
        for name,parts in groups.items():
            if sorted(parts)!=list(range(len(parts))):raise ValueError('Missing split: '+name)
            (out/name).write_bytes(b''.join(parts[i] for i in range(len(parts))))

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('apk',type=Path);parser.add_argument('--output',type=Path,default=ROOT/'assets');parser.add_argument('--scene',default='level1,level8,level23,level24,level25,level26,level4,level5,level6,level7,level14');parser.add_argument('--car',default='b2cc90f0f0aa1484bbfad019dc99f26b');args=parser.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='extreme-assets-') as d:
        extract(args.apk,Path(d));im=Importer(Path(d),args.output);im.write(args.scene,args.car)
        from export_interface import export_ui,export_showroom
        export_ui(im);export_showroom(im,'level0','Target','lobby');export_showroom(im,'level2','CarContainer','garage')
