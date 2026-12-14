#include "core.hpp"
#include "network.hpp"
#include "renderer.hpp"
#include "event_pump.hpp"
#include "car_catalog.hpp"
#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/input.h>
#include <android/log.h>
#include <android/window.h>
#include <aaudio/AAudio.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <atomic>
#include <chrono>
#include <fstream>
#include <map>
#include <android/sensor.h>
#include <memory>
#include <thread>
#include <stdexcept>

using namespace extreme;
namespace {
struct Audio {
 AAudioStream* stream=nullptr;
 std::atomic<float> pitch{.25f},volume{0},music_volume{.16f};
 std::atomic<int> engine_bank{0};
 std::atomic<float> skid_vol{0},skid_pitch{.5f};
 std::atomic<float> npc_pitch{.35f},npc_volume{0},npc_pan{0};
 std::atomic<uint32_t> door_req{0},horn_req{0},crash_req{0},cp_req{0},collect_req{0};
 std::atomic<float> crash_gain{0.5f};
 uint32_t door_ack=0,horn_ack=0,crash_ack=0,cp_ack=0,collect_ack=0;
 std::vector<float> samples,truck_samples,music,skid,npc_eng,door_sfx,horn_sfx,crash_sfx,cp_sfx,collect_sfx;
 double phase=0,npc_phase=0,music_phase=0,skid_phase=0;
 double door_pos=-1,horn_pos=-1,crash_pos=-1,cp_pos=-1,collect_pos=-1;
 float active_crash_gain=0.5f;

 static void decode_pcm16(const std::vector<uint8_t>& bytes,std::vector<float>& out){
  if(bytes.empty()||bytes.size()%2)throw std::runtime_error("Invalid PCM asset");
  out.clear();out.reserve(bytes.size()/2);
  for(size_t i=0;i<bytes.size();i+=2){
   int v=int(bytes[i])|(int(bytes[i+1])<<8);if(v>=32768)v-=65536;
   out.push_back(v/32768.f);
  }
 }
 void load(const std::vector<uint8_t>& b){decode_pcm16(b,samples);}
 void load_truck(const std::vector<uint8_t>& b){decode_pcm16(b,truck_samples);}
 void load_music(const std::vector<uint8_t>& b){decode_pcm16(b,music);}
 void load_skid(const std::vector<uint8_t>& b){decode_pcm16(b,skid);}
 void load_npc(const std::vector<uint8_t>& b){decode_pcm16(b,npc_eng);}
 void load_door(const std::vector<uint8_t>& b){decode_pcm16(b,door_sfx);}
 void load_horn(const std::vector<uint8_t>& b){decode_pcm16(b,horn_sfx);}
 void load_crash(const std::vector<uint8_t>& b){decode_pcm16(b,crash_sfx);}
 void load_checkpoint(const std::vector<uint8_t>& b){decode_pcm16(b,cp_sfx);}
 void load_collect(const std::vector<uint8_t>& b){decode_pcm16(b,collect_sfx);}

 void trigger_door(){door_req.fetch_add(1,std::memory_order_relaxed);}
 void trigger_horn(){horn_req.fetch_add(1,std::memory_order_relaxed);}
 void trigger_crash(float gain){crash_gain.store(clamp(gain,0.25f,1.f),std::memory_order_relaxed);crash_req.fetch_add(1,std::memory_order_relaxed);}
 void trigger_chime(){cp_req.fetch_add(1,std::memory_order_relaxed);}
 void trigger_collect(){collect_req.fetch_add(1,std::memory_order_relaxed);}

