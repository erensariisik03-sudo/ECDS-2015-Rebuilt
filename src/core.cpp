#include "core.hpp"
#include "physics.hpp"
#include "car_catalog.hpp"
#include "original_traffic_routes.hpp"
#include "collectibles_catalog.hpp"
#include <cstring>
#include <numeric>
#include <stdexcept>
#include <unordered_set>

namespace extreme {
Mat4 Mat4::identity(){Mat4 m;for(int i=0;i<4;i++)m.v[i*5]=1;return m;}
Mat4 Mat4::translation(Vec3 p){auto m=identity();m.v[12]=p.x;m.v[13]=p.y;m.v[14]=p.z;return m;}
Mat4 Mat4::scale(Vec3 s){auto m=identity();m.v[0]=s.x;m.v[5]=s.y;m.v[10]=s.z;return m;}
Mat4 Mat4::rotation(Quat q){auto m=identity();float x=q.x,y=q.y,z=q.z,w=q.w;m.v[0]=1-2*(y*y+z*z);m.v[1]=2*(x*y+z*w);m.v[2]=2*(x*z-y*w);m.v[4]=2*(x*y-z*w);m.v[5]=1-2*(x*x+z*z);m.v[6]=2*(y*z+x*w);m.v[8]=2*(x*z+y*w);m.v[9]=2*(y*z-x*w);m.v[10]=1-2*(x*x+y*y);return m;}
Mat4 Mat4::rotation_y(float a){auto m=identity();float c=std::cos(a),s=std::sin(a);m.v[0]=c;m.v[2]=-s;m.v[8]=s;m.v[10]=c;return m;}
Mat4 Mat4::rotation_x(float a){auto m=identity();float c=std::cos(a),s=std::sin(a);m.v[5]=c;m.v[6]=s;m.v[9]=-s;m.v[10]=c;return m;}
Mat4 Mat4::rotation_axis(Vec3 axis,float angle){
 Vec3 a=normalized(axis);
 float s=std::sin(angle*.5f),c=std::cos(angle*.5f);
 return rotation(normalize({a.x*s,a.y*s,a.z*s,c}));
}
Mat4 Mat4::operator*(const Mat4& b)const{Mat4 r;for(int c=0;c<4;c++)for(int row=0;row<4;row++)for(int k=0;k<4;k++)r.v[c*4+row]+=v[k*4+row]*b.v[c*4+k];return r;}
Mat4 Mat4::perspective(float f,float aspect,float n,float far_){Mat4 m;float t=1/std::tan(f/2);m.v[0]=t/aspect;m.v[5]=t;m.v[10]=-(far_+n)/(far_-n);m.v[11]=-1;m.v[14]=-(2*far_*n)/(far_-n);return m;}
Mat4 Mat4::ortho(float l,float r,float b,float t,float n,float far_){
 Mat4 m=identity();
 m.v[0]=2.f/(r-l);m.v[5]=2.f/(t-b);m.v[10]=-2.f/(far_-n);
 m.v[12]=-(r+l)/(r-l);m.v[13]=-(t+b)/(t-b);m.v[14]=-(far_+n)/(far_-n);
 return m;
}
Mat4 Mat4::look_at(Vec3 e,Vec3 t,Vec3 up){Vec3 f=normalized(t-e),s=normalized(cross(f,up)),u=cross(s,f);auto m=identity();m.v[0]=s.x;m.v[4]=s.y;m.v[8]=s.z;m.v[1]=u.x;m.v[5]=u.y;m.v[9]=u.z;m.v[2]=-f.x;m.v[6]=-f.y;m.v[10]=-f.z;m.v[12]=-dot(s,e);m.v[13]=-dot(u,e);m.v[14]=dot(f,e);return m;}

namespace {
bool is_prop_material(const std::string& mat){
 return mat.find("Props_")!=std::string::npos||mat.find("Banner_")!=std::string::npos
  ||mat.find("CurvaSign")!=std::string::npos||mat.find("Traffic")!=std::string::npos
  ||mat.find("Mat_Crash_Forest")!=std::string::npos||mat.find("Airport_Atlas_03")!=std::string::npos
  ||mat.find("Sign")!=std::string::npos||mat.find("Post")!=std::string::npos
  ||mat.find("Lamp")!=std::string::npos||mat.find("Light")!=std::string::npos
  ||mat.find("Pole")!=std::string::npos
  ||mat.find("Mobile_Car_Parabole")!=std::string::npos
  ||mat.find("Airplane_02")!=std::string::npos;
}
// Split statically-batched world prop meshes (streetlamps, signs, banners) into individual prop meshes
// so every single pole & sign has its own collider, knockback physics, dissolve animation, and night light!
void split_batched_props(Scene& s){
 std::vector<Mesh> out;
 out.reserve(s.meshes.size()+512);
 for(auto& m:s.meshes){
  const auto& mname=s.materials[m.material].name;
  // Remove floating sky tree (Arbol_tronco_01 / Arbol_hojas_01 hovering at y ≈ 95m in original world.bin)
  if(m.part==0&&mname.find("Arbol_")!=std::string::npos&&m.center.y>60.f&&m.radius<8.f)continue;
  bool batched=(m.part==0&&is_prop_material(mname)&&m.radius>5.5f&&!m.vertices.empty()&&m.indices.size()>=3);
  if(!batched){out.push_back(std::move(m));continue;}
  size_t nv=m.vertices.size();
  std::vector<uint32_t> parent(nv);
  std::iota(parent.begin(),parent.end(),0u);
  auto find=[&](uint32_t x){while(parent[x]!=x){parent[x]=parent[parent[x]];x=parent[x];}return x;};
  auto unite=[&](uint32_t a,uint32_t b){a=find(a);b=find(b);if(a!=b)parent[a]=b;};
  for(size_t t=0;t+2<m.indices.size();t+=3){
   unite(m.indices[t],m.indices[t+1]);
   unite(m.indices[t+1],m.indices[t+2]);
  }
  struct Comp {Vec3 lo,hi;std::vector<uint32_t> tris;};
  std::unordered_map<uint32_t,size_t> root_to_comp;
  std::vector<Comp> comps;
  for(size_t t=0;t+2<m.indices.size();t+=3){
   uint32_t r=find(m.indices[t]);
   auto it=root_to_comp.find(r);
   size_t ci;
   if(it==root_to_comp.end()){
    ci=comps.size();root_to_comp[r]=ci;
    const auto& v0=m.vertices[m.indices[t]];
    comps.push_back({{v0.x,v0.y,v0.z},{v0.x,v0.y,v0.z},{}});
   }else ci=it->second;
   auto& cp=comps[ci];
   for(int k=0;k<3;k++){
    uint32_t vi=m.indices[t+k];cp.tris.push_back(vi);
    const auto& v=m.vertices[vi];
    cp.lo.x=std::min(cp.lo.x,v.x);cp.lo.y=std::min(cp.lo.y,v.y);cp.lo.z=std::min(cp.lo.z,v.z);
    cp.hi.x=std::max(cp.hi.x,v.x);cp.hi.y=std::max(cp.hi.y,v.y);cp.hi.z=std::max(cp.hi.z,v.z);
   }
  }
  if(comps.size()<=1){out.push_back(std::move(m));continue;}
  // Merge sub-components belonging to the same pole/sign (XZ centers within 2.2m)
  std::vector<uint8_t> used(comps.size(),0);
  for(size_t a=0;a<comps.size();a++){
   if(used[a])continue;
   used[a]=1;
   Comp merged=std::move(comps[a]);
   float ax=(merged.lo.x+merged.hi.x)*0.5f,ay=(merged.lo.y+merged.hi.y)*0.5f,az=(merged.lo.z+merged.hi.z)*0.5f;
   for(size_t b=a+1;b<comps.size();b++){
    if(used[b])continue;
    float bx=(comps[b].lo.x+comps[b].hi.x)*0.5f,by=(comps[b].lo.y+comps[b].hi.y)*0.5f,bz=(comps[b].lo.z+comps[b].hi.z)*0.5f;
    float merge_r=2.2f;
    if(mname.find("Airplane_02")!=std::string::npos)merge_r=4.5f;
    else if(mname.find("Mobile_Car_Parabole")!=std::string::npos)merge_r=2.6f;
    else if(mname.find("Mat_Crash_Forest")!=std::string::npos||mname.find("Airport_Atlas_03")!=std::string::npos)merge_r=1.35f;
    if(std::abs(ay-by)<2.5f&&std::hypot(ax-bx,az-bz)<merge_r){
     used[b]=1;
     merged.lo.x=std::min(merged.lo.x,comps[b].lo.x);merged.lo.y=std::min(merged.lo.y,comps[b].lo.y);merged.lo.z=std::min(merged.lo.z,comps[b].lo.z);
     merged.hi.x=std::max(merged.hi.x,comps[b].hi.x);merged.hi.y=std::max(merged.hi.y,comps[b].hi.y);merged.hi.z=std::max(merged.hi.z,comps[b].hi.z);
     merged.tris.insert(merged.tris.end(),comps[b].tris.begin(),comps[b].tris.end());
    }
   }
   Mesh sub;sub.part=0;sub.material=m.material;
   std::unordered_map<uint32_t,uint32_t> remap;
   remap.reserve(merged.tris.size()/2+8);
   sub.indices.reserve(merged.tris.size());
   for(uint32_t old_vi:merged.tris){
    auto it=remap.find(old_vi);
    if(it==remap.end()){
     uint32_t nv_idx=uint32_t(sub.vertices.size());
     remap[old_vi]=nv_idx;
     sub.vertices.push_back(m.vertices[old_vi]);
     sub.indices.push_back(nv_idx);
    }else sub.indices.push_back(it->second);
   }
   sub.center=(merged.lo+merged.hi)*0.5f;
   sub.pivot=sub.center;
   sub.radius=length(merged.hi-merged.lo)*0.5f;
   out.push_back(std::move(sub));
  }
 }
 s.meshes=std::move(out);
 // Spatial 90m x 90m chunk batching for static non-prop, non-collectible, non-stunt-ramp meshes (massive mobile FPS boost!)
 {
  struct CellKey {
   uint32_t mat;int cx,cz;
   bool operator==(const CellKey& o)const{return mat==o.mat&&cx==o.cx&&cz==o.cz;}
  };
  struct CellHash {
   size_t operator()(const CellKey& k)const{return size_t(k.mat)*73856093u ^ size_t(k.cx)*19349663u ^ size_t(k.cz)*83492791u;}
  };
  std::unordered_map<CellKey,std::vector<uint32_t>,CellHash> groups;
  std::vector<uint8_t> batched_flag(s.meshes.size(),0);
  for(uint32_t i=0;i<uint32_t(s.meshes.size());i++){
   const auto& m=s.meshes[i];
   if(m.part!=0||m.vertices.empty()||m.indices.empty()||m.material>=s.materials.size())continue;
   const auto& mn=s.materials[m.material].name;
   if(mn.find("MiniBuhaira")!=std::string::npos||mn.find("Airport_Ramp_05")!=std::string::npos
      ||mn=="Airport_Atlas_01"||mn.find("Flare")!=std::string::npos)continue;
   if(is_prop_material(mn)){
    // Allow static non-breakable shipping containers in Airport_Atlas_03 (hi.y > 1.8m) and Props_* flat walls to batch!
    Vec3 lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
    for(const auto& v:m.vertices){lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);lo.z=std::min(lo.z,v.z);hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);hi.z=std::max(hi.z,v.z);}
    float dx=hi.x-lo.x,dy=hi.y-lo.y,dz=hi.z-lo.z;
    bool static_airport_cont=(mn=="Airport_Atlas_03"&&hi.y>1.8f);
    bool static_props_wall=(mn.rfind("Props_",0)==0&&std::min(dx,dz)<0.08f&&std::max(dx,dz)>3.5f&&dy>2.2f);
    if(!static_airport_cont&&!static_props_wall)continue;
   }
   if(m.radius>110.f)continue; // Keep huge terrain chunks as-is
   CellKey ck{m.material,int(std::floor(m.center.x/160.f)),int(std::floor(m.center.z/160.f))};
   groups[ck].push_back(i);
  }
  std::vector<Mesh> merged_out;
  merged_out.reserve(s.meshes.size());
  for(auto& [ck, list]:groups){
   if(list.size()<2)continue;
   Mesh cm;cm.part=0;cm.material=ck.mat;
   Vec3 lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
   for(uint32_t idx:list){
    batched_flag[idx]=1;
    const auto& src=s.meshes[idx];
    uint32_t base=uint32_t(cm.vertices.size());
    cm.vertices.insert(cm.vertices.end(),src.vertices.begin(),src.vertices.end());
    for(uint32_t vi:src.indices)cm.indices.push_back(base+vi);
    for(const auto& v:src.vertices){
     lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);lo.z=std::min(lo.z,v.z);
     hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);hi.z=std::max(hi.z,v.z);
    }
   }
   cm.center=(lo+hi)*0.5f;cm.pivot=cm.center;cm.radius=length(hi-lo)*0.5f;
   merged_out.push_back(std::move(cm));
  }
  for(uint32_t i=0;i<uint32_t(s.meshes.size());i++){
   if(!batched_flag[i])merged_out.push_back(std::move(s.meshes[i]));
  }
  s.meshes=std::move(merged_out);
 }
 // Extract ONLY true vertical streetlamp poles from Props_01 (exclude flat shipping container walls where dx==0 or dz==0!)
 s.street_lamps.clear();
 for(uint32_t i=0;i<s.meshes.size();i++){
  const auto& m=s.meshes[i];
  if(m.part!=0||m.vertices.empty())continue;
  const auto& mname=s.materials[m.material].name;
  if(mname.find("Props_01")==std::string::npos)continue;
  Vec3 lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
  for(const auto& v:m.vertices){
   lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);lo.z=std::min(lo.z,v.z);
   hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);hi.z=std::max(hi.z,v.z);
  }
  float dx=hi.x-lo.x, dy=hi.y-lo.y, dz=hi.z-lo.z;
  float min_xz=std::min(dx,dz), max_xz=std::max(dx,dz);
  if(dy>=6.8f&&dy<=11.5f&&min_xz>=0.20f&&min_xz<=0.70f&&max_xz<=4.2f){
   s.street_lamps.push_back({{(lo.x+hi.x)*0.5f,hi.y-0.30f,(lo.z+hi.z)*0.5f},i});
  }
 }
 // Extract all 10 baked MiniBuhaira miniature supercars (group=0, BUHAIRA car_model=7) with their exact mesh_index
 s.collectible_cars.clear();
 for(uint32_t mi=0;mi<s.meshes.size();mi++){
  const auto& m=s.meshes[mi];
  if(m.part!=0||m.vertices.empty()||m.material>=s.materials.size())continue;
  if(s.materials[m.material].name.find("MiniBuhaira")==std::string::npos)continue;
  if(m.radius<=4.5f){
   s.collectible_cars.push_back({m.center,7,0,-1,mi});
  }else{
   size_t nv=m.vertices.size();
   std::vector<uint32_t> par(nv);std::iota(par.begin(),par.end(),0u);
   auto fnd=[&](uint32_t x){while(par[x]!=x){par[x]=par[par[x]];x=par[x];}return x;};
   auto uni=[&](uint32_t a,uint32_t b){a=fnd(a);b=fnd(b);if(a!=b)par[a]=b;};
   for(size_t t=0;t+2<m.indices.size();t+=3){uni(m.indices[t],m.indices[t+1]);uni(m.indices[t+1],m.indices[t+2]);}
   std::unordered_map<uint32_t,std::pair<Vec3,Vec3>> box;
   for(uint32_t vi=0;vi<nv;vi++){
    uint32_t r=fnd(vi);const auto&v=m.vertices[vi];
    auto it=box.find(r);
    if(it==box.end())box[r]={{v.x,v.y,v.z},{v.x,v.y,v.z}};
    else{
     auto&lo=it->second.first;auto&hi=it->second.second;
     lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);lo.z=std::min(lo.z,v.z);
     hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);hi.z=std::max(hi.z,v.z);
    }
   }
   for(const auto& [r,bb]:box){
    Vec3 ctr=(bb.first+bb.second)*0.5f;
    bool dup=false;
    for(const auto& ex:s.collectible_cars)if(length(ex.pos-ctr)<3.0f){dup=true;break;}
    if(!dup)s.collectible_cars.push_back({ctr,7,0,-1,0xffffffffu});
   }
  }
 }
 // Append all 25 additional original miniature supercars (MiniLimpeza=14, MiniBaylon=4, MiniHomer=25)
 for(int i=0;i<original::extra_collectible_count;i++){
  const auto& ec=original::extra_collectibles[i];
  int cm=(ec.model_idx==0)?14:(ec.model_idx==1?4:25);
  int grp=ec.model_idx+1; // 1=LIMPEZA, 2=BAYLON, 3=HOMER
  s.collectible_cars.push_back({{ec.x,ec.y,ec.z},cm,grp,ec.model_idx,0xffffffffu});
 }
 // Extract ONLY the giant curved/vertical airport stunt ramps (red-striped Airport_Ramp_05_* and blue-striped bowl quarter-pipe Airport_Atlas_01)!
 s.stunt_ramps.clear();
 for(const auto& m:s.meshes){
  if(m.part!=0||m.vertices.empty()||m.material>=s.materials.size())continue;
  const auto& mn=s.materials[m.material].name;
  bool is_red_ramp=(mn.find("Airport_Ramp_05")!=std::string::npos);
  bool is_blue_ramp=(mn=="Airport_Atlas_01");
  if(!is_red_ramp&&!is_blue_ramp)continue;
  Vec3 lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
  for(const auto& v:m.vertices){
   lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);lo.z=std::min(lo.z,v.z);
   hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);hi.z=std::max(hi.z,v.z);
  }
  float h=hi.y-lo.y;
  if(is_red_ramp&&h>10.0f)s.stunt_ramps.push_back({lo,hi});
  else if(is_blue_ramp&&h>14.0f&&lo.y<1.0f&&hi.y<45.0f)s.stunt_ramps.push_back({lo,hi});
 }
}
} // namespace

