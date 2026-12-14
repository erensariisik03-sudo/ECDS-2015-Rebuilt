"""Export only the original controls/menu artwork and the menu showroom.
Promotions, stores, currency and purchase artwork are deliberately not selected.
"""
from pathlib import Path
import argparse,json,struct,sys
import numpy as np
from PIL import Image
from import_assets import Importer,ptr,REFLECT,sbytes

ROOT=Path(__file__).resolve().parents[1]
MENU=['abs','tc','esp','gas','brake','left','right','camera','pause','repair','respawn','handbrake','steering_wheel','gear','kmh','on','off','white_button','icon_garage','icon_back','control_accelerometer','control_arrows','control_steering_wheel','icon_mode_freemode','icon_mode_traffic']
WHITELIST={'AtlasMenu':MENU,'AtlasComun':['white_circle','icon_play','icon_map','icon_car'],'AtlasCarsIcons_Extreme':['Coche1Icon','title_game0']}

def export_ui(im):
    crops=[];provenance=[]
    for o in im.env.objects:
        if o.type.name!='MonoBehaviour':continue
        d=im.read(o)
        try:cls=d.m_Script.read().m_ClassName
        except Exception:continue
        if cls!='UIAtlas':continue
        atlas=im.read(ptr(d.m_GameObject)).m_Name
        if atlas not in WHITELIST:continue
        b=o.get_raw_data();at=24
        def read(fmt):
            nonlocal at
            values=struct.unpack_from('<'+fmt,b,at);at+=struct.calcsize('<'+fmt)
            return values[0] if len(values)==1 else values
        file,path=read('ii');count=read('I');entries=[]
        for _ in range(count):
            n=read('I');name=b[at:at+n].decode();at=(at+n+3)//4*4;values=read('12i')
            if name in WHITELIST[atlas]:entries.append((name,values[:4]))
        from UnityPy.classes import PPtr
        material=PPtr(m_FileID=file,m_PathID=path,assetsfile=o.assets_file).read()
        tex=next(p.m_Texture.read() for n,p in material.m_SavedProperties.m_TexEnvs if getattr(n,'name',n)=='_MainTex')
        image=tex.image.convert('RGBA')
        if 'Premultiplied' in material.m_Shader.read().m_Name:
            a=np.array(image,dtype=np.float32);alpha=a[:,:,3:4]/255
            a[:,:,:3]=np.divide(a[:,:,:3],alpha,out=np.zeros_like(a[:,:,:3]),where=alpha>0)
            image=Image.fromarray(np.clip(a,0,255).astype('uint8'))
        for name,(x,y,w,h) in entries:
            crops.append((name,image.crop((x,y,x+w,y+h))))
            provenance.append({'sprite':name,'atlas':atlas,'asset_file':o.assets_file.name,'path_id':o.path_id,'rect':[x,y,w,h]})
    assert len(crops)==sum(map(len,WHITELIST.values()))
    sheet=Image.new('RGBA',(1024,1024));x=y=row=2;regions=[]
    for name,crop in sorted(crops,key=lambda p:-p[1].height):
        w,h=crop.size
        if x+w+2>1024:x=2;y+=row+2;row=0
        if y+h+2>1024:raise ValueError('Control atlas overflow')
        sheet.paste(crop,(x,y));regions.append((name,x,y,w,h));x+=w+2;row=max(row,h)
    sheet.save(im.out/'ui_controls.png')
    header=['#pragma once','namespace extreme::original {','struct UiSprite {const char*name;float x,y,w,h;};','inline constexpr UiSprite ui_sprites[]={']
    for name,x,y,w,h in regions:header.append('{'+json.dumps(name)+','+','.join(str(float(v))+'f' for v in [x,y,w,h])+'},')
    header+=['};','}'];(ROOT/'src/ui_sprites.hpp').write_text('\n'.join(header)+'\n')
    (im.out/'ui_manifest.json').write_text(json.dumps({'source':'original APK UIAtlas/UISpriteData','sprites':provenance},indent=2))

def export_showroom(im,scene,anchor,label):
    # Target is the menu vehicle spawn transform; use it as the local origin.
    target=next(o for o in im.env.objects if o.assets_file.name==scene and o.type.name=='Transform' and im.read(ptr(im.read(o).m_GameObject)).m_Name==anchor)
    matrix=REFLECT@im.world(target);im.origin=matrix[:3,3].copy()
    im.materials=[];im.mat_ids={};im.terrains=[]
    meshes=im.scene(scene);camera=next(o for o in im.env.objects if o.assets_file.name==scene and o.type.name=='Camera' and im.read(ptr(im.read(o).m_GameObject)).m_Name=='Main Camera')
    cm=REFLECT@im.go_world(ptr(im.read(camera).m_GameObject));eye=cm[:3,3]-im.origin;direction=cm[:3,2]
    yaw=float(np.arctan2(matrix[0,2],-matrix[2,2]))
    # Same validated neutral geometry format; no active simulation in showroom.
    with (im.out/(label+'.bin')).open('wb') as f:
        f.write(b'EXNAT001');f.write(struct.pack('<4I4f',len(im.materials),len(meshes),0,1,0,0,0,yaw))
        for mat in im.materials:f.write(sbytes(mat['name'])+sbytes(mat['texture'])+struct.pack('<9f',*mat['color'],*mat['uv'],mat['cutoff']))
        for m in meshes:
            v,i=m['vertices'],m['indices'];lo=v[:,:3].min(axis=0);hi=v[:,:3].max(axis=0);center=(lo+hi)/2;radius=float(np.linalg.norm(hi-lo)/2)
            f.write(struct.pack('<4I7f',0,m['material'],len(v),len(i),*center,radius,0,0,0));f.write(v.astype('<f4').tobytes());f.write(i.astype('<u4').tobytes())
        f.write(struct.pack('<I6f',2,0,0,0,0,0,1))
    h=['#pragma once','namespace extreme::original {','inline constexpr float '+label+'_eye[]={'+','.join(str(float(v))+'f' for v in eye)+'};','inline constexpr float '+label+'_forward[]={'+','.join(str(float(v))+'f' for v in direction)+'};','inline constexpr float '+label+'_yaw='+str(yaw)+'f;','inline constexpr float '+label+'_fov='+str(float(camera.read_typetree()['field of view']))+'f;','}']
    (ROOT/('src/'+label+'_tuning.hpp')).write_text('\n'.join(h)+'\n')
    manifest_path=im.out/'ui_manifest.json';manifest=json.loads(manifest_path.read_text());manifest.setdefault('showrooms',[]).append({'scene':scene,'anchor':anchor,'camera_path_id':camera.path_id,'mesh_batches':len(meshes),'binary':label+'.bin'});manifest_path.write_text(json.dumps(manifest,indent=2))
    print('Original lobby:',len(meshes),'render batches')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('data',type=Path);p.add_argument('--output',type=Path,default=ROOT/'assets');args=p.parse_args()
    im=Importer(args.data,args.output);export_ui(im);export_showroom(im,'level0','Target','lobby');export_showroom(im,'level2','CarContainer','garage')
