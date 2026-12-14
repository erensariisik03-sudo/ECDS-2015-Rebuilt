#include "renderer.hpp"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"
#include <stdexcept>
#include <sstream>
#include <cstdio>
#include "font_metrics.hpp"
#include "terrain_tuning.hpp"
#include "ui_sprites.hpp"
#include "car_icons_atlas.hpp"
#include "car_lights_catalog.hpp"
#include "lobby_tuning.hpp"
#include "garage_tuning.hpp"
#include "damage.hpp"

namespace extreme {
namespace {
GLuint shader(GLenum kind,const std::string& src){GLuint s=glCreateShader(kind);const char*p=src.c_str();glShaderSource(s,1,&p,nullptr);glCompileShader(s);GLint ok;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char log[2048]{};glGetShaderInfoLog(s,sizeof(log),nullptr,log);throw std::runtime_error(std::string("Shader: ")+log);}return s;}
GLuint program(const std::string& vs,const std::string& fs){GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs),p=glCreateProgram();glAttachShader(p,v);glAttachShader(p,f);glLinkProgram(p);glDeleteShader(v);glDeleteShader(f);GLint ok;glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok)throw std::runtime_error("GPU program link failed");return p;}
std::string string_data(const std::vector<uint8_t>& b){return std::string(b.begin(),b.end());}
Car interpolated_car(const Car& c,float alpha){
 Car out=c;
 float a=clamp(alpha,0.f,1.f);
 if(length(c.position-c.prev_position)<12.f){
  out.position=lerp(c.prev_position,c.position,a);
  out.rotation=slerp(c.prev_rotation,c.rotation,a);
  out.yaw=angle_wrap(c.prev_yaw+angle_wrap(c.yaw-c.prev_yaw)*a);
  out.distance=c.prev_distance+(c.distance-c.prev_distance)*a;
  out.steer_left=c.prev_steer_left+(c.steer_left-c.prev_steer_left)*a;
  out.steer_right=c.prev_steer_right+(c.steer_right-c.prev_steer_right)*a;
  for(int w=0;w<4;w++)out.suspension[w]=c.prev_suspension[w]+(c.suspension[w]-c.prev_suspension[w])*a;
 }
 return out;
}
float hash01(uint32_t& s){s=s*1664525u+1013904223u;return float((s>>8)&0xFFFFFF)/16777216.f;}
void append_box(std::vector<Vertex>& v,std::vector<uint32_t>& idx,Vec3 center,Vec3 half,float ang_z){
 float ca=std::cos(ang_z),sa=std::sin(ang_z);
 auto xform=[&](Vec3 p){return Vec3{center.x+p.x*ca-p.y*sa,center.y+p.x*sa+p.y*ca,center.z+p.z};};
 auto rot=[&](Vec3 n){return Vec3{n.x*ca-n.y*sa,n.x*sa+n.y*ca,n.z};};
 const Vec3 corners[]={{-half.x,-half.y,-half.z},{half.x,-half.y,-half.z},{half.x,half.y,-half.z},{-half.x,half.y,-half.z},{-half.x,-half.y,half.z},{half.x,-half.y,half.z},{half.x,half.y,half.z},{-half.x,half.y,half.z}};
 const int faces[][4]={{0,3,2,1},{4,5,6,7},{0,1,5,4},{3,7,6,2},{0,4,7,3},{1,2,6,5}};
 for(auto&f:faces){
  Vec3 n=rot(normalized(cross(corners[f[1]]-corners[f[0]],corners[f[2]]-corners[f[0]])));
  uint32_t b=uint32_t(v.size());
  for(int k=0;k<4;k++){Vec3 p=xform(corners[f[k]]);v.push_back({p.x,p.y,p.z,n.x,n.y,n.z,0,0});}
  for(int k:{0,1,2,0,2,3})idx.push_back(b+k);
 }
}
void build_steering_wheel(std::vector<Vertex>& wheel_v,std::vector<uint32_t>& wheel_i,std::vector<Vertex>& mark_v,std::vector<uint32_t>& mark_i){
 constexpr float R=0.172f,r=0.0175f;
 constexpr int segs=24,tube=10;
 for(int i=0;i<segs;i++){
  float a0=float(i)/segs*2.f*pi,a1=float(i+1)/segs*2.f*pi;
  float ca0=std::cos(a0),sa0=std::sin(a0),ca1=std::cos(a1),sa1=std::sin(a1);
  // Top 12-o'clock segment (around pi/2) gets the red racing center marker!
  float amid=0.5f*(a0+a1);
  bool is_marker=(std::abs(amid-pi*0.5f)<0.16f);
  auto& vv=is_marker?mark_v:wheel_v;
  auto& ii=is_marker?mark_i:wheel_i;
  float rad_t=is_marker?(r*1.06f):r;
  for(int j=0;j<tube;j++){
   float b0=float(j)/tube*2.f*pi,b1=float(j+1)/tube*2.f*pi;
   auto pt=[&](float ca,float sa,float b)->Vertex{
    float cb=std::cos(b),sb=std::sin(b);
    float rr=R+rad_t*cb;
    Vec3 p{rr*ca,rr*sa,rad_t*sb};
    Vec3 n{cb*ca,cb*sa,sb};
    return {p.x,p.y,p.z,n.x,n.y,n.z,0,0};
   };
   uint32_t base=uint32_t(vv.size());
   vv.push_back(pt(ca0,sa0,b0));
   vv.push_back(pt(ca1,sa1,b0));
   vv.push_back(pt(ca1,sa1,b1));
   vv.push_back(pt(ca0,sa0,b1));
   for(uint32_t k:{0u,1u,2u,0u,2u,3u})ii.push_back(base+k);
  }
 }
 // Center horn hub (octagonal cylinder)
 constexpr int hsegs=12;
 constexpr float hr=0.052f,hz=0.015f;
 uint32_t fc=uint32_t(wheel_v.size());
 wheel_v.push_back({0,0,hz,0,0,1,0,0});
 uint32_t bc=uint32_t(wheel_v.size());
 wheel_v.push_back({0,0,-hz,0,0,-1,0,0});
 for(int i=0;i<hsegs;i++){
  float a0=float(i)/hsegs*2.f*pi,a1=float(i+1)/hsegs*2.f*pi;
  float c0=std::cos(a0),s0=std::sin(a0),c1=std::cos(a1),s1=std::sin(a1);
  uint32_t b=uint32_t(wheel_v.size());
  wheel_v.push_back({hr*c0,hr*s0,hz,0,0,1,0,0});
  wheel_v.push_back({hr*c1,hr*s1,hz,0,0,1,0,0});
  wheel_i.push_back(fc);wheel_i.push_back(b);wheel_i.push_back(b+1);
  uint32_t b2=uint32_t(wheel_v.size());
  wheel_v.push_back({hr*c1,hr*s1,-hz,0,0,-1,0,0});
  wheel_v.push_back({hr*c0,hr*s0,-hz,0,0,-1,0,0});
  wheel_i.push_back(bc);wheel_i.push_back(b2);wheel_i.push_back(b2+1);
  uint32_t b3=uint32_t(wheel_v.size());
  wheel_v.push_back({hr*c0,hr*s0,-hz,c0,s0,0,0,0});
  wheel_v.push_back({hr*c1,hr*s1,-hz,c1,s1,0,0,0});
  wheel_v.push_back({hr*c1,hr*s1,hz,c1,s1,0,0,0});
  wheel_v.push_back({hr*c0,hr*s0,hz,c0,s0,0,0,0});
  for(uint32_t k:{0u,1u,2u,0u,2u,3u})wheel_i.push_back(b3+k);
 }
 // 3 sporty spokes (left 180 deg, right 0 deg, bottom 270 deg)
 append_box(wheel_v,wheel_i,{-0.105f,-0.008f,-0.004f},{0.064f,0.016f,0.009f},0.06f);
 append_box(wheel_v,wheel_i,{ 0.105f,-0.008f,-0.004f},{0.064f,0.016f,0.009f},-0.06f);
 append_box(wheel_v,wheel_i,{ 0.000f,-0.106f,-0.004f},{0.019f,0.062f,0.009f},0.0f);
}
}
Renderer::GpuMesh Renderer::upload(const std::vector<Vertex>& v,const std::vector<uint32_t>& i){
 GpuMesh g;g.count=GLsizei(i.size());glGenVertexArrays(1,&g.vao);glBindVertexArray(g.vao);glGenBuffers(1,&g.vbo);glBindBuffer(GL_ARRAY_BUFFER,g.vbo);glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(Vertex),v.data(),GL_STATIC_DRAW);glGenBuffers(1,&g.ibo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,g.ibo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,i.size()*sizeof(uint32_t),i.data(),GL_STATIC_DRAW);
 for(int k=0;k<3;k++){glEnableVertexAttribArray(k);glVertexAttribPointer(k,k==2?2:3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(size_t(k==0?0:k==1?12:24)));}glBindVertexArray(0);return g;
}
std::vector<Renderer::MatCache> Renderer::build_mat_cache(const Scene& sc){
 std::vector<MatCache> out;
 out.reserve(sc.materials.size());
 for(const auto& mat:sc.materials){
  MatCache mc{};
  mc.tex=mat.texture.empty()?white_:textures_[mat.texture];
  if(!mc.tex)mc.tex=white_;
  mc.is_flare=(mat.name.find("Flare")!=std::string::npos);
  mc.building_mode=(mat.name=="City_01_Atlas")?1.f:((mat.name=="Glass_01"||mat.name=="Glass_02")?2.f:0.f);
  mc.is_npc_glass=(mat.name=="Traffic_Car_Glass");
  mc.is_npc_body=(mat.name=="Traffic_Car1"||mat.name=="Traffic_Car2"||mat.name=="Traffic_Car3");
  mc.is_body_mat=(mat.name.find("Underbody")==std::string::npos)
   &&(mat.name.find("_Body")!=std::string::npos||mat.name.find("_body")!=std::string::npos||mat.name=="CarPaint_Body");
  for(int ti=0;ti<int(std::size(original::terrains));ti++){
   if(mat.name==original::terrains[ti].name){
    mc.terrain_idx=int8_t(ti);
    for(int l=0;l<4;l++)mc.terrain_tex[l]=textures_[original::terrains[ti].layers[l]];
    break;
   }
  }
  out.push_back(mc);
 }
 return out;
}
void Renderer::load_texture(const std::string& path){
 if(path.empty()||textures_.count(path))return;
 auto bytes=read_(path);int w,h,c;unsigned char* image=stbi_load_from_memory(bytes.data(),int(bytes.size()),&w,&h,&c,4);
 if(!image)throw std::runtime_error("Texture decode: "+path);
 GLuint t;glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,image);
 stbi_image_free(image);glGenerateMipmap(GL_TEXTURE_2D);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
 textures_[path]=t;
}
Renderer::CarMetrics Renderer::compute_car_metrics(const Scene& sc){
 Renderer::CarMetrics cm{};
 Vec3 lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
 bool found=false;
 for(const auto& m:sc.meshes){
  if(m.part!=1)continue;
  for(const auto& v:m.vertices){
   lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);lo.z=std::min(lo.z,v.z);
   hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);hi.z=std::max(hi.z,v.z);
   found=true;
  }
 }
 if(!found)return cm;
 float w=std::max(1.2f,hi.x-lo.x);
 float h=std::max(0.7f,hi.y-lo.y);
 float l=std::max(2.6f,hi.z-lo.z);
 cm.half_w=w*0.5f;
 cm.half_l=l*0.5f;
 cm.lo_y=lo.y;cm.hi_y=hi.y;cm.lo_z=lo.z;cm.hi_z=hi.z;
 cm.head_x=clamp(cm.half_w*0.72f,0.48f,0.92f);
 cm.head_y=clamp(lo.y+h*0.42f,0.36f,1.25f);
 cm.head_z=lo.z-0.03f;
 cm.tail_x=clamp(cm.half_w*0.72f,0.48f,0.92f);
 cm.tail_y=clamp(lo.y+h*0.50f,0.42f,1.35f);
 cm.tail_z=hi.z+0.03f;
 return cm;
}
void Renderer::ensure_playable_car(int cm){
 if(cm<=0||cm>=original::playable_car_count||car_cache_.count(cm))return;
 CarAsset asset;
 asset.scene=Scene::load(read_(original::playable_cars[cm].file));
 for(const auto&m:asset.scene.materials)load_texture(m.texture);
 for(const auto&m:asset.scene.meshes)asset.meshes.push_back(upload(m.vertices,m.indices));
 asset.mat_cache=build_mat_cache(asset.scene);
 asset.metrics=compute_car_metrics(asset.scene);
 car_cache_.emplace(cm,std::move(asset));
}
void Renderer::initialize(const Scene& s,ReadFile read){
 scene_=&s;read_=read;program_=program(string_data(read("world.vert")),string_data(read("world.frag")));
 shadow_program_=program("#version 300 es\nprecision highp float;layout(location=0) in vec3 aPosition;uniform mat4 uLightMVP;void main(){gl_Position=uLightMVP*vec4(aPosition,1.0);}","#version 300 es\nprecision mediump float;void main(){}");
 ui_program_=program(
  "#version 300 es\nlayout(location=0) in vec2 pos;layout(location=1) in vec4 col;layout(location=2) in vec2 texcoord;layout(location=3) in float isIcon;uniform vec2 screen;out vec4 color;out vec2 uv;out float icon;void main(){color=col;uv=texcoord;icon=isIcon;gl_Position=vec4(pos.x/screen.x*2.0-1.0,1.0-pos.y/screen.y*2.0,0,1);}",
  "#version 300 es\nprecision mediump float;in vec4 color;in vec2 uv;uniform sampler2D font;uniform sampler2D icons;uniform sampler2D carIcons;uniform sampler2D pickerTex;in float icon;out vec4 frag;void main(){vec4 t=icon>2.5?texture(pickerTex,uv):icon>1.5?texture(carIcons,uv):icon>0.5?texture(icons,uv):texture(font,uv);frag=color*t;}");

 // Cache all GL uniform locations once for zero string-lookup overhead per frame!
 loc_.mvp=glGetUniformLocation(program_,"uMVP");
 loc_.model=glGetUniformLocation(program_,"uModel");
 loc_.color=glGetUniformLocation(program_,"uColor");
 loc_.uv=glGetUniformLocation(program_,"uUV");
 loc_.eye=glGetUniformLocation(program_,"uEye");
 loc_.cutoff=glGetUniformLocation(program_,"uCutoff");
 loc_.unlit=glGetUniformLocation(program_,"uUnlit");
 loc_.texture=glGetUniformLocation(program_,"uTexture");
 loc_.sky=glGetUniformLocation(program_,"uSky");
 loc_.paint=glGetUniformLocation(program_,"uPaint");
 loc_.terrain=glGetUniformLocation(program_,"uTerrain");
 loc_.building=glGetUniformLocation(program_,"uBuilding");
 loc_.night=glGetUniformLocation(program_,"uNight");
 loc_.head_pos=glGetUniformLocation(program_,"uHeadPos");
 loc_.head_dir=glGetUniformLocation(program_,"uHeadDir");
 loc_.head_on=glGetUniformLocation(program_,"uHeadOn");
 loc_.lamp_count=glGetUniformLocation(program_,"uLampCount");
 loc_.lamp_pos=glGetUniformLocation(program_,"uLampPos");
 loc_.light_vp=glGetUniformLocation(program_,"uLightVP");
 loc_.shadow_on=glGetUniformLocation(program_,"uShadowOn");
 loc_.shadow_map=glGetUniformLocation(program_,"uShadowMap");
 loc_.sky_cube=glGetUniformLocation(program_,"uSkyCube");
 loc_.paint_cube=glGetUniformLocation(program_,"uPaintCube");
 for(int l=0;l<4;l++){std::string un="uLayer"+std::to_string(l);loc_.layer[l]=glGetUniformLocation(program_,un.c_str());}
 loc_.light_mvp=glGetUniformLocation(shadow_program_,"uLightMVP");
 loc_.ui_font=glGetUniformLocation(ui_program_,"font");
 loc_.ui_icons=glGetUniformLocation(ui_program_,"icons");
 loc_.ui_car_icons=glGetUniformLocation(ui_program_,"carIcons");
 loc_.ui_picker=glGetUniformLocation(ui_program_,"pickerTex");
 loc_.ui_screen=glGetUniformLocation(ui_program_,"screen");

 // Set static sampler unit bindings once.
 glUseProgram(program_);
 glUniform1i(loc_.texture,0);
 glUniform1i(loc_.sky_cube,1);
 glUniform1i(loc_.paint_cube,2);
 for(int l=0;l<4;l++)glUniform1i(loc_.layer[l],3+l);
 glUniform1i(loc_.shadow_map,7);
 glUseProgram(ui_program_);
 glUniform1i(loc_.ui_font,0);
 glUniform1i(loc_.ui_icons,1);
 glUniform1i(loc_.ui_car_icons,2);
 glUniform1i(loc_.ui_picker,3);

 // Fast 512x512 nearby directional shadow map FBO (4x fewer shadow pixels for high FPS on older mobile GPUs).
 glGenFramebuffers(1,&shadow_fbo_);glGenTextures(1,&shadow_tex_);
 glBindTexture(GL_TEXTURE_2D,shadow_tex_);
 glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,512,512,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 glBindFramebuffer(GL_FRAMEBUFFER,shadow_fbo_);
 glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,shadow_tex_,0);
 GLenum none=GL_NONE;glDrawBuffers(1,&none);glReadBuffer(GL_NONE);
 glBindFramebuffer(GL_FRAMEBUFFER,0);

 glGenTextures(1,&white_);glBindTexture(GL_TEXTURE_2D,white_);uint32_t white=0xffffffff;glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,&white);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);

 // Procedural 128x128 radial starburst lens-flare corona texture for headlights, taillights & beacons.
 {
  constexpr int N=128;
  std::vector<uint8_t> px(N*N*4);
  for(int y=0;y<N;y++)for(int x=0;x<N;x++){
   float dx=(float(x)+0.5f)/float(N)*2.f-1.f;
   float dy=(float(y)+0.5f)/float(N)*2.f-1.f;
   float r=std::hypot(dx,dy);
   float ang=std::atan2(dy,dx);
   float edge=clamp(1.f-r,0.f,1.f);
   float core=std::exp(-r*r*26.f);
   float halo=std::exp(-r*r*4.6f)*0.68f;
   float rays=std::pow(std::abs(std::cos(ang*4.f)),14.f)*std::exp(-r*2.8f)*0.48f
            + std::pow(std::abs(std::cos(ang*2.f+0.785f)),24.f)*std::exp(-r*2.2f)*0.42f;
   float v=clamp((core+halo+rays)*edge*edge*1.35f,0.f,1.f);
   float a=clamp(v,0.f,1.f);
   size_t idx=(y*N+x)*4;
   px[idx+0]=uint8_t(clamp(v*255.f,0.f,255.f));
   px[idx+1]=uint8_t(clamp(v*255.f,0.f,255.f));
   px[idx+2]=uint8_t(clamp(v*255.f,0.f,255.f));
   px[idx+3]=uint8_t(clamp(a*255.f,0.f,255.f));
  }
  glGenTextures(1,&flare_tex_);glBindTexture(GL_TEXTURE_2D,flare_tex_);
  glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,N,N,0,GL_RGBA,GL_UNSIGNED_BYTE,px.data());
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 }

 // Procedural 64x64 soft elliptical contact shadow texture for grounded player & NPC car shadows.
 {
  constexpr int N=64;
  std::vector<uint8_t> px(N*N*4);
  for(int y=0;y<N;y++)for(int x=0;x<N;x++){
   float dx=(float(x)+0.5f)/float(N)*2.f-1.f;
   float dy=(float(y)+0.5f)/float(N)*2.f-1.f;
   float r=std::hypot(dx,dy);
   float a=clamp(1.f-r*r,0.f,1.f);
   a=a*a*0.52f;
   size_t idx=(y*N+x)*4;
   px[idx+0]=0;px[idx+1]=0;px[idx+2]=0;px[idx+3]=uint8_t(a*255.f);
  }
  glGenTextures(1,&shadow_blob_tex_);glBindTexture(GL_TEXTURE_2D,shadow_blob_tex_);
  glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,N,N,0,GL_RGBA,GL_UNSIGNED_BYTE,px.data());
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 }

 // Procedural 256x256 2D rainbow spectrum + grayscale bar texture for Car Paint Workshop.
 {
  constexpr int W=256,H=256;
  std::vector<uint8_t> px(W*H*4);
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){
   float u=(float(x)+0.5f)/float(W);
   std::array<float,3> rgb;
   if(y<200){
    float v=(float(y)+0.5f)/200.f;
    rgb=sample_paint_spectrum(u,v);
   }else{
    rgb={u,u,u};
   }
   size_t idx=((H-1-y)*W+x)*4;
   px[idx+0]=uint8_t(rgb[0]*255.f);
   px[idx+1]=uint8_t(rgb[1]*255.f);
   px[idx+2]=uint8_t(rgb[2]*255.f);
   px[idx+3]=255;
  }
  glGenTextures(1,&color_picker_tex_);glBindTexture(GL_TEXTURE_2D,color_picker_tex_);
  glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,W,H,0,GL_RGBA,GL_UNSIGNED_BYTE,px.data());
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 }

 stbi_set_flip_vertically_on_load(1);
 {auto bytes=read("ui_font.png");int w,h,c;auto*im=stbi_load_from_memory(bytes.data(),int(bytes.size()),&w,&h,&c,4);if(!im)throw std::runtime_error("UI font missing");glGenTextures(1,&font_);glBindTexture(GL_TEXTURE_2D,font_);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,im);stbi_image_free(im);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}
 {auto bytes=read("ui_controls.png");int w,h,c;auto*im=stbi_load_from_memory(bytes.data(),int(bytes.size()),&w,&h,&c,4);if(!im)throw std::runtime_error("Original control atlas missing");glGenTextures(1,&icons_);glBindTexture(GL_TEXTURE_2D,icons_);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,im);stbi_image_free(im);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}
 {auto bytes=read("car_icons.png");int w,h,c;auto*im=stbi_load_from_memory(bytes.data(),int(bytes.size()),&w,&h,&c,4);if(!im)throw std::runtime_error("Car icon atlas missing");glGenTextures(1,&car_icons_);glBindTexture(GL_TEXTURE_2D,car_icons_);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,im);stbi_image_free(im);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}
 lobby_=Scene::load(read("lobby.bin"));garage_=Scene::load(read("garage.bin"));garage_gate_=Scene::load(read("garage_gate.bin"));
 default_car_metrics_=compute_car_metrics(*scene_);
 for(int k=0;k<original::npc_car_count;k++){npc_cars_[k]=Scene::load(read(original::npc_car_files[k]));npc_metrics_[k]=compute_car_metrics(npc_cars_[k]);}
 static constexpr const char* kMiniCarFiles[3]={"cars/limpeza.bin","cars/baylon.bin","cars/homer.bin"};
 for(int k=0;k<3;k++)mini_cars_[k]=Scene::load(read(kMiniCarFiles[k]));
 for(auto name:{"sky","sky_night","paint"}){GLuint cube;glGenTextures(1,&cube);glBindTexture(GL_TEXTURE_CUBE_MAP,cube);
  for(int i=0;i<6;i++){auto bytes=read(std::string(name)+"/"+std::to_string(i)+".png");int w,h,c;auto*im=stbi_load_from_memory(bytes.data(),int(bytes.size()),&w,&h,&c,4);if(!im)throw std::runtime_error("Cubemap decode failed");glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+i,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,im);stbi_image_free(im);}
  glGenerateMipmap(GL_TEXTURE_CUBE_MAP);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);
  std::string n(name);if(n=="sky")sky_=cube;else if(n=="sky_night")sky_night_=cube;else paint_=cube;
 }
 for(const auto&m:s.materials)load_texture(m.texture);
 for(const auto&m:lobby_.materials)load_texture(m.texture);
 for(const auto&m:garage_.materials)load_texture(m.texture);
 for(const auto&m:garage_gate_.materials)load_texture(m.texture);
 for(int k=0;k<original::npc_car_count;k++)for(const auto&m:npc_cars_[k].materials)load_texture(m.texture);
 for(int k=0;k<3;k++)for(const auto&m:mini_cars_[k].materials)load_texture(m.texture);
 for(const auto&t:original::terrains)for(auto path:t.layers)load_texture(path);
 world_mat_cache_=build_mat_cache(s);
 lobby_mat_cache_=build_mat_cache(lobby_);
 garage_mat_cache_=build_mat_cache(garage_);
 garage_gate_mat_cache_=build_mat_cache(garage_gate_);
 for(int k=0;k<original::npc_car_count;k++)npc_mat_cache_[k]=build_mat_cache(npc_cars_[k]);
 for(int k=0;k<3;k++)mini_mat_cache_[k]=build_mat_cache(mini_cars_[k]);
 for(const auto&m:lobby_.meshes)lobby_meshes_.push_back(upload(m.vertices,m.indices));
 for(const auto&m:garage_.meshes)garage_meshes_.push_back(upload(m.vertices,m.indices));
 for(const auto&m:garage_gate_.meshes)garage_gate_meshes_.push_back(upload(m.vertices,m.indices));
 for(int k=0;k<original::npc_car_count;k++)for(const auto&m:npc_cars_[k].meshes)npc_car_meshes_[k].push_back(upload(m.vertices,m.indices));
 for(int k=0;k<3;k++)for(const auto&m:mini_cars_[k].meshes)mini_car_meshes_[k].push_back(upload(m.vertices,m.indices));
 for(const auto&m:s.meshes)meshes_.push_back(upload(m.vertices,m.indices));

 // Pre-split world part==0 meshes into opaque, transparent, and shadow-caster index lists!
 world_opaque_.clear();world_trans_.clear();world_shadow_casters_.clear();
 world_opaque_.reserve(s.meshes.size());
 world_shadow_casters_.reserve(s.meshes.size()/2);
 for(uint32_t i=0;i<uint32_t(s.meshes.size());i++){
  const auto& m=s.meshes[i];
  if(m.part!=0)continue;
  const auto& mat=s.materials[m.material];
  const auto& mc=world_mat_cache_[m.material];
  if(mc.is_flare)continue;
  if(mat.cutoff<0)world_trans_.push_back(i);
  else{
   world_opaque_.push_back(i);
   if(m.radius>1.2f)world_shadow_casters_.push_back(i);
  }
 }

 car_cache_.clear();deformed_model_.fill(-1);
 skids_={};skid_head_=0;last_rear_valid_={false,false};
 debris_={};debris_head_=0;last_burst_seq_={};
 glGenVertexArrays(1,&skid_vao_);glBindVertexArray(skid_vao_);glGenBuffers(1,&skid_vbo_);glBindBuffer(GL_ARRAY_BUFFER,skid_vbo_);
 for(int k=0;k<3;k++){glEnableVertexAttribArray(k);glVertexAttribPointer(k,k==2?2:3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(size_t(k==0?0:k==1?12:24)));}
 glBindVertexArray(0);
 std::vector<Vertex> vertices;std::vector<uint32_t> indices;
 const Vec3 corners[]={{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
 const int faces[][4]={{0,3,2,1},{4,5,6,7},{0,1,5,4},{3,7,6,2},{0,4,7,3},{1,2,6,5}};
 for(auto&f:faces){Vec3 n=normalized(cross(corners[f[1]]-corners[f[0]],corners[f[2]]-corners[f[0]]));uint32_t b=vertices.size();for(int k=0;k<4;k++){auto p=corners[f[k]];vertices.push_back({p.x,p.y,p.z,n.x,n.y,n.z,0,0});}for(int k:{0,1,2,0,2,3})indices.push_back(b+k);}
 cube_=upload(vertices,indices);
 std::vector<Vertex> qv={
  {-1,-1,0,0,0,1,0,0},{1,-1,0,0,0,1,1,0},{1,1,0,0,0,1,1,1},{-1,1,0,0,0,1,0,1}
 };
 std::vector<uint32_t> qi={0,1,2,0,2,3};
 quad_=upload(qv,qi);
 {
  std::vector<Vertex> sw_v,sm_v;std::vector<uint32_t> sw_i,sm_i;
  build_steering_wheel(sw_v,sw_i,sm_v,sm_i);
  steering_wheel_mesh_=upload(sw_v,sw_i);
  steering_marker_mesh_=upload(sm_v,sm_i);
 }
 glGenVertexArrays(1,&ui_vao_);glBindVertexArray(ui_vao_);glGenBuffers(1,&ui_vbo_);glBindBuffer(GL_ARRAY_BUFFER,ui_vbo_);glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(UiVertex),nullptr);glEnableVertexAttribArray(1);glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(UiVertex),reinterpret_cast<void*>(8));glEnableVertexAttribArray(2);glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(UiVertex),reinterpret_cast<void*>(24));glEnableVertexAttribArray(3);glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(UiVertex),reinterpret_cast<void*>(32));glBindVertexArray(0);
 glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);camera_ready_=false;
}
void Renderer::shutdown(){
 auto free_mesh=[](GpuMesh&m){if(m.vao)glDeleteVertexArrays(1,&m.vao);if(m.vbo)glDeleteBuffers(1,&m.vbo);if(m.ibo)glDeleteBuffers(1,&m.ibo);m={};};
 for(auto&car:deformed_){for(auto&m:car)free_mesh(m);car.clear();}dent_versions_={};deformed_model_.fill(-1);
 for(auto&m:lobby_meshes_)free_mesh(m);lobby_meshes_.clear();
 for(auto&m:garage_meshes_)free_mesh(m);garage_meshes_.clear();
 for(auto&m:garage_gate_meshes_)free_mesh(m);garage_gate_meshes_.clear();
 for(auto&kv:car_cache_){for(auto&m:kv.second.meshes)free_mesh(m);}car_cache_.clear();
 for(auto&v:npc_car_meshes_){for(auto&m:v)free_mesh(m);v.clear();}
 for(auto&v:mini_car_meshes_){for(auto&m:v)free_mesh(m);v.clear();}
 for(auto&m:meshes_)free_mesh(m);meshes_.clear();
 free_mesh(cube_);free_mesh(quad_);free_mesh(steering_wheel_mesh_);free_mesh(steering_marker_mesh_);
 world_opaque_.clear();world_trans_.clear();world_shadow_casters_.clear();
 if(skid_vao_)glDeleteVertexArrays(1,&skid_vao_);skid_vao_=0;if(skid_vbo_)glDeleteBuffers(1,&skid_vbo_);skid_vbo_=0;
 if(shadow_fbo_)glDeleteFramebuffers(1,&shadow_fbo_);shadow_fbo_=0;if(shadow_tex_)glDeleteTextures(1,&shadow_tex_);shadow_tex_=0;
 for(auto&x:textures_)glDeleteTextures(1,&x.second);textures_.clear();
 if(flare_tex_)glDeleteTextures(1,&flare_tex_);flare_tex_=0;
 if(shadow_blob_tex_)glDeleteTextures(1,&shadow_blob_tex_);shadow_blob_tex_=0;
 if(color_picker_tex_)glDeleteTextures(1,&color_picker_tex_);color_picker_tex_=0;
 if(car_icons_)glDeleteTextures(1,&car_icons_);car_icons_=0;
 if(icons_)glDeleteTextures(1,&icons_);icons_=0;if(sky_)glDeleteTextures(1,&sky_);sky_=0;if(sky_night_)glDeleteTextures(1,&sky_night_);sky_night_=0;if(paint_)glDeleteTextures(1,&paint_);paint_=0;if(font_)glDeleteTextures(1,&font_);font_=0;if(white_)glDeleteTextures(1,&white_);white_=0;if(program_)glDeleteProgram(program_);program_=0;if(shadow_program_)glDeleteProgram(shadow_program_);shadow_program_=0;if(ui_program_)glDeleteProgram(ui_program_);ui_program_=0;if(ui_vao_)glDeleteVertexArrays(1,&ui_vao_);ui_vao_=0;if(ui_vbo_)glDeleteBuffers(1,&ui_vbo_);ui_vbo_=0;
}
void Renderer::set_shader_flags(float terrain,float paint_on,float building){
 if(cur_terrain_!=terrain){cur_terrain_=terrain;glUniform1f(loc_.terrain,terrain);}
 if(cur_paint_!=paint_on){cur_paint_=paint_on;glUniform1f(loc_.paint,paint_on);}
 if(cur_building_!=building){cur_building_=building;glUniform1f(loc_.building,building);}
}
void Renderer::draw_mesh(const GpuMesh& mesh,const Mat4& model,GLuint tex,std::array<float,4> color,std::array<float,4> uv,float cutoff,bool unlit){
 auto mvp=vp_*model;
 glUniformMatrix4fv(loc_.mvp,1,GL_FALSE,mvp.v.data());
 glUniformMatrix4fv(loc_.model,1,GL_FALSE,model.v.data());
 glUniform4fv(loc_.color,1,color.data());
 glUniform4fv(loc_.uv,1,uv.data());
 glUniform1f(loc_.cutoff,cutoff);
 float uf=unlit?1.f:0.f;
 if(cur_unlit_!=uf){cur_unlit_=uf;glUniform1f(loc_.unlit,uf);}
 if(cur_tex0_!=tex){cur_tex0_=tex;glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,tex);}
 glBindVertexArray(mesh.vao);glDrawElements(GL_TRIANGLES,mesh.count,GL_UNSIGNED_INT,nullptr);
}
void Renderer::draw_shadow_mesh(const GpuMesh& mesh,const Mat4& model){
 auto lmvp=light_vp_*model;
 glUniformMatrix4fv(loc_.light_mvp,1,GL_FALSE,lmvp.v.data());
 glBindVertexArray(mesh.vao);glDrawElements(GL_TRIANGLES,mesh.count,GL_UNSIGNED_INT,nullptr);
}
void Renderer::draw_billboard(Vec3 world_pos,float size,GLuint tex,std::array<float,4> color){
 Vec3 to_cam=normalized(eye_-world_pos);
 Vec3 up_ref{0,1,0};
 if(std::abs(dot(to_cam,up_ref))>0.98f)up_ref={1,0,0};
 Vec3 right=normalized(cross(up_ref,to_cam));
 Vec3 up=cross(to_cam,right);
 Mat4 m=Mat4::identity();
 m.v[0]=right.x*size;m.v[1]=right.y*size;m.v[2]=right.z*size;
 m.v[4]=up.x*size;m.v[5]=up.y*size;m.v[6]=up.z*size;
 m.v[8]=to_cam.x*size;m.v[9]=to_cam.y*size;m.v[10]=to_cam.z*size;
 m.v[12]=world_pos.x;m.v[13]=world_pos.y;m.v[14]=world_pos.z;
 draw_mesh(quad_,m,tex,color,{1,1,0,0},0.002f,true);
}
void Renderer::spawn_debris_burst(Vec3 pos,Vec3 normal,float intensity,std::array<float,3> body_col,uint32_t seed){
 int count=int(clamp(intensity*16.f,8.f,16.f));
 Vec3 n=length(normal)>0.01f?normalized(normal):Vec3{0,1,0};
 for(int k=0;k<count;k++){
  DebrisParticle p;
  bool is_spark=(k%3==0);
  Vec3 rnd{hash01(seed)*2.f-1.f,hash01(seed)*1.4f+0.25f,hash01(seed)*2.f-1.f};
  Vec3 dir=normalized(n*0.85f+rnd*0.95f);
  float spd=(is_spark?9.f:4.5f)+(hash01(seed)*7.5f)*clamp(intensity,0.4f,1.2f);
  p.pos=pos+rnd*0.18f;
  p.vel=dir*spd+Vec3{0,is_spark?2.4f:3.2f,0};
  p.axis=normalized({hash01(seed)*2-1,hash01(seed)*2-1,hash01(seed)*2-1});
  p.angle=hash01(seed)*6.28f;
  p.ang_vel=(hash01(seed)*14.f+6.f)*(hash01(seed)>0.5f?1.f:-1.f);
  p.spark=is_spark;
  p.size=is_spark?(0.032f+hash01(seed)*0.025f):(0.048f+hash01(seed)*0.055f);
  p.max_life=is_spark?(0.32f+hash01(seed)*0.25f):(0.95f+hash01(seed)*0.65f);
  p.life=p.max_life;
  if(is_spark){
   p.color={1.0f,0.72f+hash01(seed)*0.24f,0.18f,1.f};
  }else if(k%4==1){
   p.color={0.14f,0.14f,0.16f,1.f};
  }else if(k%4==2){
   p.color={0.78f,0.84f,0.92f,0.92f};
  }else{
   p.color={body_col[0],body_col[1],body_col[2],1.f};
  }
  debris_[debris_head_]=p;
  debris_head_=(debris_head_+1)%debris_.size();
 }
}
void Renderer::cube(Vec3 position,Vec3 halfsize,std::array<float,4> color){draw_mesh(cube_,Mat4::translation(position)*Mat4::scale(halfsize),white_,color,{1,1,0,0},0,true);}
void Renderer::rect(Rect r,std::array<float,4> c){
 float x=r.x*scale_+viewport.x,y=r.y*scale_+viewport.y,w=r.w*scale_,h=r.h*scale_;UiVertex a{x,y,c[0],c[1],c[2],c[3]},b{x+w,y,c[0],c[1],c[2],c[3]},d{x,y+h,c[0],c[1],c[2],c[3]},e{x+w,y+h,c[0],c[1],c[2],c[3]};ui_.insert(ui_.end(),{a,b,e,a,e,d});
}
void Renderer::circle(float cx,float cy,float radius,std::array<float,4> c,float inner){
 for(int i=0;i<64;i++){float a=i*2*pi/64,b=(i+1)*2*pi/64;auto v=[&](float r,float angle){return UiVertex{(cx+std::cos(angle)*r)*scale_+viewport.x,(cy+std::sin(angle)*r)*scale_+viewport.y,c[0],c[1],c[2],c[3]};};auto p=v(radius,a),q=v(radius,b),r=v(inner,a),t=v(inner,b);ui_.insert(ui_.end(),{p,q,t,p,t,r});}
}
void Renderer::line(float x,float y,float xx,float yy,float thickness,std::array<float,4> c){
 float dx=xx-x,dy=yy-y,mag=std::max(.001f,std::hypot(dx,dy)),nx=-dy/mag*thickness/2,ny=dx/mag*thickness/2;
 auto v=[&](float px,float py){return UiVertex{px*scale_+viewport.x,py*scale_+viewport.y,c[0],c[1],c[2],c[3]};};auto a=v(x+nx,y+ny),b=v(xx+nx,yy+ny),d=v(x-nx,y-ny),e=v(xx-nx,yy-ny);ui_.insert(ui_.end(),{a,b,e,a,e,d});circle(x,y,thickness/2,c);circle(xx,yy,thickness/2,c);
}
void Renderer::text(float x,float y,const std::string& str,float size,std::array<float,4> c){
 float factor=size*.25f;
 for(unsigned char ch:str){if(ch<32||ch>126)continue;int k=ch-32;float u=float((k%16)*32)/512,v=float((k/16)*48)/512;
  float right=x+32*factor,bottom=y+36*factor;
  auto vertex=[&](float px,float py,float tu,float tv){return UiVertex{px*scale_+viewport.x,py*scale_+viewport.y,c[0],c[1],c[2],c[3],tu,1-tv,0};};
  auto a=vertex(x,y,u+.5f/512,v+.5f/512),b=vertex(right,y,u+31.5f/512,v+.5f/512),d=vertex(x,bottom,u+.5f/512,v+35.5f/512),e=vertex(right,bottom,u+31.5f/512,v+35.5f/512);ui_.insert(ui_.end(),{a,b,e,a,e,d});x+=font_advance[k]*factor;
 }
}
void Renderer::sprite(Rect r,const std::string& name,float rotation,std::array<float,4> color){
 const original::UiSprite*found=nullptr;for(const auto&s:original::ui_sprites)if(name==s.name){found=&s;break;}if(!found)return;
 float u=found->x/1024,v=found->y/1024,du=found->w/1024,dv=found->h/1024,cx=r.x+r.w/2,cy=r.y+r.h/2;
 auto vertex=[&](float x,float y,float uu,float vv){float dx=x-cx,dy=y-cy;float px=cx+std::cos(rotation)*dx-std::sin(rotation)*dy,py=cy+std::sin(rotation)*dx+std::cos(rotation)*dy;return UiVertex{px*scale_+viewport.x,py*scale_+viewport.y,color[0],color[1],color[2],color[3],uu,1-vv,1};};
 if(name=="white_button"&&rotation==0){
  float border=std::min({16.f,r.w/2,r.h/2});float xx[]={r.x,r.x+border,r.x+r.w-border,r.x+r.w},yy[]={r.y,r.y+border,r.y+r.h-border,r.y+r.h};float uu[]={u,u+16.f/1024,u+48.f/1024,u+du},vv[]={v,v+16.f/1024,v+48.f/1024,v+dv};
  for(int i=0;i<3;i++)for(int j=0;j<3;j++){auto a=vertex(xx[i],yy[j],uu[i],vv[j]),b=vertex(xx[i+1],yy[j],uu[i+1],vv[j]),d=vertex(xx[i],yy[j+1],uu[i],vv[j+1]),e=vertex(xx[i+1],yy[j+1],uu[i+1],vv[j+1]);ui_.insert(ui_.end(),{a,b,e,a,e,d});}
 }else{auto a=vertex(r.x,r.y,u,v),b=vertex(r.x+r.w,r.y,u+du,v),d=vertex(r.x,r.y+r.h,u,v+dv),e=vertex(r.x+r.w,r.y+r.h,u+du,v+dv);ui_.insert(ui_.end(),{a,b,e,a,e,d});}
}
void Renderer::sprite_fill(Rect r,const std::string& name,float fill_x,std::array<float,4> color){
 float f=clamp(fill_x,0.f,1.f);if(f<=0.001f)return;
 const original::UiSprite*found=nullptr;for(const auto&s:original::ui_sprites)if(name==s.name){found=&s;break;}if(!found)return;
 float u=found->x/1024,v=found->y/1024,du=(found->w/1024)*f,dv=found->h/1024,rw=r.w*f;
 auto vertex=[&](float x,float y,float uu,float vv){return UiVertex{x*scale_+viewport.x,y*scale_+viewport.y,color[0],color[1],color[2],color[3],uu,1-vv,1};};
 auto a=vertex(r.x,r.y,u,v),b=vertex(r.x+rw,r.y,u+du,v),d=vertex(r.x,r.y+r.h,u,v+dv),e=vertex(r.x+rw,r.y+r.h,u+du,v+dv);
 ui_.insert(ui_.end(),{a,b,e,a,e,d});
}
void Renderer::car_icon_sprite(Rect r,int car_idx,std::array<float,4> color){
 int idx=clamp(car_idx,0,original::playable_car_count-1);
 const auto& sr=original::car_icon_rects[idx];
 float u=sr.x/1024.f,v=sr.y/512.f,du=sr.w/1024.f,dv=sr.h/512.f;
 float aspect=sr.w/std::max(1.f,sr.h);
 float dw=r.w,dh=dw/aspect;
 if(dh>r.h){dh=r.h;dw=dh*aspect;}
 float x0=r.x+(r.w-dw)*0.5f,y0=r.y+(r.h-dh)*0.5f;
 auto vertex=[&](float x,float y,float uu,float vv){return UiVertex{x*scale_+viewport.x,y*scale_+viewport.y,color[0],color[1],color[2],color[3],uu,1.f-vv,2.f};};
 auto a=vertex(x0,y0,u,v),b=vertex(x0+dw,y0,u+du,v),d=vertex(x0,y0+dh,u,v+dv),e=vertex(x0+dw,y0+dh,u+du,v+dv);
 ui_.insert(ui_.end(),{a,b,e,a,e,d});
}
void Renderer::spectrum_rect(Rect r,bool grayscale){
 float v0=grayscale?(204.f/256.f):(1.f/256.f);
 float v1=grayscale?(254.f/256.f):(199.f/256.f);
 auto vertex=[&](float x,float y,float uu,float vv){return UiVertex{x*scale_+viewport.x,y*scale_+viewport.y,1,1,1,1,uu,1.f-vv,3.f};};
 auto a=vertex(r.x,r.y,0.f,v0),b=vertex(r.x+r.w,r.y,1.f,v0),d=vertex(r.x,r.y+r.h,0.f,v1),e=vertex(r.x+r.w,r.y+r.h,1.f,v1);
 ui_.insert(ui_.end(),{a,b,e,a,e,d});
}
void Renderer::menu_button(const Button& b,bool selected){
 bool down=b.action<int(pressed.size())&&pressed[b.action];auto r=b.rect;
 if(b.text.empty()){
  bool is_back=(b.action==43||b.action==47);
  if(!is_back){
   auto bg=down?std::array<float,4>{.22f,.24f,.28f,.90f}:selected?std::array<float,4>{.88f,.58f,.12f,.90f}:std::array<float,4>{.06f,.06f,.08f,.80f};
   rect(r,bg);
  }
  std::string ic=is_back?"icon_back":b.action==40?"control_steering_wheel":b.action==50?"respawn":"";
  if(!ic.empty()){
   float sz=std::min(r.w,r.h)*(is_back?0.68f:0.62f);
   sprite({r.x+(r.w-sz)*0.5f,r.y+(r.h-sz)*0.5f,sz,sz},ic,0,{1,1,1,down?.7f:1.f});
  }
  return;
 }
 auto bg=selected?std::array<float,4>{.86f,.52f,.08f,.92f}:down?std::array<float,4>{.24f,.27f,.32f,.92f}:std::array<float,4>{.06f,.06f,.08f,.82f};
 rect(r,bg);
 rect({r.x,r.y,r.w,2.f},{1,1,1,selected?0.45f:0.14f});
 std::string icon=
  b.action==40?"control_steering_wheel":
  b.action==41?"icon_garage":
  b.action==42||b.action==68?"icon_mode_traffic":
  b.action==66?"icon_mode_freemode":
  b.action==67?"icon_map":
  b.action==17||b.action==48?"repair":
  b.action==19?"control_arrows":
  b.action==20?"control_steering_wheel":
  b.action==21?"control_accelerometer":
  b.action==44||b.action==46?"icon_play":"";
 bool tall_tile=(r.h>=120.f&&!icon.empty());
 bool wide_mode_tile=(r.w>=280.f&&r.h>=90.f&&r.h<120.f&&!icon.empty());
 float size=b.text.size()>14?2.1f:b.text.size()>10?2.35f:2.75f;
 float tw=0;for(unsigned char ch:b.text)if(ch>=32&&ch<=126)tw+=font_advance[ch-32]*size*.25f;
 if(tall_tile){
  text(r.x+16,r.y+14,b.text,size,{1,1,1,1});
  float sz=std::min(r.w*0.50f,r.h*0.52f);
  sprite({r.x+(r.w-sz)*0.5f,r.y+r.h*0.36f+(r.h*0.60f-sz)*0.5f,sz,sz},icon,0,{1,1,1,0.96f});
 }else if(wide_mode_tile){
  text(r.x+20,r.y+r.h*0.5f-size*3.6f,b.text,size,{1,1,1,1});
  float sz=r.h*0.62f;
  sprite({r.x+r.w-sz-22,r.y+(r.h-sz)*0.5f,sz,sz},icon,0,{1,1,1,0.96f});
 }else if(!icon.empty()&&r.h>=85.f){
  text(r.x+(r.w-tw)*0.5f,r.y+12,b.text,2.1f,{1,1,1,0.92f});
  float ih=r.h*0.42f,iw=(icon=="control_arrows"||icon=="control_accelerometer")?ih*1.85f:ih;
  sprite({r.x+(r.w-iw)*0.5f,r.y+r.h*0.48f,iw,ih},icon,0,{1,1,1,0.96f});
 }else{
  text(r.x+(r.w-tw)*0.5f,r.y+r.h*0.5f-size*3.6f,b.text,size,{1,1,1,1});
 }
}
std::vector<Button> Renderer::buttons(bool modal)const{return ui_buttons(*this,viewport.width,modal);}
void Renderer::ui_flush(){
 glUseProgram(ui_program_);
 glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,font_);
 glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,icons_);
 glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,car_icons_);
 glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,color_picker_tex_);
 glUniform2f(loc_.ui_screen,float(width_),float(height_));
 glBindVertexArray(ui_vao_);glBindBuffer(GL_ARRAY_BUFFER,ui_vbo_);
 glBufferData(GL_ARRAY_BUFFER,ui_.size()*sizeof(UiVertex),ui_.data(),GL_STREAM_DRAW);
 glDrawArrays(GL_TRIANGLES,0,GLsizei(ui_.size()));
}
void Renderer::render(const Simulation& sim,const Network& network,float dt,bool modal,const std::string& ip,uint32_t /*best*/,float /*fps*/,float alpha){
 dt=clamp(dt,0.f,.1f);
 int own=clamp(network.player_id(),0,max_players-1);
 const auto& player_raw=sim.cars[own];
 Car player=interpolated_car(player_raw,alpha);
 bool showroom=!playing||menu==Home||menu==Garage||menu==ChooseMap;
 bool in_paint_workshop=(menu==Garage&&garage_from_game);
 bool is_night=night&&!showroom;

 int active_cm=clamp(showroom?car_model:int(player_raw.car_model),0,original::playable_car_count-1);
 ensure_playable_car(active_cm);
 if(!showroom){
  for(int pid=0;pid<max_players;pid++)if(sim.cars[pid].active){
   ensure_playable_car(clamp(int(sim.cars[pid].car_model),0,original::playable_car_count-1));
  }
 }

 // Update 3D collision debris & spark particles and spawn new bursts on fresh impacts.
 if(!showroom){
  for(int cid=0;cid<max_cars;cid++){
   const auto& sc=sim.cars[cid];
   if(!sc.active)continue;
   if(sc.last_burst.seq!=last_burst_seq_[cid]){
    last_burst_seq_[cid]=sc.last_burst.seq;
    std::array<float,3> bcol={0.75f,0.75f,0.78f};
    if(cid<max_players){
     int cm_i=clamp(int(sc.car_model),0,original::playable_car_count-1);
     if(cid==own&&use_custom_paint)bcol=custom_paint_rgb;
     else{const auto& dc=original::playable_cars[cm_i].default_color;bcol={dc[0],dc[1],dc[2]};}
    }else{
     int ci=clamp(int(sc.paint),0,original::npc_color_count-1);
     bcol={original::npc_colors[ci][0],original::npc_colors[ci][1],original::npc_colors[ci][2]};
    }
    spawn_debris_burst(sc.last_burst.pos,sc.last_burst.normal,sc.last_burst.intensity,bcol,sc.last_burst.seq*2654435761u+uint32_t(cid)*97u);
   }
  }
  for(auto& p:debris_){
   if(p.life<=0.f)continue;
   p.life=std::max(0.f,p.life-dt);
   p.pos+=p.vel*dt;
   p.vel.y-=(p.spark?11.f:16.5f)*dt;
   p.angle+=p.ang_vel*dt;
   float gh=sim.world.ground_height({p.pos.x,p.pos.y+1.5f,p.pos.z});
   float fl=(gh>-50.f?gh:0.f)+p.size;
   if(p.pos.y<fl){
    p.pos.y=fl;
    if(p.vel.y<-0.8f)p.vel.y=-p.vel.y*(p.spark?0.45f:0.32f);else p.vel.y=0.f;
    p.vel.x*=std::exp(-4.5f*dt);p.vel.z*=std::exp(-4.5f*dt);
    p.ang_vel*=std::exp(-5.f*dt);
   }
  }
 }

 // Pass 1: Fast 512x512 nearby directional shadow map during daytime driving.
 bool shadows_active=false; // Disabled Pass 1 shadow-map FBO for 2x FPS on older mobile GPUs (crisp contact shadow blobs kept).
 light_vp_=Mat4::identity();
 if(shadows_active){
  Vec3 sun_dir=normalized(Vec3{-0.42f,0.72f,0.55f});
  Vec3 center=player.position+forward(player.yaw)*10.f;
  float snap=84.f/512.f;
  center.x=std::floor(center.x/snap)*snap;
  center.z=std::floor(center.z/snap)*snap;
  light_vp_=Mat4::ortho(-42.f,42.f,-42.f,42.f,1.f,150.f)*Mat4::look_at(center+sun_dir*68.f,center,{0,1,0});
  glBindFramebuffer(GL_FRAMEBUFFER,shadow_fbo_);
  glViewport(0,0,512,512);
  glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);glCullFace(GL_FRONT);
  glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(2.5f,4.5f);
  glClear(GL_DEPTH_BUFFER_BIT);
  glUseProgram(shadow_program_);
  for(uint32_t i:world_shadow_casters_){
   const auto&m=scene_->meshes[i];
   Vec3 dc=m.center-center;
   float max_r=52.f+m.radius;
   if(dc.x*dc.x+dc.y*dc.y+dc.z*dc.z>max_r*max_r)continue;
   Mat4 mm=Mat4::identity();
   auto pit=sim.prop_by_mesh.find(i);
   if(pit!=sim.prop_by_mesh.end()){
    const auto&bp=sim.props[pit->second];
    if(bp.hidden)continue;
    if(bp.broken)mm=Mat4::translation(bp.pos)*Mat4::rotation_axis(bp.axis,bp.angle)*Mat4::translation(-bp.origin);
   }
   draw_shadow_mesh(meshes_[i],mm);
  }
  glDisable(GL_CULL_FACE);
  for(int cid=0;cid<max_cars;cid++)if(sim.cars[cid].active){
   Car cc=(cid==own)?player:interpolated_car(sim.cars[cid],alpha);
   Vec3 dc=cc.position-center;
   if(dc.x*dc.x+dc.z*dc.z>50.f*50.f)continue;
   const Scene* cs=scene_;const std::vector<GpuMesh>* cg=&meshes_;
   if(cid>=max_players){int ni=(cid-max_players)%original::npc_car_count;cs=&npc_cars_[ni];cg=&npc_car_meshes_[ni];}
   else if(int(cc.car_model)>0&&car_cache_.count(int(cc.car_model))){auto& ca=car_cache_.at(int(cc.car_model));cs=&ca.scene;cg=&ca.meshes;}
   Mat4 cm_mat=Mat4::translation(cc.position)*Mat4::rotation(cc.rotation);
   for(size_t i=0;i<cs->meshes.size();i++){
    const auto&m=cs->meshes[i];
    if(m.part==0||m.part==4)continue;
    draw_shadow_mesh((*cg)[i],cm_mat);
   }
  }
  glDisable(GL_POLYGON_OFFSET_FILL);
  glBindFramebuffer(GL_FRAMEBUFFER,0);
 }

 // Gather nearest 8 intact streetlamps for real-time nighttime road illumination.
 Vec3 lamp_pos[8]{};
 int lamp_count=0;
 if(is_night&&!scene_->street_lamps.empty()){
  struct Cand {float d2;Vec3 pos;};
  std::vector<Cand> nearby;
  nearby.reserve(32);
  for(const auto& sl:scene_->street_lamps){
   auto pit=sim.prop_by_mesh.find(sl.mesh_index);
   if(pit!=sim.prop_by_mesh.end()&&sim.props[pit->second].broken)continue;
   Vec3 d=sl.bulb_pos-player.position;
   float d2=d.x*d.x+d.z*d.z;
   if(d2<95.f*95.f)nearby.push_back({d2,sl.bulb_pos});
  }
  std::sort(nearby.begin(),nearby.end(),[](const Cand&a,const Cand&b){return a.d2<b.d2;});
  lamp_count=std::min(4,int(nearby.size()));
  for(int k=0;k<lamp_count;k++)lamp_pos[k]=nearby[k].pos;
 }

 // Compute camera BEFORE Pass 2 so uEye and frustum planes are ready once per frame.
 Vec3 look_offset{original::camera_look[0]-original::visual_shift[0],original::camera_look[1]-original::visual_shift[1],original::camera_look[2]-original::visual_shift[2]};
 Vec3 target=player.position+rotate_vec(player.rotation,look_offset);
 if(!camera_ready_||player_raw.reset_version!=last_reset_version_||length(target-camera_last_)>25.f){
  last_reset_version_=player_raw.reset_version;
  camera_last_=target;camera_velocity_=forward(player.yaw)*2.f;camera_yaw_=player.yaw;camera_height_=target.y+original::camera_height;camera_ready_=true;
 }
 Vec3 horiz_vel{player_raw.velocity.x,0,player_raw.velocity.z};
 float speed_sq=dot(horiz_vel,horiz_vel);
 Vec3 desired_dir=speed_sq>6.f?horiz_vel:forward(player.yaw)*2.5f;
 float vel_blend=1.f-std::exp(-original::camera_velocity_damping*dt);
 camera_velocity_+=(desired_dir-camera_velocity_)*vel_blend;
 float wanted_yaw=length(camera_velocity_)>.05f?std::atan2(camera_velocity_.x,-camera_velocity_.z):player.yaw;
 float yaw_blend=1.f-std::exp(-6.5f*dt);
 float height_blend=1.f-std::exp(-7.5f*dt);
 camera_yaw_=angle_wrap(camera_yaw_+angle_wrap(wanted_yaw-camera_yaw_)*yaw_blend);
 camera_height_+=(target.y+original::camera_height-camera_height_)*height_blend;
 camera_=target-forward(camera_yaw_)*original::camera_distance;
 camera_.y=camera_height_;
 camera_last_=target;
 Vec3 look=target+Vec3{0,original::camera_height*.5f,0};
 Vec3 cam_up{0,1,0};
 float fov=60.f;

 // Per-car non-chase camera angles (Hood, Bumper, Cockpit) from car_camera_catalog.hpp!
 // External chase camera (camera_mode == 0) remains unchanged.
 if(camera_mode){
  const auto& cp=original::playable_car_cameras[active_cm];
  if(camera_mode==1){
   Vec3 local_pos{cp.hood[0],cp.hood[1],cp.hood[2]};
   Vec3 local_fwd=normalized({0.0f,-0.04f,-1.0f});
   camera_=player.position+rotate_vec(player.rotation,local_pos);
   look=camera_+rotate_vec(player.rotation,local_fwd);
   cam_up=rotate_vec(player.rotation,{0,1,0});
  }else if(camera_mode==2){
   Vec3 local_pos{cp.bumper[0],cp.bumper[1],cp.bumper[2]};
   Vec3 local_fwd=normalized({0.0f,-0.02f,-1.0f});
   camera_=player.position+rotate_vec(player.rotation,local_pos);
   look=camera_+rotate_vec(player.rotation,local_fwd);
   cam_up=rotate_vec(player.rotation,{0,1,0});
  }else{
   Vec3 local_eye{cp.cockpit[0],cp.cockpit[1],cp.cockpit[2]};
   Vec3 local_fwd=normalized({0.0f,-0.055f,-1.0f});
   camera_=player.position+rotate_vec(player.rotation,local_eye);
   look=camera_+rotate_vec(player.rotation,local_fwd);
   cam_up=rotate_vec(player.rotation,{0,1,0});
   fov=66.f;
  }
 }
 if(showroom){
  const float*e=in_paint_workshop?original::garage_eye:original::lobby_eye;
  const float*f=in_paint_workshop?original::garage_forward:original::lobby_forward;
  camera_={e[0],e[1],e[2]};look=camera_+Vec3{f[0],f[1],f[2]};cam_up={0,1,0};
  fov=in_paint_workshop?original::garage_fov:original::lobby_fov;
  if(menu==Garage){
   garage_orbit+=dt*0.38f;
  }
  if(in_paint_workshop){
   garage_door=0.f;
   camera_={e[0],e[1],e[2]};look={0.25f,0.35f,0.f};
  }
 }
 eye_=camera_;
 vp_=Mat4::perspective(fov*pi/180,float(width_)/height_,camera_mode==3?.08f:.30f,1000)*Mat4::look_at(camera_,look,cam_up);

 // Pre-compute 6 normalized frustum planes ONCE per frame (eliminates 12,000+ sqrt calls/frame!).
 float fplanes[6][4]{};
 {
  int pi_idx=0;
  for(int row=0;row<3;row++)for(int sign:{-1,1}){
   float a=vp_.v[3]+sign*vp_.v[row];
   float b=vp_.v[7]+sign*vp_.v[4+row];
   float c=vp_.v[11]+sign*vp_.v[8+row];
   float d=vp_.v[15]+sign*vp_.v[12+row];
   float inv=1.f/std::max(1e-6f,std::sqrt(a*a+b*b+c*c));
   fplanes[pi_idx][0]=a*inv;fplanes[pi_idx][1]=b*inv;fplanes[pi_idx][2]=c*inv;fplanes[pi_idx][3]=d*inv;
   pi_idx++;
  }
 }
 auto sphere_visible=[&](Vec3 c,float r,float max_dist)->bool{
  Vec3 d=c-eye_;
  float limit=max_dist+r;
  if(d.x*d.x+d.y*d.y+d.z*d.z>=limit*limit)return false;
  for(int k=0;k<6;k++){
   if(fplanes[k][0]*c.x+fplanes[k][1]*c.y+fplanes[k][2]*c.z+fplanes[k][3]<-r)return false;
  }
  return true;
 };

 // Pass 2: Main color pass with cached uniform locations and minimal state changes.
 Vec3 head_pos=player.position+rotate_vec(player.rotation,{0,0.58f,-1.95f});
 Vec3 head_dir=normalized(rotate_vec(player.rotation,{0,-0.08f,-1.f}));
 glUseProgram(program_);
 cur_terrain_=-1.f;cur_paint_=-1.f;cur_building_=-1.f;cur_unlit_=-1.f;cur_tex0_=0;
 glUniform3f(loc_.eye,eye_.x,eye_.y,eye_.z);
 glUniform1f(loc_.sky,0);
 set_shader_flags(0.f,0.f,0.f);
 glUniform1f(loc_.night,is_night?1.f:0.f);
 glUniform3f(loc_.head_pos,head_pos.x,head_pos.y,head_pos.z);
 glUniform3f(loc_.head_dir,head_dir.x,head_dir.y,head_dir.z);
 bool lights_on=headlights&&!showroom;
 glUniform1f(loc_.head_on,lights_on?1.f:0.f);
 glUniform1i(loc_.lamp_count,lamp_count);
 if(lamp_count>0){
  float ldata[24]{};
  for(int k=0;k<lamp_count;k++){ldata[k*3+0]=lamp_pos[k].x;ldata[k*3+1]=lamp_pos[k].y;ldata[k*3+2]=lamp_pos[k].z;}
  glUniform3fv(loc_.lamp_pos,lamp_count,ldata);
 }
 glUniformMatrix4fv(loc_.light_vp,1,GL_FALSE,light_vp_.v.data());
 glUniform1f(loc_.shadow_on,shadows_active?1.f:0.f);
 glActiveTexture(GL_TEXTURE7);glBindTexture(GL_TEXTURE_2D,shadow_tex_);
 glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_CUBE_MAP,is_night?sky_night_:sky_);
 glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_CUBE_MAP,paint_);
 glViewport(0,0,width_,height_);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 if(is_night)glClearColor(.02f,.03f,.07f,1);else glClearColor(.54f,.75f,.92f,1);
 glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);

 // Skybox cube
 glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glUniform1f(loc_.sky,1);cube(camera_,{500,500,500},{1,1,1,1});glUniform1f(loc_.sky,0);glDepthMask(GL_TRUE);glEnable(GL_DEPTH_TEST);

 static const float custom_paints[8][3]={
  {.748f,.748f,.748f},{.78f,.06f,.05f},{.04f,.24f,.85f},{.05f,.05f,.06f},
  {.98f,.54f,.04f},{.06f,.58f,.18f},{.95f,.96f,.98f},{.96f,.82f,.05f},
 };
 int rendered_paint=paint;
 int rendered_car_model=active_cm;
 bool rendered_is_own=false;
 int8_t bound_terrain=-1;
 auto draw=[&](const GpuMesh&gpu,const Material&mat,const MatCache&mc,const Mat4& model,std::array<float,4> tint){
  if(mc.is_flare)return;
  bool terrain=(mc.terrain_idx>=0);
  if(terrain&&bound_terrain!=mc.terrain_idx){
   bound_terrain=mc.terrain_idx;
   for(int layer=0;layer<4;layer++){
    glActiveTexture(GL_TEXTURE3+layer);glBindTexture(GL_TEXTURE_2D,mc.terrain_tex[layer]);
   }
  }
  int rcm=clamp(rendered_car_model,0,original::playable_car_count-1);
  bool paintable=mc.is_body_mat&&original::playable_cars[rcm].paintable;
  set_shader_flags(terrain?1.f:0.f,paintable?1.f:0.f,mc.building_mode);
  auto c=mat.color;float eff_cut=mat.cutoff;
  GLuint eff_tex=mc.tex;
  if(mc.is_npc_glass){
   c={.05f,.05f,.06f,1.f};eff_cut=0.f;eff_tex=white_;
  }else if(mc.is_npc_body){
   int ci=clamp(rendered_paint,0,original::npc_color_count-1);
   for(int k=0;k<3;k++)c[k]=original::npc_colors[ci][k];
  }else if(paintable){
   if(rendered_is_own&&use_custom_paint){
    for(int k=0;k<3;k++)c[k]=custom_paint_rgb[k];
   }else{
    int pi=clamp(rendered_paint,0,7);
    if(pi==0){for(int k=0;k<3;k++)c[k]=original::playable_cars[rcm].default_color[k];}
    else{for(int k=0;k<3;k++)c[k]=custom_paints[pi][k];}
   }
  }
  for(int k=0;k<3;k++)c[k]*=tint[k];
  c[3]*=tint[3];
  bool translucent=(eff_cut<0||c[3]<0.99f);
  if(translucent)glDepthMask(GL_FALSE);
  draw_mesh(gpu,model,eff_tex,c,mat.uv,eff_cut);
  if(translucent)glDepthMask(GL_TRUE);
 };

 // Draw world or showroom environment with pre-split opaque/transparent lists & smart draw distances!
 if(showroom){
  const Scene& env=in_paint_workshop?garage_:lobby_;
  const auto& geom=in_paint_workshop?garage_meshes_:lobby_meshes_;
  const auto& mcache=in_paint_workshop?garage_mat_cache_:lobby_mat_cache_;
  for(int transparent=0;transparent<2;transparent++)for(size_t i=0;i<env.meshes.size();i++){
   const auto&m=env.meshes[i];
   if(m.part!=0)continue;
   const auto&mat=env.materials[m.material];
   if((mat.cutoff<0)!=(transparent!=0))continue;
   Mat4 mm=Mat4::identity();
   if(menu==Garage&&m.is_turntable){
    Vec3 tc=in_paint_workshop?Vec3{0.0f,0.f,0.06f}:Vec3{0.03f,0.f,-0.22f};
    mm=Mat4::translation(tc)*Mat4::rotation_y(-garage_orbit)*Mat4::translation(-tc);
   }
   draw(geom[i],mat,mcache[m.material],mm,{1,1,1,1});
  }
 }else{
  struct MeltingProp {uint32_t idx;Mat4 mm;float alpha;};
  std::vector<MeltingProp> melting;
  auto draw_world_dist=[](float r)->float{
   if(r>=35.f)return 360.f;
   if(r>=14.f)return 240.f;
   if(r>=5.f)return 150.f;
   if(r>=1.5f)return 95.f;
   return 58.f;
  };
  for(uint32_t i:world_opaque_){
   if(sim.is_collectible_mesh_collected(i))continue;
   const auto&m=scene_->meshes[i];
   Mat4 mm=Mat4::identity();
   bool is_broken=false;
   float prop_alpha=1.f;
   auto pit=sim.prop_by_mesh.find(i);
   if(pit!=sim.prop_by_mesh.end()){
    const auto&bp=sim.props[pit->second];
    if(bp.hidden)continue;
    if(bp.broken){
     mm=Mat4::translation(bp.pos)*Mat4::rotation_axis(bp.axis,bp.angle)*Mat4::translation(-bp.origin);
     is_broken=true;
     prop_alpha=bp.alpha;
     if(prop_alpha<0.99f){melting.push_back({i,mm,prop_alpha});continue;}
    }
   }
   if(is_broken||sphere_visible(m.center,m.radius,draw_world_dist(m.radius))){
    draw(meshes_[i],scene_->materials[m.material],world_mat_cache_[m.material],mm,{1,1,1,1});
   }
  }
  for(uint32_t i:world_trans_){
   if(sim.is_collectible_mesh_collected(i))continue;
   const auto&m=scene_->meshes[i];
   Mat4 mm=Mat4::identity();
   bool is_broken=false;
   float prop_alpha=1.f;
   auto pit=sim.prop_by_mesh.find(i);
   if(pit!=sim.prop_by_mesh.end()){
    const auto&bp=sim.props[pit->second];
    if(bp.hidden)continue;
    if(bp.broken){
     mm=Mat4::translation(bp.pos)*Mat4::rotation_axis(bp.axis,bp.angle)*Mat4::translation(-bp.origin);
     is_broken=true;
     prop_alpha=bp.alpha;
    }
   }
   if(is_broken||sphere_visible(m.center,m.radius,draw_world_dist(m.radius))){
    draw(meshes_[i],scene_->materials[m.material],world_mat_cache_[m.material],mm,{1,1,1,prop_alpha});
   }
  }
  for(const auto& mp:melting){
   const auto&m=scene_->meshes[mp.idx];
   draw(meshes_[mp.idx],scene_->materials[m.material],world_mat_cache_[m.material],mp.mm,{1,1,1,mp.alpha});
  }
 }

 // 3D Tire Drift Skid Marks aligned to the active car's actual rear wheel pivots.
 if(!showroom){
  const Scene* active_sc=(active_cm>0&&car_cache_.count(active_cm))?&car_cache_.at(active_cm).scene:scene_;
  Vec3 rear_local[2]={
   {original::wheel_mounts[2][0]-original::visual_shift[0],0.03f,original::wheel_mounts[2][2]-original::visual_shift[2]},
   {original::wheel_mounts[3][0]-original::visual_shift[0],0.03f,original::wheel_mounts[3][2]-original::visual_shift[2]}
  };
  for(const auto&m:active_sc->meshes){
   if(m.part==3){
    int idx=(m.pivot.x>0.f)?1:0;
    rear_local[idx]={m.pivot.x,0.03f,m.pivot.z};
   }
  }
  bool laying=(player_raw.drift_audio>0.16f);
  Vec3 car_right=rotate_vec(player.rotation,{1,0,0});car_right.y=0;
  if(length(car_right)>0.01f)car_right=normalized(car_right);else car_right={1,0,0};
  for(int r_idx=0;r_idx<2;r_idx++){
   int w=2+r_idx;
   if(laying&&player_raw.grounded[w]){
    Vec3 wp=player.position+rotate_vec(player.rotation,rear_local[r_idx]);
    float gh=sim.world.ground_height(wp+Vec3{0,0.8f,0});
    if(gh>-50.f)wp.y=gh+0.028f;
    if(last_rear_valid_[r_idx]){
     float seg_len=length(wp-last_rear_pos_[r_idx]);
     if(seg_len>0.22f&&seg_len<5.5f){
      skids_[skid_head_]={last_rear_pos_[r_idx],wp,car_right,clamp(player_raw.drift_audio*0.62f,0.18f,0.58f)};
      skid_head_=(skid_head_+1)%skids_.size();
      last_rear_pos_[r_idx]=wp;
     }else if(seg_len>=5.5f){
      last_rear_pos_[r_idx]=wp;
     }
    }else{
     last_rear_pos_[r_idx]=wp;last_rear_valid_[r_idx]=true;
    }
   }else{
    last_rear_valid_[r_idx]=false;
   }
  }
  std::vector<Vertex> skid_verts;skid_verts.reserve(skids_.size()*6);
  for(const auto&sk:skids_){
   if(sk.alpha<=0.01f)continue;
   Vec3 ds=sk.p0-eye_;
   if(ds.x*ds.x+ds.y*ds.y+ds.z*ds.z>130.f*130.f)continue;
   Vec3 half=sk.right*0.145f;
   Vec3 a=sk.p0-half,b=sk.p0+half,c=sk.p1+half,d=sk.p1-half;
   skid_verts.push_back({a.x,a.y,a.z,0,1,0,0,0});
   skid_verts.push_back({b.x,b.y,b.z,0,1,0,1,0});
   skid_verts.push_back({c.x,c.y,c.z,0,1,0,1,1});
   skid_verts.push_back({a.x,a.y,a.z,0,1,0,0,0});
   skid_verts.push_back({c.x,c.y,c.z,0,1,0,1,1});
   skid_verts.push_back({d.x,d.y,d.z,0,1,0,0,1});
  }
  if(!skid_verts.empty()){
   Mat4 idm=Mat4::identity();
   set_shader_flags(0.f,0.f,0.f);
   glUniformMatrix4fv(loc_.mvp,1,GL_FALSE,vp_.v.data());
   glUniformMatrix4fv(loc_.model,1,GL_FALSE,idm.v.data());
   glUniform4f(loc_.color,0.05f,0.05f,0.055f,0.48f);
   glUniform4f(loc_.uv,1,1,0,0);
   glUniform1f(loc_.cutoff,0.f);
   if(cur_unlit_!=1.f){cur_unlit_=1.f;glUniform1f(loc_.unlit,1.f);}
   if(cur_tex0_!=white_){cur_tex0_=white_;glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,white_);}
   glDepthMask(GL_FALSE);
   glBindVertexArray(skid_vao_);glBindBuffer(GL_ARRAY_BUFFER,skid_vbo_);
   glBufferData(GL_ARRAY_BUFFER,skid_verts.size()*sizeof(Vertex),skid_verts.data(),GL_STREAM_DRAW);
   glDrawArrays(GL_TRIANGLES,0,GLsizei(skid_verts.size()));
   glBindVertexArray(0);
   glDepthMask(GL_TRUE);
  }
 }

 // Authentic 2-panel bi-folding BENDING Workshop_Gate_01 door.
 auto draw_bending_gate=[&](float open_ease,const Mat4& base_model){
  constexpr float y_top=3.04133f,y_mid=1.62539f,y_bot=-0.71700f,z_mid=-26.380f;
  constexpr float h1=y_top-y_mid,h2=y_mid-y_bot;
  float theta=open_ease*1.46f;
  float phi=open_ease*open_ease*1.52f;
  float mid_y=y_top-h1*std::cos(theta);
  float mid_z=z_mid+h1*std::sin(theta);
  float bot_y=mid_y-h2*std::cos(phi);
  float bot_z=mid_z-h2*std::sin(phi);
  for(size_t i=0;i<garage_gate_.meshes.size();i++){
   const auto&m=garage_gate_.meshes[i];
   std::vector<Vertex> bv=m.vertices;
   for(auto&v:bv){
    float dz=v.z-z_mid;
    if(v.y>2.3f){
    }else if(v.y>0.4f){
     v.y=mid_y;v.z=mid_z+dz;
    }else{
     v.y=bot_y;v.z=bot_z+dz;
    }
   }
   glBindBuffer(GL_ARRAY_BUFFER,garage_gate_meshes_[i].vbo);
   glBufferData(GL_ARRAY_BUFFER,bv.size()*sizeof(Vertex),bv.data(),GL_STREAM_DRAW);
   draw(garage_gate_meshes_[i],garage_gate_.materials[m.material],garage_gate_mat_cache_[m.material],base_model,{1,1,1,1});
  }
 };
 if(in_paint_workshop&&!garage_gate_meshes_.empty()){
  draw_bending_gate(0.f,Mat4::identity());
  Mat4 front_door=Mat4::translation({8.24f,0.f,13.55f})*Mat4::rotation_y(pi)*Mat4::translation({-5.90f,0.f,26.38f});
  draw_bending_gate(0.f,front_door);
 }else if(!showroom&&!garage_gate_meshes_.empty()){
  Mat4 recenter=Mat4::translation({-5.900f,0.717f,26.380f});
  for(size_t g=0;g<paint_shop_bays.size();g++){
   const auto&bay=paint_shop_bays[g];
   if(!sphere_visible(bay.gate_pos,6.f,200.f))continue;
   float o=sim.paint_shop_open[g];
   float open_ease=o*o*(3.f-2.f*o);
   Mat4 gate_model=Mat4::translation(bay.gate_pos)*Mat4::rotation_y(bay.gate_yaw)*recenter;
   draw_bending_gate(open_ease,gate_model);
  }
 }

 // Soft grounded contact shadow blob under every visible player & NPC car.
 if(!showroom){
  set_shader_flags(0.f,0.f,0.f);
  glDepthMask(GL_FALSE);
  for(int cid=0;cid<max_cars;cid++){
   if(!sim.cars[cid].active)continue;
   Car cc=(cid==own)?player:interpolated_car(sim.cars[cid],alpha);
   if(cid!=own&&!sphere_visible(cc.position,3.2f,90.f))continue;
   float gh=sim.world.ground_height(cc.position+Vec3{0,1.2f,0});
   if(gh<-50.f)continue;
   float height_above=std::max(0.f,cc.position.y-gh);
   float fade=clamp(1.f-height_above/4.5f,0.f,1.f)*(is_night?0.55f:0.85f);
   if(fade<=0.02f)continue;
   const CarMetrics& cm=(cid>=max_players)?npc_metrics_[cc.car_model%original::npc_car_count]:((cc.car_model>0&&car_cache_.count(int(cc.car_model)))?car_cache_.at(int(cc.car_model)).metrics:default_car_metrics_);
   Mat4 sm=Mat4::translation({cc.position.x,gh+0.035f,cc.position.z})*Mat4::rotation_y(cc.yaw)*Mat4::rotation_x(-pi*0.5f)*Mat4::scale({cm.half_w*1.20f,cm.half_l*1.12f,1.f});
   draw_mesh(quad_,sm,shadow_blob_tex_,{1,1,1,fade},{1,1,0,0},0.002f,true);
  }
  glDepthMask(GL_TRUE);
 }

 auto free_mesh=[](GpuMesh&m){if(m.vao)glDeleteVertexArrays(1,&m.vao);if(m.vbo)glDeleteBuffers(1,&m.vbo);if(m.ibo)glDeleteBuffers(1,&m.ibo);m={};};
 for(int car_id=0;car_id<max_cars;car_id++)if(sim.cars[car_id].active&&(!showroom||car_id==own)){
  Car c=(car_id==own)?player:interpolated_car(sim.cars[car_id],alpha);
  if(showroom){c.paint=uint8_t(paint);c.car_model=uint8_t(active_cm);c.position=in_paint_workshop?Vec3{0.0f,-0.562f,0.06f}:Vec3{0.03f,-0.187f,-0.22f};c.yaw=(in_paint_workshop?original::garage_yaw:original::lobby_yaw)+(menu==Garage?garage_orbit:0.f);c.steer_left=c.steer_right=c.steering=c.distance=0;c.rotation={0,std::sin(-c.yaw/2),0,std::cos(-c.yaw/2)};c.dent_count=0;c.suspension={};}
  auto&vis=displayed_[car_id];
  if(car_id==own||car_id>=max_players||showroom||!vis.active||length(c.position-vis.position)>15.f){
   vis=c;
  }else{
   float k=1.f-std::exp(-20.f*dt);
   vis.position=lerp(vis.position,c.position,k);
   vis.rotation=slerp(vis.rotation,c.rotation,k);
   vis.yaw=angle_wrap(vis.yaw+angle_wrap(c.yaw-vis.yaw)*k);
   vis.distance+=(c.distance-vis.distance)*k;
   vis.steering+=(c.steering-vis.steering)*k;
   vis.steer_left+=(c.steer_left-vis.steer_left)*k;
   vis.steer_right+=(c.steer_right-vis.steer_right)*k;
   vis.suspension=c.suspension;
   vis.paint=c.paint;vis.car_model=c.car_model;
  }
  vis.active=true;rendered_paint=c.paint;rendered_car_model=clamp(int(c.car_model),0,original::playable_car_count-1);
  rendered_is_own=(car_id==own);
  // Frustum-cull off-screen NPC/other cars for GPU savings while keeping them simulated in world!
  if(car_id!=own&&!sphere_visible(vis.position,3.4f,125.f))continue;
  const Scene* car_scene=scene_;
  const std::vector<GpuMesh>* car_gpu=&meshes_;
  const std::vector<MatCache>* car_mcache=&world_mat_cache_;
  int model_key=0;
  if(car_id>=max_players){
   int npc_idx=(car_id-max_players)%original::npc_car_count;
   car_scene=&npc_cars_[npc_idx];car_gpu=&npc_car_meshes_[npc_idx];car_mcache=&npc_mat_cache_[npc_idx];model_key=100+npc_idx;
  }else{
   int cm=clamp(int(c.car_model),0,original::playable_car_count-1);
   auto it=car_cache_.find(cm);
   if(cm>0&&it!=car_cache_.end()){car_scene=&it->second.scene;car_gpu=&it->second.meshes;car_mcache=&it->second.mat_cache;model_key=cm;}
  }
  Mat4 model=Mat4::translation(vis.position)*Mat4::rotation(vis.rotation);
  std::array<float,4> tint=car_id<max_players&&car_id!=own?std::array<float,4>{.85f,.94f,1,1}:std::array<float,4>{1,1,1,1};
  if(c.dent_count&&(dent_versions_[car_id]!=c.damage_version||deformed_model_[car_id]!=model_key)){
   if(deformed_model_[car_id]!=model_key){for(auto&m:deformed_[car_id])free_mesh(m);deformed_[car_id].clear();deformed_model_[car_id]=model_key;}
   if(deformed_[car_id].empty())deformed_[car_id].resize(car_scene->meshes.size());
   for(size_t i=0;i<car_scene->meshes.size();i++){auto&m=car_scene->meshes[i];if(m.part!=1)continue;auto vertices=deform_vertices(m,c);auto&gpu=deformed_[car_id][i];if(!gpu.vao)gpu=upload(vertices,m.indices);else{glBindBuffer(GL_ARRAY_BUFFER,gpu.vbo);glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_DYNAMIC_DRAW);}}
   dent_versions_[car_id]=c.damage_version;
  }
  bool in_cockpit=!showroom&&car_id==own&&camera_mode==3;
  for(size_t i=0;i<car_scene->meshes.size();i++){
   auto&m=car_scene->meshes[i];
   if(!m.part||(m.part==4&&!in_cockpit))continue;
   if(in_cockpit&&m.part==1&&car_scene->materials[m.material].name=="Common_Interior")continue;
   if(in_cockpit&&m.part==4&&m.radius<0.45f)continue; // Skip baked static steering wheel so only our single rotating 3D wheel renders.
   Mat4 part=model;
   if(m.part==2||m.part==3){int wheel=(m.part==2?0:2)+(m.pivot.x>0?1:0);part=part*Mat4::translation({0,showroom?0:vis.suspension[wheel],0});part=part*Mat4::translation(m.pivot);if(m.part==2)part=part*Mat4::rotation_y(-(m.pivot.x<0?vis.steer_left:vis.steer_right));part=part*Mat4::rotation_x(-vis.distance/original::wheel_radius)*Mat4::translation(-m.pivot);}
   if(c.dent_count&&m.part==1&&!deformed_[car_id].empty()&&deformed_model_[car_id]==model_key)draw(deformed_[car_id][i],car_scene->materials[m.material],(*car_mcache)[m.material],part,tint);
   else draw((*car_gpu)[i],car_scene->materials[m.material],(*car_mcache)[m.material],part,tint);
  }
  // Visible rotating 3D sports steering wheel inside the cockpit!
  if(in_cockpit&&steering_wheel_mesh_.count>0){
   const auto& cp=original::playable_car_cameras[active_cm];
   Mat4 sw_mat=model
    *Mat4::translation({cp.wheel[0],cp.wheel[1],cp.wheel[2]})
    *Mat4::rotation_x(-0.42f)
    *Mat4::rotation_axis({0,0,1},-vis.steering*2.4f);
   set_shader_flags(0.f,0.f,0.f);
   draw_mesh(steering_wheel_mesh_,sw_mat,white_,{0.14f,0.14f,0.16f,1.f},{1,1,0,0},0.f,false);
   draw_mesh(steering_marker_mesh_,sw_mat,white_,{0.92f,0.14f,0.12f,1.f},{1,1,0,0},0.f,false);
  }
  // Authentic radial starburst lens-flare headlights & soft glowing taillights.
  if(!showroom&&!in_cockpit){
   set_shader_flags(0.f,0.f,0.f);
   Vec3 car_fwd=normalized(rotate_vec(vis.rotation,{0,0,-1}));
   Vec3 to_cam=normalized(eye_-vis.position);
   float front_facing=dot(car_fwd,to_cam);
   bool car_lights=(car_id==own?lights_on:is_night);
   glDepthMask(GL_FALSE);
   glBlendFunc(GL_SRC_ALPHA,GL_ONE);
   const auto& lm=(car_id>=max_players)?original::npc_car_lights[vis.car_model%original::npc_car_count]:original::playable_car_lights[clamp(int(vis.car_model),0,original::playable_car_count-1)];
   int lcm=clamp(int(c.car_model),0,original::playable_car_count-1);
   const CarMetrics& cm=(car_id>=max_players)?npc_metrics_[vis.car_model%original::npc_car_count]:((lcm>0&&car_cache_.count(lcm))?car_cache_.at(lcm).metrics:default_car_metrics_);
   float hx=clamp(lm.head_x,0.38f,cm.half_w*0.92f);
   float hy=clamp(lm.head_y,cm.lo_y+0.14f,cm.hi_y-0.08f);
   float hz=cm.lo_z-0.03f;
   float tx=clamp(lm.tail_x,0.38f,cm.half_w*0.92f);
   float ty=clamp(lm.tail_y,cm.lo_y+0.16f,cm.hi_y-0.08f);
   float tz=cm.hi_z+0.03f;
   if(car_lights&&front_facing>-0.15f){
    float vis_scale=clamp((front_facing+0.15f)/0.85f,0.f,1.f);
    float flare_sz=(car_id==own?0.86f:0.70f)*(0.55f+0.45f*vis_scale);
    for(float sx:{-hx,hx}){
     Vec3 wp=vis.position+rotate_vec(vis.rotation,{sx,hy,hz});
     draw_billboard(wp,flare_sz,flare_tex_,{1.0f,0.99f,0.95f,0.95f*vis_scale});
    }
   }
   bool braking=(sim.cars[car_id].brake>0.12f||sim.cars[car_id].hand>0.12f);
   if(car_id>=max_players&&(car_lights||braking)&&front_facing<0.25f){
    float rear_vis=clamp((0.25f-front_facing)/0.85f,0.f,1.f);
    float sz=braking?0.52f:0.36f;
    auto tc=braking?std::array<float,4>{1.0f,0.16f,0.08f,0.92f*rear_vis}:std::array<float,4>{0.85f,0.08f,0.05f,0.65f*rear_vis};
    for(float sx:{-tx,tx}){
     Vec3 wp=vis.position+rotate_vec(vis.rotation,{sx,ty,tz});
     draw_billboard(wp,sz,flare_tex_,tc);
    }
   }
   glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
   glDepthMask(GL_TRUE);
  }
 }

 // Render uncollected extra collectible miniature SUPERCARS (Limpeza, Baylon, Homer) using their real models.
 if(!showroom&&!scene_->collectible_cars.empty()){
  for(size_t k=0;k<scene_->collectible_cars.size();k++){
   if(k<sim.collected_minis.size()&&sim.collected_minis[k])continue;
   const auto& cc=scene_->collectible_cars[k];
   if(cc.extra_model<0||cc.extra_model>=3)continue;
   if(!sphere_visible(cc.pos,2.f,150.f))continue;
   const Scene& msc=mini_cars_[cc.extra_model];
   const auto& mgpu=mini_car_meshes_[cc.extra_model];
   const auto& mmcache=mini_mat_cache_[cc.extra_model];
   float spin=sim.elapsed*1.05f+float(k)*0.7f;
   float bob=0.06f*std::sin(sim.elapsed*2.4f+float(k));
   Mat4 mm=Mat4::translation(cc.pos+Vec3{0,bob-0.22f,0})*Mat4::rotation_y(spin)*Mat4::scale({0.36f,0.36f,0.36f});
   for(size_t mi=0;mi<msc.meshes.size();mi++){
    const auto& mmsh=msc.meshes[mi];
    if(!mmsh.part||mmsh.part==4)continue;
    draw(mgpu[mi],msc.materials[mmsh.material],mmcache[mmsh.material],mm,{1,1,1,1});
   }
  }
  // Sparkling starburst beacon centered right on all uncollected miniature supercars.
  set_shader_flags(0.f,0.f,0.f);
  glDepthMask(GL_FALSE);
  glBlendFunc(GL_SRC_ALPHA,GL_ONE);
  float pulse=0.86f+0.24f*std::sin(sim.elapsed*4.2f);
  for(size_t k=0;k<scene_->collectible_cars.size();k++){
   if(k<sim.collected_minis.size()&&sim.collected_minis[k])continue;
   const auto& cp=scene_->collectible_cars[k].pos;
   if(!sphere_visible(cp,3.5f,150.f))continue;
   Vec3 sp=cp+Vec3{0,0.12f,0};
   draw_billboard(sp,3.4f*pulse,flare_tex_,{1.0f,0.95f,0.72f,0.95f});
   draw_billboard(sp,1.85f*pulse,flare_tex_,{1.0f,1.0f,0.96f,1.0f});
  }
  glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_TRUE);
 }

 // Render 3D Collision Debris Shards & Sparks flying off impact points.
 if(!showroom){
  set_shader_flags(0.f,0.f,0.f);
  for(const auto& p:debris_){
   if(p.life<=0.f)continue;
   float a=clamp(p.life/std::max(0.01f,p.max_life),0.f,1.f);
   if(p.spark){
    glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    draw_billboard(p.pos,p.size*3.2f,flare_tex_,{p.color[0],p.color[1],p.color[2],a});
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
   }else{
    Mat4 dm=Mat4::translation(p.pos)*Mat4::rotation_axis(p.axis,p.angle)*Mat4::scale({p.size,p.size*0.38f,p.size*1.35f});
    draw_mesh(cube_,dm,white_,{p.color[0],p.color[1],p.color[2],p.color[3]*a},{1,1,0,0},0.f,false);
   }
  }
 }

 // Subtle glowing floor pad inside each AUTO PAINT SHOP bay.
 if(!showroom){
  set_shader_flags(0.f,0.f,0.f);
  glDepthMask(GL_FALSE);
  for(const auto&bay:paint_shop_bays){
   Vec3 pad=bay.gate_pos+bay.inside_dir*4.5f;
   if(!sphere_visible(pad,3.5f,120.f))continue;
   float pulse=0.25f+0.12f*std::sin(sim.elapsed*3.5f);
   cube(pad+Vec3{0,0.06f,0},{2.2f,0.06f,2.2f},{1.0f,0.72f,0.12f,pulse});
  }
  glDepthMask(GL_TRUE);
 }
 // 3D Glowing Checkpoint Beacon when Mission mode is active.
 if(!showroom&&mission&&!sim.checkpoints.empty()){
  Vec3 cp=sim.checkpoints[player_raw.checkpoint%sim.checkpoints.size()];
  set_shader_flags(0.f,0.f,0.f);
  glDepthMask(GL_FALSE);
  cube(cp+Vec3{0,14.f,0},{0.75f,14.f,0.75f},{0.15f,0.85f,1.0f,0.34f});
  cube(cp+Vec3{0,2.2f+0.35f*std::sin(sim.elapsed*4.f),0},{1.5f,0.32f,1.5f},{1.0f,0.82f,0.15f,0.85f});
  glDepthMask(GL_TRUE);
 }
 for(int i=0;i<max_cars;i++)if(!sim.cars[i].active)displayed_[i].active=false;
 glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);ui_.clear();float w=viewport.width;
 auto white=std::array<float,4>{1,1,1,.88f};
 if(menu==Driving){
  for(auto&b:buttons(false)){
   auto r=b.rect;bool down=b.action<int(pressed.size())&&pressed[b.action];auto tint=down?std::array<float,4>{.65f,.82f,1,1}:std::array<float,4>{1,1,1,1};
   std::string icon=b.action==10?"left":b.action==11?"right":b.action==12?"brake":b.action==13?"gas":b.action==14?"handbrake":b.action==15?"camera":b.action==16?"pause":b.action==3?"respawn":b.action==48?"repair":b.action==26?"steering_wheel":"";
   if(b.action>=23&&b.action<=25){sprite(r,"white_button",0,tint);sprite({r.x+5,r.y+4,r.w-10,r.h-8},b.text=="ABS"?"abs":b.text=="TC"?"tc":"esp");bool on=b.action==23?abs:b.action==24?tc:esp;sprite({r.x+r.w+12,r.y+13,on?61.f:82.f,26},on?"on":"off");}
   else if(b.action==65){
    auto htint=headlights?std::array<float,4>{1.0f,0.94f,0.68f,1.f}:tint;
    sprite(r,"white_circle",0,htint);
    std::array<float,4> ink={.16f,.16f,.18f,1.f};
    auto fast_seg=[&](float x0,float y0,float x1,float y1,float th){
     float dx=x1-x0,dy=y1-y0,mag=std::max(.001f,std::hypot(dx,dy)),nx=-dy/mag*(th*0.5f),ny=dx/mag*(th*0.5f);
     auto vx=[&](float px,float py){return UiVertex{px*scale_+viewport.x,py*scale_+viewport.y,ink[0],ink[1],ink[2],ink[3]};};
     auto va=vx(x0+nx,y0+ny),vb=vx(x1+nx,y1+ny),vd=vx(x0-nx,y0-ny),ve=vx(x1-nx,y1-ny);
     ui_.insert(ui_.end(),{va,vb,ve,va,ve,vd});
    };
    float cx=r.x+r.w*0.53f,cy=r.y+r.h*0.5f,rad=r.w*0.21f;
    constexpr int segs=8;
    for(int s=0;s<segs;s++){
     float a0=-pi*0.5f+pi*float(s)/segs;
     float a1=-pi*0.5f+pi*float(s+1)/segs;
     fast_seg(cx+std::cos(a0)*rad,cy+std::sin(a0)*rad,cx+std::cos(a1)*rad,cy+std::sin(a1)*rad,4.8f);
    }
    fast_seg(cx,cy-rad,cx,cy+rad,4.8f);
    for(int k=-2;k<=2;k++)fast_seg(cx-rad*1.32f,cy+k*rad*0.42f,cx-rad*0.36f,cy+k*rad*0.32f,4.0f);
   }
   else if(b.action==90){
    rect(r,down?std::array<float,4>{.24f,.30f,.38f,.92f}:std::array<float,4>{.06f,.08f,.12f,.82f});
    rect({r.x,r.y,r.w,2.f},{1,1,1,.30f});
    text(r.x+16.f,r.y+12.f,"CHAT",2.2f,{1,1,1,1});
    if(chat_unread)circle(r.x+r.w-12.f,r.y+12.f,6.5f,{1.0f,0.78f,0.16f,1.f});
   }
   else if(!icon.empty())sprite(r,icon,b.action==26?-wheel_angle*pi/180:0,tint);
  }
  // Compact auto-fading recent multiplayer chat feed while driving
  if(!chat_open&&(network.mode()==Network::Mode::Host||network.mode()==Network::Mode::Client)&&!network.chat_messages().empty()&&network.chat_age()<8.5){
   float fade=clamp(float((8.5-network.chat_age())/1.5),0.f,1.f);
   const auto& msgs=network.chat_messages();
   int show=std::min<int>(int(msgs.size()),3);
   float fy=384.f;
   rect({16.f,fy-6.f,390.f,float(show)*26.f+12.f},{0.04f,0.05f,0.08f,0.62f*fade});
   for(int k=0;k<show;k++){
    const auto& m=msgs[msgs.size()-show+k];
    std::string line_s="P"+std::to_string(m.sender_id+1)+": "+m.text;
    text(24.f,fy+float(k)*26.f,line_s,1.75f,{0.95f,0.97f,1.0f,fade});
   }
  }
  float bar_w=std::min(460.f,w*0.37f),bar_x=(w-bar_w)*0.5f,bar_y=12.f,bar_h=52.f;
  float min_rpm=original::engineIdleRPM-500.f;
  float rpm_frac=clamp((player_raw.engine.rpm-min_rpm)/(original::engineGearUpRPM-min_rpm),0.f,1.f);
  sprite({bar_x,bar_y,bar_w,bar_h},"revs",0,{1.f,1.f,1.f,0.22f});
  sprite_fill({bar_x,bar_y,bar_w,bar_h},"revs",rpm_frac,{1.f,1.f,1.f,0.98f});
  char buffer[96];std::string gear=player_raw.gear<0?"R":player_raw.gear==0?"N":std::to_string(clamp(player_raw.engine.gear,1,int(original::gearCount)));
  auto shadow_col=std::array<float,4>{0,0,0,0.45f};
  text(bar_x+4+2,44,gear,5,shadow_col);text(bar_x+4,42,gear,5,{1,1,1,1});
  sprite({bar_x+38,65,50,13},"gear");
  int display_kmh=original::displayed_speed(player_raw.speed);
  std::snprintf(buffer,sizeof(buffer),"%d",display_kmh);
  float spd_x=bar_x+bar_w*0.42f;
  text(spd_x+2,44,buffer,5,shadow_col);text(spd_x,42,buffer,5,{1,1,1,1});
  std::snprintf(buffer,sizeof(buffer),"%.2fKM",player_raw.odometer/1000);
  text(bar_x+bar_w*0.72f+2,58,buffer,2.8f,shadow_col);text(bar_x+bar_w*0.72f,56,buffer,2.8f,{1,1,1,1});
  if(mission&&!sim.checkpoints.empty()){
   Vec3 cp=sim.checkpoints[player_raw.checkpoint%sim.checkpoints.size()];
   int dist_m=int(length(Vec3{cp.x-player_raw.position.x,0,cp.z-player_raw.position.z}));
   rect({w*.32f,94,w*.39f,38},{0,0,0,.38f});
   std::snprintf(buffer,sizeof(buffer),"SCORE %u   TIME %ds   CP %dm",player_raw.score,int(sim.mission_time),dist_m);
   text(w*.335f,102,buffer,2.2f,{1.0f,0.88f,0.28f,1});
  }
  if(sim.collect_popup_timer>0.f){
   float slide=1.f;
   if(sim.collect_popup_timer>3.65f)slide=clamp((4.0f-sim.collect_popup_timer)/0.35f,0.f,1.f);
   else if(sim.collect_popup_timer<0.40f)slide=clamp(sim.collect_popup_timer/0.40f,0.f,1.f);
   float pw=360.f,ph=82.f;
   float px=(w-pw)*0.5f,py=96.f-(1.f-slide)*110.f;
   rect({px,py,pw,ph},{0.07f,0.08f,0.11f,0.88f*slide});
   rect({px,py,pw,4.f},{1.0f,0.84f,0.24f,0.95f*slide});
   rect({px,py+ph-2.f,pw,2.f},{1.f,1.f,1.f,0.18f*slide});
   car_icon_sprite({px+12.f,py+14.f,118.f,54.f},sim.collect_popup_car_model,{1,1,1,slide});
   static constexpr const char* kMiniNames[4]={"BUHAIRA","LIMPEZA","BAYLON","HOMER"};
   const char* cname=kMiniNames[clamp(sim.collect_popup_group,0,3)];
   text(px+142.f,py+18.f,cname,2.4f,{1.0f,0.88f,0.30f,slide});
   std::snprintf(buffer,sizeof(buffer),"%d / %d",sim.collect_popup_count,sim.collect_popup_max);
   text(px+142.f,py+48.f,buffer,2.6f,{1,1,1,slide});
   std::snprintf(buffer,sizeof(buffer),"TOTAL %u/35",sim.collected_total);
   text(px+232.f,py+52.f,buffer,1.8f,{0.78f,0.82f,0.90f,slide});
  }
 }else{
  char odo_buf[48];std::snprintf(odo_buf,sizeof(odo_buf),"%.2f KM",player_raw.odometer/1000.f);
  if(menu==Pause||menu==Settings||menu==Lan)rect({0,0,w,720},{0,0,0,.46f});
  rect({0,0,w,92},{0,0,0,.52f});
  rect({0,92,w,2},{1,1,1,.78f});
  text(w-210,28,odo_buf,3.0f,{1,1,1,1});
  if(menu==Home){
   sprite({36,8,std::min(490.f,w-340),56},"title_game0");
   text(40,66,"COMEBACK EDITION",1.85f,{1.0f,0.82f,0.28f,0.95f});
  }else if(menu==ChooseMap){
   sprite({104,12,std::min(510.f,w-380),66},"title_game0");
  }else if(menu==Garage){
   if(garage_from_game){
    text(36,26,"CAR PAINT WORKSHOP",3.6f,{1,1,1,1});
    rect({w-412,120,384,370},{.04f,.04f,.06f,.88f});
    rect({w-412,120,384,2},{1,1,1,.25f});
    text(w-394,136,"COLOR",2.8f,{1,1,1,1});
    if(original::playable_cars[active_cm].paintable){
     Rect spec_r{w-396,178,352,236};
     Rect gray_r{w-396,424,352,46};
     spectrum_rect(spec_r,false);
     spectrum_rect(gray_r,true);
     if(!picker_is_gray){
      float cx=spec_r.x+picker_u*spec_r.w,cy=spec_r.y+picker_v*spec_r.h;
      circle(cx,cy,9.f,{0,0,0,0.9f},6.5f);
      circle(cx,cy,7.f,{1,1,1,1.f},4.5f);
     }else{
      float cx=gray_r.x+picker_gray*gray_r.w,cy=gray_r.y+gray_r.h*0.5f;
      circle(cx,cy,9.f,{0,0,0,0.9f},6.5f);
      circle(cx,cy,7.f,{1,1,1,1.f},4.5f);
     }
    }else{
     text(w-392,270,"SPECIAL LIVERY CAR",2.3f,{.85f,.85f,.9f,1});
    }
   }else{
    text(104,26,"GARAGE",3.8f,{1,1,1,1});
    char cbuf[96];
    int kmh_est=int(std::round(original::maxSpeed*original::playable_cars[active_cm].top_mult*7.2f));
    std::snprintf(cbuf,sizeof(cbuf),"%d/%d  %s  (%d KM/H)",active_cm+1,original::playable_car_count,original::playable_cars[active_cm].name,kmh_est);
    rect({28,504,460,40},{.04f,.04f,.06f,.72f});
    text(44,512,cbuf,2.4f,{1,1,1,1});
    rect({0,548,w,152},{.04f,.04f,.06f,.86f});
    rect({0,548,w,2},{1,1,1,.22f});
   }
  }else{
   std::string title=menu==Pause?"PAUSED":menu==Settings?"SETTINGS":"MULTIPLAYER";
   text(menu==Pause?36.f:104.f,26,title,3.8f,{1,1,1,1});
   if(menu==Settings){text(w/2-280,142,"CONTROLS",2.6f,white);}
   if(menu==Lan){
    text(w/2-310,126,network.status(),2.6f,{.85f,.93f,1,1});
    if(network.mode()==Network::Mode::Host||network.mode()==Network::Mode::Client){
     for(int i=0;i<max_players;i++){
      bool active=sim.cars[i].active;
      rect({w/2-310,178.f+i*58.f,620,48},active?std::array<float,4>{.12f,.22f,.19f,.9f}:std::array<float,4>{.09f,.11f,.13f,.9f});
      std::string label="EMPTY SLOT";
      if(active){
       int pcm=clamp(int(sim.cars[i].car_model),0,original::playable_car_count-1);
       label=(i==own?"PLAYER "+std::to_string(i+1)+" - YOU":"PLAYER "+std::to_string(i+1))+" ("+original::playable_cars[pcm].name+")";
      }
      text(w/2-292,190.f+i*58.f,label,2.2f,active?white:std::array<float,4>{.5f,.55f,.6f,1});
     }
     text(w/2-300,432,"SAME WIFI - UP TO 4 PLAYERS",2.2f,{.8f,.86f,.94f,1});
    }else{
     const auto& rooms=network.discovered_rooms();
     text(w/2-310,168,"NEARBY LAN GAMES (SAME WIFI):",2.15f,{1.0f,0.84f,0.28f,1});
     if(rooms.empty()){
      rect({w/2-310,205.f,620,110},{.07f,.09f,.12f,.82f});
      text(w/2-285,232,"SCANNING SAME WIFI FOR GAMES...",2.3f,white);
      text(w/2-285,268,"TAP HOST ON ONE DEVICE TO APPEAR HERE",1.85f,{.72f,.78f,.86f,1});
     }else{
      int show=std::min<int>(int(rooms.size()),4);
      for(int i=0;i<show;i++){
       const auto& rm=rooms[i];
       rect({w/2-310,205.f+i*58.f,475,46},{.10f,.16f,.22f,.90f});
       std::string car_nm=original::playable_cars[clamp(int(rm.host_car_model),0,original::playable_car_count-1)].name;
       std::string info=rm.ip+"  "+std::to_string(rm.players)+"/"+std::to_string(rm.max_players_count)+"  "+car_nm+(rm.started?" [LIVE]":"");
       text(w/2-296,217.f+i*58.f,info,1.95f,{1,1,1,1});
      }
     }
     text(w/2-300,442,"TAP JOIN ON ANY DEVICE OR USE MANUAL IP",1.95f,{.78f,.84f,.92f,1});
    }
   }
  }
  for(const auto&b:buttons(false)){
   if(b.action>=70&&b.action<=74){
    int slot=b.action-70;
    int cidx=(garage_scroll+slot)%original::playable_car_count;
    bool sel=(cidx==active_cm);
    if(sel){
     rect(b.rect,{1.f,1.f,1.f,0.14f});
     rect({b.rect.x,b.rect.y+b.rect.h-4.f,b.rect.w,4.f},{1.f,0.78f,0.16f,1.f});
    }
    Rect icon_r{b.rect.x+10.f,b.rect.y+8.f,b.rect.w-20.f,b.rect.h-32.f};
    car_icon_sprite(icon_r,cidx,{1,1,1,sel?1.f:0.86f});
    std::string nm=original::playable_cars[cidx].name;
    float sz=1.55f,tw=0;for(unsigned char ch:nm)if(ch>=32&&ch<=126)tw+=font_advance[ch-32]*sz*.25f;
    text(b.rect.x+(b.rect.w-tw)*0.5f,b.rect.y+b.rect.h-24.f,nm,sz,sel?std::array<float,4>{1,1,1,1}:std::array<float,4>{.75f,.78f,.84f,.9f});
   }else if(b.action==80||b.action==81){
   }else{
    bool selected=(menu==ChooseMap&&b.action==30+selected_zone)||((menu==Settings||menu==Pause)&&b.action==19+control_mode)||(b.action==60&&night)||(b.action==61&&mission);
    menu_button(b,selected);
   }
  }
 }
 if(modal&&!chat_open){rect({0,0,w,720},{0,0,0,.72f});rect({w/2-210,115,420,555},{.035f,.07f,.11f,1});text(w/2-180,137,"SAME WIFI - HOST IPV4",2.5f,{.7f,.9f,1,1});text(w/2-180,169,"TAP ADDRESS TO CLEAR",1.7f,{.6f,.7f,.8f,1});text(w/2-180,205,ip,3,{1,1,1,1});for(const auto&b:buttons(true)){rect(b.rect,{.1f,.22f,.32f,1});float size=b.text.size()>5?2.f:3;text(b.rect.x+(b.rect.w-b.text.size()*size*6)/2,b.rect.y+23,b.text,size,{1,1,1,1});}}
 if(chat_open){
  float px=w*0.5f-410.f;
  rect({0,0,w,720},{0,0,0,.62f});
  rect({px,86,820,624},{.05f,.07f,.10f,.95f});
  rect({px,86,820,3},{1.0f,0.78f,0.16f,.95f});
  text(px+20,98,"MULTIPLAYER CHAT",2.6f,{1,1,1,1});
  rect({px+16,144,788,198},{.03f,.04f,.06f,.90f});
  const auto& msgs=network.chat_messages();
  if(msgs.empty()){
   text(px+30,224,"NO MESSAGES YET - TAP QUICK CHAT OR TYPE BELOW",1.9f,{.60f,.66f,.74f,1});
  }else{
   int show=std::min<int>(int(msgs.size()),6);
   for(int k=0;k<show;k++){
    const auto& m=msgs[msgs.size()-show+k];
    std::string ln="P"+std::to_string(m.sender_id+1)+": "+m.text;
    text(px+28,154.f+float(k)*30.f,ln,2.05f,m.sender_id==own?std::array<float,4>{1.0f,0.88f,0.38f,1}:std::array<float,4>{0.92f,0.96f,1.0f,1});
   }
  }
  rect({px+16,408,788,46},{.09f,.12f,.16f,1});
  std::string draft_disp=chat_draft.empty()?"TYPE MESSAGE...":(chat_draft+"_");
  text(px+28,420,draft_disp,2.15f,chat_draft.empty()?std::array<float,4>{.55f,.60f,.68f,1}:std::array<float,4>{1,1,1,1});
  for(const auto&b:buttons(false)){
   bool is_send=(b.action==158),is_close=(b.action==159),is_quick=(b.action>=120&&b.action<=125);
   auto bg=is_send?std::array<float,4>{.14f,.54f,.28f,1}:is_close?std::array<float,4>{.55f,.16f,.16f,1}:is_quick?std::array<float,4>{.16f,.24f,.34f,1}:std::array<float,4>{.14f,.18f,.24f,1};
   rect(b.rect,bg);
   float sz=is_quick?1.55f:(b.text.size()>1?2.0f:2.4f);
   float tw=0;for(unsigned char ch:b.text)if(ch>=32&&ch<=126)tw+=font_advance[ch-32]*sz*.25f;
   text(b.rect.x+(b.rect.w-tw)*0.5f,b.rect.y+b.rect.h*0.5f-sz*3.6f,b.text,sz,{1,1,1,1});
  }
 }
 if(loading_timer>0.f){
  loading_timer=std::max(0.f,loading_timer-dt);
  float a=clamp(loading_timer/0.30f,0.f,1.f);
  rect({0,0,w,720},{0.88f,0.89f,0.91f,0.90f*a});
  text(w*0.70f,510.f,"LOADING...",4.0f,{0.04f,0.04f,0.05f,a});
 }
 ui_flush();glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);
}
}