struct Reader {
 const std::vector<uint8_t>& data;size_t at=0;
 void take(void* out,size_t bytes){if(bytes>data.size()-std::min(at,data.size()))throw std::runtime_error("Truncated world asset");std::memcpy(out,data.data()+at,bytes);at+=bytes;}
 uint32_t u32(){uint8_t b[4];take(b,4);return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);}
 float f32(){uint32_t b=u32();float f;std::memcpy(&f,&b,4);if(!std::isfinite(f))throw std::runtime_error("Non-finite asset float");return f;}
 Vec3 vec(){return{f32(),f32(),f32()};}
 uint32_t count(uint32_t limit){auto n=u32();if(n>limit)throw std::runtime_error("Asset count exceeds limit");return n;}
 std::string str(){auto n=count(4096);std::string s(n,'\0');take(s.data(),n);return s;}
};
Scene Scene::load(const std::vector<uint8_t>& data){
 Reader r{data};char magic[8];r.take(magic,8);if(std::memcmp(magic,"EXNAT001",8))throw std::runtime_error("Unknown world format");
 auto nm=r.count(2048),ng=r.count(4096),nt=r.count(2000000),nr=r.count(4096);Scene s;s.spawn=r.vec();s.spawn_yaw=r.f32();
 for(uint32_t i=0;i<nm;i++){Material m;m.name=r.str();m.texture=r.str();if(m.texture.find("..")!=std::string::npos||(!m.texture.empty()&&m.texture[0]=='/'))throw std::runtime_error("Invalid texture path");for(auto& c:m.color)c=r.f32();for(auto& u:m.uv)u=r.f32();m.cutoff=r.f32();s.materials.push_back(std::move(m));}
 for(uint32_t i=0;i<ng;i++){Mesh m;m.part=r.u32();m.material=r.u32();auto nv=r.count(2000000),ni=r.count(6000000);if(m.material>=nm||m.part>4||ni%3)throw std::runtime_error("Invalid mesh");m.center=r.vec();m.radius=r.f32();m.pivot=r.vec();m.vertices.resize(nv);m.indices.resize(ni);for(auto& v:m.vertices){v={r.f32(),r.f32(),r.f32(),r.f32(),r.f32(),r.f32(),r.f32(),r.f32()};}for(auto& k:m.indices){k=r.u32();if(k>=nv)throw std::runtime_error("Mesh index outside vertex array");}s.meshes.push_back(std::move(m));}
 for(uint32_t i=0;i<nt;i++)s.collision.push_back({r.vec(),r.vec(),r.vec()});
 for(uint32_t i=0;i<nr;i++){auto n=r.count(100000);std::vector<Vec3> route;for(uint32_t j=0;j<n;j++)route.push_back(r.vec());if(n>=2)s.routes.push_back(std::move(route));}
 if(r.at!=data.size()||s.meshes.empty()||s.routes.empty())throw std::runtime_error("Invalid or empty world");
 if(!s.collision.empty()){
  if(s.routes.size()>1){s.spawn={-315.741f,-0.95f,279.684f};s.spawn_yaw=-0.0021f;}
  split_batched_props(s);
 }else{
  // Tag showroom turntable meshes and split garage.bin's circular turntable rings out of Metal_03 / Metal_04
  std::vector<Mesh> extra_turntables;
  for(auto& m:s.meshes){
   if(m.material>=s.materials.size())continue;
   const auto& mname=s.materials[m.material].name;
   if(mname=="Plataforma_01"||mname=="Plataforma_02"||(mname=="Asfalto_03"&&std::hypot(m.center.x,m.center.z)<1.2f)){
    m.is_turntable=true;
   }else if(mname=="Metal_03"||mname=="Metal_04"){
    std::vector<uint32_t> keep_idx,turn_idx;
    for(size_t t=0;t+2<m.indices.size();t+=3){
     const auto& v0=m.vertices[m.indices[t]];
     const auto& v1=m.vertices[m.indices[t+1]];
     const auto& v2=m.vertices[m.indices[t+2]];
     float cx=(v0.x+v1.x+v2.x)/3.f,cy=(v0.y+v1.y+v2.y)/3.f,cz=(v0.z+v1.z+v2.z)/3.f;
     if(std::hypot(cx,cz)<3.4f&&cy<-0.45f){
      turn_idx.push_back(m.indices[t]);turn_idx.push_back(m.indices[t+1]);turn_idx.push_back(m.indices[t+2]);
     }else{
      keep_idx.push_back(m.indices[t]);keep_idx.push_back(m.indices[t+1]);keep_idx.push_back(m.indices[t+2]);
     }
    }
    if(!turn_idx.empty()){
     Mesh sub;sub.part=m.part;sub.material=m.material;sub.is_turntable=true;
     sub.vertices=m.vertices;sub.indices=std::move(turn_idx);
     sub.center={0.0f,-0.64f,0.06f};sub.pivot=sub.center;sub.radius=3.5f;
     extra_turntables.push_back(std::move(sub));
     m.indices=std::move(keep_idx);
    }
   }
  }
  for(auto& sub:extra_turntables)s.meshes.push_back(std::move(sub));
 }
 // Strip the 272-vertex (1182-index) baked static steering wheel from Interior_01 on Cars 1..25
 // so every playable car displays ONLY ONE clean rotating 3D steering wheel in cockpit view!
 for(auto& m:s.meshes){
  if(m.part==4&&m.material<s.materials.size()&&s.materials[m.material].name=="Interior_01"&&m.vertices.size()==1002&&m.indices.size()==3018){
   bool front_wheel=true,back_wheel=true;
   for(size_t k=0;k<1182;k++)if(m.indices[k]>=272){front_wheel=false;break;}
   if(front_wheel)for(size_t k=1182;k<3018;k++)if(m.indices[k]<272){front_wheel=false;break;}
   for(size_t k=0;k<1836;k++)if(m.indices[k]>=730){back_wheel=false;break;}
   if(back_wheel)for(size_t k=1836;k<3018;k++)if(m.indices[k]<730){back_wheel=false;break;}
   if(front_wheel){
    m.indices.erase(m.indices.begin(),m.indices.begin()+1182);
   }else if(back_wheel){
    m.indices.resize(1836);
   }
  }
 }
 return s;
}