 static inline float sample_lerp(const std::vector<float>& buf,double pos){
  size_t idx=size_t(pos),next=(idx+1)%buf.size();float f=float(pos-idx);
  return buf[idx]+(buf[next]-buf[idx])*f;
 }
 static inline float sample_oneshot(const std::vector<float>& buf,double& pos,double step){
  if(pos<0||buf.empty())return 0.f;
  size_t idx=size_t(pos);
  if(idx+1>=buf.size()){pos=-1;return 0.f;}
  float f=float(pos-idx);
  float v=buf[idx]+(buf[idx+1]-buf[idx])*f;
  pos+=step;
  if(pos>=double(buf.size()-1))pos=-1;
  return v;
 }
 static aaudio_data_callback_result_t callback(AAudioStream*,void* user,void* output,int32_t frames){
  auto*a=static_cast<Audio*>(user);
  float pitch=a->pitch.load(std::memory_order_relaxed),volume=a->volume.load(std::memory_order_relaxed);
  float svol=a->skid_vol.load(std::memory_order_relaxed),spitch=a->skid_pitch.load(std::memory_order_relaxed);
  float npitch=a->npc_pitch.load(std::memory_order_relaxed),nvol=a->npc_volume.load(std::memory_order_relaxed),npan=a->npc_pan.load(std::memory_order_relaxed);
  float mvol=a->music_volume.load(std::memory_order_relaxed);
  uint32_t dr=a->door_req.load(std::memory_order_relaxed);if(dr!=a->door_ack){a->door_ack=dr;a->door_pos=0;}
  uint32_t hr=a->horn_req.load(std::memory_order_relaxed);if(hr!=a->horn_ack){a->horn_ack=hr;a->horn_pos=0;}
  uint32_t cr=a->crash_req.load(std::memory_order_relaxed);if(cr!=a->crash_ack){a->crash_ack=cr;a->crash_pos=0;a->active_crash_gain=a->crash_gain.load(std::memory_order_relaxed);}
  uint32_t pr=a->cp_req.load(std::memory_order_relaxed);if(pr!=a->cp_ack){a->cp_ack=pr;a->cp_pos=0;}
  uint32_t clr=a->collect_req.load(std::memory_order_relaxed);if(clr!=a->collect_ack){a->collect_ack=clr;a->collect_pos=0;}

  auto*p=static_cast<float*>(output);
  const auto& npc_buf=a->npc_eng.empty()?a->samples:a->npc_eng;
  for(int i=0;i<frames;i++){
   float vl=0,vr=0;
   const auto& eng_buf=(a->engine_bank.load(std::memory_order_relaxed)==1&&!a->truck_samples.empty())?a->truck_samples:a->samples;
   if(!eng_buf.empty()&&volume>0.001f){
    if(a->phase>=eng_buf.size())a->phase=std::fmod(a->phase,double(eng_buf.size()));
    float eng=sample_lerp(eng_buf,a->phase)*volume;
    vl+=eng;vr+=eng;
    a->phase+=pitch;while(a->phase>=eng_buf.size())a->phase-=eng_buf.size();
   }
   if(!a->skid.empty()&&svol>0.003f){
    float sk=sample_lerp(a->skid,a->skid_phase)*svol;
    vl+=sk;vr+=sk;
    a->skid_phase+=spitch;while(a->skid_phase>=a->skid.size())a->skid_phase-=a->skid.size();
   }
   if(!npc_buf.empty()&&nvol>0.002f){
    float neng=sample_lerp(npc_buf,a->npc_phase)*nvol;
    vl+=neng*(1.f-npan*0.45f);vr+=neng*(1.f+npan*0.45f);
    a->npc_phase+=npitch;while(a->npc_phase>=npc_buf.size())a->npc_phase-=npc_buf.size();
   }
   if(!a->music.empty()&&mvol>0.001f){
    float m=sample_lerp(a->music,a->music_phase)*mvol;
    vl+=m;vr+=m;
    a->music_phase+=.5;if(a->music_phase>=a->music.size())a->music_phase-=a->music.size();
   }
   if(a->door_pos>=0){float s=sample_oneshot(a->door_sfx,a->door_pos,0.5)*0.55f;vl+=s;vr+=s;}
   if(a->horn_pos>=0){float s=sample_oneshot(a->horn_sfx,a->horn_pos,0.5)*0.38f;vl+=s;vr+=s;}
   if(a->crash_pos>=0){float s=sample_oneshot(a->crash_sfx,a->crash_pos,0.5)*(0.55f*a->active_crash_gain);vl+=s;vr+=s;}
   if(a->cp_pos>=0){float s=sample_oneshot(a->cp_sfx,a->cp_pos,0.5)*0.45f;vl+=s;vr+=s;}
   if(a->collect_pos>=0){float s=sample_oneshot(a->collect_sfx,a->collect_pos,0.459375)*0.62f;vl+=s;vr+=s;}
   *p++=clamp(vl,-1.f,1.f);*p++=clamp(vr,-1.f,1.f);
  }
  return AAUDIO_CALLBACK_RESULT_CONTINUE;
 }
 void start(){if(stream)return;AAudioStreamBuilder*b=nullptr;if(AAudio_createStreamBuilder(&b)!=AAUDIO_OK)return;AAudioStreamBuilder_setDirection(b,AAUDIO_DIRECTION_OUTPUT);AAudioStreamBuilder_setFormat(b,AAUDIO_FORMAT_PCM_FLOAT);AAudioStreamBuilder_setSampleRate(b,48000);AAudioStreamBuilder_setChannelCount(b,2);AAudioStreamBuilder_setPerformanceMode(b,AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);AAudioStreamBuilder_setDataCallback(b,callback,this);if(AAudioStreamBuilder_openStream(b,&stream)==AAUDIO_OK)AAudioStream_requestStart(stream);else stream=nullptr;AAudioStreamBuilder_delete(b);}
 void stop(){if(stream){AAudioStream_requestStop(stream);AAudioStream_close(stream);stream=nullptr;}}
 ~Audio(){stop();}
};
struct Game {
 android_app* app=nullptr;Scene scene;std::unique_ptr<Simulation> sim;Network network;Renderer renderer;Audio audio;
 EGLDisplay display=EGL_NO_DISPLAY;EGLContext context=EGL_NO_CONTEXT;EGLSurface surface=EGL_NO_SURFACE;
 TouchInput touch;float tilt=0;ASensorManager* sensor_manager=nullptr;ASensorEventQueue* sensor_queue=nullptr;const ASensor* accelerometer=nullptr;
 bool focused=false,modal=false,reset=false;std::string ip="192.168.1.100";
 uint32_t best=0,saved_best=0,last_score=0,last_chat_seq=0;int width=1280,height=720;std::string save_path;
 float horn_cooldown=0,crash_cooldown=0;
 explicit Game(android_app*a):app(a){
  sensor_manager=ASensorManager_getInstanceForPackage("com.eren.extremenative");if(sensor_manager){accelerometer=ASensorManager_getDefaultSensor(sensor_manager,ASENSOR_TYPE_ACCELEROMETER);sensor_queue=ASensorManager_createEventQueue(sensor_manager,app->looper,LOOPER_ID_USER,nullptr,nullptr);}
  audio.load(read("engine.pcm"));audio.load_truck(read("engine_truck.pcm"));audio.load_music(read("music.pcm"));
  audio.load_skid(read("skid.pcm"));audio.load_npc(read("npc_engine.pcm"));
  audio.load_door(read("garage_door.pcm"));audio.load_horn(read("horn.pcm"));
  audio.load_crash(read("crash.pcm"));audio.load_checkpoint(read("checkpoint.pcm"));audio.load_collect(read("collect.pcm"));
  auto bytes=read("world.bin");scene=Scene::load(bytes);sim=std::make_unique<Simulation>(scene);
  save_path=std::string(app->activity->internalDataPath)+"/native-save.bin";std::ifstream f(save_path,std::ios::binary);uint32_t magic=0,score=0;f.read(reinterpret_cast<char*>(&magic),4);f.read(reinterpret_cast<char*>(&score),4);if(f&&magic==0x31535845&&score<100000000)best=saved_best=score;
  std::ifstream preferences(std::string(app->activity->internalDataPath)+"/controls.bin",std::ios::binary);std::array<uint32_t,6> settings{};preferences.read(reinterpret_cast<char*>(settings.data()),sizeof(settings));
  if((settings[0]==0x33505545||settings[0]==0x34505545)&&settings[1]<=2&&settings[2]<=7&&settings[3]<=2&&settings[4]<16384){
   renderer.control_mode=settings[1];renderer.paint=settings[2];renderer.selected_zone=settings[3];
   renderer.abs=settings[4]&1;renderer.tc=settings[4]&2;renderer.esp=settings[4]&4;renderer.traffic=settings[4]&8;
   renderer.night=(settings[4]&16)!=0;renderer.mission=(settings[4]&32)!=0;renderer.tune=0;
   renderer.car_model=int((settings[4]>>8)&31);
   if(renderer.car_model>=original::playable_car_count)renderer.car_model=0;
   renderer.garage_scroll=renderer.car_model;
   if(settings[0]==0x34505545&&(settings[4]&8192)){
    renderer.use_custom_paint=true;
    uint32_t rgb=settings[5];
    renderer.custom_paint_rgb={float((rgb>>16)&255)/255.f,float((rgb>>8)&255)/255.f,float(rgb&255)/255.f};
   }
  }
 }
 std::vector<uint8_t> read(const std::string& name){
  AAsset* a=AAssetManager_open(app->activity->assetManager,name.c_str(),AASSET_MODE_BUFFER);if(!a)throw std::runtime_error("Missing asset: "+name);
  auto size=AAsset_getLength64(a);if(size<0||size>256*1024*1024){AAsset_close(a);throw std::runtime_error("Asset too large");}
  std::vector<uint8_t> data(static_cast<size_t>(size));size_t at=0;while(at<data.size()){int n=AAsset_read(a,data.data()+at,data.size()-at);if(n<=0){AAsset_close(a);throw std::runtime_error("Asset read failed");}at+=size_t(n);}AAsset_close(a);return data;
 }
 void save_preferences(){
  uint32_t flags=uint32_t((renderer.abs?1:0)|(renderer.tc?2:0)|(renderer.esp?4:0)|(renderer.traffic?8:0)|(renderer.night?16:0)|(renderer.mission?32:0)|((renderer.car_model&31)<<8)|(renderer.use_custom_paint?8192:0));
  uint32_t rgb=(uint32_t(clamp(renderer.custom_paint_rgb[0]*255.f,0.f,255.f))<<16)|(uint32_t(clamp(renderer.custom_paint_rgb[1]*255.f,0.f,255.f))<<8)|uint32_t(clamp(renderer.custom_paint_rgb[2]*255.f,0.f,255.f));
  std::array<uint32_t,6> settings{0x34505545,uint32_t(renderer.control_mode),uint32_t(renderer.paint),uint32_t(renderer.selected_zone),flags,rgb};
  std::ofstream preferences(std::string(app->activity->internalDataPath)+"/controls.bin",std::ios::binary|std::ios::trunc);preferences.write(reinterpret_cast<const char*>(settings.data()),sizeof(settings));
 }
 void save(){save_preferences();if(best==saved_best)return;std::ofstream f(save_path,std::ios::binary|std::ios::trunc);uint32_t magic=0x31535845;f.write(reinterpret_cast<char*>(&magic),4);f.write(reinterpret_cast<char*>(&best),4);if(f)saved_best=best;}
 bool init_window(){
  if(display!=EGL_NO_DISPLAY)return true;display=eglGetDisplay(EGL_DEFAULT_DISPLAY);if(!eglInitialize(display,nullptr,nullptr))return false;
  EGLint attrs[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,24,EGL_NONE};EGLConfig config;EGLint count=0;
  if(!eglChooseConfig(display,attrs,&config,1,&count)||!count)return false;EGLint format;eglGetConfigAttrib(display,config,EGL_NATIVE_VISUAL_ID,&format);ANativeWindow_setBuffersGeometry(app->window,0,0,format);
  surface=eglCreateWindowSurface(display,config,app->window,nullptr);EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};context=eglCreateContext(display,config,EGL_NO_CONTEXT,ctx);
  if(surface==EGL_NO_SURFACE||context==EGL_NO_CONTEXT||!eglMakeCurrent(display,surface,surface,context))return false;eglSwapInterval(display,1);renderer.initialize(scene,[this](const std::string&n){return read(n);});eglQuerySurface(display,surface,EGL_WIDTH,&width);eglQuerySurface(display,surface,EGL_HEIGHT,&height);renderer.resize(std::max(1,width),std::max(1,height));return true;
 }
 void reset_input(){int id=network.player_id();auto&c=sim->cars[clamp(id,0,max_players-1)];auto&s=c.original_input;s.gas={};s.brake={};s.left={};s.right={};c.gas=c.brake=c.steering=0;c.smooth_gas=c.smooth_brake=c.smooth_hand=c.smooth_steer=0;}
 void clear_touches(){touch.clear();renderer.pressed={};}
 ~Game(){if(sensor_queue&&sensor_manager)ASensorManager_destroyEventQueue(sensor_manager,sensor_queue);}
 void sensor_focus(bool on){if(sensor_queue&&accelerometer){if(on&&renderer.control_mode==2){ASensorEventQueue_enableSensor(sensor_queue,accelerometer);ASensorEventQueue_setEventRate(sensor_queue,accelerometer,16667);}else ASensorEventQueue_disableSensor(sensor_queue,accelerometer);}}
 void sensors(){if(!sensor_queue)return;ASensorEvent e;while(ASensorEventQueue_getEvents(sensor_queue,&e,1)>0)if(e.type==ASENSOR_TYPE_ACCELEROMETER)tilt=clamp(-e.acceleration.y/9.81f*1.3f,-1.f,1.f);}
 void terminate_window(){clear_touches();save();audio.stop();if(display!=EGL_NO_DISPLAY){if(context!=EGL_NO_CONTEXT)renderer.shutdown();eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);eglTerminate(display);}display=EGL_NO_DISPLAY;context=EGL_NO_CONTEXT;surface=EGL_NO_SURFACE;}
 Controls controls(){auto c=touch.controls(renderer,tilt);if(modal||renderer.chat_open){auto cm=c.car_model;auto pt=c.paint;c={};c.car_model=cm;c.paint=pt;}c.reset=reset;return c;}
 void reset_inputs_and_touches(){reset_input();clear_touches();}
 void start_driving(bool move){
  if(move||renderer.garage_from_game)renderer.loading_timer=0.75f;
  if(!move&&renderer.garage_from_game&&network.mode()==Network::Mode::Offline){sim->exit_paint_shop(0);}
  if(move&&network.mode()==Network::Mode::Offline){sim->move_to_zone(0,renderer.selected_zone);if(renderer.mission){sim->restart_mission();last_score=0;}}
  if(network.mode()==Network::Mode::Offline)for(int i=max_players;i<max_cars;i++)sim->cars[i].active=renderer.traffic;
  renderer.garage_from_game=false;
  renderer.playing=true;renderer.menu=Driving;reset_inputs_and_touches();
 }
 void activate(int action){
  if(action==1){renderer.playing=false;sim->move_to_zone(0,renderer.selected_zone);network.host(*sim);renderer.menu=Lan;reset_inputs_and_touches();}
  else if(action==2){modal=true;clear_touches();}
  else if(action==3)reset=true;
  else if(action==5){network.offline(*sim);renderer.chat_open=false;renderer.chat_unread=false;renderer.chat_draft.clear();renderer.menu=Lan;clear_touches();}
  else if(action==15)renderer.camera_mode=(renderer.camera_mode+1)%4;
  else if(action==16){renderer.menu=Pause;clear_touches();}
  else if(action==17){renderer.settings_return=renderer.menu==Driving?Pause:renderer.menu;renderer.menu=Settings;clear_touches();}
  else if(action==18)start_driving(false);
  else if(action>=19&&action<=21){renderer.control_mode=action-19;clear_touches();sensor_focus(focused);}
  else if(action==23)renderer.abs=!renderer.abs;
  else if(action==24)renderer.tc=!renderer.tc;
  else if(action==25)renderer.esp=!renderer.esp;
  else if(action>=30&&action<=32){renderer.selected_zone=action-30;}
  else if(action==40){
   if(renderer.menu==Garage&&renderer.garage_from_game){start_driving(false);}
   else{renderer.menu=ChooseMap;clear_touches();}
  }
  else if(action==41){renderer.garage_from_game=false;renderer.menu=Garage;renderer.garage_scroll=renderer.car_model;renderer.loading_timer=0.70f;clear_touches();}
  else if(action==42){renderer.menu=Lan;clear_touches();}
  else if(action==43){
   if(renderer.menu==Garage&&renderer.garage_from_game){start_driving(false);}
   else{network.offline(*sim);renderer.chat_open=false;renderer.chat_unread=false;renderer.chat_draft.clear();renderer.playing=false;renderer.garage_from_game=false;renderer.menu=Home;reset_inputs_and_touches();}
  }
  else if(action==44)start_driving(true);
  else if(action==45)renderer.traffic=!renderer.traffic;
  else if(action==46){if(network.mode()==Network::Mode::Host){network.start_session();start_driving(false);}else if(network.mode()==Network::Mode::Client&&network.session_started())start_driving(false);}
  else if(action==49){renderer.music=!renderer.music;}
  else if(action==48){sim->repair_car(network.player_id());}
  else if(action==47){renderer.menu=renderer.settings_return;clear_touches();}
  else if(action==50){renderer.paint=0;renderer.use_custom_paint=false;save_preferences();}
  else if(action>=51&&action<=56){renderer.paint=action-50;renderer.use_custom_paint=false;}
  else if(action==60){renderer.night=!renderer.night;if(renderer.night)renderer.headlights=true;}
  else if(action==61)renderer.mission=!renderer.mission;
  else if(action==63){
   renderer.garage_scroll=(renderer.garage_scroll+1)%original::playable_car_count;
   renderer.car_model=(renderer.car_model+1)%original::playable_car_count;
   renderer.paint=0;renderer.use_custom_paint=false;
  }
  else if(action==64){
   renderer.garage_scroll=(renderer.garage_scroll+original::playable_car_count-1)%original::playable_car_count;
   renderer.car_model=(renderer.car_model+original::playable_car_count-1)%original::playable_car_count;
   renderer.paint=0;renderer.use_custom_paint=false;
  }
  else if(action==65){renderer.headlights=!renderer.headlights;}
  else if(action==66){renderer.mission=false;renderer.traffic=false;start_driving(true);}
  else if(action==67){renderer.mission=true;renderer.traffic=false;start_driving(true);}
  else if(action==68){renderer.mission=false;renderer.traffic=true;start_driving(true);}
  else if(action>=70&&action<=74){
   int slot=action-70;
   renderer.car_model=(renderer.garage_scroll+slot)%original::playable_car_count;
   renderer.paint=0;renderer.use_custom_paint=false;
  }
  else if(action>=100&&action<=110){static const std::string digits="123456789.0";if(ip.size()<15)ip+=digits[action-100];}
  else if(action==111){if(!ip.empty())ip.pop_back();}
  else if(action==112){modal=false;clear_touches();}
  else if(action==113){renderer.playing=false;network.join(*sim,ip);modal=false;renderer.menu=Lan;clear_touches();}
  else if(action>=85&&action<=88){
   size_t idx=size_t(action-85);
   const auto& rooms=network.discovered_rooms();
   if(idx<rooms.size()){
    ip=rooms[idx].ip;
    renderer.playing=false;
    network.join(*sim,rooms[idx].ip,rooms[idx].port);
    modal=false;renderer.menu=Lan;clear_touches();
   }
  }
  else if(action==90){
   if(network.mode()==Network::Mode::Host||network.mode()==Network::Mode::Client){
    renderer.chat_open=!renderer.chat_open;
    if(renderer.chat_open)renderer.chat_unread=false;
    clear_touches();
   }
  }
  else if(action>=120&&action<=125){
   static constexpr const char* kQuick[6]={"HELLO!","RACE?","FOLLOW ME","NICE CAR!","WAIT UP!","GG!"};
   network.send_chat(kQuick[action-120]);
   renderer.chat_open=false;renderer.chat_unread=false;clear_touches();
  }
  else if(action>=130&&action<=155){
   if(renderer.chat_draft.size()<44)renderer.chat_draft.push_back(char('A'+(action-130)));
  }
  else if(action==156){
   if(!renderer.chat_draft.empty()&&renderer.chat_draft.back()!=' '&&renderer.chat_draft.size()<44)renderer.chat_draft.push_back(' ');
  }
  else if(action==157){
   if(!renderer.chat_draft.empty())renderer.chat_draft.pop_back();
  }
  else if(action==158){
   if(!renderer.chat_draft.empty()){network.send_chat(renderer.chat_draft);renderer.chat_draft.clear();}
   renderer.chat_open=false;renderer.chat_unread=false;clear_touches();
  }
  else if(action==159){
   renderer.chat_open=false;renderer.chat_unread=false;clear_touches();
  }
  if((action>=19&&action<=25)||(action>=30&&action<=32)||action==45||(action>=50&&action<=56)||(action>=60&&action<=64)||(action>=70&&action<=74))save_preferences();
 }
 static int32_t input(android_app* app,AInputEvent* event){
  auto*g=static_cast<Game*>(app->userData);if(!g)return 0;
  if(AInputEvent_getType(event)==AINPUT_EVENT_TYPE_KEY){
   if(AKeyEvent_getKeyCode(event)!=AKEYCODE_BACK)return 0;
   if(AKeyEvent_getAction(event)==AKEY_EVENT_ACTION_UP){
    if(g->renderer.chat_open){g->renderer.chat_open=false;g->renderer.chat_unread=false;}
    else if(g->modal)g->modal=false;
    else if(g->renderer.menu==Driving)g->renderer.menu=Pause;
    else if(g->renderer.menu==Pause)g->start_driving(false);
    else if(g->renderer.menu==Settings)g->renderer.menu=g->renderer.settings_return;
    else if(g->renderer.menu!=Home)g->activate(43);
    else ANativeActivity_finish(app->activity);
    g->clear_touches();
   }return 1;
  }
  if(AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION)return 0;
  int action=AMotionEvent_getAction(event),masked=action&AMOTION_EVENT_ACTION_MASK,index=(action&AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
  if(masked==AMOTION_EVENT_ACTION_CANCEL){g->clear_touches();return 1;}
  if(index<0||size_t(index)>=AMotionEvent_getPointerCount(event))return 0;
  auto sample_workshop_picker=[&](float px,float py){
   if(g->renderer.menu!=Garage||!g->renderer.garage_from_game||g->modal)return false;
   int cm=clamp(g->renderer.car_model,0,original::playable_car_count-1);
   if(!original::playable_cars[cm].paintable)return false;
   float w=g->renderer.viewport.width;
   Rect spec_r{w-396.f,178.f,352.f,236.f};
   Rect gray_r{w-396.f,424.f,352.f,46.f};
   if(spec_r.contains(px,py)){
    g->renderer.picker_u=clamp((px-spec_r.x)/spec_r.w,0.f,1.f);
    g->renderer.picker_v=clamp((py-spec_r.y)/spec_r.h,0.f,1.f);
    g->renderer.picker_is_gray=false;
    g->renderer.custom_paint_rgb=sample_paint_spectrum(g->renderer.picker_u,g->renderer.picker_v);
    g->renderer.use_custom_paint=true;
    return true;
   }
   if(gray_r.contains(px,py)){
    g->renderer.picker_gray=clamp((px-gray_r.x)/gray_r.w,0.f,1.f);
    g->renderer.picker_is_gray=true;
    float v=g->renderer.picker_gray;
    g->renderer.custom_paint_rgb={v,v,v};
    g->renderer.use_custom_paint=true;
    return true;
   }
   return false;
  };
  for(size_t k=0;k<AMotionEvent_getPointerCount(event);k++){
   auto p=g->renderer.viewport.point(AMotionEvent_getX(event,k),AMotionEvent_getY(event,k));
   g->touch.move(AMotionEvent_getPointerId(event,k),p[0],p[1]);
   if(masked==AMOTION_EVENT_ACTION_MOVE)sample_workshop_picker(p[0],p[1]);
  }
  int id=AMotionEvent_getPointerId(event,index);
  if(masked==AMOTION_EVENT_ACTION_UP||masked==AMOTION_EVENT_ACTION_POINTER_UP){
   if(g->renderer.menu==Garage&&g->renderer.garage_from_game&&g->renderer.use_custom_paint)g->save_preferences();
   g->touch.up(id);return 1;
  }
  if(masked==AMOTION_EVENT_ACTION_DOWN||masked==AMOTION_EVENT_ACTION_POINTER_DOWN){
   auto p=g->renderer.viewport.point(AMotionEvent_getX(event,index),AMotionEvent_getY(event,index));
   if(g->modal&&p[0]>=g->renderer.viewport.width/2-180&&p[0]<=g->renderer.viewport.width/2+180&&p[1]>=185&&p[1]<=240){g->ip.clear();return 1;}
   if(sample_workshop_picker(p[0],p[1]))return 1;
   int clicked=g->touch.down(id,p[0],p[1],g->renderer.buttons(g->modal));if(clicked)g->activate(clicked);
  }
  return 1;
 }
 static void command(android_app* app,int32_t cmd){auto*g=static_cast<Game*>(app->userData);if(!g)return;
  try{
   if(cmd==APP_CMD_INIT_WINDOW&&app->window){if(!g->init_window())throw std::runtime_error("OpenGL ES 3 context creation failed");}
   else if(cmd==APP_CMD_TERM_WINDOW)g->terminate_window();
   else if(cmd==APP_CMD_GAINED_FOCUS){g->focused=true;g->reset_input();g->audio.start();g->sensor_focus(true);}
   else if(cmd==APP_CMD_LOST_FOCUS||cmd==APP_CMD_PAUSE){g->focused=false;g->clear_touches();g->sensor_focus(false);g->audio.stop();g->save();}
  }catch(const std::exception&e){__android_log_print(ANDROID_LOG_ERROR,"ExtremeNative","%s",e.what());ANativeActivity_finish(app->activity);}
 }
};
}

