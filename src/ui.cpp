#include "ui.hpp"
#include "car_catalog.hpp"
namespace extreme {
std::vector<Button> ui_buttons(const UiState&s,float w,bool modal){
 if(s.chat_open){
  std::vector<Button> b;
  float px=w*0.5f-410.f;
  // Close button top-right of chat box
  b.push_back({{px+728.f,92.f,82.f,44.f},"X",159});
  // 6 one-tap Quick Chat English buttons
  static constexpr const char* kQuick[6]={"HELLO!","RACE?","FOLLOW ME","NICE CAR!","WAIT UP!","GG!"};
  for(int i=0;i<6;i++){
   b.push_back({{px+12.f+i*133.f,354.f,126.f,44.f},kQuick[i],120+i});
  }
  // Compact QWERTY English keyboard (actions 130..155 = 'A'..'Z')
  static constexpr const char* kRows[3]={"QWERTYUIOP","ASDFGHJKL","ZXCVBNM"};
  for(int r=0;r<3;r++){
   std::string row=kRows[r];
   float kw=72.f,gap=6.f;
   float total=row.size()*kw+(row.size()-1)*gap;
   float rx=w*0.5f-total*0.5f;
   float ry=466.f+r*60.f;
   for(size_t c=0;c<row.size();c++){
    int ch=row[c]-'A';
    b.push_back({{rx+c*(kw+gap),ry,kw,52.f},row.substr(c,1),130+ch});
   }
  }
  // Bottom row: SPACE (156), DEL (157), SEND (158)
  b.push_back({{w*0.5f-290.f,646.f,270.f,52.f},"SPACE",156});
  b.push_back({{w*0.5f-8.f,646.f,132.f,52.f},"DEL",157});
  b.push_back({{w*0.5f+136.f,646.f,160.f,52.f},"SEND",158});
  return b;
 }
 if(modal){std::vector<Button>b;float x=w/2-180,y=260;std::string digits="123456789.0";for(int k=0;k<11;k++)b.push_back({{x+(k%3)*120,y+(k/3)*76,110,66},digits.substr(k,1),100+k});b.push_back({{x+240,y+228,110,66},"DEL",111});b.push_back({{w/2-180,586,170,62},"BACK",112});b.push_back({{w/2+10,586,170,62},"JOIN",113});return b;}
 if(s.menu==Home){
  // Authentic ECDS Home: right-side 2x2 dark translucent tiles (DRIVE!, GARAGE, MULTIPLAYER, SETTINGS) + DAY/NIGHT.
  float gx=w-440.f;
  return{
   {{gx,128,200,190},"DRIVE!",40},
   {{gx+216,128,200,190},"GARAGE",41},
   {{gx,334,200,126},"MULTIPLAYER",42},
   {{gx+216,334,200,126},"SETTINGS",17},
   {{gx,476,416,84},s.night?"TIME: NIGHT":"TIME: DAY",60}
  };
 }
 if(s.menu==Garage){
  int cm=clamp(s.car_model,0,original::playable_car_count-1);
  if(!s.garage_from_game){
   // Authentic ECDS Pre-Game Garage:
   // Top-left back arrow, right-side DRIVE IT! square tile, bottom 5-car thumbnail carousel + < / > arrows.
   std::vector<Button> b={
    {{18,14,72,64},"",43},
    {{w-235,168,200,185},"DRIVE IT!",40},
    {{16,560,76,124},"<",64},
    {{w-92,560,76,124},">",63}
   };
   float strip_x=104.f,strip_w=std::max(300.f,w-208.f);
   float slot_w=strip_w/5.f;
   for(int k=0;k<5;k++){
    b.push_back({{strip_x+k*slot_w+6.f,558.f,slot_w-12.f,128.f},"",70+k});
   }
   return b;
  }
  // Authentic ECDS CAR PAINT WORKSHOP:
  std::vector<Button> b={
   {{22,120,96,96},"",40},
   {{22,226,96,96},"",50},
   {{w-412,514,384,92},"APPLY PAINT JOB",40}
  };
  if(original::playable_cars[cm].paintable){
   b.push_back({{w-396,178,352,236},"",80}); // 2D Rainbow Color Spectrum Canvas
   b.push_back({{w-396,424,352,46},"",81});  // Grayscale / Monochrome Bar
  }
  return b;
 }
 if(s.menu==ChooseMap){
  float rx=w-385.f;
  return{
   {{18,14,72,64},"",43},
   {{rx,145,350,104},"FREE MODE",66},
   {{rx,265,350,104},"CHECKPOINT MODE",67},
   {{rx,385,350,104},"TRAFFIC MODE",68},
   {{rx,512,110,62},"CITY",32},
   {{rx+120,512,110,62},"OFFROAD",31},
   {{rx+240,512,110,62},"AIRPORT",30},
   {{rx,590,350,62},s.night?"TIME: NIGHT":"TIME: DAY",60}
  };
 }
 if(s.menu==Lan){
  std::vector<Button> b={
   {{18,14,72,64},"",43},
   {{w/2-310,480,190,72},"HOST",1},
   {{w/2-95,480,190,72},"MANUAL IP",2},
   {{w/2+120,480,190,72},"DISCONNECT",5},
   {{w/2-200,585,400,76},s.network_role==3?"WAITING FOR HOST":"START",46}
  };
  if(s.network_role==0){
   int n=clamp(s.lan_room_count,0,4);
   for(int i=0;i<n;i++){
    b.push_back({{w/2+175,205.f+i*58.f,135,46},"JOIN",85+i});
   }
  }else if(s.network_role==1||s.network_role==3){
   b.push_back({{w/2+215,585,120,76},"CHAT",90});
  }
  return b;
 }
 if(s.menu==Pause){
  float cx=w*0.5f;
  return{
   {{cx-420,160,266,115},s.music?"MUSIC ON":"MUSIC OFF",49},
   {{cx-133,160,266,115},s.night?"NIGHT":"DAY",60},
   {{cx+154,160,266,115},"REPAIR CAR",48},
   {{cx-420,295,266,110},"ARROWS",19},
   {{cx-133,295,266,110},"WHEEL",20},
   {{cx+154,295,266,110},"TILT",21},
   {{cx-420,425,266,84},"MULTIPLAYER",42},
   {{cx-133,425,266,84},s.traffic?"TRAFFIC ON":"TRAFFIC OFF",45},
   {{cx+154,425,266,84},"SETTINGS",17},
   {{cx-420,540,405,86},"BACK TO MENU",43},
   {{cx+15,540,405,86},"CONTINUE",18}
  };
 }
 if(s.menu==Settings)return{{{18,14,72,64},"",47},{{w/2-280,185,175,92},"ARROWS",19},{{w/2-87,185,175,92},"WHEEL",20},{{w/2+105,185,175,92},"TILT",21},{{w/2-280,310,270,74},s.night?"TIME: NIGHT":"TIME: DAY",60},{{w/2+10,310,270,74},s.music?"MUSIC ON":"MUSIC OFF",49},{{w/2-280,410,560,74},"REPAIR CAR",48},{{w/2-280,530,560,78},"BACK",47}};
 std::vector<Button>b={
  {{16,16,112,54},"ABS",23,false,{16,16,210,54}},
  {{16,80,112,54},"TC",24,false,{16,80,210,54}},
  {{16,144,112,54},"ESP",25,false,{16,144,210,54}},
  {{16,214,98,98},"",65,true},
  {{w-220,16,96,96},"",15,true},
  {{w-112,16,96,96},"",16,true},
  {{w-220,126,96,96},"",48,true},
  {{w-112,126,96,96},"",3,true},
  {{w-112,242,96,96},"",14,true},
  {{w-168,390,94,270},"",13},
  {{w-343,550,160,110},"",12}
 };
 if(s.network_role==1||s.network_role==3){
  b.push_back({{16,324,104,48},"CHAT",90});
 }
 if(s.control_mode==0){b.push_back({{55,485,146,146},"",10,true});b.push_back({{220,485,146,146},"",11,true});}
 if(s.control_mode==1)b.push_back({{70,365,245,245},"",26,true});
 return b;
}
int TouchInput::down(int id,float x,float y,const std::vector<Button>& buttons){
 if(pointers_.count(id))return 0;
 for(const auto&b:buttons)if(b.contains(x,y)){
  if(b.action==26&&wheel_id_>=0)return 0;
  pointers_[id]={b.action,x,y,b.rect.x+b.rect.w/2,b.rect.y+b.rect.h/2};
  if(b.action==26){wheel_id_=id;wheel.press(x-pointers_[id].cx,y-pointers_[id].cy);}
  return ((b.action>=10&&b.action<=14)||b.action==26)?0:b.action;
 }
 pointers_[id]={0,x,y,0,0};return 0;
}
void TouchInput::move(int id,float x,float y){auto it=pointers_.find(id);if(it==pointers_.end())return;auto&p=it->second;p.x=x;p.y=y;if(id==wheel_id_)wheel.drag(x-p.cx,y-p.cy);}
void TouchInput::up(int id){pointers_.erase(id);if(id==wheel_id_){wheel_id_=-1;wheel.release();}}
void TouchInput::clear(){pointers_.clear();wheel_id_=-1;wheel.reset();}
bool TouchInput::held(int action)const{for(const auto&p:pointers_)if(p.second.action==action)return true;return false;}
std::array<bool,192> TouchInput::pressed()const{std::array<bool,192>a{};for(const auto&p:pointers_)if(p.second.action>0&&p.second.action<int(a.size()))a[p.second.action]=true;return a;}
Controls TouchInput::controls(const UiState&s,float tilt)const{
 Controls c;c.paint=uint8_t(s.paint);c.tune=0;c.car_model=uint8_t(clamp(s.car_model,0,original::playable_car_count-1));c.abs=s.abs;c.tc=s.tc;c.esp=s.esp;if(s.menu!=Driving||s.chat_open)return c;
 c.throttle=held(13)?1:0;c.brake=held(12)?1:0;c.handbrake=held(14);c.left=held(10);c.right=held(11);
 if(s.control_mode){c.direct_steer=true;c.steer=s.control_mode==1?wheel.value():clamp(tilt,-1.f,1.f);}return c;
}
}
