#pragma once
#include "core.hpp"
#include "network.hpp"
#include "ui.hpp"
#include "car_catalog.hpp"
#include "car_camera_catalog.hpp"
#include <GLES3/gl3.h>
#include <map>

namespace extreme {
class Renderer : public UiState {
 struct GpuMesh {GLuint vao=0,vbo=0,ibo=0;GLsizei count=0;};
 struct MatCache {
  GLuint tex=0;
  GLuint terrain_tex[4]{};
  int8_t terrain_idx=-1;
  bool is_flare=false;
  float building_mode=0.f;
  bool is_npc_glass=false;
  bool is_npc_body=false;
  bool is_body_mat=false;
 };
 struct UniformLocs {
  GLint mvp=-1,model=-1,color=-1,uv=-1,eye=-1,cutoff=-1,unlit=-1,texture=-1;
  GLint sky=-1,paint=-1,terrain=-1,building=-1,night=-1;
  GLint head_pos=-1,head_dir=-1,head_on=-1,lamp_count=-1,lamp_pos=-1;
  GLint light_vp=-1,shadow_on=-1,shadow_map=-1,sky_cube=-1,paint_cube=-1;
  GLint layer[4]{-1,-1,-1,-1};
  GLint light_mvp=-1;
  GLint ui_font=-1,ui_icons=-1,ui_car_icons=-1,ui_picker=-1,ui_screen=-1;
 };
 struct UiVertex {float x,y,r,g,b,a;float u=511.5f/512,v=.5f/512,icon=0;};
 struct SkidSeg {Vec3 p0,p1,right;float alpha=0;};
 struct DebrisParticle {
  Vec3 pos{},vel{},axis{1,0,0};
  float angle=0,ang_vel=0,size=0.08f,life=0,max_life=1.f;
  std::array<float,4> color{1,1,1,1};
  bool spark=false;
 };
 const Scene* scene_=nullptr;
 GLuint program_=0,shadow_program_=0,ui_program_=0,ui_vao_=0,ui_vbo_=0,white_=0,font_=0,sky_=0,sky_night_=0,paint_=0,icons_=0,car_icons_=0,color_picker_tex_=0,flare_tex_=0,shadow_blob_tex_=0;
 GLuint shadow_fbo_=0,shadow_tex_=0;
 GLuint skid_vao_=0,skid_vbo_=0;
 UniformLocs loc_{};
 float cur_terrain_=-1.f,cur_paint_=-1.f,cur_building_=-1.f,cur_unlit_=-1.f;
 GLuint cur_tex0_=0;
 Scene lobby_,garage_,garage_gate_;
 struct CarMetrics {
  float head_x=0.66f,head_y=0.56f,head_z=-1.96f;
  float tail_x=0.64f,tail_y=0.68f,tail_z=1.94f;
  float half_w=1.05f,half_l=2.35f;
  float lo_y=0.20f,hi_y=1.35f,lo_z=-2.15f,hi_z=2.15f;
 };
 struct CarAsset {
  Scene scene;
  std::vector<GpuMesh> meshes;
  std::vector<MatCache> mat_cache;
  CarMetrics metrics{};
 };
 std::map<int,CarAsset> car_cache_;
 std::vector<MatCache> world_mat_cache_,lobby_mat_cache_,garage_mat_cache_,garage_gate_mat_cache_;
 std::array<std::vector<MatCache>,original::npc_car_count> npc_mat_cache_;
 std::array<std::vector<MatCache>,3> mini_mat_cache_;
 std::vector<uint32_t> world_opaque_,world_trans_,world_shadow_casters_;
 static CarMetrics compute_car_metrics(const Scene& sc);
 CarMetrics default_car_metrics_{};
 std::array<CarMetrics,original::npc_car_count> npc_metrics_{};
 std::array<Scene,original::npc_car_count> npc_cars_;
 std::vector<GpuMesh> lobby_meshes_,garage_meshes_,garage_gate_meshes_;
 std::array<std::vector<GpuMesh>,original::npc_car_count> npc_car_meshes_;
 std::array<Scene,3> mini_cars_;
 std::array<std::vector<GpuMesh>,3> mini_car_meshes_;
 std::vector<GpuMesh> meshes_;
 std::array<std::vector<GpuMesh>,max_cars> deformed_;
 std::array<uint32_t,max_cars> dent_versions_{};
 std::array<int,max_cars> deformed_model_{};
 std::map<std::string,GLuint> textures_;GpuMesh cube_,quad_,steering_wheel_mesh_,steering_marker_mesh_;
 std::array<SkidSeg,512> skids_{};size_t skid_head_=0;
 std::array<Vec3,2> last_rear_pos_{};std::array<bool,2> last_rear_valid_{};
 std::array<DebrisParticle,128> debris_{};size_t debris_head_=0;
 std::array<uint32_t,max_cars> last_burst_seq_{};
 std::vector<UiVertex> ui_;Vec3 camera_,camera_last_,camera_velocity_;float camera_yaw_=0,camera_height_=0;bool camera_ready_=false;uint32_t last_reset_version_=0;std::array<Car,max_cars> displayed_{};
 Mat4 vp_,light_vp_;Vec3 eye_;int width_=1280,height_=720;float scale_=1;ReadFile read_;
 GpuMesh upload(const std::vector<Vertex>&,const std::vector<uint32_t>&);
 std::vector<MatCache> build_mat_cache(const Scene&);
 void load_texture(const std::string& path);
 void ensure_playable_car(int cm);
 void set_shader_flags(float terrain,float paint_on,float building);
 void draw_mesh(const GpuMesh&,const Mat4&,GLuint,std::array<float,4>,std::array<float,4>,float,bool=false);
 void draw_shadow_mesh(const GpuMesh&,const Mat4&);
 void draw_billboard(Vec3 world_pos,float size,GLuint tex,std::array<float,4> color);
 void spawn_debris_burst(Vec3 pos,Vec3 normal,float intensity,std::array<float,3> body_col,uint32_t seed);
 void sprite(Rect,const std::string&,float rotation=0,std::array<float,4> color={1,1,1,1});
 void sprite_fill(Rect,const std::string&,float fill_x,std::array<float,4> color={1,1,1,1});
 void car_icon_sprite(Rect,int car_idx,std::array<float,4> color={1,1,1,1});
 void spectrum_rect(Rect,bool grayscale);
 void menu_button(const Button&,bool selected=false);
 void circle(float,float,float,std::array<float,4>,float inner=0);
 void line(float,float,float,float,float,std::array<float,4>);
 void rect(Rect,std::array<float,4>);void text(float,float,const std::string&,float,std::array<float,4>);
 void ui_flush();void cube(Vec3,Vec3,std::array<float,4>);
 public:
 UiViewport viewport;
 void initialize(const Scene&,ReadFile);
 void shutdown();void resize(int w,int h,int left=0,int top=0,int right=0,int bottom=0){width_=w;height_=h;viewport.resize(w,h,left,top,right,bottom);scale_=viewport.scale;}
 std::vector<Button> buttons(bool modal)const;
 void render(const Simulation&,const Network&,float dt,bool modal,const std::string& ip,uint32_t best,float fps,float alpha=1.f);
 float ui_scale()const{return scale_;}
};
}