CollisionWorld::CollisionWorld(const Scene& s):scene_(&s){
 for(uint32_t i=0;i<s.collision.size();i++){const auto& t=s.collision[i];if(length(cross(t.b-t.a,t.c-t.a))<.00001f)continue;
  int x0=int(std::floor(std::min({t.a.x,t.b.x,t.c.x})/8)),x1=int(std::floor(std::max({t.a.x,t.b.x,t.c.x})/8));
  int z0=int(std::floor(std::min({t.a.z,t.b.z,t.c.z})/8)),z1=int(std::floor(std::max({t.a.z,t.b.z,t.c.z})/8));
  if(int64_t(x1-x0+1)*(z1-z0+1)>100000)continue;
  for(int x=x0;x<=x1;x++)for(int z=z0;z<=z1;z++)cells_[key(x,z)].push_back(i);
 }
}
float CollisionWorld::ground_height(Vec3 p)const{
 auto it=cells_.find(key(int(std::floor(p.x/8)),int(std::floor(p.z/8))));if(it==cells_.end())return -10000;
 float best=-10000;
 for(auto index:it->second){const auto&t=scene_->collision[index];Vec3 n=normalized(cross(t.b-t.a,t.c-t.a));if(std::abs(n.y)<.55f)continue;
  float den=(t.b.z-t.c.z)*(t.a.x-t.c.x)+(t.c.x-t.b.x)*(t.a.z-t.c.z);if(std::abs(den)<1e-8f)continue;
  float a=((t.b.z-t.c.z)*(p.x-t.c.x)+(t.c.x-t.b.x)*(p.z-t.c.z))/den;
  float b=((t.c.z-t.a.z)*(p.x-t.c.x)+(t.a.x-t.c.x)*(p.z-t.c.z))/den,c=1-a-b;
  if(a<-.001f||b<-.001f||c<-.001f)continue;
  float h=a*t.a.y+b*t.b.y+c*t.c.y;if(h<=p.y+1.0f&&h>best)best=h;
 }return best;
}
static Vec3 closest_triangle(Vec3 p,const Triangle&t){
 Vec3 ab=t.b-t.a,ac=t.c-t.a,ap=p-t.a;float d1=dot(ab,ap),d2=dot(ac,ap);if(d1<=0&&d2<=0)return t.a;
 Vec3 bp=p-t.b;float d3=dot(ab,bp),d4=dot(ac,bp);if(d3>=0&&d4<=d3)return t.b;
 float vc=d1*d4-d3*d2;if(vc<=0&&d1>=0&&d3<=0)return t.a+ab*(d1/(d1-d3));
 Vec3 cp=p-t.c;float d5=dot(ab,cp),d6=dot(ac,cp);if(d6>=0&&d5<=d6)return t.c;
 float vb=d5*d2-d1*d6;if(vb<=0&&d2>=0&&d6<=0)return t.a+ac*(d2/(d2-d6));
 float va=d3*d6-d5*d4;if(va<=0&&(d4-d3)>=0&&(d5-d6)>=0)return t.b+(t.c-t.b)*((d4-d3)/((d4-d3)+(d5-d6)));
 float inv=1/(va+vb+vc);return t.a+ab*(vb*inv)+ac*(vc*inv);
}
bool CollisionWorld::resolve_walls(Vec3& p,float radius)const{
 bool hit=false;int cx=int(std::floor(p.x/8)),cz=int(std::floor(p.z/8));std::unordered_set<uint32_t> visited;
 for(int x=cx-1;x<=cx+1;x++)for(int z=cz-1;z<=cz+1;z++){
  auto it=cells_.find(key(x,z));if(it==cells_.end())continue;
  for(auto index:it->second){if(!visited.insert(index).second)continue;const auto&t=scene_->collision[index];Vec3 n=normalized(cross(t.b-t.a,t.c-t.a));if(std::abs(n.y)>.65f)continue;
   Vec3 center=p+Vec3{0,.85f,0},q=closest_triangle(center,t),d=center-q;float dist=length(d),horizontal=std::sqrt(d.x*d.x+d.z*d.z);
   if(dist<radius&&horizontal>.0001f){float penetration=(radius-dist)*.8f;p.x+=d.x/horizontal*penetration;p.z+=d.z/horizontal*penetration;hit=true;}
  }
 }return hit;
}

