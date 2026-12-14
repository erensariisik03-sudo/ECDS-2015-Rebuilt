#include "core.hpp"
#include "car_camera_catalog.hpp"
#include "damage.hpp"
#include "car_catalog.hpp"
#include <iostream>
#include <fstream>
#include <stdexcept>
using namespace extreme;
static int checks=0;static void check(bool ok,const char*s){if(!ok)throw std::runtime_error(s);checks++;}
static Scene flat(){Scene s;s.spawn={0,.15f,0};s.routes={{{0,0,0},{0,0,-100},{100,0,-100}}};s.collision={{{-500,0,-500},{500,0,500},{500,0,-500}},{{-500,0,-500},{-500,0,500},{500,0,500}}};return s;}
static void no_traffic(Simulation&s){for(int i=4;i<max_cars;i++)s.cars[i].active=false;}
int main(int argc,char**argv){try{
 Scene s=flat();Simulation sim(s);no_traffic(sim);std::array<Controls,4> in{};
 for(int i=0;i<150;i++)sim.tick(in,.02f);
 auto&c=sim.cars[0];check(std::abs(c.position.y)<.1f,"Suspension reaches stable ride height");check(c.grounded[0]&&c.grounded[1]&&c.grounded[2]&&c.grounded[3],"Four independent contact rays support car");
 in[0].throttle=1;for(int i=0;i<200;i++)sim.tick(in,.02f);check(c.speed>5&&c.position.z< -10,"Original commands drive rigid chassis forward");
 in[0].direct_steer=true;in[0].steer=1;for(int i=0;i<100;i++)sim.tick(in,.02f);check(c.yaw>.2f&&length(c.angular)>.1f,"Tyre contact forces create yaw torque");check(std::abs(c.rotation.z)+std::abs(c.rotation.x)>.001f,"Body pitches/rolls rather than remaining a flat yaw billboard");
 c.position={0,6,0};c.rotation={};c.velocity={0,0,-8};c.angular={};float yaw=0;in[0]={};in[0].direct_steer=true;in[0].steer=1;
 for(int i=0;i<10;i++)sim.tick(in,.02f);check(std::abs(c.yaw-yaw)<.02f,"Airborne steering does not kinematically rotate chassis");check(!c.grounded[0]&&!c.grounded[3]&&c.velocity.y< -1,"Airborne car obeys gravity with lost wheel contacts");
 Scene wall=flat();wall.collision.push_back({{-.13f,0,-14},{.13f,4,-14},{.13f,0,-14}});wall.collision.push_back({{-.13f,0,-14},{-.13f,4,-14},{.13f,4,-14}});
 Simulation impact(wall);no_traffic(impact);in={};in[0].throttle=1;
 for(int i=0;i<300;i++)impact.tick(in,.02f);
 auto&hit=impact.cars[0];check(hit.position.z> -14&&hit.speed<2,"Thin pole/sign collision stops the chassis");check(hit.dent_count>0,"Contact impulse records permanent vehicle damage");
 Mesh m;m.part=1;auto p=hit.dents[0].point;m.vertices={{p.x-.05f,p.y,p.z,0,0,1,0,0},{p.x+.05f,p.y,p.z,0,0,1,1,0},{p.x,p.y+.05f,p.z,0,0,1,.5f,1}};m.indices={0,1,2};auto deformed=deform_vertices(m,hit);
 float displacement=0;for(int i=0;i<3;i++){Vec3 a{m.vertices[i].x,m.vertices[i].y,m.vertices[i].z},b{deformed[i].x,deformed[i].y,deformed[i].z};float d=length(a-b);displacement=std::max(displacement,d);check(d<=original::damage_maxDeform+.0001f,"Original maxDeform bound respected");}
 check(displacement>.001f,"Impact deforms mesh geometry, not just paint color");
 hit.velocity={};hit.speed=0;hit.position={30,.1f,30};in={};impact.repair_car(0);for(int i=0;i<150;i++)impact.tick(in,.02f);check(hit.dent_count==0&&!hit.repairing,"Source-rate repair restores original geometry");
 if(argc>1){std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t>b((std::istreambuf_iterator<char>(f)),{});auto world=Scene::load(b);bool exterior=false,interior=false;float actual_dent=0;
  Car crashed;crashed.dent_count=1;crashed.dents[0]={p,hit.dents[0].displacement,1};
  for(auto&m:world.meshes){exterior|=m.part==1;interior|=m.part==4;if(m.part==1){auto changed=deform_vertices(m,crashed);for(size_t i=0;i<changed.size();i++)actual_dent=std::max(actual_dent,length(Vec3{changed[i].x-m.vertices[i].x,changed[i].y-m.vertices[i].y,changed[i].z-m.vertices[i].z}));}}
  check(exterior&&interior,"Interior/exterior camera geometry is separated");check(world.collision.size()>230000,"Sphere and capsule colliders are included");check(actual_dent>.001f,"Solver impact visibly deforms the recovered original car mesh");}

 // 0.5.0 physics & traffic regressions: supercar acceleration, drift stability, and all-zone traffic.
 {
  Scene f=flat();Simulation accel(f);no_traffic(accel);std::array<Controls,4> ain{};ain[0].throttle=1;ain[0].tc=true;ain[0].esp=true;
  float prev_y=0,max_dy=0;
  for(int i=0;i<250;i++){accel.tick(ain,.02f);if(i>20)max_dy=std::max(max_dy,std::abs(accel.cars[0].position.y-prev_y));prev_y=accel.cars[0].position.y;}
  check(accel.cars[0].speed>25.f&&original::displayed_speed(accel.cars[0].speed)>180,"Supercar reaches 180+ HUD km/h within 5s with TC ON");
  check(max_dy<.015f,"Suspension stays stable without vertical jitter during acceleration");
  for(int i=0;i<250;i++)accel.tick(ain,.02f);
  check(accel.cars[0].speed>36.f&&accel.cars[0].engine.gear>=5,"Car climbs smoothly through upper gears past 260 HUD km/h");
 }
 {
  Scene f=flat();Simulation drift(f);no_traffic(drift);std::array<Controls,4> din{};din[0].throttle=1;din[0].tc=false;din[0].esp=false;
  for(int i=0;i<150;i++)drift.tick(din,.02f);
  din[0].direct_steer=true;din[0].steer=1.f;din[0].handbrake=true;din[0].throttle=.8f;
  float max_slip=0,max_drift_audio=0;
  for(int i=0;i<75;i++){drift.tick(din,.02f);max_slip=std::max(max_slip,std::abs(drift.cars[0].slip_angle));max_drift_audio=std::max(max_drift_audio,drift.cars[0].drift_audio);}
  check(max_slip>.35f,"Handbrake + steer initiates a real >20 deg drift angle");
  check(max_drift_audio>.45f,"Drifting drives real tire screech audio telemetry");
  check(drift.cars[0].speed>3.f,"Drift stabilization carries forward momentum without spinning into reverse");
 }

 // 0.6.0 regressions: curb-climbing with zero self-damage, neutral/handbrake revving, NPC impact physics, and tune tiers.
 {
  Scene curb=flat();
  curb.collision.push_back({{-20,0,-18},{20,0.14f,-18},{20,0,-18}});
  curb.collision.push_back({{-20,0,-18},{-20,0.14f,-18},{20,0.14f,-18}});
  curb.collision.push_back({{-20,0.14f,-18},{20,0.14f,-60},{20,0.14f,-18}});
  curb.collision.push_back({{-20,0.14f,-18},{-20,0.14f,-60},{20,0.14f,-60}});
  Simulation csim(curb);no_traffic(csim);std::array<Controls,4> cin{};cin[0].throttle=1;
  for(int i=0;i<200;i++)csim.tick(cin,.02f);
  check(csim.cars[0].position.z< -26.f&&csim.cars[0].speed>8.f,"Beveled chassis climbs 14cm curb smoothly without snagging");
  check(csim.cars[0].dent_count==0,"Climbing a normal curb causes zero false self-damage");
 }
 {
  Scene f=flat();Simulation rsim(f);no_traffic(rsim);std::array<Controls,4> rin{};
  rin[0].throttle=1;rin[0].handbrake=true;
  for(int i=0;i<15;i++)rsim.tick(rin,.02f);
  check(rsim.cars[0].engine.rpm>8500.f&&rsim.cars[0].gear==0,"0.7.0: Neutral rev snaps straight past 8500 RPM within 0.3s");
  check(std::abs(rsim.cars[0].speed)<0.5f,"Car stays planted while revving in neutral");
 }
 {
  Scene f=flat();Simulation nsim(f);no_traffic(nsim);
  nsim.cars[max_players].active=true;
  nsim.cars[max_players].position={0,0.04f,-16.f};
  nsim.cars[max_players].route=0;nsim.cars[max_players].node=0;nsim.cars[max_players].direction=-1;
  nsim.cars[max_players].yaw=pi;nsim.cars[max_players].rotation=from_yaw_pitch(pi,0);
  nsim.cars[max_players].speed=6.f;nsim.cars[max_players].snapshot_pose();
  std::array<Controls,4> nin{};nin[0].throttle=1;
  bool knocked=false;
  for(int i=0;i<180;i++){nsim.tick(nin,.02f);if(nsim.cars[max_players].stun_timer>0.2f)knocked=true;}
  check(knocked,"Player collision physically knocks and stuns NPC traffic vehicle");
 }
 {
  Scene f=flat();Simulation s0(f),s2(f);no_traffic(s0);no_traffic(s2);
  std::array<Controls,4> in0{},in2{};in0[0].throttle=1;in0[0].tune=0;in2[0].throttle=1;in2[0].tune=2;
  for(int i=0;i<150;i++){s0.tick(in0,.02f);s2.tick(in2,.02f);}
  check(std::abs(s2.cars[0].speed-s0.cars[0].speed)<0.05f,"0.14.0: Artificial STOCK/PERFORMANCE/EXTREME tiers removed; every car keeps authentic original speed");
 }

 // 0.7.0 regression: suspension self-levels cleanly after hard cornering (fixes inverted ARB stuck-lean bug).
 {
  Scene f=flat();Simulation lsim(f);no_traffic(lsim);std::array<Controls,4> lin{};
  lin[0].throttle=1;lin[0].tc=true;lin[0].esp=true;
  for(int i=0;i<120;i++)lsim.tick(lin,.02f);
  lin[0].direct_steer=true;lin[0].steer=1.f;
  for(int i=0;i<75;i++)lsim.tick(lin,.02f);
  lin[0].steer=0.f;lin[0].throttle=0.4f;
  for(int i=0;i<100;i++)lsim.tick(lin,.02f);
  float roll_sin=std::abs(rotate_vec(lsim.cars[0].rotation,{1,0,0}).y);
  check(roll_sin<0.025f,"0.7.0: Suspension self-levels cleanly after hard cornering without stuck lean");
 }

 // 0.8.0 regressions: airborne free-spinning wheel hits 9000 RPM, continuous brake-to-reverse engages reliably, and breakable props fly on impact.
 {
  Scene f=flat();Simulation asim(f);no_traffic(asim);std::array<Controls,4> ain{};
  asim.cars[0].position={0,12,0};asim.cars[0].velocity={0,0,0};asim.cars[0].snapshot_pose();
  ain[0].throttle=1;
  for(int i=0;i<18;i++)asim.tick(ain,.02f);
  check(asim.cars[0].engine.rpm>8500.f,"0.8.0: Airborne free-spinning wheel snaps to 9000 RPM");
 }
 {
  Scene f=flat();Simulation rev(f);no_traffic(rev);std::array<Controls,4> rin{};
  rin[0].throttle=1;for(int i=0;i<60;i++)rev.tick(rin,.02f);
  check(rev.cars[0].speed>4.f,"0.8.0: Car accelerates forward before brake-to-reverse test");
  rin[0].throttle=0;rin[0].brake=1;
  for(int i=0;i<180;i++)rev.tick(rin,.02f);
  check(rev.cars[0].gear==-1&&rev.cars[0].speed<-2.f,"0.8.0: Holding brake continuously from forward speed reliably engages reverse gear");
 }
 {
  Scene pf=flat();
  Material pm;pm.name="Props_03";pm.color={1,1,1,1};pm.uv={1,1,0,0};pf.materials.push_back(pm);
  Mesh pmsh;pmsh.part=0;pmsh.material=0;pmsh.center={0,1.2f,-12.f};pmsh.radius=1.5f;
  pmsh.vertices={{0,0,-12,0,1,0,0,0},{.2f,0,-12,0,1,0,1,0},{0,2.4f,-12,0,1,0,0,1}};pmsh.indices={0,1,2};
  pf.meshes.push_back(pmsh);
  Simulation psim(pf);no_traffic(psim);
  check(psim.props.size()==1,"0.8.0: Small pole/sign prop registered as breakable");
  std::array<Controls,4> pin{};pin[0].throttle=1;
  for(int i=0;i<160;i++)psim.tick(pin,.02f);
  check(psim.props[0].broken&&length(psim.props[0].pos-psim.props[0].origin)>0.5f,"0.8.0: Driving into pole/sign prop knocks it flying");
 }

 if(argc>1){
  std::ifstream wf(argv[1],std::ios::binary);std::vector<uint8_t> wb((std::istreambuf_iterator<char>(wf)),{});auto world=Scene::load(wb);
  Simulation zsim(world);
  check(!zsim.props.empty(),"0.8.0: World contains breakable street props");
  for(int zone=0;zone<3;zone++){
   zsim.move_to_zone(0,zone);
   int nearby=0;
   for(int i=max_players;i<max_cars;i++)if(zsim.cars[i].active&&length(zsim.cars[i].position-zsim.cars[0].position)<220.f)nearby++;
   check(nearby>=3,"Traffic vehicles are present and visible near spawn in every zone");
   check(zsim.checkpoints.size()==5,"Mission checkpoints are populated for every zone");
  }
  // Verify all 25 external playable cars + 3 true moving NPC traffic cars load cleanly with exact scale & 4 wheels.
  auto check_car_bounds=[&](const Scene& sc,const char* label){
   check(!sc.meshes.empty()&&!sc.materials.empty(),label);
   float minx=1e9f,maxx=-1e9f,miny=1e9f,maxy=-1e9f,minz=1e9f,maxz=-1e9f;
   int fw=0,rw=0;
   for(const auto& m:sc.meshes){
    if(m.part==2)fw++;
    if(m.part==3)rw++;
    if(m.part==1||m.part==2||m.part==3){
     for(const auto& v:m.vertices){
      minx=std::min(minx,v.x);maxx=std::max(maxx,v.x);
      miny=std::min(miny,v.y);maxy=std::max(maxy,v.y);
      minz=std::min(minz,v.z);maxz=std::max(maxz,v.z);
     }
    }
   }
   float W=maxx-minx,H=maxy-miny,L=maxz-minz;
   check(W>1.4f&&W<3.0f&&H>0.9f&&H<2.6f&&L>3.2f&&L<6.5f,"0.9.0 car dimensions are realistic");
   check(fw==2&&rw==2,"0.9.0 car has exactly 2 front + 2 rear wheel meshes");
  };
  std::string base(argv[1]);
  auto slash=base.find_last_of('/');
  std::string dir=slash==std::string::npos?".":base.substr(0,slash);
  for(int k=1;k<original::playable_car_count;k++){
   std::ifstream af(dir+"/"+original::playable_cars[k].file,std::ios::binary);
   std::vector<uint8_t> ab((std::istreambuf_iterator<char>(af)),{});
   auto sc=Scene::load(ab);
   check_car_bounds(sc,"0.9.0 playable car .bin loads cleanly");
  }
  for(int k=0;k<original::npc_car_count;k++){
   std::ifstream af(dir+"/"+original::npc_car_files[k],std::ios::binary);
   std::vector<uint8_t> ab((std::istreambuf_iterator<char>(af)),{});
   auto sc=Scene::load(ab);
   check_car_bounds(sc,"0.9.0 true moving NPC car .bin loads cleanly");
  }
  // Verify 0.13.0 authentic GameLogic::Reset lifts car +3m, retains horizontal momentum, zeroes angular velocity & bumps reset_version for instant camera snap.
  {
   zsim.cars[0].velocity={10,2,5};zsim.cars[0].angular={1,2,3};zsim.cars[0].speed=12.f;
   zsim.cars[0].original_input.brake_release=false;
   uint32_t rv0=zsim.cars[0].reset_version;
   float y0=zsim.cars[0].position.y;
   zsim.upright_car(0);
   check(zsim.cars[0].position.y>=y0+2.9f,"0.13.0 GameLogic::Reset lifts car +3m cleanly");
   check(length(zsim.cars[0].angular)<1e-4f&&length(zsim.cars[0].velocity)>8.f&&std::abs(zsim.cars[0].velocity.y)<1e-4f,"0.13.0 recovery retains horizontal momentum and zeroes angular/vertical velocity");
   check(zsim.cars[0].reset_version==rv0+1&&zsim.cars[0].original_input.brake_release,"0.13.0 recovery triggers instant camera snap & arms brake_release");
  }
  {
   std::ifstream af(dir+"/garage_gate.bin",std::ios::binary);
   std::vector<uint8_t> ab((std::istreambuf_iterator<char>(af)),{});
   auto sc=Scene::load(ab);
   check(!sc.meshes.empty(),"0.8.0 garage_gate.bin loads cleanly");
  }
  // 0.10.0 checks: engine_truck.pcm, smooth steering return, repair action 48, 10 NPC colors.
  {
   std::ifstream tf(dir+"/engine_truck.pcm",std::ios::binary);
   std::vector<uint8_t> tb((std::istreambuf_iterator<char>(tf)),{});
   check(tb.size()>50000&&tb.size()%2==0,"0.10.0 engine_truck.pcm exists and is valid PCM16");
   check(original::npc_color_count==10,"0.10.0 original CarsColors 10-color palette loaded");
   // Verify smooth steering returns monotonically to 0 without jitter.
   zsim.cars[0].smooth_steer=1.f;
   Controls idle{};
   float prev_s=1.f;
   for(int k=0;k<20;k++){
    zsim.step_car(0,idle,1.f/60.f);
    check(zsim.cars[0].smooth_steer<=prev_s,"0.10.0 steering return is monotonic with zero jitter");
    prev_s=zsim.cars[0].smooth_steer;
   }
   check(zsim.cars[0].smooth_steer<0.05f,"0.10.0 steering returns cleanly at original ECDS speed");
  }
 }
 // 0.11.0 checks: exact InfoCar order & defaultColor, crisp lag-free controls, 4 Auto Paint Shop doors, safe NPC recycling.
 if(argc>1){
  std::ifstream wf(argv[1],std::ios::binary);std::vector<uint8_t> wb((std::istreambuf_iterator<char>(wf)),{});
  auto wscene=Scene::load(wb);Simulation wsim(wscene);
  check(std::string(original::playable_cars[0].name)=="REVENTIN","0.11.0 car 0 is REVENTIN (InfoCar id=1)");
  check(std::string(original::playable_cars[1].name)=="TUNGSTEN","0.11.0 car 1 is TUNGSTEN (InfoCar id=2)");
  check(std::string(original::playable_cars[2].name)=="NISUN GTR","0.11.0 car 2 is NISUN GTR (InfoCar id=3)");
  check(std::string(original::playable_cars[3].name)=="LAFERROTI","0.11.0 car 3 is LAFERROTI (InfoCar id=5)");
  check(std::string(original::playable_cars[4].name)=="BAYLON","0.11.0 car 4 is BAYLON (InfoCar id=6)");
  check(std::string(original::playable_cars[5].name)=="MONSTER TRUCK"&&!original::playable_cars[5].paintable,"0.11.0 car 5 is non-paintable MONSTER TRUCK (InfoCar id=7)");
  check(std::string(original::playable_cars[25].name)=="HOMER SUV"&&original::playable_cars[25].paintable,"0.11.0 car 25 is HOMER SUV (InfoCar id=111)");
  wsim.reset_car(0);
  Controls gas_cmd{};gas_cmd.throttle=1.f;
  for(int k=0;k<8;k++)wsim.step_car(0,gas_cmd,0.02f);
  check(wsim.cars[0].gas>0.85f,"0.11.0 gas pedal responds crisply without 10Hz lag");
  wsim.paint_shop_open={};wsim.paint_shop_door_sound=false;
  wsim.cars[0].position=paint_shop_bays[2].gate_pos-paint_shop_bays[2].inside_dir*10.f;
  wsim.cars[0].garage_cooldown=0.f;wsim.cars[0].garage_trigger=false;
  std::array<Controls,max_players> idle_in{};
  for(int k=0;k<25;k++)wsim.tick(idle_in,0.02f);
  check(wsim.paint_shop_open[2]>0.35f&&wsim.paint_shop_door_sound,"0.11.0 Auto Paint Shop gate opens smoothly on approach with sound");
  wsim.cars[0].position=paint_shop_bays[2].gate_pos+paint_shop_bays[2].inside_dir*4.5f;
  wsim.cars[0].speed=2.f;wsim.cars[0].garage_cooldown=0.f;wsim.cars[0].garage_trigger=false;
  wsim.tick(idle_in,0.02f);
  check(wsim.cars[0].garage_trigger,"0.11.0 driving inside Auto Paint Shop triggers paint workshop");
  wsim.cars[max_players].active=true;
  wsim.cars[max_players].position=wsim.cars[0].position+Vec3{25.f,0.f,0.f};
  wsim.cars[max_players].stuck_timer=12.f;
  Vec3 before_npc=wsim.cars[max_players].position;
  wsim.tick(idle_in,0.02f);
  check(length(wsim.cars[max_players].position-before_npc)<5.f,"0.11.0 nearby NPC is never teleported/vanished");
  // 0.12.0 checks: calibrated original ECDS top speeds, strong acceleration/ramp climb, 3D NPC bounce/tumble.
  check(original::playable_cars[4].top_mult>=1.25f,"0.12.0 BAYLON calibrated to authentic 400+ KMH top speed tier");
  check(original::playable_cars[0].top_mult>=1.03f,"0.12.0 REVENTIN calibrated to authentic 335+ KMH top speed tier");
  wsim.reset_car(0);
  Controls full_gas{};full_gas.throttle=1.f;full_gas.car_model=4; // BAYLON
  for(int k=0;k<120;k++)wsim.step_car(0,full_gas,0.02f);
  check(original::displayed_speed(wsim.cars[0].speed)>=160,"0.12.0 strong AWD torque reaches high speed rapidly without bogging");
  // 0.13.0: Verify real dynamic Bullet rigidbody NPC collision & authentic airborne wheelspin coast-down.
  wsim.reset_car(0);
  auto&npc=wsim.cars[max_players];
  npc.active=true;npc.stun_timer=0.f;
  npc.position=wsim.cars[0].position+forward(wsim.cars[0].yaw)*18.f;
  npc.speed=0.f;npc.velocity={};npc.snapshot_pose();
  Vec3 npc_start=npc.position;
  Controls ram{};ram.throttle=1.f;ram.car_model=4;
  std::array<Controls,max_players> ram_in{};ram_in[0]=ram;
  for(int k=0;k<110;k++)wsim.tick(ram_in,0.02f);
  check(length(npc.position-npc_start)>1.5f,"0.13.0 dynamic 1150kg Bullet NPC rigidbody is physically pushed/launched on impact");
  // Verify airborne wheelspin revs to redline on gas and coasts down gradually on release.
  wsim.cars[0].position.y+=25.f;wsim.cars[0].snapshot_pose();
  Controls air_gas{};air_gas.throttle=1.f;
  for(int k=0;k<35;k++)wsim.step_car(0,air_gas,0.02f);
  float peak_rpm=wsim.cars[0].engine.rpm;
  Controls air_coast{};
  for(int k=0;k<135;k++)wsim.step_car(0,air_coast,0.02f);
  float coast_rpm=wsim.cars[0].engine.rpm;
  check(peak_rpm>8000.f&&coast_rpm<peak_rpm&&coast_rpm>2200.f,"0.13.0 airborne free-spin revs to redline and coasts down gradually like original WheelCollider");
  // 0.14.0 checks: split batched streetlamps/signs hitboxes, nighttime street_lamps, prop dissolve & out-of-sight respawn, impact debris burst.
  check(wscene.street_lamps.size()>=50,"0.14.0 world extracts 50+ tall streetlamps for nighttime illumination");
  check(wsim.props.size()>=300,"0.14.0 split_batched_props registers 300+ individual breakable poles/signs with hitboxes");
  {
   Scene pf2=flat();
   Material pm2;pm2.name="Props_01";pm2.color={1,1,1,1};pm2.uv={1,1,0,0};pf2.materials.push_back(pm2);
   Mesh pmsh2;pmsh2.part=0;pmsh2.material=0;pmsh2.center={0,3.5f,-12.f};pmsh2.radius=3.5f;
   pmsh2.vertices={{0,0,-12,0,1,0,0,0},{.3f,0,-12,0,1,0,1,0},{0,7.0f,-12,0,1,0,0,1}};pmsh2.indices={0,1,2};
   pf2.meshes.push_back(pmsh2);
   Simulation dsim(pf2);no_traffic(dsim);
   uint32_t b0=dsim.cars[0].last_burst.seq;
   std::array<Controls,4> pin{};pin[0].throttle=1;
   for(int i=0;i<140;i++)dsim.tick(pin,.02f);
   check(dsim.props[0].broken,"0.14.0 tall streetlamp pole has hitbox and knocks down on impact");
   check(dsim.cars[0].last_burst.seq>b0,"0.14.0 impact emits debris/spark burst from collision point");
   std::array<Controls,4> idle{};idle[0].brake=1.f;idle[0].handbrake=true;
   for(int i=0;i<260;i++)dsim.tick(idle,.02f); // 5.2s staying nearby
   check(dsim.props[0].hidden&&dsim.props[0].alpha<0.01f,"0.14.0 knocked-down prop dissolves away after a few seconds");
   dsim.cars[0].position={200.f,1.f,0.f};dsim.cars[0].snapshot_pose();
   dsim.tick(idle,.02f);
   check(!dsim.props[0].broken&&!dsim.props[0].hidden&&dsim.props[0].alpha>0.99f,"0.14.0 dissolved prop automatically respawns upright once player drives out of sight");
  }
  // 0.15.0 checks: all 4 garage doors face outward ("NO PARKING" outside), aligned exit outside door, parked cars collision, fences & airport barriers breakable.
  for(size_t g=0;g<paint_shop_bays.size();g++){
   const auto& bay=paint_shop_bays[g];
   Vec3 gate_front={-std::sin(bay.gate_yaw),0.f,-std::cos(bay.gate_yaw)};
   Vec3 outward={-bay.inside_dir.x,0.f,-bay.inside_dir.z};
   check(dot(gate_front,outward)>0.99f,"0.15.0 every Auto Paint Shop door has NO PARKING facing strictly outward");
  }
  wsim.active_paint_shop=2;
  wsim.exit_paint_shop(0);
  {
   const auto& bay=paint_shop_bays[2];
   Vec3 outward={-bay.inside_dir.x,0.f,-bay.inside_dir.z};
   Vec3 rel=wsim.cars[0].position-bay.gate_pos;rel.y=0;
   check(dot(rel,outward)>3.2f&&dot(rel,outward)<5.2f&&dot(forward(wsim.cars[0].yaw),outward)>0.99f,"0.16.0 exiting Car Paint Workshop places car aligned right inside the garage doorway threshold");
  }
  size_t heavy_props=0;
  for(const auto& p:wsim.props)if(p.heavy)heavy_props++;
  check(heavy_props>=40,"0.17.0 parked cars (Mobile_Car_Parabole) and small airplanes (Airplane_02) are knockable heavy props");
  check(wsim.props.size()>=500,"0.17.0 offroad fences, airport barriers, parked cars & small planes registered as breakable props");
  check(wscene.collectible_cars.size()>=35,"0.19.0 all 35 original collectible miniature supercars (MiniBuhaira + MiniLimpeza + MiniBaylon + MiniHomer) loaded");
  // 0.17.0 check: garage.bin & lobby.bin turntable meshes tagged (including split Metal_03/Metal_04 rings in garage.bin)
  {
   std::string base2(argv[1]);std::string dir2=base2.substr(0,base2.find_last_of("/\\"));
   auto count_tt=[&](const std::string& fn){
    std::ifstream f(dir2+"/"+fn,std::ios::binary);
    std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{});
    auto sc=Scene::load(b);
    size_t n=0;for(const auto& m:sc.meshes)if(m.is_turntable)n++;
    return n;
   };
   check(count_tt("lobby.bin")>=2,"0.17.0 lobby.bin turntable platform meshes tagged");
   check(count_tt("garage.bin")>=3,"0.17.0 garage.bin full turntable platform (Asfalto_03 + Metal_03 + Metal_04) tagged");
  }
  // 0.17.0 check: airborne free-spin locks current gear (no upshift to 6th) and coasts down slowly on release
  {
   wsim.upright_car(0);wsim.cars[0].velocity={0,0,0};wsim.cars[0].speed=0.f;
   wsim.cars[0].gear=1;wsim.cars[0].engine.gear=1;wsim.cars[0].engine.rpm=original::engineIdleRPM;
   std::array<Controls,max_players> air_gas{};air_gas[0].throttle=1.f;
   for(int k=0;k<22;k++)wsim.tick(air_gas,1.f/60.f);
   check(wsim.cars[0].engine.gear==1&&wsim.cars[0].engine.rpm>7500.f,"0.17.0 airborne forward gas revs to redline while staying locked in current gear (no 6th gear shift)");
   float rpm_peak=wsim.cars[0].engine.rpm;
   std::array<Controls,max_players> air_coast{};
   for(int k=0;k<20;k++)wsim.tick(air_coast,1.f/60.f);
   check(wsim.cars[0].engine.rpm>rpm_peak*0.90f,"0.18.0 airborne RPM holds near redline for 2 seconds after releasing gas");
   for(int k=0;k<160;k++)wsim.tick(air_coast,1.f/60.f);
   check(wsim.cars[0].engine.rpm<rpm_peak*0.85f,"0.18.0 airborne RPM slows down smoothly after the 2-second hold");
  }
  // 0.18.0 checks: stunt ramp booster boxes extracted, fast garage entry triggers, and jumping over short props does not smash them!
  check(wscene.stunt_ramps.size()>=4&&wscene.stunt_ramps.size()<=16,"0.19.0 stunt ramp booster restricted strictly to giant vertical airport ramps only");
  {
   // 0.19.0 check: driving through an uncollected miniature supercar collects it and opens the pull-down popup!
   Vec3 mini_p=wscene.collectible_cars[0].pos;
   wsim.cars[0].position=mini_p;wsim.cars[0].speed=10.f;
   std::array<Controls,max_players> pick_in{};
   wsim.tick(pick_in,1.f/60.f);
   check(wsim.collected_total>=1&&wsim.collect_popup_timer>3.5f&&wsim.collected_minis[0]==1,"0.19.0 driving through a miniature supercar collects it and triggers the pull-down mini-window");
  }
  {
   const auto& bay=paint_shop_bays[2];
   wsim.cars[0].position=bay.gate_pos+bay.inside_dir*2.2f;
   wsim.cars[0].prev_position=bay.gate_pos-bay.inside_dir*1.0f;
   wsim.cars[0].speed=35.f;wsim.cars[0].garage_cooldown=0.f;wsim.cars[0].garage_trigger=false;
   std::array<Controls,max_players> idle_fast{};
   wsim.tick(idle_fast,1.f/60.f);
   check(wsim.cars[0].garage_trigger,"0.18.0 fast entry across Auto Paint Shop doorway triggers workshop immediately");
  }
  {
   // Find a short prop (max_y - min_y < 2.0m) and jump 2.5m above it — must NOT break!
   size_t short_idx=wsim.props.size();
   for(size_t pi=0;pi<wsim.props.size();pi++){
    if(!wsim.props[pi].broken&&(wsim.props[pi].max_y-wsim.props[pi].min_y)<2.0f){short_idx=pi;break;}
   }
   check(short_idx<wsim.props.size(),"0.18.0 found short breakable prop for jump-over clearance test");
   if(short_idx<wsim.props.size()){
    wsim.cars[0].position={wsim.props[short_idx].origin.x,wsim.props[short_idx].max_y+2.5f,wsim.props[short_idx].origin.z};
    wsim.cars[0].speed=18.f;
    wsim.step_car(0,Controls{},1.f/60.f);
    check(!wsim.props[short_idx].broken,"0.18.0 jumping cleanly above a short prop does not break it");
   }
  }
  {
   original::EngineState e_fast{},e_slow{};
   float fast_top=original::maxSpeed*original::playable_cars[4].top_mult/original::wheel_radius; // BAYLON
   float slow_top=original::maxSpeed*original::playable_cars[25].top_mult/original::wheel_radius; // HOMER SUV
   for(int k=0;k<60;k++){e_fast.update(fast_top,0.05f,original::playable_cars[4].top_mult);e_slow.update(slow_top,0.05f,original::playable_cars[25].top_mult);}
   check(e_fast.gear==6&&e_fast.rpm>8600.f&&e_slow.gear==6&&e_slow.rpm>8600.f,"0.16.0 gear 6 hits exact redline at each car's own authentic top speed");
  }
  // 0.20.0 checks: floating sky tree removed, container doors unbreakable, blue curved airport ramp boosted, NPC no suspension bounce, collect.pcm present, 26 per-car cameras.
  {
   bool found_sky_tree=false;
   for(const auto& m:wscene.meshes){
    const auto& mn=wscene.materials[m.material].name;
    if(m.part==0&&mn.find("Arbol_")!=std::string::npos&&m.center.y>60.f&&m.radius<8.f)found_sky_tree=true;
   }
   check(!found_sky_tree,"0.20.0 floating sky tree (Arbol_* at y>60m) stripped from scene");
   bool found_container_door_prop=false;
   for(const auto& pr:wsim.props){
    const auto& mn=wscene.materials[wscene.meshes[pr.mesh_index].material].name;
    if(mn=="Airport_Atlas_03"&&pr.max_y>1.8f)found_container_door_prop=true;
   }
   check(!found_container_door_prop,"0.20.0 shipping container doors (Airport_Atlas_03 hi.y>1.8m) are solid & unbreakable");
   bool found_blue_ramp=false;
   for(const auto& sr:wscene.stunt_ramps){
    if(sr.lo.x<=820.f&&sr.hi.x>=810.f&&sr.lo.z<=720.f&&sr.hi.z>=712.f)found_blue_ramp=true;
   }
   check(found_blue_ramp,"0.20.0 blue-striped curved giant airport ramp next to bowl included in stunt_ramps");
   std::array<Controls,max_players> npc_in{};
   for(int k=0;k<20;k++)wsim.tick(npc_in,1.f/60.f);
   bool npc_no_bounce=true;
   for(int ci=max_players;ci<max_cars;ci++){
    if(wsim.cars[ci].active&&std::abs(wsim.cars[ci].npc_accel_pitch)>1e-4f)npc_no_bounce=false;
   }
   check(npc_no_bounce,"0.20.0 NPC cars have suspension pitch/roll bounce disabled");
   std::string base3(argv[1]);std::string dir3=base3.substr(0,base3.find_last_of("/\\"));
   std::ifstream cf(dir3+"/collect.pcm",std::ios::binary);
   check(cf.good(),"0.20.0 original collectible pickup sound assets/collect.pcm exists");
   bool cams_valid=true;
   for(int ci=0;ci<original::playable_car_count;ci++){
    const auto& cp=original::playable_car_cameras[ci];
    if(!(cp.hood[1]>cp.bumper[1]&&cp.bumper[2]<cp.hood[2]&&cp.wheel[2]<cp.cockpit[2]))cams_valid=false;
   }
   check(cams_valid,"0.20.0 all 26 playable cars have valid per-car Hood, Bumper, Cockpit & Steering Wheel coordinates");
  }
  // 0.21.0 checks: City FirstSpawnPoint, zero container walls in street_lamps/props, spatial chunk batching, on-rails NPCs moving cleanly without deadlocks.
  {
   check(std::hypot(wscene.spawn.x-(-315.741f),wscene.spawn.z-279.684f)<0.5f,"0.21.0 City initial spawn matches original Unity FirstSpawnPoint");
   check(std::hypot(original::zone_spawns[2][0]-(-315.741f),original::zone_spawns[2][2]-279.684f)<0.5f,"0.21.0 City zone_spawns[2] matches original FirstSpawnPoint");
   bool flat_panel_lamp=false;
   for(const auto& sl:wscene.street_lamps){
    const auto& m=wscene.meshes[sl.mesh_index];
    Vec3 lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
    for(const auto& v:m.vertices){lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);lo.z=std::min(lo.z,v.z);hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);hi.z=std::max(hi.z,v.z);}
    if(std::min(hi.x-lo.x,hi.z-lo.z)<0.15f)flat_panel_lamp=true;
   }
   check(!flat_panel_lamp&&!wscene.street_lamps.empty(),"0.21.0 street_lamps contains ONLY real streetlamp poles (zero shipping containers)");
   bool flat_container_prop=false;
   for(const auto& pr:wsim.props){
    const auto& m=wscene.meshes[pr.mesh_index];
    const auto& mn=wscene.materials[m.material].name;
    if(mn.rfind("Props_",0)==0){
     Vec3 lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
     for(const auto& v:m.vertices){lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);lo.z=std::min(lo.z,v.z);hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);hi.z=std::max(hi.z,v.z);}
     float dx=hi.x-lo.x,dy=hi.y-lo.y,dz=hi.z-lo.z;
     if(std::min(dx,dz)<0.08f&&std::max(dx,dz)>3.5f&&dy>2.2f)flat_container_prop=true;
    }
   }
   check(!flat_container_prop,"0.21.0 Props_* shipping container walls are solid & unbreakable");
   check(wscene.meshes.size()<2400,"0.21.0 spatial 90m chunk batching significantly reduces static world draw calls");
   std::array<Controls,max_players> idle_npc{};
   for(int k=0;k<90;k++)wsim.tick(idle_npc,1.f/60.f);
   int moving_npcs=0;
   for(int ci=max_players;ci<max_cars;ci++){
    if(wsim.cars[ci].active&&wsim.cars[ci].speed>2.5f)moving_npcs++;
   }
   check(moving_npcs>=6,"0.21.0 rebuilt on-rails TrafficWaypoint NPCs cruise smoothly without snagging or deadlocking");
  }
  // 0.22.0 checks: baked static steering wheel stripped from Interior_01 on all Cars 1..25, 100% lit building windows shader, stunt ramp zero self-damage, authentic pure-pursuit NPCs.
  {
   std::string base4(argv[1]);std::string dir4=base4.substr(0,base4.find_last_of("/\\"));
   bool all_single_wheel=true;
   for(int ci=1;ci<original::playable_car_count;ci++){
    std::ifstream cf(dir4+"/"+original::playable_cars[ci].file,std::ios::binary);
    if(!cf){all_single_wheel=false;break;}
    std::vector<uint8_t> buf((std::istreambuf_iterator<char>(cf)),std::istreambuf_iterator<char>());
    auto cs=Scene::load(buf);
    for(const auto& m:cs.meshes){
     if(m.part==4&&m.material<cs.materials.size()&&cs.materials[m.material].name=="Interior_01"){
      if(m.indices.size()!=1836)all_single_wheel=false;
     }
    }
   }
   check(all_single_wheel,"0.22.0 baked static steering wheel stripped from Interior_01 on all 25 extra playable cars");
   std::ifstream wf(dir4+"/world.frag");
   std::string wfrag((std::istreambuf_iterator<char>(wf)),std::istreambuf_iterator<char>());
   check(wfrag.find("h1 > 0.42")==std::string::npos&&wfrag.find("smoothstep(0.20, 0.55, sampled.a)")!=std::string::npos,
         "0.22.0 nighttime world.frag lights 100% of building windows without random dark cutoff");
   // Verify boosted stunt ramp causes ZERO self-damage (0 dents) on player car
   if(!wscene.stunt_ramps.empty()){
    const auto& rb=wscene.stunt_ramps.front();
    wsim.cars[0].dent_count=0;
    wsim.cars[0].position={(rb.lo.x+rb.hi.x)*0.5f,rb.lo.y+1.2f,(rb.lo.z+rb.hi.z)*0.5f};
    wsim.cars[0].velocity={0,-9.5f,0};
    wsim.cars[0].snapshot_pose();
    std::array<Controls,max_players> ramp_in{};
    ramp_in[0].throttle=1.f;
    for(int k=0;k<35;k++)wsim.tick(ramp_in,1.f/60.f);
    check(wsim.cars[0].dent_count==0,"0.22.0 boosted stunt ramps cause zero self-damage to the player car");
   }
  }
 }
 std::cout<<"PASS "<<checks<<" rigidbody/suspension/airborne/pole-impact/dent/repair/0.22-full-suite checks\n";return 0;
 }catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