extern "C" void android_main(android_app* app){
 ANativeActivity_setWindowFlags(app->activity,AWINDOW_FLAG_FULLSCREEN|AWINDOW_FLAG_KEEP_SCREEN_ON,0);
 try{
  Game game(app);app->userData=&game;app->onAppCmd=Game::command;app->onInputEvent=Game::input;
  using Clock=std::chrono::steady_clock;auto last=Clock::now();double accumulator=0,fps_time=0;int frames=0;float fps=60;
  while(!app->destroyRequested){
   android_poll_source* source=nullptr;int events=0;
   pump_events([&](bool first){
    source=nullptr;
    return ALooper_pollOnce(first&&(game.display==EGL_NO_DISPLAY||!game.focused)?50:0,nullptr,&events,reinterpret_cast<void**>(&source));
   },[&](int ident){
    if(ident==LOOPER_ID_USER)game.sensors();
    else if(source)source->process(app,source);
   },[&]{return app->destroyRequested!=0;});
   auto now=Clock::now();float dt=std::chrono::duration<float>(now-last).count();last=now;
   if(game.display==EGL_NO_DISPLAY||!game.focused){accumulator=0;continue;}
   dt=clamp(dt,0.f,.1f);game.sensors();game.touch.wheel.update(dt);game.renderer.wheel_angle=game.touch.wheel.angle;game.renderer.pressed=game.touch.pressed();accumulator+=dt;
   game.horn_cooldown=std::max(0.f,game.horn_cooldown-dt);
   game.crash_cooldown=std::max(0.f,game.crash_cooldown-dt);
   eglQuerySurface(game.display,game.surface,EGL_WIDTH,&game.width);eglQuerySurface(game.display,game.surface,EGL_HEIGHT,&game.height);game.renderer.resize(std::max(1,game.width),std::max(1,game.height));
   while(accumulator>=.02){if((game.renderer.menu==Driving&&!game.modal)||game.network.mode()!=Network::Mode::Offline)game.network.tick(*game.sim,game.controls(),.02f);game.reset=false;accumulator-=.02;}
   if(game.network.mode()!=Network::Mode::Offline)game.network.pump_realtime(*game.sim,dt);
   if(game.renderer.menu==Lan&&game.network.mode()==Network::Mode::Offline){
    game.network.poll_discovery(dt);
    game.renderer.lan_room_count=int(game.network.discovered_rooms().size());
   }else{
    game.renderer.lan_room_count=0;
   }
   if(game.network.chat_seq()!=game.last_chat_seq){
    game.last_chat_seq=game.network.chat_seq();
    if(!game.renderer.chat_open)game.renderer.chat_unread=true;
   }
   int previous_role=game.renderer.network_role;game.renderer.network_role=int(game.network.mode());
   if((previous_role==int(Network::Mode::Client)||previous_role==int(Network::Mode::Connecting))&&game.network.mode()==Network::Mode::Offline){game.renderer.menu=Lan;game.renderer.playing=false;game.reset_inputs_and_touches();}
   if(game.network.mode()==Network::Mode::Client&&game.network.session_started()&&!game.renderer.playing)game.start_driving(false);
   int own=game.network.player_id();
   auto&pl=game.sim->cars[own];
   if(pl.score>game.last_score&&game.renderer.mission){game.audio.trigger_chime();}
   game.last_score=pl.score;
   game.best=std::max(game.best,pl.score);
   bool driving=(game.renderer.menu==Driving&&!game.modal);
   // Play hydraulic garage door sound when approaching an in-world AUTO PAINT SHOP bay.
   if(driving&&game.sim->collect_sound){
    game.sim->collect_sound=false;
    game.audio.trigger_collect();
   }
   if(driving&&game.sim->paint_shop_door_sound){
    game.sim->paint_shop_door_sound=false;
    game.audio.trigger_door();
   }
   // Driving into an in-world AUTO PAINT SHOP opens the paint & customization workshop seamlessly.
   if(driving&&pl.garage_trigger){
    pl.garage_trigger=false;
    game.renderer.garage_from_game=true;
    game.renderer.menu=Garage;
    game.renderer.garage_door=0.f;
    game.renderer.loading_timer=0.75f;
    game.audio.trigger_door();
    game.reset_inputs_and_touches();
    driving=false;
   }
   int cm=clamp(int(pl.car_model),0,original::playable_car_count-1);
   const auto& spec=original::playable_cars[cm];
   game.audio.engine_bank.store(spec.engine_sound,std::memory_order_relaxed);
   // Equalized neutral/redline RPM pitch across all vehicles (matches original CarSound::Update 1:1).
   game.audio.pitch.store(pl.engine.pitch(),std::memory_order_relaxed);
   game.audio.volume.store(driving?pl.engine.volume():0.f,std::memory_order_relaxed);
   // Per-car constant drift pitch; ONLY volume scales with drift intensity!
   game.audio.skid_vol.store(driving?clamp(pl.drift_audio*0.48f,0.f,0.48f):0.f,std::memory_order_relaxed);
   game.audio.skid_pitch.store(spec.skid_pitch,std::memory_order_relaxed);
   if(driving&&pl.impact_audio>0.25f&&game.crash_cooldown<=0.f){game.audio.trigger_crash(pl.impact_audio);game.crash_cooldown=0.32f;}
   if(driving&&pl.npc_horn>0.2f&&game.horn_cooldown<=0.f){game.audio.trigger_horn();game.horn_cooldown=1.6f;}
   float best_dist=45.f,nvol=0.f,npitch=0.45f,npan=0.f;
   if(driving){
    Vec3 pright{std::cos(pl.yaw),0,std::sin(pl.yaw)};
    for(int i=max_players;i<max_cars;i++){
     const auto&npc=game.sim->cars[i];if(!npc.active)continue;
     Vec3 delta=npc.position-pl.position;float d=length(delta);
     if(d<best_dist&&d>0.5f){
      best_dist=d;
      Vec3 dir=delta/d;
      float closing=dot(pl.velocity-npc.velocity,dir);
      float doppler=clamp(1.f+closing/140.f,0.75f,1.30f);
      npitch=clamp((0.36f+std::abs(npc.speed)*0.015f)*doppler,0.28f,0.90f);
      nvol=clamp(0.36f/(1.f+0.014f*d*d),0.f,0.36f);
      npan=clamp(dot(dir,pright),-1.f,1.f);
     }
    }
   }
   game.audio.npc_pitch.store(npitch,std::memory_order_relaxed);
   game.audio.npc_volume.store(nvol,std::memory_order_relaxed);
   game.audio.npc_pan.store(npan,std::memory_order_relaxed);
   game.audio.music_volume.store(game.renderer.music&&game.renderer.menu!=Pause&&!game.modal?.16f:0.f,std::memory_order_relaxed);
   fps_time+=dt;frames++;if(fps_time>.5){fps=float(frames/fps_time);frames=0;fps_time=0;}
   float alpha=((game.renderer.menu==Driving&&!game.modal)||game.network.mode()!=Network::Mode::Offline)?clamp(float(accumulator/0.02),0.f,1.f):1.f;
   game.renderer.render(*game.sim,game.network,dt,game.modal,game.ip,game.best,fps,alpha);
   if(!eglSwapBuffers(game.display,game.surface)){game.terminate_window();if(app->window)game.init_window();}
  }
  game.terminate_window();app->userData=nullptr;
 }catch(const std::exception&e){__android_log_print(ANDROID_LOG_ERROR,"ExtremeNative","Fatal: %s",e.what());std::ofstream f(std::string(app->activity->internalDataPath)+"/last_error.txt");f<<e.what();ANativeActivity_finish(app->activity);}
}