void Simulation::build_breakable_props(){
 props.clear();prop_by_mesh.clear();
 for(uint32_t i=0;i<scene_->meshes.size();i++){
  const auto&m=scene_->meshes[i];
  if(m.part!=0||m.radius<0.25f||m.vertices.empty())continue;
  const auto&mat=scene_->materials[m.material].name;
  if(!is_prop_material(mat))continue;
  bool is_car=(mat.find("Mobile_Car_Parabole")!=std::string::npos);
  bool is_plane=(mat.find("Airplane_02")!=std::string::npos);
  float max_rad=is_plane?14.0f:9.5f;
  if(m.radius>max_rad)continue;
  Vec3 lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
  for(const auto& v:m.vertices){
   lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);lo.z=std::min(lo.z,v.z);
   hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);hi.z=std::max(hi.z,v.z);
  }
  float dx=hi.x-lo.x, h=hi.y-lo.y, dz=hi.z-lo.z;
  float min_xz=std::min(dx,dz), w=std::max(dx,dz);
  if(mat.find("Airport_Atlas_03")!=std::string::npos&&(hi.y>=1.25f||h>=1.85f))continue; // Keep shipping containers, container doors & guard booths solid; break ONLY thin entry barriers!
  if(mat.find("Props_")!=std::string::npos&&((min_xz<0.08f&&w>3.5f&&h>2.2f)||(h>4.2f&&w>4.5f)))continue; // Keep Props_01/02/03 shipping container walls & large containers strictly solid!
  if(!is_plane&&(h>13.5f||w>12.5f))continue; // Skip giant overhead highway gantries
  if(is_plane&&(h>8.0f||w>18.0f))continue;
  BreakableProp bp;bp.mesh_index=i;bp.origin=m.center;bp.pos=m.center;
  bp.height=std::max(0.5f,h);bp.min_y=lo.y;bp.max_y=hi.y;
  bp.heavy=is_car||is_plane;
  // Base-level hitbox radius (poles ~0.75m, signs/fences ~1.4-2.6m, parked cars ~1.8-2.4m, small planes ~2.5-4.5m)
  if(is_plane)bp.hit_radius=clamp(w*0.34f,2.2f,4.5f);
  else if(is_car)bp.hit_radius=clamp(w*0.44f,1.55f,2.45f);
  else bp.hit_radius=clamp(w*0.42f,0.75f,2.6f);
  prop_by_mesh[i]=props.size();
  props.push_back(bp);
 }
}
void Simulation::update_breakable_props(float dt){
 for(auto&p:props){
  if(!p.broken){
   for(int i=0;i<max_players;i++){
    auto&c=cars[i];if(!c.active||std::abs(c.speed)<1.5f)continue;
    Vec3 d=p.origin-c.position;
    // Strict vertical bounds check so jumping cleanly over short fences, signs, barriers & parked cars never shatters them!
    if(c.position.y+1.45f<p.min_y||c.position.y>p.max_y+0.30f)continue;
    float hdist=std::hypot(d.x,d.z);
    if(hdist<p.hit_radius+1.15f){
     p.broken=true;p.hidden=false;p.broken_timer=0.f;p.alpha=1.f;
     Vec3 away=hdist>0.1f?Vec3{d.x/hdist,0,d.z/hdist}:forward(c.yaw);
     float spd=clamp(std::abs(c.speed),3.5f,36.f);
     if(p.heavy){
      // Parked cars & small airport planes launch, slide and tumble realistically on impact!
      p.vel=away*(spd*0.62f+3.2f)+Vec3{0,clamp(spd*0.14f+1.2f,1.2f,4.2f),0};
      p.axis=normalized(cross(Vec3{0,1,0},away)+Vec3{0,0.28f,0});
      p.ang_vel=clamp(spd*0.22f,1.4f,4.8f);
     }else{
      // Grounded, realistic knockback scaled by prop height/mass so tall poles & big signs topple instead of rocketing skyward
      float mass_k=clamp(1.45f/std::max(1.0f,p.height*0.38f),0.34f,0.95f);
      p.vel=away*(spd*0.36f+1.6f)*mass_k+Vec3{0,clamp((spd*0.09f+1.0f)*mass_k,0.85f,3.1f),0};
      p.axis=normalized(cross(Vec3{0,1,0},away));
      p.ang_vel=clamp(spd*0.26f*mass_k,1.8f,5.8f);
     }
     c.impact_audio=std::max(c.impact_audio,clamp(spd/28.f,0.34f,0.85f));
     // Trigger collision debris & sparks burst at the exact prop impact point!
     Vec3 hit_pos=c.position+away*1.35f+Vec3{0,0.65f,0};
     c.last_burst={hit_pos,-away,clamp(spd/22.f,0.35f,1.0f),c.last_burst.seq+1};
     break;
    }
   }
  }else{
   p.broken_timer+=dt;
   if(!p.hidden){
    if(length(p.vel)>0.05f||std::abs(p.ang_vel)>0.05f){
     p.pos+=p.vel*dt;
     p.vel.y-=18.f*dt;
     p.angle+=p.ang_vel*dt;
     float h=world.ground_height({p.pos.x,p.pos.y+2.5f,p.pos.z});
     float floor_y=(h>-50.f?h:0.f)+0.35f;
     if(p.pos.y<floor_y){
      p.pos.y=floor_y;
      if(p.vel.y<-1.2f)p.vel.y=-p.vel.y*0.32f;else p.vel.y=0.f;
      p.vel.x*=std::exp(-5.5f*dt);p.vel.z*=std::exp(-5.5f*dt);
      p.ang_vel*=std::exp(-6.5f*dt);
     }
    }
    // Melt/dissolve away after 3.2s so broken signs & poles never litter the road!
    if(p.broken_timer>3.2f){
     float fade=clamp(1.f-(p.broken_timer-3.2f)/1.4f,0.f,1.f);
     p.alpha=fade;
     p.pos.y-=0.45f*dt;
     if(fade<=0.01f){p.hidden=true;p.alpha=0.f;}
    }
   }else{
    // Automatically restore upright once all players drive out of sight (>= 105m away)!
    float min_player=1e9f;
    for(int i=0;i<max_players;i++)if(cars[i].active){
     Vec3 d=p.origin-cars[i].position;
     min_player=std::min(min_player,std::hypot(d.x,d.z));
    }
    if(min_player>=105.f){
     p.broken=false;p.hidden=false;p.broken_timer=0.f;p.alpha=1.f;
     p.pos=p.origin;p.vel={};p.angle=0.f;p.ang_vel=0.f;
    }
   }
  }
 }
}

