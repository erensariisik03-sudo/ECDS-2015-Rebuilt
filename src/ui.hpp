#pragma once
#include "core.hpp"
#include <map>
#include <utility>
namespace extreme {
struct Rect {float x=0,y=0,w=0,h=0;bool contains(float px,float py)const{return px>=x&&px<=x+w&&py>=y&&py<=y+h;}};
struct Button {
 Rect rect;std::string text;int action=0;bool round=false;Rect hit;
 Button(Rect r,std::string t,int a,bool circular=false,Rect touch={}):rect(r),text(std::move(t)),action(a),round(circular),hit(touch){}
 bool contains(float x,float y)const{
  if(hit.w>0)return hit.contains(x,y);
  if(!round)return rect.contains(x,y);
  float dx=(x-rect.x-rect.w/2)/(rect.w/2),dy=(y-rect.y-rect.h/2)/(rect.h/2);return dx*dx+dy*dy<=1;
 }
};
struct UiViewport {
 float scale=1,x=0,y=0,width=1280;
 void resize(int w,int h,int left=0,int top=0,int right=0,int bottom=0){
  int usable_w=std::max(1,w-left-right),usable_h=std::max(1,h-top-bottom);
  scale=float(usable_h)/720;x=float(left);y=float(top);width=usable_w/scale;
 }
 std::array<float,2> point(float px,float py)const{return{(px-x)/scale,(py-y)/scale};}
};
// Existing screen IDs retained for pause/settings; launch now opens Home.
enum Screen {Driving=0,Pause=1,Settings=2,Home=3,ChooseMap=4,Lan=5,Garage=6};
struct UiState {
 int menu=Home,camera_mode=0,control_mode=0,selected_zone=2,paint=0,settings_return=Home,tune=0,car_model=0;
 int garage_scroll=0,workshop_cam=0;
 bool abs=true,tc=true,esp=true,traffic=true,playing=false,music=true,night=false,mission=false,garage_from_game=false,headlights=false;
 bool use_custom_paint=false;
 std::array<float,3> custom_paint_rgb{0.545f,0.545f,0.545f};
 float picker_u=0.5f,picker_v=0.5f,picker_gray=0.5f;
 bool picker_is_gray=false;
 int network_role=0,lan_room_count=0;
 bool chat_open=false,chat_unread=false;
 std::string chat_draft;
 float garage_orbit=0,garage_door=1.f,loading_timer=0.f;
 float wheel_angle=0;std::array<bool,192> pressed{};
};
// Helper: sample RGB from the authentic ECDS 2D rainbow spectrum (u=hue 0..1, v=0 white -> 0.5 vivid -> 1.0 black).
inline std::array<float,3> sample_paint_spectrum(float u,float v){
 u=clamp(u,0.f,1.f);v=clamp(v,0.f,1.f);
 float h=u*6.f;
 int sector=int(std::floor(h))%6;
 float f=h-std::floor(h);
 float r=0,g=0,b=0;
 switch(sector){
  case 0: r=1;g=f;b=0;break;
  case 1: r=1-f;g=1;b=0;break;
  case 2: r=0;g=1;b=f;break;
  case 3: r=0;g=1-f;b=1;break;
  case 4: r=f;g=0;b=1;break;
  default: r=1;g=0;b=1-f;break;
 }
 if(v<0.5f){
  float t=v*2.f; // 0=white, 1=vivid
  r=1.f+(r-1.f)*t;g=1.f+(g-1.f)*t;b=1.f+(b-1.f)*t;
 }else{
  float t=1.f-(v-0.5f)*2.f; // 1=vivid, 0=black
  r*=t;g*=t;b*=t;
 }
 return{clamp(r,0.f,1.f),clamp(g,0.f,1.f),clamp(b,0.f,1.f)};
}
std::vector<Button> ui_buttons(const UiState&,float width,bool modal=false);
class TouchInput {
 struct Pointer {int action=0;float x=0,y=0,cx=0,cy=0;};
 std::map<int,Pointer> pointers_;int wheel_id_=-1;
 public:
 original::SteeringWheel wheel;
 int down(int id,float x,float y,const std::vector<Button>& buttons);
 void move(int id,float x,float y);void up(int id);void clear();
 bool held(int action)const;
 std::array<bool,192> pressed()const;
 Controls controls(const UiState&,float tilt=0)const;
};
}
