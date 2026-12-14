#include "ui.hpp"
#include "event_pump.hpp"
#include <iostream>
#include <fstream>
#include <stdexcept>
using namespace extreme;
static int checks=0;
static void check(bool ok,const char*msg){if(!ok)throw std::runtime_error(msg);checks++;}
static Button button(const UiState&s,float w,int action){for(auto&b:ui_buttons(s,w))if(b.action==action)return b;throw std::runtime_error("Button missing");}
static void press(TouchInput&touch,const UiState&s,float width,int action,int pointer){auto r=button(s,width,action).rect;touch.down(pointer,r.x+r.w/2,r.y+r.h/2,ui_buttons(s,width));}
int main(int argc,char**argv){try{
 check(argc>1,"World file supplied");std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t>b((std::istreambuf_iterator<char>(f)),{});auto scene=Scene::load(b);
 UiState ui;check(ui.menu==Home,"App opens its home lobby");check(button(ui,1280,41).text=="GARAGE"&&button(ui,1280,42).text=="MULTIPLAYER","Home exposes garage and multiplayer");
 ui.menu=Driving;TouchInput touch;UiViewport view;
 for(auto dims:{std::pair<int,int>{1536,709},{1280,720},{2400,1080},{2340,1080}}){
  view.resize(dims.first,dims.second);auto gas=button(ui,view.width,13).rect;float x=(gas.x+gas.w/2)*view.scale+view.x,y=(gas.y+gas.h/2)*view.scale+view.y;auto pos=view.point(x,y);
  check(touch.down(7,pos[0],pos[1],ui_buttons(ui,view.width))==0,"Pedal down stays a held input");check(touch.controls(ui).throttle==1,"Actual screen size maps to gas");touch.up(7);check(touch.controls(ui).throttle==0,"Pedal up releases gas");
 }
 view.resize(2400,1080,80,20,40,40);auto point=view.point(view.x+120*view.scale,view.y+500*view.scale);check(std::abs(point[0]-120)<.001&&std::abs(point[1]-500)<.001,"Inset viewport input inverse matches drawing");
 view.resize(1536,709);float width=view.width;
 press(touch,ui,width,13,0);press(touch,ui,width,10,8);auto c=touch.controls(ui);check(c.throttle==1&&c.left,"Gas and steering accept independent pointer IDs including zero");touch.up(8);c=touch.controls(ui);check(c.throttle==1&&!c.left,"Releasing steering keeps gas held");
 touch.move(0,200,250);check(touch.controls(ui).throttle==1,"Pedal capture survives finger sliding outside widget");touch.up(0);check(!touch.held(13),"Captured pointer can release outside widget");
 press(touch,ui,width,13,1);press(touch,ui,width,12,2);check(touch.controls(ui).throttle==1&&touch.controls(ui).brake==1,"Simultaneous gas and brake do not cancel each other");touch.clear();check(!touch.held(12)&&!touch.held(13),"Focus loss/cancel releases every pointer");
 auto r=button(ui,width,10).rect;touch.down(11,r.x,r.y,ui_buttons(ui,width));check(!touch.held(10),"Transparent circular button corners do not steer");touch.clear();
 auto abs=button(ui,width,23).rect;int action=touch.down(0,abs.x+abs.w+40,abs.y+25,ui_buttons(ui,width));check(action==23,"ABS state text is inside touch target");touch.clear();
 ui.control_mode=1;r=button(ui,width,26).rect;float cx=r.x+r.w/2,cy=r.y+r.h/2;touch.down(2,cx,cy-100,ui_buttons(ui,width));press(touch,ui,width,13,3);touch.move(2,cx+100,cy);c=touch.controls(ui);check(c.throttle==1&&c.direct_steer&&c.steer>.6f,"Wheel gesture plus gas works with separate fingers");touch.up(2);touch.wheel.update(.2f);check(std::abs(touch.controls(ui).steer)<.001f&&touch.controls(ui).throttle==1,"Wheel recentres without releasing gas");touch.clear();ui.control_mode=0;
 press(touch,ui,width,13,1);ui.menu=Pause;check(touch.controls(ui).throttle==0,"Menus cannot drive car");touch.clear();ui.menu=Driving;
 // Real regression: sensor FD remains ready unless dispatch drains it.
 Simulation sim(scene);for(int i=max_players;i<max_cars;i++)sim.cars[i].active=false;Vec3 start=sim.cars[0].position;bool input_pending=true;int sensor_reads=0;
 for(int frame=0;frame<150;frame++){
  bool sensor_ready=true;
  int events=pump_events([&](bool){return sensor_ready?3:input_pending?2:-3;},[&](int id){if(id==3){sensor_ready=false;sensor_reads++;}else{press(touch,ui,width,13,0);input_pending=false;}},[]{return false;});
  check(events<=2,"Sensor and motion queue drains before frame update");
  sim.step_car(0,touch.controls(ui),.02f);
 }
 check(sensor_reads==150,"All recurring sensor events serviced");check(sim.cars[0].gas>.99f&&sim.cars[0].speed>2&&length(sim.cars[0].position-start)>2,"Sensor + real gas coordinates advance actual city car");
 int flooded=0;int events=pump_events([](bool){return 3;},[&](int){flooded++;},[]{return false;});check(events==64&&flooded==64,"Continuous event flood yields to simulation after bounded batch");
 // 0.14.0 UI checks: authentic pre-game Garage (5-car thumbnail strip, no paint/tune) & Car Paint Workshop (2D spectrum + grayscale bar, no Stock/Performance/Extreme tiers).
 {
  UiState g;g.menu=Garage;g.garage_from_game=false;g.car_model=0;
  int slot_cnt=0;bool has_picker=false,has_tune=false;
  for(const auto&b:ui_buttons(g,1280)){
   if(b.action>=70&&b.action<=74)slot_cnt++;
   if(b.action==80||b.action==81)has_picker=true;
   if(b.action==62)has_tune=true;
  }
  check(slot_cnt==5,"0.14.0 pre-game Garage exposes 5-car bottom thumbnail carousel");
  check(!has_picker&&!has_tune,"0.14.0 pre-game Garage hides paint picker and removed tune tiers");
  check(button(g,1280,40).text=="DRIVE IT!","0.14.0 pre-game Garage exposes DRIVE IT! tile");
  g.garage_from_game=true;
  bool has_spec=false,has_gray=false,has_cam=false;has_tune=false;
  for(const auto&b:ui_buttons(g,1280)){
   if(b.action==80)has_spec=true;
   if(b.action==81)has_gray=true;
   if(b.action==69)has_cam=true;
   if(b.action==62)has_tune=true;
  }
  check(has_spec&&has_gray&&!has_cam,"0.15.0 Car Paint Workshop exposes 2D color spectrum & grayscale bar without camera button (auto-rotates car)");
  check(!has_tune,"0.14.0 removes Stock/Performance/Extreme tier button completely");
  auto red=sample_paint_spectrum(0.0f,0.5f);
  auto white=sample_paint_spectrum(0.0f,0.0f);
  auto black=sample_paint_spectrum(0.0f,1.0f);
  check(red[0]>0.9f&&red[1]<0.1f&&white[0]>0.95f&&white[1]>0.95f&&black[0]<0.08f,"0.14.0 2D color spectrum sampling works accurately");
  g.car_model=5; // MONSTER TRUCK (paintable=false)
  has_spec=false;for(const auto&b:ui_buttons(g,1280))if(b.action==80||b.action==81)has_spec=true;
  check(!has_spec,"0.14.0 Car Paint Workshop hides color picker for non-paintable MONSTER TRUCK");
  UiState drv;drv.menu=Driving;
  check(button(drv,1280,65).round,"0.13.0 Driving HUD exposes circular Headlights button under ESP");
 }
 std::cout<<"PASS "<<checks<<" UI/event checks: ready sensor regression, phone coordinates, multitouch, capture, wheel, real city acceleration\n";return 0;
 }catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