void Simulation::build_traffic_routes(){
 traffic_routes_=scene_->routes;
 if(scene_->routes.size()<=1)return;
 // Append authentic Unity TrafficWaypoint routes for Airport (16 routes) and Forest (9 routes).
 for(const auto&src:original::extra_traffic_routes()){
  std::vector<Vec3> route;
  route.reserve(src.size());
  bool elevated_deck=(!src.empty()&&src[0][1]>5.0f&&src[0][2]>600.f&&src[0][0]>-120.f&&src[0][0]<120.f);
  if(elevated_deck)continue; // Keep ground traffic off elevated multi-story parking decks
  for(const auto&pt:src){
   Vec3 p{pt[0],pt[1],pt[2]};
   float h=world.ground_height({p.x,p.y+2.5f,p.z});
   if(h>-50.f&&std::abs(h-p.y)<4.5f)p.y=h;
   route.push_back(p);
  }
  if(route.size()>=2)traffic_routes_.push_back(std::move(route));
 }
}
void Simulation::rebuild_checkpoints_for_zone(int zone){
 if(traffic_routes_.empty())return;
 size_t idx=0;
 if(zone==0&&traffic_routes_.size()>scene_->routes.size()+original::airport_route_offset)
  idx=scene_->routes.size()+original::airport_route_offset; // Airport
 else if(zone==1&&traffic_routes_.size()>scene_->routes.size()+original::forest_route_offset)
  idx=scene_->routes.size()+original::forest_route_offset; // Forest
 const auto& r=traffic_routes_[idx];
 checkpoints.clear();
 int step=std::max(1,int(r.size()/5));
 int mid=int(r.size()/2);
 for(int k=1;k<=5;k++){
  Vec3 pt=r[(mid+k*step)%r.size()];
  float h=world.ground_height({pt.x,pt.y+4.f,pt.z});
  if(h>-50.f)pt.y=h;
  checkpoints.push_back(pt);
 }
}
void Simulation::place_npc_on_route(int id,uint32_t route_idx,uint32_t node_idx){
 auto&c=cars[id];
 c.route=route_idx%uint32_t(traffic_routes_.size());
 const auto&path=traffic_routes_[c.route];
 uint32_t start=node_idx%uint32_t(path.size());
 c.position=path[start];
 float h=world.ground_height({c.position.x,c.position.y+2.5f,c.position.z});
 if(h>-50.f&&std::abs(h-c.position.y)<4.5f)c.position.y=h+.04f;else c.position.y+=.04f;
 // All Unity routes (City, Airport, Forest) are authored on exact lanes — follow them strictly with zero sideways shove!
 c.direction=1;
 int next=int(start)+1;
 if(next>=int(path.size())){start=0;c.position=path[0];next=path.size()>1?1:0;}
 c.node=uint32_t(clamp(next,0,int(path.size()-1)));
 Vec3 d=path[c.node]-c.position;d.y=0;
 c.yaw=length(d)>.01f?std::atan2(d.x,-d.z):0.f;
 world.resolve_walls(c.position,1.35f);
 float gh=world.ground_height(c.position+Vec3{0,1.5f,0});
 if(gh>-50.f&&std::abs(gh-path[start].y)<3.0f)c.position.y=gh+0.03f;
 c.rotation=from_yaw_pitch(c.yaw,0.f);
 c.speed=8.5f+float(id%4)*1.4f;
 c.vertical_speed=0;c.steering=0;c.steer_left=0;c.steer_right=0;
 c.stun_timer=0;c.knock_vel={};c.knock_yaw=0;c.knock_pitch=0;c.knock_roll=0;c.knock_pitch_vel=0;c.knock_roll_vel=0;c.npc_accel_pitch=0;c.stuck_timer=0;
 c.dent_count=0;c.damage_scale=1;c.repairing=false;
 c.paint=uint8_t(((id-max_players)*3+int(c.route))%original::npc_color_count);
 c.car_model=uint8_t((id-max_players)%original::npc_car_count);
 c.snapshot_pose();
}
void Simulation::populate_traffic_near(Vec3 center){
 if(traffic_routes_.empty())return;
 struct Candidate {uint32_t r,n;float dist;};
 std::vector<Candidate> list;
 for(uint32_t r=0;r<traffic_routes_.size();r++){
  const auto&path=traffic_routes_[r];
  for(uint32_t n=0;n+1<path.size();n++){
   Vec3 d=path[n]-center;d.y=0;float dist=length(d);
   if(dist>=38.f&&dist<=220.f)list.push_back({r,n,dist});
  }
 }
 // Prefer nearby traffic (30..170m) so other vehicles are immediately visible on spawn.
 std::sort(list.begin(),list.end(),[](const Candidate&a,const Candidate&b){
  float sa=std::abs(a.dist-75.f),sb=std::abs(b.dist-75.f);
  return sa<sb;
 });
 std::vector<Vec3> placed;
 for(int i=max_players;i<max_cars;i++){
  bool found=false;
  for(const auto&cand:list){
   Vec3 p=traffic_routes_[cand.r][cand.n];
   bool clear=true;
   for(const auto&q:placed){Vec3 dd=p-q;dd.y=0;if(length(dd)<18.f){clear=false;break;}}
   if(!clear)continue;
   place_npc_on_route(i,cand.r,cand.n);
   placed.push_back(cars[i].position);
   found=true;break;
  }
  if(!found){
   uint32_t r=uint32_t(i-max_players)%uint32_t(traffic_routes_.size());
   const auto& path=traffic_routes_[r];
   uint32_t n=uint32_t(i-max_players)%uint32_t(std::max<size_t>(1,path.size()-1));
   place_npc_on_route(i,r,n);
   if(path.size()>=2){
    float frac=std::fmod(float((i-max_players)/std::max<size_t>(1,path.size()-1))*0.31f+0.17f,0.82f)+0.10f;
    if(cars[i].node<path.size()){
     cars[i].position=lerp(cars[i].position,path[cars[i].node],frac);
     cars[i].snapshot_pose();
    }
   }
  }
 }
}
void Simulation::recycle_traffic(){
 if(traffic_routes_.size()<=1)return;
 Vec3 anchor=cars[0].position;
 for(int i=max_players;i<max_cars;i++){
  auto&c=cars[i];if(!c.active||c.stun_timer>0.f)continue;
  float min_player=1e9f;
  for(int p=0;p<max_players;p++)if(cars[p].active){Vec3 d=c.position-cars[p].position;d.y=0;min_player=std::min(min_player,length(d));}
  // Never pop/disappear an NPC right in front of the player (< 50m).
  if(min_player<50.f)continue;
  bool too_far=(min_player>=220.f);
  bool stuck_away=(min_player>=55.f&&c.stuck_timer>6.0f);
  if(!too_far&&!stuck_away)continue;
  // Find a route node 95..195m from player 0 and clear of all cars.
  float best_score=1e9f;uint32_t best_r=0,best_n=0;bool ok=false;
  for(uint32_t r=0;r<traffic_routes_.size();r++){
   const auto&path=traffic_routes_[r];
   for(uint32_t n=0;n+1<path.size();n++){
    Vec3 d=path[n]-anchor;d.y=0;float dist=length(d);
    if(dist<95.f||dist>195.f)continue;
    bool clear=true;
    for(int j=0;j<max_cars;j++)if(j!=i&&cars[j].active){Vec3 dd=path[n]-cars[j].position;dd.y=0;if(length(dd)<20.f){clear=false;break;}}
    if(!clear)continue;
    float score=std::abs(dist-135.f)+float((r*7+n*3+i*11)%19);
    if(score<best_score){best_score=score;best_r=r;best_n=n;ok=true;}
   }
  }
  if(ok){place_npc_on_route(i,best_r,best_n);if(physics_)physics_->teleport(i);}
 }
}

Simulation::Simulation(const Scene& s):scene_(&s),world(s){
 build_traffic_routes();
 build_breakable_props();
 collected_minis.assign(s.collectible_cars.size(),0);
 reset_car(0);cars[0].active=true;
 const auto& r=s.routes.front();int mid=int(r.size()/2);
 for(int k=1;k<=5;k++)checkpoints.push_back(r[(mid+k*std::max(1,int(r.size()/5)))%r.size()]);
 for(int i=max_players;i<max_cars;i++)cars[i].active=true;
 populate_traffic_near(cars[0].position);
 physics_=std::make_unique<VehiclePhysics>(s,cars);
}
Simulation::~Simulation()=default;
bool Simulation::is_collectible_mesh_collected(uint32_t mesh_idx)const{
 if(mesh_idx==0xffffffffu)return false;
 for(size_t i=0;i<scene_->collectible_cars.size()&&i<collected_minis.size();i++){
  if(collected_minis[i]&&scene_->collectible_cars[i].mesh_index==mesh_idx)return true;
 }
 return false;
}
void Simulation::repair_car(int id){if(id<0||id>=max_cars)return;cars[id].repairing=true;}

