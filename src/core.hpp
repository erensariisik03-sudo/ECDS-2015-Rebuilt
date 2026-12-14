#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include "original_control.hpp"

namespace extreme {
constexpr float pi=3.14159265359f;
template<class T> T clamp(T v,T lo,T hi){return std::max(lo,std::min(hi,v));}
struct Vec3 {
 float x=0,y=0,z=0;
 Vec3 operator+(Vec3 b)const{return{x+b.x,y+b.y,z+b.z};}
 Vec3 operator-(Vec3 b)const{return{x-b.x,y-b.y,z-b.z};}
 Vec3 operator-()const{return{-x,-y,-z};}
 Vec3 operator*(float a)const{return{x*a,y*a,z*a};}
 Vec3 operator/(float a)const{return *this*(1/a);}
 Vec3& operator+=(Vec3 b){x+=b.x;y+=b.y;z+=b.z;return *this;}
};
inline float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec3 cross(Vec3 a,Vec3 b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float length(Vec3 a){return std::sqrt(dot(a,a));}
inline Vec3 normalized(Vec3 a){return a/std::max(length(a),.000001f);}
inline Vec3 lerp(Vec3 a,Vec3 b,float t){return a+(b-a)*t;}
inline Vec3 forward(float yaw){return{std::sin(yaw),0,-std::cos(yaw)};}
inline float angle_wrap(float a){return std::remainder(a,2*pi);}
inline bool finite(Vec3 a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
struct Quat {float x=0,y=0,z=0,w=1;};
inline Quat normalize(Quat q){float l=std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);return l>1e-6f?Quat{q.x/l,q.y/l,q.z/l,q.w/l}:Quat{0,0,0,1};}
inline Quat mul_quat(Quat a,Quat b){return normalize({a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z});}
inline Quat slerp(Quat a,Quat b,float t){
 float d=a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w;
 if(d<0){b={-b.x,-b.y,-b.z,-b.w};d=-d;}
 if(d>.9995f)return normalize({a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t,a.w+(b.w-a.w)*t});
 float theta=std::acos(clamp(d,-1.f,1.f)),s=std::sin(theta);
 float wa=std::sin((1-t)*theta)/s,wb=std::sin(t*theta)/s;
 return normalize({a.x*wa+b.x*wb,a.y*wa+b.y*wb,a.z*wa+b.z*wb,a.w*wa+b.w*wb});
}
inline Vec3 rotate_vec(Quat q,Vec3 v){
 Vec3 u{q.x,q.y,q.z};
 Vec3 t=cross(u,v)*2.f;
 return v+t*q.w+cross(u,t);
}
inline Quat from_yaw_pitch(float yaw,float pitch=0){
 float cy=std::cos(-yaw*.5f),sy=std::sin(-yaw*.5f);
 float cp=std::cos(pitch*.5f),sp=std::sin(pitch*.5f);
 return normalize({cy*sp,sy*cp,-sy*sp,cy*cp});
}
inline Quat from_yaw_pitch_roll(float yaw,float pitch,float roll){
 Quat yp=from_yaw_pitch(yaw,pitch);
 Quat rq{0,0,std::sin(roll*.5f),std::cos(roll*.5f)};
 return mul_quat(yp,rq);
}
struct Mat4 {
 std::array<float,16> v{};
 static Mat4 identity();static Mat4 translation(Vec3);static Mat4 scale(Vec3);
 static Mat4 rotation(Quat);static Mat4 rotation_y(float);static Mat4 rotation_x(float);
 static Mat4 rotation_axis(Vec3 axis,float angle);
 static Mat4 perspective(float fov,float aspect,float near_,float far_);
 static Mat4 ortho(float l,float r,float b,float t,float near_,float far_);
 static Mat4 look_at(Vec3 eye,Vec3 target,Vec3 up={0,1,0});
 Mat4 operator*(const Mat4&)const;
};
struct Vertex {float x,y,z,nx,ny,nz,u,v;};
struct Material {std::string name,texture;std::array<float,4> color,uv;float cutoff;};
struct Mesh {uint32_t part=0,material=0;bool is_turntable=false;Vec3 center,pivot;float radius=0;std::vector<Vertex> vertices;std::vector<uint32_t> indices;};
struct Triangle {Vec3 a,b,c;};
using ReadFile=std::function<std::vector<uint8_t>(const std::string&)>;
struct StreetLamp {
 Vec3 bulb_pos{};
 uint32_t mesh_index=0;
};
struct CollectibleCar {Vec3 pos{};int car_model=7;int group=0;int extra_model=-1;uint32_t mesh_index=0xffffffffu;};
struct StuntRampBox {Vec3 lo{},hi{};};
struct Scene {
 std::vector<Material> materials;std::vector<Mesh> meshes;std::vector<Triangle> collision;
 std::vector<std::vector<Vec3>> routes;Vec3 spawn;float spawn_yaw=0;
 std::vector<StreetLamp> street_lamps;
 std::vector<CollectibleCar> collectible_cars;
 std::vector<StuntRampBox> stunt_ramps;
 static Scene load(const std::vector<uint8_t>&);
};
class CollisionWorld {
 const Scene* scene_;std::unordered_map<uint64_t,std::vector<uint32_t>> cells_;
 static uint64_t key(int x,int z){return(uint64_t(uint32_t(x))<<32)|uint32_t(z);}
 public:
 explicit CollisionWorld(const Scene&);
 float ground_height(Vec3 p)const;
 bool resolve_walls(Vec3& p,float radius=.8f)const;
};
struct DamageHit {Vec3 point,displacement;uint32_t seed=0;};
struct ImpactBurst {Vec3 pos{},normal{};float intensity=0;uint32_t seq=0;};
struct BreakableProp {
 uint32_t mesh_index=0;
 Vec3 origin{},pos{},vel{},axis{1,0,0};
 float angle=0,ang_vel=0;
 float hit_radius=1.5f;
 float height=2.5f,min_y=0.f,max_y=0.f;
 float broken_timer=0,alpha=1.f;
 bool broken=false,hidden=false,heavy=false;
};
struct Controls {float throttle=0,steer=0;bool handbrake=false,reset=false;float brake=0;bool direct_steer=false,left=false,right=false,abs=true,tc=true,esp=true;uint8_t paint=0;uint8_t tune=0;uint8_t car_model=0;};
struct Car {
 Quat rotation;Vec3 velocity,angular;std::array<float,4> suspension{};std::array<bool,4> grounded{};std::array<DamageHit,16> dents{};uint32_t dent_count=0,damage_version=0,reset_version=0;float damage_scale=1;bool repairing=false;
 ImpactBurst last_burst{};
 Vec3 position;float yaw=0,speed=0,vertical_speed=0,distance=0,odometer=0,steering=0;
 original::InputState original_input;original::EngineState engine;int gear=0;float steer_left=0,steer_right=0,yaw_rate=0,gas=0,brake=0,hand=0;
 float wheel_spin=0,slip_angle=0,free_rev_hold=0;
 float drift_audio=0,impact_audio=0,npc_horn=0;
 bool garage_trigger=false;float garage_cooldown=0;
 float stun_timer=0;Vec3 knock_vel{};float knock_yaw=0;float knock_pitch=0,knock_roll=0,knock_pitch_vel=0,knock_roll_vel=0,npc_accel_pitch=0;float stuck_timer=0;
 float smooth_steer=0,smooth_gas=0,smooth_brake=0,smooth_hand=0;
 Vec3 prev_position;Quat prev_rotation;float prev_yaw=0,prev_distance=0,prev_steer_left=0,prev_steer_right=0;std::array<float,4> prev_suspension{};
 bool active=false;uint32_t checkpoint=0,score=0;uint32_t route=0,node=0;int direction=1;uint8_t paint=0;uint8_t tune=0;uint8_t car_model=0;
 void snapshot_pose(){prev_position=position;prev_rotation=rotation;prev_yaw=yaw;prev_distance=distance;prev_steer_left=steer_left;prev_steer_right=steer_right;prev_suspension=suspension;}
};
class VehiclePhysics;
constexpr int max_players=4,npc_count=14,max_cars=max_players+npc_count;
struct PaintShopBay {
 Vec3 gate_pos;
 float gate_yaw;
 Vec3 inside_dir;
};
// Exact 4 in-world AUTO PAINT SHOP (Workshop_Gate) bays extracted from original level4 & level8.
inline constexpr std::array<PaintShopBay,4> paint_shop_bays={{
 // garage_gate.bin front ("NO PARKING") faces local (0,0,-1); gate_yaw orients it strictly OUTWARD (-inside_dir).
 {Vec3{ 1045.08f,  0.24f,  678.20f},  1.5707963f, Vec3{ 1.f, 0.f,  0.f}}, // Airport Paint Shop (outward -X)
 {Vec3{  -59.61f, 24.43f,  664.15f}, -1.5707963f, Vec3{-1.f, 0.f,  0.f}}, // Forest Paint Shop (outward +X)
 {Vec3{ -325.44f,  0.50f,  167.86f}, -1.5707963f, Vec3{-1.f, 0.f,  0.f}}, // City Paint Shop 1 (outward +X)
 {Vec3{  163.50f,  0.53f,  -62.56f},  3.1415926f, Vec3{ 0.f, 0.f, -1.f}}, // City Paint Shop 2 (outward +Z)
}};
class Simulation {
 const Scene* scene_;std::unique_ptr<VehiclePhysics> physics_;
 std::vector<std::vector<Vec3>> traffic_routes_;
 void control_car(int,Controls,float);
 void build_traffic_routes();
 void build_breakable_props();
 void update_breakable_props(float dt);
 void place_npc_on_route(int id,uint32_t route_idx,uint32_t node_idx);
 void populate_traffic_near(Vec3 center);
 void recycle_traffic();
 void rebuild_checkpoints_for_zone(int zone);
 public:
 CollisionWorld world;std::array<Car,max_cars> cars{};std::vector<Vec3> checkpoints;
 std::vector<BreakableProp> props;
 std::unordered_map<uint32_t,size_t> prop_by_mesh;
 std::array<float,4> paint_shop_open{};
 int active_paint_shop=-1;
 bool paint_shop_door_sound=false;
 std::vector<uint8_t> collected_minis;
 std::array<uint8_t,4> collected_by_group{};
 uint32_t collected_total=0;
 float collect_popup_timer=0.f;
 int collect_popup_car_model=7,collect_popup_group=0,collect_popup_count=0,collect_popup_max=10;
 bool collect_sound=false;
 bool is_collectible_mesh_collected(uint32_t mesh_idx)const;
 float elapsed=0,mission_time=180;uint32_t mission_number=1;
 explicit Simulation(const Scene&);
 ~Simulation();
 void repair_car(int id);
 const Scene& scene()const{return *scene_;}
 void reset_car(int id);
 void restart_mission();
 void upright_car(int id);
 void exit_paint_shop(int id);
 void move_to_zone(int id,int zone);
 void step_car(int id,Controls input,float dt);
 void tick(const std::array<Controls,max_players>& inputs,float dt);
 void tick_local_mp(int local_id,Controls local_input,float dt,bool recycle_npcs);
 void teleport_car(int id);
 void predict(int id,Controls input,float dt);
 Controls npc_input(int id);
};
}
