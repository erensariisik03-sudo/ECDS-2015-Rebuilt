#include "damage.hpp"
namespace extreme {
static uint32_t hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
std::vector<Vertex> deform_vertices(const Mesh&m,const Car&c){
 auto vertices=m.vertices;
 // Slightly wider effective deform radius so longer supercar bumpers (LaFerroti, Baylon, etc.)
 // always receive crisp, visible crumpling while still strictly obeying original::damage_maxDeform.
 float radius=original::damage_deformRadius*1.65f;
 for(size_t i=0;i<vertices.size();i++){
  Vec3 original{vertices[i].x,vertices[i].y,vertices[i].z},p=original;
  for(uint32_t h=0;h<c.dent_count;h++){const auto&hit=c.dents[h];float distance=length(p-hit.point);if(distance>=radius)continue;
   uint32_t seed=hash(hit.seed^uint32_t(i));Vec3 random{float(int(seed&1023)-512),float(int((seed>>10)&1023)-512),float(int((seed>>20)&1023)-512)};
   p+=hit.displacement*((radius-distance)/radius)+normalized(random)*original::damage_deformNoise;
   Vec3 delta=p-original;if(length(delta)>original::damage_maxDeform)p=original+normalized(delta)*original::damage_maxDeform;
  }
  p=original+(p-original)*c.damage_scale;vertices[i].x=p.x;vertices[i].y=p.y;vertices[i].z=p.z;
 }
 std::vector<Vec3> normals(vertices.size());
 for(size_t i=0;i<m.indices.size();i+=3){auto a=m.indices[i],b=m.indices[i+1],d=m.indices[i+2];auto position=[&](size_t k){auto&v=vertices[k];return Vec3{v.x,v.y,v.z};};Vec3 n=cross(position(b)-position(a),position(d)-position(a));const auto&old=m.vertices[a];if(dot(n,{old.nx,old.ny,old.nz})<0)n=-n;normals[a]+=n;normals[b]+=n;normals[d]+=n;}
 for(size_t i=0;i<vertices.size();i++){Vec3 n=normalized(normals[i]);vertices[i].nx=n.x;vertices[i].ny=n.y;vertices[i].nz=n.z;}return vertices;
}
}