void Simulation::reset_car(int id){if(id<0||id>=max_players)return;auto&c=cars[id];c.position=scene_->spawn+Vec3{float(id)*3,0,0};c.yaw=scene_->spawn_yaw;c.speed=0;c.vertical_speed=0;c.steering=0;c.steer_left=0;c.steer_right=0;c.original_input={};c.gear=0;c.yaw_rate=0;c.gas=c.brake=c.hand=0;c.smooth_steer=c.smooth_gas=c.smooth_brake=c.smooth_hand=0;c.wheel_spin=0;c.slip_angle=0;c.drift_audio=0;c.impact_audio=0;c.npc_horn=0;c.garage_trigger=false;c.garage_cooldown=2.f;c.velocity={};c.angular={};c.rotation={0,std::sin(-c.yaw/2),0,std::cos(-c.yaw/2)};c.reset_version++;c.snapshot_pose();if(physics_)physics_->teleport(id);}
void Simulation::exit_paint_shop(int id){
 if(id<0||id>=max_players)return;
 auto&c=cars[id];
 int bay_idx=active_paint_shop;
 if(bay_idx<0||bay_idx>=int(paint_shop_bays.size())){
  float best=1e9f;
  for(size_t g=0;g<paint_shop_bays.size();g++){
   float d=length(c.position-paint_shop_bays[g].gate_pos);
   if(d<best){best=d;bay_idx=int(g);}
  }
 }
 if(bay_idx>=0&&bay_idx<int(paint_shop_bays.size())){
  const auto&bay=paint_shop_bays[bay_idx];
  Vec3 out={-bay.inside_dir.x,0.f,-bay.inside_dir.z};
  Vec3 pos=bay.gate_pos+out*3.8f;
  float gh=world.ground_height({pos.x,pos.y+3.0f,pos.z});
  if(gh>-50.f)pos.y=gh+0.12f;
  c.position=pos;
  c.yaw=std::atan2(out.x,-out.z);
  c.rotation=from_yaw_pitch(c.yaw,0.f);
  c.speed=0;c.vertical_speed=0;c.velocity={};c.angular={};
  c.steering=0;c.steer_left=0;c.steer_right=0;c.yaw_rate=0;
  c.gas=c.brake=c.hand=0;c.smooth_gas=c.smooth_brake=c.smooth_hand=c.smooth_steer=0;
  c.original_input={};c.gear=0;c.garage_trigger=false;c.garage_cooldown=4.0f;
  c.reset_version++;c.snapshot_pose();
  if(physics_)physics_->teleport(id);
  paint_shop_open[bay_idx]=1.f;
 }
}
void Simulation::upright_car(int id){
 if(id<0||id>=max_players)return;
 auto&c=cars[id];
 float gh=world.ground_height({c.position.x,c.position.y+4.f,c.position.z});
 float base_y=(gh>-50.f)?std::max(c.position.y,gh):c.position.y;
 c.position.y=base_y+3.0f;
 world.resolve_walls(c.position,1.35f);
 c.rotation=from_yaw_pitch(c.yaw,0.f);
 c.velocity.y=0.f;c.vertical_speed=0.f;
 c.angular={};c.yaw_rate=0.f;
 c.smooth_steer=0;c.steering=0;c.steer_left=0;c.steer_right=0;
 c.original_input.brake_release=true;
 c.reset_version++;
 c.snapshot_pose();
 if(physics_)physics_->teleport(id);
}
void Simulation::move_to_zone(int id,int zone){
 if(id<0||id>=max_players||zone<0||zone>=3)return;
 reset_car(id);auto&p=original::zone_spawns[zone];cars[id].position={p[0],p[1],p[2]};cars[id].yaw=p[3];cars[id].rotation={0,std::sin(-p[3]/2),0,std::cos(-p[3]/2)};cars[id].snapshot_pose();if(physics_)physics_->teleport(id);
 if(id==0){
  rebuild_checkpoints_for_zone(zone);
  cars[0].checkpoint=0;
  populate_traffic_near(cars[0].position);
  if(physics_)for(int i=max_players;i<max_cars;i++)if(cars[i].active)physics_->teleport(i);
 }
}
void Simulation::restart_mission(){mission_time=180;mission_number++;for(int i=0;i<max_players;i++){cars[i].checkpoint=0;cars[i].score=0;}}
void Simulation::control_car(int id,Controls input,float dt){
 auto&c=cars[id];if(!c.active)return;if(input.reset&&id<max_players)upright_car(id);
 Vec3 previous_position=c.position;
 dt=clamp(dt,0.f,.05f);
 float gas=std::isfinite(input.throttle)?clamp(input.throttle,-1.f,1.f):0;
 float steer=std::isfinite(input.steer)?clamp(input.steer,-1.f,1.f):0;
 if(id<max_players){
  c.paint=std::min<uint8_t>(input.paint,7);c.tune=0; // Original ECDS has no Stock/Sport/Extreme tiers
  c.car_model=std::min<uint8_t>(input.car_model,uint8_t(original::playable_car_count-1));
  auto&state=c.original_input;
  auto approach=[&](float cur,float target,float press_rate,float release_rate){
   float rate=(std::abs(target)>std::abs(cur))?press_rate:release_rate;
   float step=rate*dt;
   if(cur<target)return std::min(target,cur+step);
   if(cur>target)return std::max(target,cur-step);
   return target;
  };
  float target_g=(gas>0.f)?clamp(gas,0.f,1.f):0.f;
  float target_b=(gas<0.f)?clamp(-gas,0.f,1.f):clamp(input.brake,0.f,1.f);
  float target_h=input.handbrake?1.f:0.f;
  c.smooth_gas=approach(c.smooth_gas,target_g,6.5f,8.5f);
  c.smooth_brake=approach(c.smooth_brake,target_b,7.5f,9.0f);
  c.smooth_hand=approach(c.smooth_hand,target_h,8.0f,9.0f);
  float pedal=c.smooth_gas,brake=c.smooth_brake,hand=c.smooth_hand;
  bool steer_l=input.left||(!input.direct_steer&&steer<0);
  bool steer_r=input.right||(!input.direct_steer&&steer>0);
  float steer_cmd=0.f;
  if(input.direct_steer){
   c.smooth_steer=clamp(steer,-1.f,1.f);
   steer_cmd=c.smooth_steer;
  }else{
   float target_s=(steer_r?1.f:0.f)-(steer_l?1.f:0.f);
   float rate=(target_s!=0.f)?5.2f:(original::wheel_return_speed/original::wheel_angle_max);
   float step=rate*dt;
   if(c.smooth_steer<target_s)c.smooth_steer=std::min(target_s,c.smooth_steer+step);
   else if(c.smooth_steer>target_s)c.smooth_steer=std::max(target_s,c.smooth_steer-step);
   steer_cmd=c.smooth_steer;
  }
  if(state.gear<0&&pedal>0.f&&brake==0.f&&c.speed>=-0.35f){state.gear=1;state.brake_release=true;}
  if(brake>0.05f&&pedal==0.f&&c.speed<=0.40f){state.gear=-1;state.brake_release=true;}
  auto drive=original::send_input(state,pedal,brake,steer_cmd,hand,c.speed,dot(c.velocity,{std::cos(c.yaw),0,std::sin(c.yaw)}),length(c.angular));
  c.gear=drive.gear;c.gas=pedal;c.brake=brake;c.hand=hand;c.steering=drive.steer;
  auto angles=original::steer_angles(c.steering,c.speed,input.esp);c.steer_left=angles[0];c.steer_right=angles[1];
  physics_->control(id,drive,input,dt);
  return;
 }else if(c.stun_timer>0.f){
  // Real dynamic Bullet rigidbody simulates knocked/tumbling NPC until stun_timer expires.
  c.stun_timer=std::max(0.f,c.stun_timer-dt);
  c.engine.update(c.speed/original::wheel_radius,dt);
  if(c.stun_timer<=0.f&&!traffic_routes_.empty()){
   // Clean post-crash recovery: snap smoothly back to nearest on-road TrafficWaypoint and resume rolling.
   uint32_t best_r=c.route%uint32_t(traffic_routes_.size()),best_n=0;
   float best_d=1e9f;
   for(uint32_t r=0;r<traffic_routes_.size();r++){
    const auto& rp=traffic_routes_[r];
    for(uint32_t n=0;n+1<rp.size();n++){
     if(std::abs(rp[n].y-c.position.y)>4.5f)continue;
     float d=std::hypot(rp[n].x-c.position.x,rp[n].z-c.position.z);
     if(d<best_d){best_d=d;best_r=r;best_n=n;}
    }
   }
   c.route=best_r;
   const auto& path=traffic_routes_[c.route];
   uint32_t next_n=std::min<uint32_t>(best_n+1,uint32_t(path.size()-1));
   c.node=next_n;c.direction=1;c.stuck_timer=0.f;
   c.position=path[best_n];
   float gh=world.ground_height(c.position+Vec3{0,1.5f,0});
   if(gh>-50.f)c.position.y=gh+0.04f;
   Vec3 seg=path[next_n]-c.position;seg.y=0;
   if(length(seg)>0.2f)c.yaw=std::atan2(seg.x,-seg.z);
   c.rotation=from_yaw_pitch_roll(c.yaw,0.f,0.f);
   c.speed=6.5f;c.velocity=forward(c.yaw)*c.speed;c.angular={};
   if(physics_)physics_->teleport(id);
  }
  if(!finite(c.position)||c.position.y< -45||std::abs(c.position.x)>4500||std::abs(c.position.z)>4500)place_npc_on_route(id,c.route,0);
  return;
 }else{
  // Authentic original ECDS TSTrafficAI + TSSimpleCar pure-pursuit lookahead steering & bicycle kinematics:
  // Smooth front-wheel steering, rounded corner arcs, true mid-route intersection chaining, zero rail-snapping.
  c.brake=gas<-0.1f?-gas:0.f;
  float accel=(gas>=0.f)?(gas*5.4f):(gas*18.5f);
  if(std::abs(gas)<0.01f)accel=-c.speed*0.42f;
  c.speed=clamp(c.speed+accel*dt,0.f,15.5f);
  c.npc_accel_pitch=0.f;c.knock_pitch=0.f;c.knock_roll=0.f;
  c.knock_pitch_vel=0.f;c.knock_roll_vel=0.f;
  c.vertical_speed=0.f;
  c.engine.update(c.speed/original::wheel_radius,dt);
  if(c.speed<0.5f)c.stuck_timer+=dt;else c.stuck_timer=std::max(0.f,c.stuck_timer-dt*2.f);

  if(!traffic_routes_.empty()){
   auto find_continuation=[&](uint32_t cur_r,Vec3 end_pt,Vec3 cur_dir,uint32_t& out_r,uint32_t& out_n)->bool{
    const auto& cr=traffic_routes_[cur_r%traffic_routes_.size()];
    if(cr.size()>=2){
     Vec3 wrap_d=cr.front()-cr.back();wrap_d.y=0;
     if(length(wrap_d)<28.f){out_r=cur_r;out_n=0;return true;}
    }
    float best_score=1e9f;bool found=false;
    for(uint32_t r=0;r<traffic_routes_.size();r++){
     const auto& rp=traffic_routes_[r];
     if(rp.size()<2)continue;
     for(uint32_t n=0;n+1<rp.size();n++){
      if(r==cur_r&&n+2>=rp.size())continue;
      if(std::abs(rp[n].y-end_pt.y)>3.5f)continue;
      float d=std::hypot(rp[n].x-end_pt.x,rp[n].z-end_pt.z);
      if(d>36.f)continue;
      Vec3 nd=rp[n+1]-rp[n];nd.y=0;float nl=length(nd);
      if(nl<0.5f)continue;
      nd=nd*(1.f/nl);
      float align=dot(cur_dir,nd);
      if(align<-0.35f)continue; // Never snap into oncoming lane
      float score=d+(1.f-align)*8.0f;
      if(score<best_score){best_score=score;out_r=r;out_n=n+1;found=true;}
     }
    }
    return found;
   };

   // 1. Advance waypoint index cleanly when reaching or passing route[c.node], chaining across intersections.
   int hops=0;
   while(hops++<4){
    const auto& route=traffic_routes_[c.route%traffic_routes_.size()];
    if(route.size()<2)break;
    c.node=std::min<uint32_t>(c.node,uint32_t(route.size()-1));
    Vec3 tgt=route[c.node];
    Vec3 to_tgt=tgt-c.position;to_tgt.y=0;
    float dist_tgt=length(to_tgt);
    bool passed=false;
    if(c.node>0){
     Vec3 seg=route[c.node]-route[c.node-1];seg.y=0;
     if(length(seg)>0.2f&&dot(c.position-tgt,normalized(seg))>0.f)passed=true;
    }
    float reach_r=clamp(2.4f+c.speed*0.24f,2.4f,5.2f);
    if(dist_tgt<=reach_r||passed){
     if(c.node+1<route.size()){
      c.node++;
      continue;
     }
     uint32_t nr=c.route,nn=0;
     Vec3 cur_dir=forward(c.yaw);
     if(find_continuation(c.route,tgt,cur_dir,nr,nn)){
      c.route=nr;c.node=nn;
      continue;
     }
     // True dead-end: recycle cleanly off-screen (never jump 450m across buildings to route[0]!).
     Vec3 ref=cars[0].position;
     uint32_t rec_r=c.route,rec_n=0;float best_sc=1e9f;bool ok=false;
     for(uint32_t r=0;r<traffic_routes_.size();r++){
      const auto& path=traffic_routes_[r];
      for(uint32_t n=0;n+1<path.size();n+=2){
       Vec3 dp=path[n]-ref;dp.y=0;float d=length(dp);
       if(d<55.f||d>195.f)continue;
       bool crowded=false;
       for(int j=0;j<max_cars;j++)if(j!=id&&cars[j].active){Vec3 dd=path[n]-cars[j].position;dd.y=0;if(length(dd)<24.f){crowded=true;break;}}
       if(crowded)continue;
       float sc=std::abs(d-115.f);
       if(sc<best_sc){best_sc=sc;rec_r=r;rec_n=n;ok=true;}
      }
     }
     if(ok){place_npc_on_route(id,rec_r,rec_n);if(physics_)physics_->teleport(id);return;}
     c.node=0;
     break;
    }
    break;
   }

   // 2. Original TSTrafficAI Lookahead point (LOOKAHEAD_CONST=2.0 + LOOKAHEAD_FACTOR=0.33 * speed) spanning corners!
   const auto& route=traffic_routes_[c.route%traffic_routes_.size()];
   if(route.size()>=2){
    uint32_t ni=std::min<uint32_t>(c.node,uint32_t(route.size()-1));
    float look_dist=clamp(2.2f+0.33f*c.speed,2.5f,8.5f);
    Vec3 look_pt=route[ni];
    Vec3 p_cur=c.position;p_cur.y=0;
    float rem=look_dist;
    uint32_t walk_r=c.route,walk_n=ni;
    for(int s=0;s<4&&rem>0.01f;s++){
     const auto& wr=traffic_routes_[walk_r%traffic_routes_.size()];
     if(walk_n>=wr.size())break;
     Vec3 wp=wr[walk_n];wp.y=0;
     Vec3 d=wp-p_cur;float dl=length(d);
     if(dl>=rem){
      look_pt=p_cur+d*(rem/std::max(0.001f,dl));
      rem=0.f;
      break;
     }
     rem-=dl;p_cur=wp;look_pt=wp;
     if(walk_n+1<wr.size()){
      walk_n++;
     }else{
      Vec3 wdir=(walk_n>0)?normalized(Vec3{wr[walk_n].x-wr[walk_n-1].x,0.f,wr[walk_n].z-wr[walk_n-1].z}):forward(c.yaw);
      uint32_t nr=walk_r,nn=0;
      if(find_continuation(walk_r,wr[walk_n],wdir,nr,nn)){walk_r=nr;walk_n=nn;}
      else break;
     }
    }
    // 3. Pure-pursuit bicycle steering & smooth heading integration (real car arcs, never robotic snapping!)
    Vec3 fwd=forward(c.yaw);
    Vec3 right{std::cos(c.yaw),0.f,std::sin(c.yaw)};
    Vec3 to_look=look_pt-c.position;to_look.y=0;
    float ld=std::max(1.5f,length(to_look));
    float local_x=dot(to_look,right);
    float local_z=dot(to_look,fwd);
    float target_steer=0.f;
    if(local_z<0.f){
     target_steer=(local_x>=0.f)?0.58f:-0.58f;
    }else{
     float kappa=2.0f*local_x/(ld*ld);
     target_steer=clamp(std::atan(2.65f*kappa),-0.58f,0.58f);
    }
    float cur_steer_rad=c.steering*0.58f;
    cur_steer_rad+=(target_steer-cur_steer_rad)*std::min(1.f,dt*9.0f);
    c.steering=clamp(cur_steer_rad/0.58f,-1.f,1.f);
    c.steer_left=cur_steer_rad*0.85f;
    c.steer_right=cur_steer_rad*0.85f;
    float yaw_rate=(c.speed/2.65f)*std::tan(cur_steer_rad);
    c.yaw=angle_wrap(c.yaw+yaw_rate*dt);
    Vec3 move_dir=forward(c.yaw);
    c.position.x+=move_dir.x*c.speed*dt;
    c.position.z+=move_dir.z*c.speed*dt;
    // Gentle lane-centering tether if cross-track error exceeds 2.2m on tight corners.
    if(ni>0&&ni<route.size()){
     Vec3 a=route[ni-1],b=route[ni];a.y=0;b.y=0;
     Vec3 ab=b-a;float ab2=dot(ab,ab);
     if(ab2>0.25f){
      float t=clamp(dot(Vec3{c.position.x-a.x,0.f,c.position.z-a.z},ab)/ab2,0.f,1.f);
      Vec3 proj=a+ab*t;
      Vec3 err{proj.x-c.position.x,0.f,proj.z-c.position.z};
      float el=length(err);
      if(el>2.2f){
       float pull=std::min(el-2.2f,dt*3.5f);
       c.position.x+=err.x/el*pull;
       c.position.z+=err.z/el*pull;
      }
     }
    }
   }
  }
  Vec3 dir=forward(c.yaw);
  c.distance+=c.speed*dt;
  c.odometer+=c.speed*dt;
  c.velocity=dir*c.speed;
  // Direct road-surface snap + smooth terrain-slope pitch only (zero suspension bounce, zero curb snagging).
  float h=world.ground_height({c.position.x,c.position.y+1.2f,c.position.z});
  if(h>-50.f)c.position.y=h+0.04f;
  float hf=world.ground_height(c.position+dir*1.4f+Vec3{0,1.2f,0}),hb=world.ground_height(c.position-dir*1.4f+Vec3{0,1.2f,0});
  float pitch=(hf>-50.f&&hb>-50.f&&std::abs(hf-hb)<1.1f)?clamp(std::atan2(hf-hb,2.8f),-.18f,.18f):0.f;
  c.rotation=slerp(c.rotation,from_yaw_pitch_roll(c.yaw,pitch,0.f),std::min(1.f,dt*14.f));
  if(!finite(c.position)||c.position.y< -45||std::abs(c.position.x)>4500||std::abs(c.position.z)>4500)place_npc_on_route(id,c.route,0);
 }
}
Controls Simulation::npc_input(int id){
 const auto&c=cars[id];
 float base_cruise=11.2f+float((id-max_players)%4)*1.0f; // Original TSSimpleCar ~40-51 km/h
 float desired=base_cruise;
 // Authentic TSTrafficAI::GetBrakeForCorners — slow smoothly before approaching sharp turns!
 if(!traffic_routes_.empty()){
  const auto& route=traffic_routes_[c.route%traffic_routes_.size()];
  if(route.size()>=2){
   uint32_t n0=std::min<uint32_t>(c.node,uint32_t(route.size()-1));
   Vec3 d0=route[n0]-c.position;d0.y=0;
   float l0=length(d0);
   if(l0>0.3f){
    float seg_yaw=std::atan2(d0.x,-d0.z);
    float corner=std::abs(angle_wrap(seg_yaw-c.yaw));
    if(l0<18.f&&n0+1<route.size()){
     Vec3 d1=route[n0+1]-route[n0];d1.y=0;
     if(length(d1)>0.3f){
      float next_turn=std::abs(angle_wrap(std::atan2(d1.x,-d1.z)-seg_yaw));
      float prox=clamp(1.f-l0/18.f,0.f,1.f);
      corner=std::max(corner,next_turn*(0.45f+0.55f*prox));
     }
    }
    desired=std::max(4.5f,base_cruise/(1.f+corner*2.1f));
   }
  }
 }
 // Clean longitudinal-only spacing & antisymmetric intersection yield (zero deadlocks, never stops for oncoming traffic).
 Vec3 fwd=forward(c.yaw);
 Vec3 right{std::cos(c.yaw),0,std::sin(c.yaw)};
 bool hard_stop=false;
 for(int j=0;j<max_cars;j++)if(j!=id&&cars[j].active){
  Vec3 d=cars[j].position-c.position;
  if(std::abs(d.y)>2.6f)continue;
  d.y=0;
  float ahead=dot(d,fwd);
  if(ahead<=0.f||ahead>=18.5f)continue;
  float lat=std::abs(dot(d,right));
  if(j<max_players){
   if(lat<2.6f){
    if(ahead<6.5f){desired=0.f;hard_stop=true;}
    else desired=std::min(desired,(ahead-6.5f)*1.15f);
   }
  }else{
   float same_dir=dot(fwd,forward(cars[j].yaw));
   if(same_dir<-0.50f)continue; // Oncoming traffic in opposite lane: never stop!
   if(same_dir>0.50f){
    // Same-lane vehicle ahead: maintain clean bumper gap (if overlapping < 1.5m, lower id pulls away first).
    if(lat<2.3f&&!(ahead<1.5f&&id<j)){
     if(ahead<7.2f){desired=0.f;hard_stop=true;}
     else{
      float cap=(ahead-7.2f)*1.10f;
      if(cars[j].speed>0.5f)cap=std::min(cap,cars[j].speed*0.95f);
      desired=std::min(desired,cap);
     }
    }
   }else{
    // Crossing intersection: strict antisymmetric priority (higher id yields, lower id always proceeds -> zero deadlocks).
    if(ahead<13.0f&&lat<3.0f){
     bool other_stopped=(cars[j].speed<0.5f||cars[j].stun_timer>0.f);
     if(id>j||(other_stopped&&ahead<6.8f)){
      if(ahead<7.2f){desired=0.f;hard_stop=true;}
      else desired=std::min(desired,(ahead-7.2f)*1.10f);
     }
    }
   }
  }
 }
 float throttle_cmd=hard_stop?-1.f:clamp((desired-c.speed)*0.65f,-1.f,1.f);
 return{throttle_cmd,0.f,false,false};
}
void Simulation::tick(const std::array<Controls,max_players>& inputs,float dt){
 dt=clamp(dt,0.f,.05f);elapsed+=dt;mission_time=std::max(0.f,mission_time-dt);collect_popup_timer=std::max(0.f,collect_popup_timer-dt);
 for(auto&c:cars)if(c.active){c.snapshot_pose();c.npc_horn=std::max(0.f,c.npc_horn-dt);c.garage_cooldown=std::max(0.f,c.garage_cooldown-dt);}
 for(int i=0;i<max_cars;i++)control_car(i,i<max_players?inputs[i]:npc_input(i),dt);
 physics_->step(dt);
 update_breakable_props(dt);
 // Gentle longitudinal-only rear braking if two same-lane NPCs ever close within 5m (never shoves NPCs off-rail).
 for(int i=max_players;i<max_cars;i++)if(cars[i].active&&cars[i].stun_timer<=0.f)for(int j=i+1;j<max_cars;j++)if(cars[j].active&&cars[j].stun_timer<=0.f){
  Vec3 d=cars[j].position-cars[i].position;if(std::abs(d.y)>2.2f)continue;
  d.y=0;float l=length(d);
  if(l<5.2f&&dot(forward(cars[i].yaw),forward(cars[j].yaw))>0.5f){
   if(dot(d,forward(cars[i].yaw))>0.f)cars[i].speed*=0.4f;
   else cars[j].speed*=0.4f;
  }
 }
 recycle_traffic();
 // In-world AUTO PAINT SHOP animated doors (open on approach <= 22m, enter bay to customize paint!).
 for(size_t g=0;g<paint_shop_bays.size();g++){
  const auto&bay=paint_shop_bays[g];
  bool near_door=false,far_from_door=true;
  for(int i=0;i<max_players;i++){
   const auto&c=cars[i];if(!c.active)continue;
   Vec3 d=c.position-bay.gate_pos;
   float hdist=std::hypot(d.x,d.z);
   if(std::abs(d.y)<4.5f&&hdist<22.f)near_door=true;
   if(std::abs(d.y)<5.5f&&hdist<26.f)far_from_door=false;
  }
  float prev_open=paint_shop_open[g];
  if(near_door){
   paint_shop_open[g]=std::min(1.f,paint_shop_open[g]+dt*0.85f);
   if(prev_open<0.05f&&paint_shop_open[g]>=0.05f)paint_shop_door_sound=true;
  }else if(far_from_door){
   paint_shop_open[g]=std::max(0.f,paint_shop_open[g]-dt*0.55f);
  }
 }
 for(int i=0;i<max_players;i++){
  auto&c=cars[i];if(!c.active||c.garage_cooldown>0.f)continue;
  Vec3 mid_pos=(c.prev_position+c.position)*0.5f;
  for(size_t g=0;g<paint_shop_bays.size();g++){
   const auto&bay=paint_shop_bays[g];
   Vec3 right_bay{-bay.inside_dir.z,0.f,bay.inside_dir.x};
   auto inside_bay=[&](Vec3 pt){
    Vec3 rel=pt-bay.gate_pos;
    if(std::abs(rel.y)>3.2f)return false;
    float depth=rel.x*bay.inside_dir.x+rel.z*bay.inside_dir.z;
    float lat=std::abs(rel.x*right_bay.x+rel.z*right_bay.z);
    return depth>=1.0f&&depth<=13.5f&&lat<=3.6f;
   };
   if(inside_bay(c.position)||inside_bay(mid_pos)){
    c.garage_trigger=true;c.garage_cooldown=5.0f;active_paint_shop=int(g);break;
   }
  }
 }
 if(mission_time>0)for(int i=0;i<max_players;i++){auto&c=cars[i];if(!c.active||checkpoints.empty())continue;Vec3 d=c.position-checkpoints[c.checkpoint%checkpoints.size()];d.y=0;if(length(d)<7){c.checkpoint++;c.score+=100;}}
 // Original ECDS collectible miniature supercar pickup (no reward/currency, shows pull-down mini-window!)
 if(!scene_->collectible_cars.empty()&&collected_minis.size()==scene_->collectible_cars.size()){
  static constexpr int kGroupMax[4]={10,5,10,10};
  for(int p=0;p<max_players;p++){
   const auto& c=cars[p];if(!c.active)continue;
   Vec3 car_ctr=c.position+Vec3{0,0.65f,0};
   for(size_t k=0;k<scene_->collectible_cars.size();k++){
    if(collected_minis[k])continue;
    const auto& cc=scene_->collectible_cars[k];
    if(length(car_ctr-cc.pos)<3.4f){
     collected_minis[k]=1;
     collected_total++;
     int grp=clamp(cc.group,0,3);
     collected_by_group[grp]++;
     collect_popup_timer=4.0f;
     collect_popup_car_model=cc.car_model;
     collect_popup_group=grp;
     collect_popup_count=collected_by_group[grp];
     collect_popup_max=kGroupMax[grp];
     collect_sound=true;
    }
   }
  }
 }
}
void Simulation::step_car(int id,Controls input,float dt){
 if(id>=0&&id<max_cars&&cars[id].active)cars[id].snapshot_pose();
 control_car(id,input,dt);physics_->step(dt);update_breakable_props(dt);
}
void Simulation::predict(int id,Controls input,float dt){if(id>=0&&id<max_players)step_car(id,input,dt);}
void Simulation::teleport_car(int id){if(id>=0&&id<max_cars&&physics_)physics_->teleport(id);}
void Simulation::tick_local_mp(int local_id,Controls local_input,float dt,bool recycle_npcs){
 dt=clamp(dt,0.f,.05f);elapsed+=dt;mission_time=std::max(0.f,mission_time-dt);collect_popup_timer=std::max(0.f,collect_popup_timer-dt);
 if(local_id>=0&&local_id<max_players&&cars[local_id].active){
  cars[local_id].snapshot_pose();
  cars[local_id].npc_horn=std::max(0.f,cars[local_id].npc_horn-dt);
  cars[local_id].garage_cooldown=std::max(0.f,cars[local_id].garage_cooldown-dt);
 }
 for(int i=max_players;i<max_cars;i++)if(cars[i].active){
  cars[i].snapshot_pose();
  cars[i].npc_horn=std::max(0.f,cars[i].npc_horn-dt);
 }
 if(local_id>=0&&local_id<max_players&&cars[local_id].active)control_car(local_id,local_input,dt);
 for(int i=max_players;i<max_cars;i++)control_car(i,npc_input(i),dt);
 physics_->step(dt,local_id);
 update_breakable_props(dt);
 for(int i=max_players;i<max_cars;i++)if(cars[i].active&&cars[i].stun_timer<=0.f)for(int j=i+1;j<max_cars;j++)if(cars[j].active&&cars[j].stun_timer<=0.f){
  Vec3 d=cars[j].position-cars[i].position;if(std::abs(d.y)>2.2f)continue;
  d.y=0;float l=length(d);
  if(l<5.2f&&dot(forward(cars[i].yaw),forward(cars[j].yaw))>0.5f){
   if(dot(d,forward(cars[i].yaw))>0.f)cars[i].speed*=0.4f;
   else cars[j].speed*=0.4f;
  }
 }
 if(recycle_npcs)recycle_traffic();
 for(size_t g=0;g<paint_shop_bays.size();g++){
  const auto&bay=paint_shop_bays[g];
  bool near_door=false,far_from_door=true;
  for(int i=0;i<max_players;i++){
   const auto&c=cars[i];if(!c.active)continue;
   Vec3 d=c.position-bay.gate_pos;
   float hdist=std::hypot(d.x,d.z);
   if(std::abs(d.y)<4.5f&&hdist<22.f)near_door=true;
   if(std::abs(d.y)<5.5f&&hdist<26.f)far_from_door=false;
  }
  float prev_open=paint_shop_open[g];
  if(near_door){
   paint_shop_open[g]=std::min(1.f,paint_shop_open[g]+dt*0.85f);
   if(prev_open<0.05f&&paint_shop_open[g]>=0.05f)paint_shop_door_sound=true;
  }else if(far_from_door){
   paint_shop_open[g]=std::max(0.f,paint_shop_open[g]-dt*0.55f);
  }
 }
 if(local_id>=0&&local_id<max_players&&cars[local_id].active&&cars[local_id].garage_cooldown<=0.f){
  auto&c=cars[local_id];
  Vec3 mid_pos=(c.prev_position+c.position)*0.5f;
  for(size_t g=0;g<paint_shop_bays.size();g++){
   const auto&bay=paint_shop_bays[g];
   Vec3 right_bay{-bay.inside_dir.z,0.f,bay.inside_dir.x};
   auto inside_bay=[&](Vec3 pt){
    Vec3 rel=pt-bay.gate_pos;
    if(std::abs(rel.y)>3.2f)return false;
    float depth=rel.x*bay.inside_dir.x+rel.z*bay.inside_dir.z;
    float lat=std::abs(rel.x*right_bay.x+rel.z*right_bay.z);
    return depth>=1.0f&&depth<=13.5f&&lat<=3.6f;
   };
   if(inside_bay(c.position)||inside_bay(mid_pos)){
    c.garage_trigger=true;c.garage_cooldown=5.0f;active_paint_shop=int(g);break;
   }
  }
 }
 if(mission_time>0&&local_id>=0&&local_id<max_players&&cars[local_id].active&&!checkpoints.empty()){
  auto&c=cars[local_id];Vec3 d=c.position-checkpoints[c.checkpoint%checkpoints.size()];d.y=0;if(length(d)<7){c.checkpoint++;c.score+=100;}
 }
 if(!scene_->collectible_cars.empty()&&collected_minis.size()==scene_->collectible_cars.size()&&local_id>=0&&local_id<max_players&&cars[local_id].active){
  static constexpr int kGroupMax[4]={10,5,10,10};
  const auto& c=cars[local_id];
  Vec3 car_ctr=c.position+Vec3{0,0.65f,0};
  for(size_t k=0;k<scene_->collectible_cars.size();k++){
   if(collected_minis[k])continue;
   const auto& cc=scene_->collectible_cars[k];
   if(length(car_ctr-cc.pos)<3.4f){
    collected_minis[k]=1;
    collected_total++;
    int grp=clamp(cc.group,0,3);
    collected_by_group[grp]++;
    collect_popup_timer=4.0f;
    collect_popup_car_model=cc.car_model;
    collect_popup_group=grp;
    collect_popup_count=collected_by_group[grp];
    collect_popup_max=kGroupMax[grp];
    collect_sound=true;
   }
  }
 }
}
}
