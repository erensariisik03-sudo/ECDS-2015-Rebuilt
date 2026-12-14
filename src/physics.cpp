#include "physics.hpp"
#include "car_catalog.hpp"
#include <btBulletDynamicsCommon.h>
#include <BulletDynamics/Vehicle/btRaycastVehicle.h>
#include <BulletDynamics/Vehicle/btWheelInfo.h>
#include <vector>

namespace extreme {
namespace {
btVector3 bt(Vec3 p){return{p.x,p.y,p.z};}
Vec3 vec(const btVector3&p){return{p.x(),p.y(),p.z()};}
btQuaternion bq(Quat q){return{q.x,q.y,q.z,q.w};}
Quat quat(const btQuaternion&q){return{q.x(),q.y(),q.z(),q.w()};}
btTransform pose(const Car&c){btTransform t;t.setIdentity();t.setOrigin(bt(c.position));t.setRotation(bq(c.rotation));return t;}
std::unique_ptr<btCollisionShape> make_chassis_hull(){
 // Raised & beveled sports-car hull around COM (Y≈0.41m):
 // - Belly sits at local Y=-0.14 (world ~0.27m) between the axles so 12-18cm curbs never snag.
 // - Front/rear chin tapers up to local Y=+0.05 (world ~0.46m) at Z=±2.10m to glide over ramps & curbs.
 // - Bumper/body at Y=+0.18 (world ~0.59m) catches walls, poles, and traffic cleanly.
 auto hull=std::make_unique<btConvexHullShape>();
 const float pts[][3]={
  {-0.86f,-0.14f,-1.48f},{ 0.86f,-0.14f,-1.48f},
  {-0.86f,-0.14f, 1.48f},{ 0.86f,-0.14f, 1.48f},
  {-0.88f, 0.05f,-2.10f},{ 0.88f, 0.05f,-2.10f},
  {-0.88f, 0.05f, 2.10f},{ 0.88f, 0.05f, 2.10f},
  {-0.92f, 0.18f,-2.10f},{ 0.92f, 0.18f,-2.10f},
  {-0.92f, 0.18f, 2.10f},{ 0.92f, 0.18f, 2.10f},
  {-0.66f, 0.58f,-0.75f},{ 0.66f, 0.58f,-0.75f},
  {-0.66f, 0.58f, 0.95f},{ 0.66f, 0.58f, 0.95f},
 };
 for(const auto&p:pts)hull->addPoint({p[0],p[1],p[2]},false);
 hull->recalcLocalAabb();
 hull->setMargin(0.02f);
 return hull;
}
struct Actor {
 std::unique_ptr<btCollisionShape> shape;std::unique_ptr<btDefaultMotionState> motion;std::unique_ptr<btRigidBody> body;
 std::unique_ptr<btVehicleRaycaster> ray;std::unique_ptr<btRaycastVehicle> vehicle;
 bool added=false;Vec3 last_position;Quat last_rotation;float last_impact=-10;
 original::Drive drive{};Controls input{};
 std::array<float,4> smooth_susp{};
 int tuned_car_model=-1;
 float stunt_ramp_grace=0.f;
};
}
struct VehiclePhysics::Impl {
 std::array<Car,max_cars>&cars;const Scene&scene;
 btDefaultCollisionConfiguration config;btCollisionDispatcher dispatcher{&config};btDbvtBroadphase broadphase;btSequentialImpulseConstraintSolver solver;
 btDiscreteDynamicsWorld world{&dispatcher,&broadphase,&solver,&config};
 std::unique_ptr<btTriangleMesh> triangles;std::unique_ptr<btBvhTriangleMeshShape> ground_shape;std::unique_ptr<btRigidBody> ground;
 std::array<Actor,max_cars> actors;std::array<btVector3,max_cars> before_velocity;std::array<float,4> visual_hub{.34f,.34f,.34f,.34f};float time=0;
 btVector3 com;
 void apply_car_suspension(Actor& a,int cm){
  if(!a.vehicle||a.tuned_car_model==cm)return;
  a.tuned_car_model=cm;
  bool is_truck=(original::playable_cars[cm].engine_sound==1);
  float stiff_mult=is_truck?0.86f:1.08f;
  float travel_base=is_truck?0.28f:0.22f;
  for(int w=0;w<4;w++){
   auto*p=original::wheel_mounts[w];
   auto&wheel=a.vehicle->getWheelInfo(w);
   float travel=std::max(p[4],travel_base);
   float stiffness=(p[5]/(original::mass*.25f))*stiff_mult;
   float critical=2.f*std::sqrt(stiffness);
   wheel.m_suspensionRestLength1=travel;
   wheel.m_maxSuspensionTravelCm=travel*100.f;
   wheel.m_suspensionStiffness=stiffness;
   wheel.m_wheelsDampingCompression=.44f*critical;
   wheel.m_wheelsDampingRelaxation=.62f*critical;
   wheel.m_maxSuspensionForce=original::mass*9.81f*3.20f;
   wheel.m_rollInfluence=is_truck?0.14f:0.11f;
  }
 }
 Impl(const Scene&s,std::array<Car,max_cars>&c):cars(c),scene(s){
  world.setInternalTickCallback(&Impl::pre_tick,this,true);world.setInternalTickCallback(&Impl::post_tick,this,false);
  world.setGravity({0,-9.81f,0});world.getSolverInfo().m_numIterations=12;
  triangles=std::make_unique<btTriangleMesh>();for(const auto&t:s.collision)if(length(cross(t.b-t.a,t.c-t.a))>1e-5f)triangles->addTriangle(bt(t.a),bt(t.b),bt(t.c),false);
  // Empty geometry is legal in visual-only menu scenes and synthetic tests.
  if(triangles->getNumTriangles()){
   ground_shape=std::make_unique<btBvhTriangleMeshShape>(triangles.get(),true);btRigidBody::btRigidBodyConstructionInfo ci(0,nullptr,ground_shape.get());ground=std::make_unique<btRigidBody>(ci);ground->setFriction(.85f);ground->setUserIndex(-1);world.addRigidBody(ground.get());
  }
  com={original::com_local[0]-original::visual_shift[0],original::com_local[1]-original::visual_shift[1],original::com_local[2]-original::visual_shift[2]};
  for(auto&m:s.meshes)if(m.part==2||m.part==3)visual_hub[(m.part==2?0:2)+(m.pivot.x>0?1:0)]=m.pivot.y;
  for(int i=0;i<max_cars;i++){
   auto&a=actors[i];
   if(i>=max_players){
    // Model-accurate NPC hitboxes: 0=Hatchback (3.9m), 1=Van (4.85m), 2=Sedan (4.45m)
    int nm=(i-max_players)%original::npc_car_count;
    float hx=(nm==1)?0.96f:0.86f;
    float hy=(nm==1)?0.82f:0.58f;
    float hz=(nm==1)?2.42f:(nm==2?2.22f:1.95f);
    a.shape=std::make_unique<btBoxShape>(btVector3(hx,hy,hz));
   }else{
    a.shape=make_chassis_hull();
   }
   btTransform t=pose(cars[i]);t.setOrigin(t*com);
   a.motion=std::make_unique<btDefaultMotionState>(t);btVector3 inertia{0,0,0};float mass=i<max_players?original::mass:1150.f;
   a.shape->calculateLocalInertia(mass,inertia);
   btRigidBody::btRigidBodyConstructionInfo ci(mass,a.motion.get(),a.shape.get(),inertia);
   // Realistic chassis friction (0.22) so cars never climb vertical walls like cats.
   ci.m_friction=i<max_players?.22f:.30f;ci.m_restitution=i<max_players?.05f:.10f;ci.m_linearDamping=i<max_players?.01f:.14f;ci.m_angularDamping=i<max_players?.18f:.35f;
   a.body=std::make_unique<btRigidBody>(ci);a.body->setUserIndex(i);a.body->setActivationState(DISABLE_DEACTIVATION);
   a.body->setCcdMotionThreshold(.25f);a.body->setCcdSweptSphereRadius(.3f);
   if(i>=max_players){/* Real 1150kg dynamic rigidbody for authentic ECDS car-to-car collision physics */}
   else{
    a.ray=std::make_unique<btDefaultVehicleRaycaster>(&world);btRaycastVehicle::btVehicleTuning tune;
    a.vehicle=std::make_unique<btRaycastVehicle>(tune,a.body.get(),a.ray.get());a.vehicle->setCoordinateSystem(0,1,2);
    for(int w=0;w<4;w++){
     auto*p=original::wheel_mounts[w];float travel=std::max(p[4],0.22f),radius=p[3];
     float stiffness=(p[5]/(original::mass*.25f))*1.08f;
     float sag=9.81f/(4*stiffness);
     btVector3 hardpoint(p[0]-original::visual_shift[0],radius+travel-sag,p[2]-original::visual_shift[2]);hardpoint-=com;
     auto&wheel=a.vehicle->addWheel(hardpoint,{0,-1,0},{1,0,0},travel,radius,tune,w<2);
     wheel.m_frictionSlip=w<2?original::frontSidewaysGrip*1.65f:original::rearSidewaysGrip*1.55f;
    }
    apply_car_suspension(a,0);
   }
  }
 }
 ~Impl(){for(auto&a:actors)if(a.added){if(a.vehicle)world.removeVehicle(a.vehicle.get());world.removeRigidBody(a.body.get());}if(ground)world.removeRigidBody(ground.get());}
 void teleport(int id){
  auto&a=actors[id];auto&c=cars[id];auto t=pose(c);t.setOrigin(t*com);
  a.body->setWorldTransform(t);a.motion->setWorldTransform(t);a.body->setInterpolationWorldTransform(t);
  a.body->setLinearVelocity(bt(c.velocity));a.body->setAngularVelocity(bt(c.angular));a.body->clearForces();
  if(a.vehicle)a.vehicle->resetSuspension();
  a.last_position=c.position;a.last_rotation=c.rotation;a.smooth_susp={};
 }
 void sync(){
  for(int i=0;i<max_cars;i++){
   auto&a=actors[i];auto&c=cars[i];
   if(c.active&&!a.added){teleport(i);world.addRigidBody(a.body.get());if(a.vehicle)world.addVehicle(a.vehicle.get());a.added=true;}
   else if(!c.active&&a.added){if(a.vehicle)world.removeVehicle(a.vehicle.get());world.removeRigidBody(a.body.get());a.added=false;}
   if(!a.added)continue;
   if(i>=max_players){
    if(c.stun_timer<=0.f)teleport(i);
    else if(length(c.position-a.last_position)>1.5f)teleport(i);
   }else if(length(c.position-a.last_position)>.005f){teleport(i);}
  }
 }
 void control(int id,const original::Drive&drive,const Controls&input,float dt){
  (void)dt;sync();auto&a=actors[id];
  a.drive=drive;a.input=input;
  int cm=clamp(int(input.car_model),0,original::playable_car_count-1);
  apply_car_suspension(a,cm);
  auto&body=*a.body;auto&vehicle=*a.vehicle;
  auto basis=body.getWorldTransform().getBasis();
  auto f=-basis.getColumn(2),r=basis.getColumn(0);
  auto velocity=body.getLinearVelocity();
  float speed=velocity.dot(f),lat_speed=velocity.dot(r);
  float slip=std::atan2(lat_speed,std::max(1.5f,std::abs(speed)));

  auto angles=original::steer_angles(drive.steer,speed,input.esp);
  if(!input.esp&&std::abs(slip)>.12f){
   float boost=1.f+std::min(.30f,std::abs(slip)*.42f);
   angles[0]=clamp(angles[0]*boost,-.70f,.70f);
   angles[1]=clamp(angles[1]*boost,-.70f,.70f);
  }
  bool abs_locked=(!input.abs&&drive.brake>0.45f&&std::abs(speed)>4.5f);
  if(abs_locked){
   angles[0]*=0.38f;
   angles[1]*=0.38f;
  }
  vehicle.setSteeringValue(-angles[0],0);
  vehicle.setSteeringValue(-angles[1],1);

  float abs_speed=std::abs(speed);
  bool hand_drifting=drive.hand>.08f&&std::abs(drive.steer)>.12f&&speed>4.5f;
  bool power_sliding=std::abs(slip)>.14f&&speed>4.5f;
  bool neutral_rev=(input.throttle>0.05f&&input.handbrake&&abs_speed<2.5f);

  // Authentic per-car original top speed & acceleration (no artificial Stock/Sport/Extreme tiers).
  float tune_force=original::playable_cars[cm].force_mult;
  float tune_top=original::playable_cars[cm].top_mult;

  float speed_ratio=clamp(abs_speed/(original::maxSpeed*tune_top),0.f,1.2f);
  float base_drive_force=0.f;
  if(neutral_rev){
   base_drive_force=0.f;
  }else if(drive.gear>0&&drive.motor>0.001f){
   float torque_shape=1.22f-0.32f*speed_ratio*speed_ratio;
   float top_taper=clamp((1.06f-speed_ratio)*6.5f,0.f,1.f);
   float tc_mult=input.tc?1.0f:(abs_speed<18.f?1.24f:1.12f);
   base_drive_force=drive.motor*11600.f*torque_shape*top_taper*tc_mult*tune_force;
   if(hand_drifting)base_drive_force*=0.95f;
  }else if(drive.gear<0&&drive.motor>0.001f){
   float rev_taper=clamp((1.f-abs_speed/15.f)*2.5f,0.f,1.f);
   base_drive_force=-drive.motor*8200.f*rev_taper*tune_force;
  }

  for(int w=0;w<4;w++){
   auto&wheel=vehicle.getWheelInfo(w);
   float split=(w<2)?0.35f:0.65f;
   float wheel_engine=base_drive_force*(split*.5f);
   vehicle.applyEngineForce(wheel_engine,w);

   float brake_impulse=0.f;
   if(drive.brake>0.001f){
    float b_split=w<2?1.18f:0.82f;
    float abs_mult=input.abs?1.04f:0.86f;
    brake_impulse=drive.brake*24.f*b_split*abs_mult;
   }
   if(w>=2&&drive.hand>0.001f){
    float hb_impulse=neutral_rev?44.f:(hand_drifting?(drive.motor>0.25f&&std::abs(slip)>0.18f?0.f:drive.hand*5.5f):(drive.hand*34.f));
    brake_impulse=std::max(brake_impulse,hb_impulse);
   }
   if(drive.motor<0.01f&&drive.brake<0.01f&&drive.hand<0.01f){
    brake_impulse=std::max(brake_impulse,0.65f);
   }
   vehicle.setBrake(brake_impulse,w);

   float grip=w<2?(original::frontSidewaysGrip*1.70f):(original::rearSidewaysGrip*1.58f);
   if(w>=2){
    if(!input.esp)grip*=0.82f;
    if(drive.hand>0.02f){
     float target_hb=hand_drifting?(input.esp?0.74f:0.56f):0.50f;
     grip=grip*(1.f-drive.hand)+target_hb*drive.hand;
    }
    float steer_mag=std::abs(drive.steer);
    if(!input.tc&&drive.motor>0.35f&&steer_mag>0.15f&&speed>3.5f){
     float oversteer=clamp((drive.motor-0.30f)*steer_mag,0.f,1.f);
     grip*=1.f-0.54f*oversteer;
    }
    if(abs_locked)grip*=0.78f;
    if(power_sliding){
     float drift_factor=clamp((std::abs(slip)-0.10f)/0.50f,0.f,1.f);
     float floor_grip=input.esp?1.08f:0.56f;
     grip=std::max(floor_grip,grip*(1.f-(1.f-original::sidewaysDriftFriction)*0.72f*drift_factor));
    }
   }else{
    if(abs_locked)grip*=0.48f;
    if(power_sliding)grip*=1.06f;
   }
   wheel.m_frictionSlip=std::max(.34f,grip);
  }
 }
 void apply_substep_forces(){
  for(int i=0;i<max_players;i++){
   auto&a=actors[i];if(!a.added||!a.vehicle)continue;
   auto&body=*a.body;auto&vehicle=*a.vehicle;
   auto xform=body.getWorldTransform();
   auto basis=xform.getBasis();
   btVector3 f=-basis.getColumn(2),r=basis.getColumn(0),u=basis.getColumn(1);
   btVector3 vel=body.getLinearVelocity(),ang=body.getAngularVelocity();
   float vf=vel.dot(f),vr=vel.dot(r);
   float speed_mag=vel.length();

   if(speed_mag>0.01f){
    float drag_mag=0.5f*original::airDrag*0.18f*speed_mag*(speed_mag+original::frictionDrag*0.20f);
    body.applyCentralForce(-vel*(drag_mag/speed_mag));
   }

   int grounded_count=0;
   std::array<float,4> comp{};
   for(int w=0;w<4;w++){
    auto&wi=vehicle.getWheelInfo(w);
    if(wi.m_raycastInfo.m_isInContact){
     grounded_count++;
     float rest=std::max(0.01f,wi.m_suspensionRestLength1);
     comp[w]=clamp((rest-wi.m_raycastInfo.m_suspensionLength)/rest,0.f,1.f);
    }
   }
   // Check if car is currently on or entering one of the game's boosted stunt ramps / vertical quarter-pipes / loops!
   Vec3 cpos=vec(xform.getOrigin());
   bool near_stunt_ramp=false;
   bool on_stunt_ramp=false;
   for(const auto& rb:scene.stunt_ramps){
    if(cpos.x>=rb.lo.x-2.0f&&cpos.x<=rb.hi.x+2.0f&&cpos.y>=rb.lo.y-0.8f&&cpos.y<=rb.hi.y+2.5f&&cpos.z>=rb.lo.z-2.0f&&cpos.z<=rb.hi.z+2.0f){
     near_stunt_ramp=true;
     if(f.y()>0.14f&&cpos.x>=rb.lo.x-0.5f&&cpos.x<=rb.hi.x+0.5f&&cpos.y>=rb.lo.y+0.35f&&cpos.y<=rb.hi.y+1.8f&&cpos.z>=rb.lo.z-0.5f&&cpos.z<=rb.hi.z+0.5f){
      on_stunt_ramp=true;
     }
     break;
    }
   }
   if(near_stunt_ramp)a.stunt_ramp_grace=0.75f;
   if(grounded_count<1)continue;
   if(on_stunt_ramp&&a.drive.gear>0&&a.drive.motor>0.08f){
    // Authentic stunt-ramp boost & curved loop downforce so cars rocket cleanly up vertical red-striped quarter-pipes without bogging down!
    float motor_k=std::max(a.drive.motor,0.75f);
    float boost_force=original::mass*(9.81f*std::max(0.f,f.y())*1.45f+15.5f)*motor_k;
    body.applyCentralForce(f*boost_force);
    float grip_down=original::mass*(7.5f+0.22f*std::max(0.f,vf));
    body.applyCentralForce(-u*grip_down);
   }
   if(grounded_count<2)continue;

   // Standard slope assist on normal drivable ramps (3..44 deg, u.y > 0.62) — strictly ZERO on building walls!
   if(!on_stunt_ramp&&a.drive.gear>0&&a.drive.motor>0.08f&&u.y()>0.62f&&f.y()>0.05f&&f.y()<0.70f){
    float ramp_fade=clamp((0.70f-f.y())/0.12f,0.f,1.f);
    float motor_k=std::max(a.drive.motor,0.65f);
    float slope_assist=original::mass*9.81f*f.y()*1.22f*ramp_fade*motor_k;
    float low_spd_push=clamp(1.f-vf/26.f,0.f,1.f)*original::mass*3.6f*ramp_fade*motor_k;
    body.applyCentralForce(f*(slope_assist+low_spd_push));
   }

   float downforce=std::min(1600.f,0.75f*vf*vf);
   body.applyCentralForce(-u*downforce);

   // Progressive anti-roll bar & pitch/roll damping for planted, authentic ECDS suspension feel.
   const float arb_stiffness=4400.f;
   for(int axle=0;axle<2;axle++){
    int wl=axle*2,wr=axle*2+1;
    auto&il=vehicle.getWheelInfo(wl);auto&ir=vehicle.getWheelInfo(wr);
    if(il.m_raycastInfo.m_isInContact&&ir.m_raycastInfo.m_isInContact){
     float arb_force=(comp[wl]-comp[wr])*arb_stiffness;
     btVector3 pl=il.m_raycastInfo.m_hardPointWS-xform.getOrigin();
     btVector3 pr=ir.m_raycastInfo.m_hardPointWS-xform.getOrigin();
     body.applyForce( u*arb_force,pl);
     body.applyForce(-u*arb_force,pr);
    }
   }
   float roll_vel=ang.dot(f),pitch_vel=ang.dot(r);
   body.applyTorque(-f*(roll_vel*1050.f)-r*(pitch_vel*820.f));

   float vh=std::hypot(vf,vr);
   if(vh>3.5f){
    float slip=std::atan2(vr,std::max(1.5f,std::abs(vf)));
    float yaw_vel=ang.dot(u);
    float steer=a.drive.steer;

    if(a.drive.hand>0.1f&&std::abs(steer)>0.1f&&vf>4.5f){
     float target_slip=-steer*(a.input.esp?0.36f:0.58f);
     float slip_err=target_slip-slip;
     float kick_yaw=-steer*a.drive.hand*clamp(vf/14.f,0.3f,1.1f)*(a.input.esp?1550.f:2250.f);
     if(std::abs(slip)<0.56f&&(slip_err*steer<0.f||std::abs(slip)<0.12f)){
      body.applyTorque(u*kick_yaw);
     }
    }

    if((!a.input.esp||!a.input.tc)&&a.drive.motor>0.35f&&std::abs(steer)>0.15f&&vf>5.5f&&std::abs(slip)<0.55f){
     float kick_scale=(!a.input.esp?1350.f:0.f)+(!a.input.tc?750.f:0.f);
     float power_yaw=-steer*a.drive.motor*kick_scale*clamp(vf/16.f,0.35f,1.1f);
     body.applyTorque(u*power_yaw);
    }

    float max_drift_angle=a.input.esp?0.22f:0.62f;
    float abs_slip=std::abs(slip);
    if(abs_slip>0.10f){
     float damp_k=a.input.esp?3400.f:1450.f;
     body.applyTorque(-u*(yaw_vel*damp_k));
    }
    if(abs_slip>max_drift_angle){
     float excess=(abs_slip-max_drift_angle)*(slip>0?1.f:-1.f);
     float restore_k=a.input.esp?18500.f:14500.f;
     body.applyTorque(-u*(excess*restore_k));
    }
    if(abs_slip>0.18f&&abs_slip<1.10f&&a.drive.motor>0.3f&&vf>3.f){
     float carry=a.drive.motor*std::sin(abs_slip)*(a.input.esp?3600.f:5400.f);
     body.applyCentralForce(f*carry);
    }
    if(abs_slip>0.16f&&(-steer*yaw_vel<0.f)){
     body.applyTorque(-u*(steer*1500.f));
    }
   }
  }
 }
 void dent(int id,const btVector3&point,const btVector3&delta,float impulse){
  if(id<0||id>=max_cars)return;auto&a=actors[id];auto&c=cars[id];
  if(time-a.last_impact<.08f||delta.length()<original::damage_minForce||impulse<1400.f||(c.repairing&&a.body->getLinearVelocity().length()<1.5f))return;
  a.last_impact=time;c.damage_scale=1;c.repairing=false;btTransform root=a.body->getWorldTransform();root.setOrigin(root.getOrigin()-root.getBasis()*com);
  DamageHit hit;hit.point=vec(root.inverse()*point);hit.displacement=vec(root.getBasis().transpose()*delta)*(original::damage_multiplier*.42f);hit.seed=++c.damage_version*1664525u+1013904223u;
  if(c.dent_count<16)c.dents[c.dent_count++]=hit;else{for(int i=1;i<16;i++)c.dents[i-1]=c.dents[i];c.dents[15]=hit;}
  float intensity=clamp(float(delta.length())/14.f,0.35f,1.0f);
  Vec3 nrm=length(vec(delta))>0.01f?normalized(vec(delta)):Vec3{0,1,0};
  c.last_burst={vec(point),nrm,intensity,c.last_burst.seq+1};
  if(id<max_players)c.impact_audio=std::max(c.impact_audio,intensity);
 }
 void knock_npc(int npc_id,int player_id,const btVector3&hit_point,float impact_speed){
  auto&npc=cars[npc_id];auto&pl=cars[player_id];auto&na=actors[npc_id];
  npc.stun_timer=std::max(npc.stun_timer,clamp(impact_speed*0.18f,1.4f,3.2f));
  if(na.body){
   Vec3 dir=npc.position-pl.position;dir.y=0;
   if(length(dir)<0.05f)dir=forward(pl.yaw);else dir=normalized(dir);
   float lift=clamp(impact_speed*0.18f,0.8f,4.2f);
   btVector3 rel=hit_point-na.body->getWorldTransform().getOrigin();
   na.body->applyImpulse(btVector3(dir.x*impact_speed*110.f,lift*520.f,dir.z*impact_speed*110.f),rel*0.55f);
  }
  pl.npc_horn=std::max(pl.npc_horn,0.85f);
 }
 static void pre_tick(btDynamicsWorld*w,btScalar){
  auto*self=static_cast<Impl*>(w->getWorldUserInfo());
  for(int i=0;i<max_cars;i++)self->before_velocity[i]=self->actors[i].body->getLinearVelocity();
  self->apply_substep_forces();
 }
 static void post_tick(btDynamicsWorld*w,btScalar){static_cast<Impl*>(w->getWorldUserInfo())->capture_impacts();}
 void capture_impacts(){
  for(int i=0;i<dispatcher.getNumManifolds();i++){
   auto*m=dispatcher.getManifoldByIndexInternal(i);int ia=m->getBody0()->getUserIndex(),ib=m->getBody1()->getUserIndex();
   for(int j=0;j<m->getNumContacts();j++){auto&p=m->getContactPoint(j);
    float imp=p.getAppliedImpulse();
    if(imp<900.f)continue;
    btVector3 va=(ia>=0&&ia<max_cars)?(ia<max_players?before_velocity[ia]:bt(cars[ia].velocity)):btVector3(0,0,0);
    btVector3 vb=(ib>=0&&ib<max_cars)?(ib<max_players?before_velocity[ib]:bt(cars[ib].velocity)):btVector3(0,0,0);
    btVector3 relative=va-vb;
    btVector3 normal=p.m_normalWorldOnB;
    float closing=std::abs(relative.dot(normal));
    float dv=imp/original::mass;
    if((ia<0||ib<0)&&std::abs(normal.y())>0.65f&&closing<6.5f&&dv<4.5f)continue;
    float impact_force=std::max(closing,dv*1.6f);
    if(ia>=0&&ia<max_players&&ib>=max_players&&ib<max_cars)knock_npc(ib,ia,p.getPositionWorldOnB(),impact_force);
    else if(ib>=0&&ib<max_players&&ia>=max_players&&ia<max_cars)knock_npc(ia,ib,p.getPositionWorldOnA(),impact_force);
    if(imp<1400.f)continue;
    btVector3 delta=normal*impact_force;
    // Suppress static-world self-damage on boosted stunt ramps / quarter-pipes (still dents on real car/wall crashes elsewhere).
    bool a_ramp_safe=(ib<0&&ia>=0&&ia<max_players&&actors[ia].stunt_ramp_grace>0.f);
    bool b_ramp_safe=(ia<0&&ib>=0&&ib<max_players&&actors[ib].stunt_ramp_grace>0.f);
    // Prevent cruising NPCs from taking self-damage from road curbs/seams; only dent NPCs on player impact or while stunned!
    bool a_can_dent=(!a_ramp_safe)&&((ia>=0&&ia<max_players)||(ia>=max_players&&ia<max_cars&&((ib>=0&&ib<max_players)||cars[ia].stun_timer>0.f)));
    bool b_can_dent=(!b_ramp_safe)&&((ib>=0&&ib<max_players)||(ib>=max_players&&ib<max_cars&&((ia>=0&&ia<max_players)||cars[ib].stun_timer>0.f)));
    if(a_can_dent)dent(ia,p.getPositionWorldOnA(),delta,imp);
    if(b_can_dent)dent(ib,p.getPositionWorldOnB(),-delta,imp);
   }
  }
 }
 void step(float dt,int local_only_player=-1){
  for(auto&c:cars){
   c.impact_audio=std::max(0.f,c.impact_audio-dt*3.5f);
   if(c.repairing){c.damage_scale=std::max(0.f,c.damage_scale-original::damage_bounceSpeed/original::damage_maxDeform*dt);c.damage_version++;if(c.damage_scale==0){c.dent_count=0;c.damage_scale=1;c.repairing=false;}}
  }
  for(int i=0;i<max_players;i++)actors[i].stunt_ramp_grace=std::max(0.f,actors[i].stunt_ramp_grace-dt);
  sync();
  if(local_only_player>=0){
   for(int i=0;i<max_players;i++)if(i!=local_only_player&&actors[i].added)teleport(i);
  }
  time+=dt;world.stepSimulation(dt,8,.005f);
  for(int i=0;i<max_players;i++)if(actors[i].added){
   if(local_only_player>=0&&i!=local_only_player){teleport(i);continue;}
   auto&a=actors[i];auto&c=cars[i];
   auto t=a.body->getWorldTransform();
   auto root=t.getOrigin()-t.getBasis()*com;
   Vec3 previous=c.position;
   c.position=vec(root);c.rotation=normalize(quat(t.getRotation()));
   c.velocity=vec(a.body->getLinearVelocity());c.angular=vec(a.body->getAngularVelocity());
   if(length(c.angular)>8.5f){c.angular=normalized(c.angular)*8.5f;a.body->setAngularVelocity(bt(c.angular));}
   auto f=-t.getBasis().getColumn(2),r=t.getBasis().getColumn(0);
   c.yaw=std::atan2(f.x(),-f.z());
   c.speed=a.body->getLinearVelocity().dot(f);
   float lat=a.body->getLinearVelocity().dot(r);
   c.slip_angle=std::atan2(lat,std::max(1.5f,std::abs(c.speed)));
   c.vertical_speed=c.velocity.y;c.yaw_rate=-c.angular.y;
   c.distance+=c.speed*dt;
   int grounded_wheels=0;
   for(int w=0;w<4;w++){
    auto&wheel=a.vehicle->getWheelInfo(w);c.grounded[w]=wheel.m_raycastInfo.m_isInContact;
    if(c.grounded[w])grounded_wheels++;
    auto wheelpoint=wheel.m_raycastInfo.m_hardPointWS+wheel.m_raycastInfo.m_wheelDirectionWS*wheel.m_raycastInfo.m_suspensionLength;
    btTransform rt=t;rt.setOrigin(root);
    float raw_susp=clamp((rt.inverse()*wheelpoint).y()-visual_hub[w],-.14f,.18f);
    a.smooth_susp[w]+=(raw_susp-a.smooth_susp[w])*std::min(1.f,dt*28.f);
    c.suspension[w]=a.smooth_susp[w];
   }
   if(grounded_wheels>0)c.odometer+=length(c.position-previous);
   float abs_spd=std::abs(c.speed);
   bool burnout_spin=(!a.input.tc&&a.input.throttle>0.45f&&abs_spd<12.f&&grounded_wheels>=2);
   float target_drift=0.f;
   if(grounded_wheels>=2&&(abs_spd>2.5f||burnout_spin)){
    float slip_screech=clamp((std::abs(c.slip_angle)-0.13f)/0.34f,0.f,1.f)*clamp(abs_spd/7.5f,0.f,1.f);
    float hb_screech=(a.drive.hand>0.15f&&abs_spd>3.5f)?clamp(a.drive.hand*abs_spd/8.5f,0.f,1.f):0.f;
    float lock_screech=(!a.input.abs&&a.drive.brake>0.45f&&abs_spd>4.5f)?0.80f:0.f;
    float burn_screech=burnout_spin?clamp(a.input.throttle*0.85f,0.f,0.85f):0.f;
    target_drift=std::max({slip_screech,hb_screech,lock_screech,burn_screech});
   }
   c.drift_audio+=(target_drift-c.drift_audio)*clamp(dt*14.f,0.f,1.f);

   // Authentic original ECDS WheelCollider + CarSound RPM physics:
   bool wheels_free=(grounded_wheels==0);
   bool in_neutral_rev=!wheels_free&&((a.input.handbrake&&abs_spd<3.5f)||(a.input.brake>0.05f&&a.input.throttle>0.05f&&abs_spd<2.5f)||(c.gear==0&&abs_spd<2.0f));
   float road_omega=c.speed/original::wheel_radius;
   if(in_neutral_rev){
    c.gear=0;c.engine.gear=0;c.wheel_spin=0.f;
    if(a.input.throttle>0.05f){
     float redline=9000.f*(0.98f+0.02f*std::sin(time*115.f));
     c.engine.rpm+=(redline-c.engine.rpm)*clamp(dt*26.f,0.f,1.f);
    }else{
     c.engine.rpm+=(original::engineIdleRPM-c.engine.rpm)*clamp(dt*5.5f,0.f,1.f);
    }
   }else if(wheels_free){
    // Authentic ECDS airborne free-spin: keep current gear locked (no upshift to 6th!),
    // rev to redline on BOTH forward gas and reverse gas, and coast down very slowly on release.
    bool rev_gas=(a.input.brake>0.05f&&(c.gear<=0||c.speed<=0.8f));
    bool fwd_gas=(a.input.throttle>0.05f);
    if(rev_gas&&!fwd_gas){
     c.gear=-1;c.engine.gear=-1;
    }else if(fwd_gas&&c.engine.gear<=0){
     c.gear=1;c.engine.gear=1;
    }
    float max_omega=140.f;
    if(fwd_gas){
     c.wheel_spin+=a.input.throttle*(max_omega*4.8f)*dt;
     c.wheel_spin=clamp(c.wheel_spin,-max_omega,max_omega);
     float redline=9000.f*(0.98f+0.02f*std::sin(time*115.f));
     c.engine.rpm+=(redline-c.engine.rpm)*clamp(dt*16.f,0.f,1.f);
     c.free_rev_hold=2.0f;
    }else if(rev_gas){
     c.wheel_spin-=a.input.brake*(max_omega*4.8f)*dt;
     c.wheel_spin=clamp(c.wheel_spin,-max_omega,max_omega);
     float redline=9000.f*(0.98f+0.02f*std::sin(time*115.f));
     c.engine.rpm+=(redline-c.engine.rpm)*clamp(dt*16.f,0.f,1.f);
     c.free_rev_hold=2.0f;
    }else if((a.input.brake>0.05f&&c.gear>0)||a.input.handbrake){
     c.free_rev_hold=0.f;
     c.wheel_spin*=std::exp(-12.f*dt);
     c.engine.rpm+=(original::engineIdleRPM-c.engine.rpm)*clamp(dt*8.f,0.f,1.f);
    }else if(c.free_rev_hold>0.f){
     // Hold near redline for 2 full seconds after releasing gas while wheels spin freely in mid-air!
     c.free_rev_hold=std::max(0.f,c.free_rev_hold-dt);
     float redline=8950.f*(0.985f+0.015f*std::sin(time*110.f));
     c.engine.rpm+=(redline-c.engine.rpm)*clamp(dt*10.f,0.f,1.f);
     c.wheel_spin*=std::exp(-0.08f*dt);
    }else{
     // Slow free-wheel inertia coast-down after the 2-second redline hold
     c.wheel_spin*=std::exp(-0.55f*dt);
     c.engine.rpm=original::engineIdleRPM+(c.engine.rpm-original::engineIdleRPM)*std::exp(-0.62f*dt);
    }
   }else{
    c.free_rev_hold=0.f;
    float spin_boost=(burnout_spin?42.f:(!a.input.tc&&a.drive.motor>0.4f&&(std::abs(c.slip_angle)>0.15f||abs_spd<12.f)?a.drive.motor*16.f:0.f))*(c.gear<0?-1.f:1.f);
    float target_omega=road_omega+spin_boost;
    c.wheel_spin+=(target_omega-c.wheel_spin)*clamp(dt*24.f,0.f,1.f);
    c.engine.update(c.wheel_spin,dt,original::playable_cars[clamp(int(c.car_model),0,original::playable_car_count-1)].top_mult);
   }
   a.last_position=c.position;a.last_rotation=c.rotation;
   if(!finite(c.position)||c.position.y< -45){c.position=scene.spawn;c.velocity={};c.angular={};c.rotation={0,0,0,1};c.snapshot_pose();teleport(i);}
  }
  // Sync back dynamic 3D Bullet rigidbody poses for stunned/collided NPC traffic cars!
  for(int i=max_players;i<max_cars;i++)if(actors[i].added&&cars[i].active&&cars[i].stun_timer>0.f){
   auto&a=actors[i];auto&c=cars[i];
   auto t=a.body->getWorldTransform();
   auto root=t.getOrigin()-t.getBasis()*com;
   c.position=vec(root);c.rotation=normalize(quat(t.getRotation()));
   c.velocity=vec(a.body->getLinearVelocity());c.angular=vec(a.body->getAngularVelocity());
   if(length(c.angular)>9.f){c.angular=normalized(c.angular)*9.f;a.body->setAngularVelocity(bt(c.angular));}
   auto f=-t.getBasis().getColumn(2);
   c.yaw=std::atan2(f.x(),-f.z());
   c.speed=a.body->getLinearVelocity().dot(f);
   c.vertical_speed=c.velocity.y;
   c.distance+=c.speed*dt;
   a.last_position=c.position;a.last_rotation=c.rotation;
  }
 }
};
VehiclePhysics::VehiclePhysics(const Scene&s,std::array<Car,max_cars>&c):impl_(std::make_unique<Impl>(s,c)){}
VehiclePhysics::~VehiclePhysics()=default;
void VehiclePhysics::control(int id,const original::Drive&d,const Controls&c,float dt){impl_->control(id,d,c,dt);}
void VehiclePhysics::step(float dt,int local_only_player){impl_->step(dt,local_only_player);}
void VehiclePhysics::teleport(int id){impl_->teleport(id);}
}
